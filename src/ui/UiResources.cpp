#include "UiResources.hpp"
#include "UiStyleReader.hpp"
#include "../manager/KeyManager.hpp"
#include "../model/MapFile.hpp"
#include "../model/Localization.hpp"
#include "../util/Log.hpp"
#include <nlohmann/json.hpp>
#include <algorithm>
#include <climits>
#include <fstream>
#include <unordered_set>
#include <set>

namespace maptool
{
namespace
{
using json = nlohmann::json;

std::optional<std::filesystem::path> childPath(const std::filesystem::path& root, const std::string& relative)
{
	if (relative.empty()) return std::nullopt;
	const std::filesystem::path rel(relative);
	if (rel.is_absolute()) return std::nullopt;
	for (const auto& part : rel)
		if (part == "..") return std::nullopt;
	auto full = (root / rel).lexically_normal();
	const auto rootText = root.lexically_normal().generic_string();
	const auto fullText = full.generic_string();
	if (fullText != rootText && !fullText.starts_with(rootText + "/")) return std::nullopt;
	return full;
}

sf::Vector2f size2(const json& value, const char* field)
{
	if (value.is_array() && value.size() == 2) return { value[0].get<float>(), value[1].get<float>() };
	if (value.is_object() && value.contains("width") && value.contains("height"))
		return { value.at("width").get<float>(), value.at("height").get<float>() };
	throw std::runtime_error(std::string(field) + " needs a size");
}

json readJson(const std::filesystem::path& file)
{
	std::ifstream in(file);
	if (!in) throw std::runtime_error("missing " + file.generic_string());
	return json::parse(in);
}

UiMapStyle readMapStyle(const uiStyle::Section& style, sf::Vector2f window)
{
	UiMapStyle result{};
	const auto& data = style.data;
	const auto metric = [](const json& object, const char* key, float minimum = 0.f) {
		try { return uiStyle::number(object.at(key), minimum, 8192.f); }
		catch (const std::exception& e) { throw std::runtime_error(std::string(key) + ": " + e.what()); }
	};
	const auto pair = [&](const char* key, float minimum) {
		const auto v = uiStyle::point(data.at(key));
		if (v.x < minimum || v.y < minimum) throw std::runtime_error(std::string(key) + " out of range");
		return v;
	};
	result.minWidth = metric(data, "minWidth", 1.f);
	result.baseWindow = pair("baseWindow", 1.f);
	result.windowStep = pair("windowStep", 0.f);
	result.maxSpacing = pair("maxSpacing", 1.f);
	result.margin = pair("margin", 0.f);
	result.centerOffset = uiStyle::point(data.at("centerOffset"));
	result.labelClearance = pair("labelClearance", 0.f);
	result.pathInset = metric(data, "pathInset");
	result.labelTop = metric(data, "labelTop");
	result.labelHeight = metric(data, "labelHeight", 1.f);
	result.labelPadding = metric(data, "labelPadding");
	const auto& ui = style.ui;
	const float minWidth = std::min(window.x, std::max(result.minWidth, result.baseWindow.x));
	const float minHeight = std::min(window.y, result.baseWindow.y);
	if (minWidth <= 2.f * (ui.padding + result.margin.x)
		|| minHeight <= 2.f * (ui.padding + result.margin.y) + ui.titleHeight + ui.titleGap + ui.footerHeight)
		throw std::runtime_error("window and margin leave no map area");

	const auto line = [&](const char* key) {
		const auto& value = data.at(key);
		UiMapStyle::Line out{};
		out.color = style.color(value.at("color"));
		out.width = metric(value, "width", 1.f);
		if (value.contains("dash") || value.contains("gap"))
		{
			out.dash = metric(value, "dash", 1.f);
			out.gap = metric(value, "gap", 1.f);
		}
		return out;
	};
	const auto marker = [&](const char* key) {
		const auto& value = data.at(key);
		UiMapStyle::Marker out;
		out.label = style.color(value.at("label"));
		const auto& layers = value.at("layers");
		if (!layers.is_array() || layers.empty()) throw std::runtime_error(std::string(key) + ".layers is empty");
		for (const auto& layer : layers)
		{
			const auto path = style.path + "." + key + ".layers[" + std::to_string(out.layers.size()) + "]";
			auto& part = out.layers.emplace_back();
			part.size = metric(layer, "size", 1.f);
			if (layer.contains("offset")) part.offset = uiStyle::point(layer.at("offset"));
			part.color = style.color(layer.at("color"));
			part.currentColor = layer.contains("currentColor") ? style.color(layer.at("currentColor")) : part.color;
			const auto shape = layer.at("shape").get<std::string>();
			using Shape = UiMapStyle::Layer::Shape;
			if (shape == "gem") part.shape = Shape::Gem;
			else if (shape == "star") part.shape = Shape::Star;
			else if (shape == "arrow") part.shape = Shape::Arrow;
			else if (shape == "circle")
			{
				part.shape = Shape::Circle;
				part.outline = style.color(layer.at("outline"));
				part.outlineWidth = metric(layer, "outlineWidth");
				part.segments = static_cast<std::size_t>(uiStyle::number(layer.at("segments"), 3.f, 512.f));
			}
			else if (shape == "icon")
			{
				part.shape = Shape::Icon;
				uiStyle::loadIcon({layer, ui, path}, part.icon);
				if (part.icon.empty()) throw std::runtime_error(path + " needs a sprite or paths");
			}
			else throw std::runtime_error(path + " unknown shape " + shape);
		}
		return out;
	};
	result.road = line("road");
	result.door = line("door");
	result.indoor = marker("indoor");
	result.outdoor = marker("outdoor");
	result.current = marker("current");
	const auto& cursor = data.at("current");
	if (cursor.contains("bobHeight")) result.bobHeight = uiStyle::number(cursor.at("bobHeight"), 0.f, 30.f);
	if (cursor.contains("bobPeriod")) result.bobPeriod = uiStyle::number(cursor.at("bobPeriod"), .2f, 10.f);
	return result;
}

FieldUiStyle readFieldStyle(const std::filesystem::path& file, const UiResources& ui)
{
	const auto doc = readJson(file);
	if (doc.value("version", 0) != 1) throw std::runtime_error("field UI version");
	const uiStyle::Section root{ doc, ui, file.generic_string() };
	FieldUiStyle style;
	const auto panel = [&](const char* id, FieldUiStyle::Panel& dest) {
		const auto section = root.child(id);
		uiStyle::readFrame(section, dest);
		section.read("cut", dest.cut);
	};
	panel("window", style.window);
	panel("button", style.button);
	panel("selected", style.selected);
	panel("key", style.key);
	panel("inset", style.inset);
	uiStyle::readGem(root.child("gem"), style.gem);
	root.read("usePanelTextures", style.usePanelTextures);
	root.read("cornerRadius", style.cornerRadius, 0.f, 32.f);
	root.read("starRadius", style.starRadius, 0.f, 32.f);
	root.read("selectedText", style.selectedText);
	root.read("icon", style.icon);
	const auto icons = root.child("icons");
	for (const auto& item : ui.menuItems)
	{
		if (item.icon.empty() || !icons.data.contains(item.icon)) continue;
		uiStyle::loadIcon(icons.child(item.icon.c_str()), style.icons[item.icon]);
	}
	root.read("rule", style.rule);
	root.read("gaugeBottom", style.gaugeBottom);
	root.read("gaugeHighlight", style.gaugeHighlight);
	const auto hud = root.child("hud");
	hud.read("showLocation", style.hud.showLocation);
	hud.read("margin", style.hud.margin, 0.f, ui.canvas.x * 0.2f);
	hud.read("height", style.hud.height, 36.f, ui.canvas.y * 0.25f);
	hud.read("menuWidth", style.hud.menuWidth, 96.f, ui.canvas.x * 0.4f);
	hud.read("maxLocationWidth", style.hud.maxLocationWidth, 96.f, ui.canvas.x * 0.5f);
	hud.read("pickupCenterY", style.hud.pickupCenterY, 0.f, 1.f);
	hud.read("pickupIconSize", style.hud.pickupIconSize, 1.f, ui.canvas.y * 0.25f);
	hud.read("padding", style.hud.padding, 0.f, style.hud.height * 0.5f);
	hud.read("cut", style.hud.cut);
	const auto hover = root.child("hover");
	hover.read("enemy", style.hover.enemy);
	hover.read("interactable", style.hover.interactable);
	hover.read("walkable", style.hover.walkable);
	hover.read("blocked", style.hover.blocked);
	const auto dialogue = root.child("dialogue");
	auto& d = style.dialogue;
	dialogue.read("showSpeaker", d.showSpeaker);
	dialogue.read("portraitHeightTiles", d.portraitHeightTiles, 0.f, 12.f);
	dialogue.read("portraitMaxWidthRatio", d.portraitMaxWidthRatio, 0.f, 1.f);
	dialogue.read("portraitAlignment", d.portraitAlignment, 0.f, 1.f);
	const auto portraits = dialogue.child("portraits");
	for (const auto& [speaker, entry] : portraits.data.items())
	{
		if (speaker.empty()) continue;
		try
		{
			const auto path = childPath(file.parent_path(), entry.get<std::string>());
			if (!path) throw std::runtime_error("invalid portrait path");
			sf::Texture portrait;
			if (!std::filesystem::is_regular_file(*path) || !portrait.loadFromFile(*path))
				throw std::runtime_error("cannot load " + path->generic_string());
			portrait.setSmooth(true);
			// The battle roster uses the same artwork at thumbnail scale.
			if (!portrait.generateMipmap()) Log::warning(portraits.path + "." + speaker + ": mipmaps unavailable");
			d.portraits.emplace(speaker, std::move(portrait));
		}
		catch (const std::exception& error)
		{
			Log::warning(portraits.path + "." + speaker + ": " + error.what());
		}
	}
	dialogue.read("heightTiles", d.heightTiles, 2.f, 8.f);
	dialogue.read("gapTiles", d.gapTiles, 0.f, 2.f);
	dialogue.read("paddingTiles", d.paddingTiles, 0.1f, 0.9f);
	dialogue.read("textTiles", d.textTiles, 0.2f, 1.f);
	dialogue.read("nameScale", d.nameScale, 0.5f, 1.5f);
	dialogue.read("markerScale", d.markerScale, 0.f, 1.f);
	dialogue.read("bob", d.bob, 0.f, 16.f);
	dialogue.read("text", d.text);
	dialogue.read("name", d.name);
	return style;
}
}

UiColor UiColor::parse(const std::string& text)
{
	if (text.size() != 7 && text.size() != 9) throw std::runtime_error("bad color " + text);
	if (text[0] != '#') throw std::runtime_error("bad color " + text);
	auto hex = [](char c) {
		if (c >= '0' && c <= '9') return c - '0';
		if (c >= 'a' && c <= 'f') return c - 'a' + 10;
		if (c >= 'A' && c <= 'F') return c - 'A' + 10;
		throw std::runtime_error("bad color digit");
	};
	auto byte = [&](int i) { return static_cast<std::uint8_t>(hex(text[i]) * 16 + hex(text[i + 1])); };
	UiColor color;
	color.r = byte(1);
	color.g = byte(3);
	color.b = byte(5);
	color.a = text.size() == 9 ? byte(7) : 255;
	return color;
}

namespace
{
sf::IntRect rect4(const json& value)
{
	if (!value.is_array() || value.size() != 4) throw std::runtime_error("expected [x, y, w, h]");
	return { { value[0].get<int>(), value[1].get<int>() }, { value[2].get<int>(), value[3].get<int>() } };
}

bool fitsSheet(const sf::IntRect& rect, sf::Vector2u size)
{
	return rect.position.x >= 0 && rect.position.y >= 0 && rect.size.x > 0 && rect.size.y > 0
		&& rect.position.x <= int(size.x) - rect.size.x && rect.position.y <= int(size.y) - rect.size.y;
}

void loadInventoryPortraits(UiInventory& inventory, const std::filesystem::path& root, const json& sheet)
{
	const std::string context = "inventory.portraits";
	try
	{
		const auto file = sheet.at("file").get<std::string>();
		const auto path = childPath(root, file);
		sf::Image image;
		if (!path || !std::filesystem::is_regular_file(*path) || !image.loadFromFile(*path))
			throw std::runtime_error("cannot load " + file);
		const auto& regions = sheet.at("regions");
		if (!regions.is_object()) throw std::runtime_error("expected regions by character ID");
		for (const auto& [id, bounds] : regions.items())
		{
			try
			{
				const auto rect = rect4(bounds);
				if (id.empty() || !fitsSheet(rect, image.getSize())) throw std::runtime_error("invalid portrait region");
				// Separate textures keep the neighbouring figure out of lower mip levels.
				sf::Texture portrait;
				if (!portrait.loadFromImage(image, false, rect)) throw std::runtime_error("cannot load portrait");
				portrait.setSmooth(true);
				if (!portrait.generateMipmap()) Log::warning(context + "." + id + ": mipmaps unavailable");
				inventory.portraits.emplace(id, std::move(portrait));
			}
			catch (const std::exception& error)
			{
				Log::warning(context + ".regions." + id + " (" + file + "): " + error.what());
			}
		}
	}
	catch (const std::exception& error)
	{
		Log::warning(context + ": " + error.what());
	}
}

std::unordered_map<std::string, std::string> stringMap(const json& object)
{
	std::unordered_map<std::string, std::string> out;
	if (!object.is_object()) return out;
	for (auto it = object.begin(); it != object.end(); ++it)
		if (it.value().is_string()) out.emplace(it.key(), it.value().get<std::string>());
	return out;
}

bool loadTexture(sf::Texture& texture, const std::filesystem::path& file, bool smooth)
{
	if (!texture.loadFromFile(file)) return false;
	texture.setSmooth(smooth);
	return true;
}
}

UiColor UiResources::color(const std::string& name) const
{
	const auto found = colors.find(name);
	return found == colors.end() ? UiColor{} : found->second;
}

const sf::Texture* UiResources::panelTexture(const std::string& id) const
{
	const auto found = frames_.find(id);
	return found == frames_.end() ? nullptr : &found->second;
}

const sf::Texture* UiResources::inventoryPortrait(const std::string& characterId) const
{
	if (const auto it = inventory.portraits.find(characterId); it != inventory.portraits.end())
		return &it->second;
	const auto& portraits = fieldStyle.dialogue.portraits;
	const auto it = portraits.find("character." + characterId + ".name");
	return it == portraits.end() ? nullptr : &it->second;
}

// The resource pack sets the overall level. Player percentages scale that mix.
float UiResources::channelVolume(bool enabled, int percent) const
{
	if (!audio || !audioSettings_.masterEnabled || !enabled) return 0.f;
	return volume * audioSettings_.masterVolume / 100.f * percent / 100.f;
}

float UiResources::musicVolume() const
{
	return channelVolume(audioSettings_.musicEnabled, audioSettings_.musicVolume);
}

float UiResources::effectsVolume() const
{
	return channelVolume(audioSettings_.effectsEnabled, audioSettings_.effectsVolume);
}

float UiResources::ambienceVolume() const
{
	return channelVolume(audioSettings_.ambienceEnabled, audioSettings_.ambienceVolume);
}

void UiResources::setAudioSettings(const AudioSettings& settings)
{
	const float previous = effectsVolume();
	audioSettings_ = settings;
	audioSettings_.masterVolume = std::clamp(settings.masterVolume, 0, 100);
	audioSettings_.musicVolume = std::clamp(settings.musicVolume, 0, 100);
	audioSettings_.effectsVolume = std::clamp(settings.effectsVolume, 0, 100);
	audioSettings_.ambienceVolume = std::clamp(settings.ambienceVolume, 0, 100);
	const float level = effectsVolume();
	if (level == previous) return;
	for (auto& [cue, voice] : voices_)
	{
		if (voice.getStatus() == sf::SoundSource::Status::Stopped) continue;
		if (level == 0.f) voice.stop();
		else voice.setVolume(level);
	}
}

void UiResources::play(const std::string& cue)
{
	const float level = effectsVolume();
	if (level == 0.f) return;
	const auto found = voices_.find(cue);
	if (found == voices_.end()) return;
	try
	{
		found->second.setVolume(level);
		found->second.play();
	}
	catch (const std::exception& error)
	{
		audio = false;
		Log::warning(std::string("ui audio playback failed: ") + error.what());
	}
}

void UiResources::refreshText()
{
	// Keep the resource key when the display text changes across language switches.
	const auto translate = [&](const std::string& key, std::string& text) {
		const auto& source = textKeys_.try_emplace(key, text.empty() ? key : text).first->second;
		text = localizedText(source);
	};
	const auto translateMap = [&](const std::string& prefix, auto& strings) {
		for (auto& [id, text] : strings) translate(prefix + id, text);
	};
	const auto translateRows = [&](const std::string& prefix, auto& rows) {
		for (auto& row : rows) translate(prefix + row.id, row.label);
	};
	translate("ui.menu.title", menuTitle);
	translateRows("ui.menu.", menuItems);
	translateRows("ui.inventory.tabs.", inventory.tabs);
	for (auto& tab : inventory.tabs)
	{
		const sf::Text caption(font(),sf::String::fromUtf8(tab.label.begin(),tab.label.end()),16);
		tab.minWidth = caption.getLocalBounds().size.x+15.f;
	}
	translateMap("ui.inventory.labels.", inventory.labels);
	translate("ui.status.title", status.title);
	translateRows("ui.status.gauges.", status.gauges);
	for (auto& row : status.stats) translate("stat." + row.id + ".name", row.label);
	translateRows("ui.status.aliases.", status.aliases);
	translateRows("ui.status.tabs.", status.tabs);
	for (auto& [id, name] : status.classes) translate("class." + id + ".name", name);
	translateMap("ui.status.primary.", status.primary);
	translateMap("ui.status.effectKinds.", status.effectKinds);
	translateMap("ui.status.labels.", status.labels);
	translateMap("ui.equipment.labels.", equipment.labels);
	translateMap("ui.journal.labels.", journal.labels);
	translateMap("ui.map.labels.", mapPage.labels);
	translateMap("ui.saveLoad.labels.", saveLoad.labels);
	translate("ui.settings.shade.label", shadeLabel);
	translateRows("ui.settings.shade.", shades);
	translateMap("ui.common.", labels);
	translateMap("ui.keys.", keyLabels);
}

bool UiResources::load(const sf::Font& fallback)
{
	ok_ = false;
	textKeys_.clear();
	font_ = &fallback;
	battleHud = {};
	const auto root = projectDirectory() / "ui";
	const auto configFile = root / "ui_config.json";
	if (!std::filesystem::exists(configFile))
	{
		Log::warning("field menu disabled, missing " + configFile.generic_string());
		return false;
	}
	try
	{
		const json config = readJson(configFile);
		if (config.value("version", 0) != 1) throw std::runtime_error("ui_config version");
		const auto canvasSize = size2(config.at("canvas"), "canvas");
		if (!(canvasSize.x > 0.f) || !(canvasSize.y > 0.f)) throw std::runtime_error("canvas size");
		canvas = canvasSize;
		if (const auto hud = config.find("battleHud"); hud != config.end())
		{
			battleHud.margin = hud->value("margin", battleHud.margin);
			battleHud.gap = hud->value("gap", battleHud.gap);
			const auto hudSize = [&](const char* key, sf::Vector2f fallback) {
				if (!hud->contains(key)) return fallback;
				const auto size = size2(hud->at(key), key);
				return size.x >= 60.f && size.y >= 32.f ? size : fallback;
			};
			battleHud.phase = hudSize("phase", battleHud.phase);
			battleHud.actor = hudSize("actor", battleHud.actor);
			battleHud.command = hudSize("command", battleHud.command);
			battleHud.margin = std::max(0.f, battleHud.margin);
			battleHud.gap = std::clamp(battleHud.gap, 4.f, 30.f);
		}
		for (auto it = config.at("colors").begin(); it != config.at("colors").end(); ++it)
			colors.emplace(it.key(), UiColor::parse(it.value().get<std::string>()));
		if (!colors.contains("text") || !colors.contains("gold") || !colors.contains("dimmer"))
			throw std::runtime_error("colors missing text, gold, or dimmer");
		if (!colors.contains("ink")) colors.emplace("ink", colors.at("text"));
		if (colors.contains("secondary") && !colors.contains("muted")) colors.emplace("muted", colors.at("secondary"));
		if (colors.contains("track") && !colors.contains("gaugeBack")) colors.emplace("gaugeBack", colors.at("track"));
		for (auto it = config.at("panels").begin(); it != config.at("panels").end(); ++it)
		{
			const auto& value = it.value();
			UiPanel panel;
			panel.file = value.at("file").get<std::string>();
			panel.slice = value.at("slice").get<int>();
			panel.top = value.at("top").get<std::string>();
			panel.bottom = value.at("bottom").get<std::string>();
			panel.pattern = value.value("pattern", false);
			if (!colors.contains(panel.top) || !colors.contains(panel.bottom))
				throw std::runtime_error("panel color " + it.key());
			if (panel.slice <= 0) throw std::runtime_error("panel slice " + it.key());
			panels.emplace(it.key(), std::move(panel));
			if (!childPath(root, panels.at(it.key()).file)) throw std::runtime_error("panel path " + it.key());
		}
		const auto& icon = config.at("icons");
		const auto iconFile = childPath(root, icon.at("file").get<std::string>());
		if (!iconFile) throw std::runtime_error("icon path");
		for (auto it = icon.at("regions").begin(); it != icon.at("regions").end(); ++it)
			icons.emplace(it.key(), rect4(it.value()));
		for (const auto& name : icon.at("tintable")) tintable.push_back(name.get<std::string>());
		const auto& grainValue = config.at("pattern");
		patternOpacity = grainValue.at("opacity").get<float>();
		const auto grainFile = childPath(root, grainValue.at("file").get<std::string>());
		if (!grainFile) throw std::runtime_error("pattern path");
		const auto& fontValue = config.at("font");
		const auto& type = fontValue.at("sizes");
		fontTitle = type.at("title").get<int>();
		fontHeading = type.at("heading").get<int>();
		fontBody = type.at("body").get<int>();
		fontSmall = type.at("small").get<int>();
		fontHint = type.at("hint").get<int>();
		lineHeight = fontValue.at("lineHeight").get<float>();
		const auto& metrics = config.at("metrics");
		padding = metrics.at("padding").get<float>();
		titleHeight = metrics.at("titleHeight").get<float>();
		titleGap = metrics.at("titleGap").get<float>();
		iconSize = metrics.at("iconSize").get<float>();
		iconGap = metrics.at("iconGap").get<float>();
		rowInset = metrics.at("rowInset").get<float>();
		rowHeight = metrics.at("rowHeight").get<float>();
		rowGap = metrics.at("rowGap").get<float>();
		keySize = size2(metrics.at("keySize"), "keySize");
		backSize = size2(metrics.at("backSize"), "backSize");
		buttonHeight = metrics.at("buttonHeight").get<float>();
		buttonPadding = metrics.at("buttonPadding").get<float>();
		buttonGap = metrics.at("buttonGap").get<float>();
		sectionGap = metrics.at("sectionGap").get<float>();
		footerHeight = metrics.at("footerHeight").get<float>();
		shadowOffset = size2(metrics.at("shadowOffset"), "shadowOffset");
		ruleWidth = metrics.at("ruleWidth").get<float>();
		if (padding <= 0.f || rowHeight <= 0.f || menuWidth < 0.f) throw std::runtime_error("metrics");
		if (fontValue.at("files").is_array() && !fontValue.at("files").empty())
		{
			const auto fontFile = childPath(root, fontValue.at("files").at(0).get<std::string>());
			if (!fontFile || !ownedFont_.openFromFile(*fontFile))
				Log::warning("ui font missing, using dialogue font");
			else
				font_ = &ownedFont_;
		}
		const auto menuFile = childPath(root, config.at("fieldMenu").get<std::string>());
		if (!menuFile) throw std::runtime_error("menu path");
		const json menu = readJson(*menuFile);
		if (menu.value("version", 0) != 1) throw std::runtime_error("field_menu version");
		menuTitle = menu.at("title").get<std::string>();
		anchor = menu.at("anchor").get<std::string>();
		menuWidth = menu.at("width").get<float>();
		menuRowHeight = rowHeight;
		uiStyle::Section{ menu, *this, menuFile->generic_string() }.read("rowHeight", menuRowHeight, 1.f, canvas.y);
		groupGap = menu.at("groupGap").get<float>();
		showLocation = menu.at("showLocation").get<bool>();
		showShortcuts = menu.at("showShortcuts").get<bool>();
		marker = menu.at("marker").get<std::string>();
		std::unordered_set<std::string> seen;
		for (const auto& item : menu.at("items"))
		{
			UiMenuItem row;
			row.id = item.at("id").get<std::string>();
			if (!seen.insert(row.id).second) throw std::runtime_error("duplicate menu id " + row.id);
			row.label = item.at("label").get<std::string>();
			row.enabled = item.at("enabled").get<bool>();
			row.group = item.at("group").get<std::string>();
			if (!item.at("shortcut").is_null()) row.shortcut = item.at("shortcut").get<std::string>();
			row.icon = item.at("icon").get<std::string>();
			row.file = item.at("file").get<std::string>();
			if (!childPath(root, row.file)) throw std::runtime_error("menu item path " + row.file);
			if (row.shortcut)
			{
				row.key = KeyManager::keyFromName(*row.shortcut);
				if (!row.key) Log::warning("unknown menu shortcut " + *row.shortcut);
			}
			menuItems.push_back(std::move(row));
		}
		if (!seen.contains("keySettings"))
		{
			UiMenuItem keySettings;
			keySettings.id = "keySettings";
			keySettings.group = "system";
			keySettings.icon = "keySettings";
			const auto settingsRow = std::find_if(menuItems.begin(), menuItems.end(), [](const UiMenuItem& item) { return item.id == "settings"; });
			menuItems.insert(settingsRow, std::move(keySettings));
		}
		if (!seen.contains("quit"))
		{
			UiMenuItem quit;
			quit.id = "quit";
			quit.group = "system";
			quit.icon = "back";
			menuItems.push_back(std::move(quit));
		}
		auto loadPage = [&](const std::string& id) {
			const auto found = std::find_if(menuItems.begin(), menuItems.end(), [&](const UiMenuItem& item) { return item.id == id; });
			if (found == menuItems.end()) throw std::runtime_error("missing menu item " + id);
			const auto file = childPath(root, found->file);
			if (!file) throw std::runtime_error("page path");
			const auto local = childPath(profileDirectory(root), found->file);
			json page = readJson(local && std::filesystem::is_regular_file(*local) ? *local : *file);
			if (page.value("version", 0) != 1) throw std::runtime_error(id + " version");
			return page;
		};
		const json inventoryJson = loadPage("inventory");
		inventory.window = size2(inventoryJson.at("window"), "inventory.window");
		if (inventoryJson.contains("shop"))
		{
			const auto& config = inventoryJson.at("shop");
			auto& shop = inventory.shop;
			shop.window = size2(config.at("window"), "inventory.shop.window");
			shop.listWidth = config.at("listWidth").get<float>();
			shop.rows = config.at("rows").get<int>();
			const float width = shop.window.x - 2.f * padding - iconGap;
			const float body = shop.window.y - 2.f * padding - titleHeight - titleGap;
			if (shop.window.x > canvas.x || shop.window.y > canvas.y || body < 680.f
				|| shop.listWidth < 540.f || width - shop.listWidth < 550.f || !config.at("rows").is_number_integer()
				|| shop.rows < 1 || shop.rows > 8 || (body - 292.f) / shop.rows < 70.f)
				throw std::runtime_error("inventory.shop invalid window, listWidth or rows");
		}
		if (inventoryJson.contains("columnWidths"))
		{
			const auto& widths = inventoryJson.at("columnWidths");
			if (!widths.is_array() || widths.size() != inventory.columnWidths.size())
				throw std::runtime_error("inventory.columnWidths");
			for (std::size_t i=0; i<widths.size(); ++i)
			{
				const float width = widths[i].get<float>();
				if (!(width > 0.f && width <= canvas.x)) throw std::runtime_error("inventory.columnWidths");
				inventory.columnWidths[i] = width;
			}
		}
		for (const auto& tab : inventoryJson.at("tabs"))
		{
			const auto id = tab.at("id").get<std::string>();
			if (std::any_of(inventory.tabs.begin(), inventory.tabs.end(), [&](const UiInventory::Tab& other) { return other.id == id; }))
				throw std::runtime_error("duplicate inventory tab " + id);
			inventory.tabs.push_back({ id, tab.at("label").get<std::string>() });
		}
		if (inventoryJson.contains("grid"))
		{
			const auto& dims = inventoryJson.at("grid");
			if (!dims.is_array() || dims.size()!=2 || !dims[0].is_number_integer() || !dims[1].is_number_integer()
				|| dims[0]<1 || dims[0]>8 || dims[1]<1 || dims[1]>8) throw std::runtime_error("inventory.grid");
			inventory.columns = dims[0].get<int>();
			inventory.gridRows = dims[1].get<int>();
		}
		inventory.listWidth = inventoryJson.at("listWidth").get<float>();
		inventory.rowsPerPage = inventoryJson.at("rowsPerPage").get<int>();
		inventory.detailIconSize = inventoryJson.at("detailIconSize").get<float>();
		inventory.labels = stringMap(inventoryJson.at("labels"));
		if (inventoryJson.contains("portraits"))
			loadInventoryPortraits(inventory, root, inventoryJson.at("portraits"));
		if (inventoryJson.contains("icons"))
		{
			const auto& sheet = inventoryJson.at("icons");
			const auto path = childPath(root, sheet.at("file").get<std::string>());
			if (!path || !loadTexture(itemSheet.emplace(), *path, false))
				throw std::runtime_error("inventory icon sheet");
			const auto size = itemSheet->getSize();
			for (const auto& [id, bounds] : sheet.at("regions").items())
			{
				const auto rect = rect4(bounds);
				if (!fitsSheet(rect, size) || icons.contains(id)) throw std::runtime_error("invalid inventory icon " + id);
				itemIcons.emplace(id, rect);
			}
		}
		const json statusJson = loadPage("status");
		status.window = size2(statusJson.at("window"), "status.window");
		status.title = statusJson.at("title").get<std::string>();
		status.portraitSize = statusJson.at("portraitSize").get<float>();
		status.detailPortrait = statusJson.at("detailPortrait").get<float>();
		status.animation = statusJson.at("portrait").at("animation").get<std::string>();
		status.direction = statusJson.at("portrait").at("direction").get<std::string>();
		status.frame = statusJson.at("portrait").at("frame").get<int>();
		status.crop = rect4(statusJson.at("portrait").at("crop"));
		status.rowHeight = statusJson.at("rowHeight").get<float>();
		status.rowsPerPage = statusJson.at("rowsPerPage").get<int>();
		status.nameWidth = statusJson.at("nameWidth").get<float>();
		status.gaugeHeight = statusJson.at("gaugeHeight").get<float>();
		status.footerButton = size2(statusJson.at("footerButton"), "status.footerButton");
		status.skillListWidth = statusJson.at("skillListWidth").get<float>();
		status.skillRowHeight = statusJson.at("skillRowHeight").get<float>();
		status.skillsPerPage = statusJson.at("skillsPerPage").get<int>();
		status.columns = statusJson.at("columns").get<int>();
		const uiStyle::Section style{statusJson, *this, "status"};
		style.read("hoverDelay", status.hoverDelay, 0.f, 2.f);
		style.read("traitHeight", status.traitHeight, 56.f, 120.f);
		style.read("tooltipPadding", status.tooltipPadding, 8.f, 36.f);
		style.read("switchKey", status.switchKey);
		if (!KeyManager::keyFromName(status.switchKey)) throw std::runtime_error("status.switchKey");
		if (statusJson.contains("combatStats"))
		{
			const auto allowed = status.combatStats;
			status.combatStats.clear();
			for (const auto& entry : statusJson.at("combatStats"))
			{
				const auto id = entry.get<std::string>();
				if (std::find(allowed.begin(),allowed.end(),id) == allowed.end()
					|| std::find(status.combatStats.begin(),status.combatStats.end(),id) != status.combatStats.end())
					throw std::runtime_error("invalid status.combatStats entry " + id);
				status.combatStats.push_back(id);
			}
			if (status.combatStats.empty()) throw std::runtime_error("empty status.combatStats");
		}
		if (statusJson.contains("equipment"))
			status.equipment = statusJson.at("equipment").get<decltype(status.equipment)>();
		if (statusJson.contains("symbols"))
			for (const auto& [id, row] : statusJson.at("symbols").items())
			{
				auto& symbol = status.symbols[id];
				symbol.tint = style.color(row.at("color"));
				uiStyle::loadIcon({row,*this,"status.symbols." + id},symbol.icon);
			}
		if (!(status.window.x > 0.f) || !(status.window.y > 0.f) || status.portraitSize <= 0.f || status.detailPortrait <= 0.f
			|| status.rowHeight <= 0.f || status.rowsPerPage <= 0 || status.nameWidth <= 0.f || status.gaugeHeight <= 0.f
			|| status.footerButton.x <= 0.f || status.footerButton.y <= 0.f
			|| status.skillListWidth <= 0.f || status.skillRowHeight <= 0.f || status.skillsPerPage <= 0 || status.columns <= 0)
			throw std::runtime_error("status metrics");
		std::unordered_set<std::string> gaugeIds;
		for (const auto& gauge : statusJson.at("gauges"))
		{
			UiStatus::Gauge row;
			row.id = gauge.at("id").get<std::string>();
			if (!gaugeIds.insert(row.id).second) throw std::runtime_error("duplicate status gauge " + row.id);
			row.label = gauge.at("label").get<std::string>();
			row.max = gauge.at("max").get<std::string>();
			row.color = gauge.at("color").get<std::string>();
			if (!colors.contains(row.color)) throw std::runtime_error("status gauge color " + row.color);
			status.gauges.push_back(std::move(row));
		}
		if (status.gauges.empty()) throw std::runtime_error("status.gauges");
		std::unordered_set<std::string> statIds;
		for (const auto& stat : statusJson.at("stats"))
		{
			const auto id = stat.at("id").get<std::string>();
			if (!statIds.insert(id).second) throw std::runtime_error("duplicate status stat " + id);
			status.stats.push_back({ id, stat.at("label").get<std::string>() });
		}
		if (status.stats.empty()) throw std::runtime_error("status.stats");
		if (statusJson.contains("aliases"))
		{
			for (const auto& stat : statusJson.at("aliases"))
			{
				const auto id = stat.at("id").get<std::string>();
				status.aliases.push_back({ id, stat.at("label").get<std::string>() });
			}
		}
		std::unordered_set<std::string> tabIds;
		for (const auto& tab : statusJson.at("tabs"))
		{
			const auto id = tab.at("id").get<std::string>();
			if (!tabIds.insert(id).second) throw std::runtime_error("duplicate status tab " + id);
			status.tabs.push_back({ id, tab.at("label").get<std::string>() });
		}
		if (!tabIds.contains("stats") || !tabIds.contains("skills") || !tabIds.contains("gear"))
			throw std::runtime_error("status.tabs");
		status.classes = statusJson.contains("classes") ? stringMap(statusJson.at("classes")) : decltype(status.classes){};
		status.primary = stringMap(statusJson.at("primary"));
		status.effectKinds = stringMap(statusJson.at("effectKinds"));
		status.labels = stringMap(statusJson.at("labels"));
		for (const char* key : { "none", "strength", "agility", "vitality", "endurance", "intelligence", "willpower" })
			if (!status.primary.contains(key)) throw std::runtime_error(std::string("status.primary.") + key);
		for (const char* key : { "strike", "spell", "cover" })
			if (!status.effectKinds.contains(key)) throw std::runtime_error(std::string("status.effectKinds.") + key);
		for (const char* key : { "back", "toList", "empty", "emptySkills", "emptyGear", "pool", "skillCost", "costLine", "rangeLine", "primaryLine", "resourceLine", "regenLine", "memberTitle" })
			if (!status.labels.contains(key)) throw std::runtime_error(std::string("status.labels.") + key);
		auto simple = [&](const std::string& id, UiSimplePage& out) {
			json page = loadPage(id);
			out.window = size2(page.at("window"), "window");
			if (page.contains("rowsPerPage")) out.rowsPerPage = page.at("rowsPerPage").get<int>();
			if (page.contains("labels")) out.labels = stringMap(page.at("labels"));
			return page;
		};
		if (seen.contains("equipment")) simple("equipment", equipment);
		simple("journal", journal);
		simple("saveLoad", saveLoad);
		for (const auto* id : { "summary", "damaged", "loadBackup", "restorePrompt", "loadBackupPrompt",
			"saveDone", "restoreDone", "saveFailed", "loadFailed", "unavailable" })
			saveLoad.labels.try_emplace(id);
		const json settingsJson = loadPage("settings");
		settings.window = size2(settingsJson.at("window"), "settings.window");
		const auto presets = settingsJson.value("cameraZoomPresets", cameraZoomPresets);
		if (!std::is_sorted(presets.begin(), presets.end())
			|| !std::includes(cameraZoomPresets.begin(), cameraZoomPresets.end(), presets.begin(), presets.end())
			|| !std::binary_search(presets.begin(), presets.end(), 1.f))
			throw std::runtime_error("settings.cameraZoomPresets must be an ordered subset of [0.5, 1, 2, 3, 4] including 1");
		cameraZoomPresets = presets;
		shadeLabel = settingsJson.at("shade").at("label").get<std::string>();
		shadeDefault = settingsJson.at("shade").at("default").get<std::string>();
		for (const auto& choice : settingsJson.at("shade").at("choices"))
		{
			const auto id = choice.at("id").get<std::string>();
			shades.push_back({ id, choice.at("label").get<std::string>(),
				choice.at("menu").get<float>(), choice.at("detail").get<float>() });
		}
		labels = stringMap(config.at("labels"));
		keyLabels = stringMap(config.at("input").at("keyLabels"));
		toggleAction = config.at("input").at("toggle").get<std::string>();
		confirmAction = config.at("input").at("confirm").get<std::string>();
		rightClickBack = config.at("input").value("rightClickBack", true);
		audio = config.at("audio").value("enabled", false);
		volume = std::clamp(config.at("audio").value("volume", 32.f), 0.f, 100.f);
		selfTestVolume = std::clamp(config.at("audio").value("selfTestVolume", 10.f), 0.f, 100.f);
		previewEnabled = config.at("preview").value("enabled", false);
		previewFile = config.at("preview").value("file", "");
		if (previewEnabled && !childPath(root, previewFile)) throw std::runtime_error("preview path");

		for (const auto& [id, panel] : panels)
		{
			const auto file = childPath(root, panel.file);
			sf::Texture texture;
			if (!file || !loadTexture(texture, *file, false))
				Log::warning("ui panel missing " + panel.file);
			else
				frames_.emplace(id, std::move(texture));
		}
		iconSheet_.emplace();
		if (!loadTexture(*iconSheet_, *iconFile, false))
		{
			Log::warning("ui icons missing");
			iconSheet_.reset();
		}
		grain_.emplace();
		if (!loadTexture(*grain_, *grainFile, false))
		{
			Log::warning("ui grain missing");
			grain_.reset();
		}
		else
			grain_->setRepeated(true);
		if (audio)
		{
			try
			{
				for (const auto& [cue, path] : config.at("audio").items())
				{
					if (!path.is_string()) continue; // Only sound cues have file paths.
					const auto file = childPath(root, path.get<std::string>());
					sf::SoundBuffer buffer;
					if (!file || !buffer.loadFromFile(*file))
						Log::warning(std::string("ui sound missing ") + cue);
					else
						buffers_.emplace(cue, std::move(buffer));
				}
				voices_.reserve(buffers_.size());
				for (const auto& [cue, buffer] : buffers_)
					voices_.emplace(std::piecewise_construct, std::forward_as_tuple(cue), std::forward_as_tuple(buffer));
			}
			catch (const std::exception& error)
			{
				audio = false;
				Log::warning(std::string("ui audio disabled: ") + error.what());
			}
		}
		if (iconSheet_)
		{
			const auto size = iconSheet_->getSize();
			for (auto it = icons.begin(); it != icons.end();)
			{
				const auto& rect = it->second;
				const bool inside = rect.position.x >= 0 && rect.position.y >= 0 && rect.size.x > 0 && rect.size.y > 0
					&& rect.position.x + rect.size.x <= static_cast<int>(size.x)
					&& rect.position.y + rect.size.y <= static_cast<int>(size.y);
				if (!inside)
				{
					Log::warning("ui icon rect out of range " + it->first);
					it = icons.erase(it);
				}
				else
					++it;
			}
		}
		for (const auto& [id, panel] : panels)
		{
			const auto texture = frames_.find(id);
			if (texture == frames_.end()) continue;
			const auto size = texture->second.getSize();
			if (panel.slice * 2 > static_cast<int>(size.x) || panel.slice * 2 > static_cast<int>(size.y))
				Log::warning("ui panel slice exceeds " + id);
		}
		// Game-owned styling is independent of player preferences and language changes.
		fieldStyle = {};
		try
		{
			const auto path = childPath(root, menu.value("style", "field_ui.json"));
			if (!path) throw std::runtime_error("invalid field menu style path");
			if (menu.contains("style") || std::filesystem::is_regular_file(*path))
				fieldStyle = readFieldStyle(*path, *this);
		}
		catch (const std::exception& error)
		{
			Log::warning(std::string("field UI style rejected, using defaults: ") + error.what());
		}
		try
		{
			const auto hud = config.find("battleHud");
			const bool explicitStyle = hud != config.end() && hud->contains("style");
			const auto path = childPath(root, explicitStyle ? hud->at("style").get<std::string>() : "battle_ui.json");
			if (!path) throw std::runtime_error("invalid battleHud.style path");
			if (explicitStyle || std::filesystem::is_regular_file(*path)) loadBattleStyle(*path);
		}
		catch (const std::exception& error)
		{
			Log::warning(std::string("battle UI style rejected, using defaults: ") + error.what());
		}
		// Sprite-backed map layers need the validated icon sheet.
		if (auto row = std::find_if(menuItems.begin(), menuItems.end(), [](const auto& item) { return item.id == "map"; });
			row != menuItems.end() && row->enabled)
		try
		{
			const auto page = simple("map", mapPage);
			mapStyle = readMapStyle({page.at("style"), *this, row->file + ".style"}, mapPage.window);
			const auto point = [](const json& xy) {
				if (!xy.is_array() || xy.size() != 2 || !xy[0].is_number_integer() || !xy[1].is_number_integer())
					throw std::runtime_error("map.places requires integer coordinate pairs");
				return sf::Vector2i{ xy[0].get<int>(), xy[1].get<int>() };
			};
			mapPlaces.clear();
			panoramas.clear();
			atlases.clear();
			if (page.contains("atlases"))
			for (const auto& spec : page.at("atlases"))
			{
				auto [it, fresh] = atlases.try_emplace(spec.at("chapter").get<int>());
				if (!fresh) throw std::runtime_error("duplicate map atlas");
				auto& atlas = it->second;
				atlas.size = point(spec.at("size"));
				if (atlas.size.x <= 0 || atlas.size.y <= 0) throw std::runtime_error("invalid atlas size");
				for (const auto& sheet : spec.at("sheets"))
				{
					const auto xy = point(sheet.at("map"));
					if (!atlas.sheets.emplace(std::pair{xy.x, xy.y}, point(sheet.at("offset"))).second)
						throw std::runtime_error("duplicate atlas sheet");
				}
				for (const auto& value : spec.at("sites"))
				{
					UiAtlas::Site site;
					site.map = point(value.at("map"));
					site.place = {point(value.at("at")), value.at("label").get<std::string>(), value.value("indoor", false)};
					if (site.place.label.empty() || !sf::IntRect{{}, atlas.size}.contains(site.place.position))
						throw std::runtime_error("invalid atlas site");
					if (value.contains("area"))
					{
						const auto& a = value.at("area");
						site.area = sf::IntRect{point(a.at(0)), point(a.at(1))};
						if (site.area->size.x <= 0 || site.area->size.y <= 0) throw std::runtime_error("invalid discovery area");
					}
					atlas.sites.push_back(std::move(site));
				}
			}
			for (const auto& entry : page.at("places"))
			{
				const int chapter = entry.at("chapter").get<int>();
				const UiMapPlace place{ point(entry.at("at")), entry.value("label", ""), entry.value("indoor", false) };
				for (const auto& xy : entry.at("maps"))
				{
					const auto world = point(xy);
					if (!mapPlaces.emplace(std::tuple{ chapter, world.x, world.y }, place).second)
						throw std::runtime_error("map.places duplicate world map " + xy.dump());
				}
			}
			const auto mapImage = [&](const json& entry) {
				const auto file = entry.at("image").get<std::string>();
				auto path = childPath(profileDirectory(root), file);
				if (!path || !std::filesystem::is_regular_file(*path)) path = childPath(root, file);
				if (!path || !std::filesystem::is_regular_file(*path)) throw std::runtime_error("missing " + file);
				return *path;
			};
			worldMap = {};
			if (page.contains("worldMap"))
			try
			{
				const auto& spec = page.at("worldMap");
				worldMap.image = mapImage(spec);
				const uiStyle::Section options{spec, *this, "worldMap"};
				// A legacy chapter entry is a place covering the entire chapter.
				const auto& places = spec.at(spec.contains("places") ? "places" : "chapters");
				if (!places.is_array() || places.empty()) throw std::runtime_error("expected world map places");
				std::set<std::string> labels;
				for (const auto& entry : places)
				{
					auto& marker = worldMap.places.emplace_back();
					marker.at = uiStyle::point(entry.at("at"));
					marker.label = entry.at("label").get<std::string>();
					if (marker.label.empty() || !labels.insert(marker.label).second ||
						marker.at.x < 0.f || marker.at.x > 1.f || marker.at.y < 0.f || marker.at.y > 1.f)
						throw std::runtime_error("invalid world map place " + marker.label);
					if (entry.contains("color")) marker.color = options.color(entry.at("color"));
					const auto& chapter = entry.at("chapter");
					if (!chapter.is_null())
					{
						if (!chapter.is_number_integer() || chapter < 1 || chapter > INT_MAX)
							throw std::runtime_error("invalid chapter for " + marker.label);
						marker.chapter = chapter.get<int>();
					}
					if (entry.contains("maps"))
					{
						const auto& maps = entry.at("maps");
						if (!marker.chapter || !maps.is_array() || maps.empty())
							throw std::runtime_error("invalid maps for " + marker.label);
						for (const auto& xy : maps) marker.maps.push_back(point(xy));
					}
				}
			}
			catch (const std::exception& error)
			{
				worldMap = {};
				Log::warning("world map ignored: " + row->file + ": " + error.what());
			}
			// Optional art augments the normal visited-place graph. A bad art pack
			// must not disable navigation or expose an unvisited layer.
			if (page.contains("panoramas"))
			try
			{
				const auto& specs = page.at("panoramas");
				if (!specs.is_array()) throw std::runtime_error("expected array");
				for (const auto& spec : specs)
				{
					const int chapter = spec.at("chapter").get<int>();
					auto [entry, fresh] = panoramas.try_emplace(chapter);
					if (!fresh || atlases.contains(chapter)) throw std::runtime_error("duplicate chapter");
					auto& layout = entry->second;
					const uiStyle::Section options{spec, *this, "panoramas"};
					layout.margin = uiStyle::number(spec.at("margin"), 0.f, 512.f);
					layout.chapterScale = uiStyle::number(spec.at("chapterScale"), .01f, 8.f);
					layout.houseScale = uiStyle::number(spec.at("houseScale"), .01f, 8.f);
					layout.panSpeed = uiStyle::number(spec.at("panSpeed"), 1.f, 8192.f);
					layout.tabWidth = uiStyle::number(spec.at("tabWidth"), 1.f, 2048.f);
					layout.pinRadius = uiStyle::number(spec.at("pinRadius"), 1.f, 100.f);
					layout.pinColor = options.color(spec.at("pinColor"));
					layout.arrowColor = spec.contains("arrowColor") ? options.color(spec.at("arrowColor")) : layout.pinColor;
					layout.worldPinRadius = spec.contains("worldPinRadius")
						? uiStyle::number(spec.at("worldPinRadius"), 1.f, 100.f) : layout.pinRadius;
					layout.iconSize = uiStyle::number(spec.at("iconSize"), 1.f, std::min(layout.tabWidth, backSize.y));
					layout.houseLabelSize = uiStyle::number(spec.at("houseLabelSize"), 1.f, mapStyle.labelHeight);
					const auto icons = options.child("icons");
					uiStyle::loadIcon(icons.child("indoor"), layout.indoorIcon);
					uiStyle::loadIcon(icons.child("chapter"), layout.chapterIcon);
					uiStyle::loadIcon(icons.child("world"), layout.worldIcon);
					if (layout.indoorIcon.empty() || layout.chapterIcon.empty() || layout.worldIcon.empty())
						throw std::runtime_error("missing map scale icon");
					layout.indoorTop = options.color(spec.at("indoorTop"));
					layout.indoorBottom = options.color(spec.at("indoorBottom"));
					layout.backgroundTop = options.color(spec.at("backgroundTop"));
					layout.backgroundBottom = options.color(spec.at("backgroundBottom"));
					layout.singleWindow = spec.contains("singleWindow") ? uiStyle::point(spec.at("singleWindow")) : mapPage.window;
					if (layout.singleWindow.x > mapPage.window.x || layout.singleWindow.y > mapPage.window.y)
						throw std::runtime_error("singleWindow exceeds map window");
					const auto usable = layout.singleWindow - sf::Vector2f(2.f*padding,2.f*padding + titleHeight + titleGap + footerHeight);
					if (usable.x <= std::max(2.f*layout.margin, mapStyle.labelClearance.x + 4.f*mapStyle.labelPadding + fontSmall)
						|| usable.y <= std::max(2.f*layout.margin, mapStyle.labelHeight + 2.f*mapStyle.labelPadding))
						throw std::runtime_error("panorama has no usable area");
					layout.plate = options.color(spec.at("plate"));
					layout.trim = options.color(spec.at("trim"));
					std::set<std::pair<int,int>> covered;
					for (const auto& sheet : spec.at("sheets"))
					{
						auto& out = layout.sheets.emplace_back();
						out.xAxis = uiStyle::point(sheet.at("xAxis"));
						out.yAxis = uiStyle::point(sheet.at("yAxis"));
						out.rise = uiStyle::point(sheet.at("rise"));
						for (const auto& layer : sheet.at("layers"))
						{
							const auto xy = point(layer.at("map"));
							const auto it = mapPlaces.find({chapter,xy.x,xy.y});
							if (it == mapPlaces.end()) throw std::runtime_error("unknown map " + layer.at("map").dump());
							const auto key = it->second.position;
							if (!covered.emplace(key.x,key.y).second) throw std::runtime_error("duplicate place " + layer.at("map").dump());
							auto site = it->second;
							if (site.label.empty()) site.label = mapNameKey(chapter, xy.x, xy.y);
							std::optional<sf::Vector2i> district;
							if (layer.contains("district"))
							{
								const auto parent = point(layer.at("district"));
								const auto owner = mapPlaces.find({chapter, parent.x, parent.y});
								if (!site.indoor || owner == mapPlaces.end() || owner->second.indoor)
									throw std::runtime_error("invalid outdoor district for " + layer.at("map").dump());
								district = owner->second.position;
							}
							out.layers.push_back({site, district, mapImage(layer), uiStyle::point(layer.at("offset")),
								uiStyle::point(layer.at("label")),uiStyle::point(layer.at("pin"))});
						}
						if (out.layers.empty()) throw std::runtime_error("empty sheet");
					}
					if (layout.sheets.empty()) throw std::runtime_error("missing sheets");
					if (2.f * layout.tabWidth + iconGap > layout.singleWindow.x - 2.f * (padding + backSize.x))
						throw std::runtime_error("invalid map header width");
					for (const auto& [id, place] : mapPlaces)
						if (std::get<0>(id) == chapter && !covered.contains({place.position.x,place.position.y}))
							throw std::runtime_error("missing map layer " + std::to_string(std::get<1>(id)) + "," + std::to_string(std::get<2>(id)));
				}
			}
			catch (const std::exception& error)
			{
				panoramas.clear();
				Log::warning("map panoramas ignored: " + row->file + ": " + error.what());
			}
		}
		catch (const std::exception& error)
		{
			Log::warning("map page disabled: " + row->file + ": " + error.what());
			row->enabled = false;
			mapPlaces.clear();
			atlases.clear();
		}
		refreshText();
		ok_ = true;
		Log::info("field menu loaded");
		return true;
	}
	catch (const std::exception& error)
	{
		Log::error(std::string("field menu rejected: ") + error.what());
		ok_ = false;
		return false;
	}
}
}
