#include "UiResources.hpp"
#include "../util/Log.hpp"
#include <nlohmann/json.hpp>
#include <cmath>
#include <fstream>
#include <stdexcept>
#include <utility>

namespace maptool
{
namespace
{
using json = nlohmann::json;

float number(const json& value, float lo, float hi)
{
	if (!value.is_number()) throw std::runtime_error("expected a number");
	const float v = value.get<float>();
	if (!std::isfinite(v) || v < lo || v > hi) throw std::runtime_error("number out of range");
	return v;
}

sf::Vector2f point(const json& value)
{
	if (!value.is_array() || value.size() != 2) throw std::runtime_error("expected [x, y]");
	return { number(value[0], -8192.f, 8192.f), number(value[1], -8192.f, 8192.f) };
}

// Decode independently so a malformed option does not disable the rest of the UI.
struct Section
{
	const json& data;
	const UiResources& ui;
	std::string path;

	Section child(const char* key) const
	{
		static const auto empty = json::object();
		const auto it = data.find(key);
		const auto name = path + "." + key;
		if (it != data.end() && !it->is_object()) Log::warning(name + " must be an object");
		return { it != data.end() && it->is_object() ? *it : empty, ui, name };
	}

	sf::Color color(const json& value) const
	{
		const auto name = value.get<std::string>();
		if (name.starts_with('#')) return UiColor::parse(name).sf();
		if (!ui.colors.contains(name)) throw std::runtime_error("unknown UI color " + name);
		return ui.color(name).sf();
	}

	template<class Fn>
	void optional(const char* key, Fn decode) const
	{
		const auto it = data.find(key);
		if (it == data.end()) return;
		try { decode(*it); }
		catch (const std::exception& error) { Log::warning(path + "." + key + ": " + error.what()); }
	}

	void read(const char* key, float& dest, float lo = 0.f, float hi = 8192.f) const
	{
		optional(key, [&](const json& v) { dest = number(v, lo, hi); });
	}
	void read(const char* key, int& dest, int lo, int hi) const
	{
		optional(key, [&](const json& v) {
			if (!v.is_number_integer()) throw std::runtime_error("expected integer");
			dest = static_cast<int>(number(v, static_cast<float>(lo), static_cast<float>(hi)));
		});
	}
	void read(const char* key, bool& dest) const
	{
		optional(key, [&](const json& v) { dest = v.get<bool>(); });
	}
	void read(const char* key, std::string& dest) const
	{
		optional(key, [&](const json& v) { dest = v.get<std::string>(); });
	}
	void read(const char* key, sf::Vector2f& dest) const
	{
		optional(key, [&](const json& v) { dest = point(v); });
	}
	void read(const char* key, sf::Color& dest) const
	{
		optional(key, [&](const json& v) { dest = color(v); });
	}
	void read(const char* key, sf::FloatRect& dest) const
	{
		optional(key, [&](const json& v) {
			if (!v.is_array() || v.size() != 4) throw std::runtime_error("expected [x, y, w, h]");
			const sf::FloatRect crop{ { number(v[0], 0.f, 1.f), number(v[1], 0.f, 1.f) },
				{ number(v[2], 0.f, 1.f), number(v[3], 0.f, 1.f) } };
			if (crop.size.x <= 0.f || crop.size.y <= 0.f || crop.position.x + crop.size.x > 1.f
				|| crop.position.y + crop.size.y > 1.f) throw std::runtime_error("crop outside frame");
			dest = crop;
		});
	}
};

void loadIcon(const Section& source, BattleUiStyle::Icon& icon)
{
	source.read("sprite", icon.sprite);
	if (!icon.sprite.empty() && (!source.ui.iconTexture() || !source.ui.icons.contains(icon.sprite)))
	{
		Log::warning(source.path + ": unknown sprite " + icon.sprite);
		icon.sprite.clear();
	}
	source.read("viewBox", icon.viewBox, 1.f, 8192.f);
	source.read("stroke", icon.stroke, 0.f, icon.viewBox);
	source.optional("paths", [&](const json& paths) {
		if (!paths.is_array()) throw std::runtime_error("expected paths array");
		std::vector<std::vector<sf::Vector2f>> decoded;
		for (const auto& path : paths)
		{
			if (!path.is_array() || path.size() < (icon.stroke > 0.f ? 2u : 3u))
				throw std::runtime_error("too few points");
			auto& line = decoded.emplace_back();
			for (const auto& p : path)
			{
				const auto v = point(p);
				if (v.x < 0.f || v.x > icon.viewBox || v.y < 0.f || v.y > icon.viewBox)
					throw std::runtime_error("point outside viewBox");
				if (line.empty() || v != line.back()) line.push_back(v);
			}
			if (line.size() < (icon.stroke > 0.f ? 2u : 3u)) throw std::runtime_error("degenerate path");
		}
		icon.paths = std::move(decoded);
	});
}
}

void UiResources::loadBattleStyle(const std::filesystem::path& file)
{
	std::ifstream in(file);
	if (!in) throw std::runtime_error("missing " + file.generic_string());
	const auto doc = json::parse(in);
	if (doc.value("version", 0) != 1) throw std::runtime_error("battle UI version");
	const Section root{ doc, *this, file.generic_string() };
	BattleUiStyle style;
	const auto tiles = root.child("tiles");
	const auto tile = [&](const char* key, BattleUiStyle::Tile& dest) {
		const auto s = tiles.child(key);
		s.read("fill", dest.fill);
		s.read("outline", dest.outline);
		s.read("thickness", dest.thickness, -64.f, 64.f);
	};
	tile("grid", style.tiles.grid);
	tile("move", style.tiles.move);
	tile("attackRange", style.tiles.attackRange);
	tile("attackTarget", style.tiles.attackTarget);
	tile("skillAlly", style.tiles.skillAlly);
	tile("skillEnemy", style.tiles.skillEnemy);
	tile("selectionGlow", style.tiles.selectionGlow);
	tile("selection", style.tiles.selection);
	tile("cursor", style.tiles.cursor);
	tile("cursorBlocked", style.tiles.cursorBlocked);
	tile("cursorAlly", style.tiles.cursorAlly);
	tile("cursorEnemy", style.tiles.cursorEnemy);
	tile("cursorAttack", style.tiles.cursorAttack);

	{
		const auto s = root.child("layout");
		s.read("maxMarginRatio", style.layout.maxMarginRatio, 0.f, 0.25f);
		s.read("maxCardWidthRatio", style.layout.maxCardWidthRatio, 0.1f, 0.45f);
		s.read("minRowPadding", style.layout.minRowPadding);
		s.read("minHeaderPadding", style.layout.minHeaderPadding);
		s.read("returnWidth", style.layout.returnWidth, 1.f, 4096.f);
		s.read("commandBottomGaps", style.layout.commandBottomGaps);
		s.read("contextGaps", style.layout.contextGaps);
		s.read("phaseOffset", style.layout.phaseOffset);
		s.read("actorOffset", style.layout.actorOffset);
		s.read("targetOffset", style.layout.targetOffset);
		s.read("commandOffset", style.layout.commandOffset);
		s.read("contextOffset", style.layout.contextOffset);
	}
	{
		const auto s = root.child("unitHp");
		s.read("visible", style.unitHp.visible);
		s.read("widthRatio", style.unitHp.widthRatio, 0.01f, 4.f);
		s.read("height", style.unitHp.height, 0.1f, 256.f);
		s.read("offset", style.unitHp.offset);
		s.read("border", style.unitHp.border);
		s.read("highlightHeight", style.unitHp.highlightHeight);
		s.read("track", style.unitHp.track);
		s.read("ally", style.unitHp.ally);
		s.read("enemy", style.unitHp.enemy);
		s.read("highlight", style.unitHp.highlight);
	}
	{
		const auto s = root.child("arrow");
		s.read("visible", style.arrow.visible);
		s.read("offset", style.arrow.offset);
		s.read("scale", style.arrow.scale, 0.01f, 20.f);
		s.read("wingHeight", style.arrow.wingHeight);
		s.read("notchRatio", style.arrow.notchRatio, 0.f, 1.f);
		s.read("tipExtension", style.arrow.tipExtension);
		s.optional("layers", [&](const json& layers) {
			if (!layers.is_array()) throw std::runtime_error("expected arrow layers");
			std::vector<BattleUiStyle::ArrowLayer> decoded;
			for (const auto& layer : layers)
				decoded.push_back({ number(layer.at("halfWidth"), 0.1f, 512.f),
					number(layer.at("y"), -512.f, 512.f), s.color(layer.at("color")) });
			style.arrow.layers = std::move(decoded);
		});
	}
	{
		const auto s = root.child("frame");
		s.read("top", style.frame.top);
		s.read("bottom", style.frame.bottom);
		s.read("shadow", style.frame.shadow);
		s.read("shadowOutline", style.frame.shadowOutline);
		s.read("shadowOffset", style.frame.shadowOffset);
		s.read("shadowStroke", style.frame.shadowStroke);
		s.read("stroke", style.frame.stroke);
		s.read("cardCut", style.frame.cardCut);
		s.read("phaseCutRatio", style.frame.phaseCutRatio, 0.f, 0.49f);
		s.read("trim", style.frame.trim);
	}
	{
		const auto s = root.child("gem");
		s.read("visible", style.gem.visible);
		s.read("border", style.gem.border);
		s.read("stroke", style.gem.stroke);
		s.read("highlight", style.gem.highlight);
		s.read("highlightScale", style.gem.highlightScale);
		s.read("highlightLift", style.gem.highlightLift);
		s.read("accent", style.gem.accent);
		s.read("enemy", style.gem.enemy);
		s.read("inner", style.gem.inner);
	}
	{
		const auto s = root.child("phase");
		s.read("endInset", style.phase.endInset);
		s.read("endRadius", style.phase.endRadius);
		s.read("centerRadius", style.phase.centerRadius);
		s.read("textGap", style.phase.textGap);
		s.read("padding", style.phase.padding);
	}
	{
		const auto s = root.child("card");
		s.read("padding", style.card.padding);
		s.read("maxPaddingRatio", style.card.maxPaddingRatio, 0.f, 0.25f);
		s.read("portraitInset", style.card.portraitInset);
		s.read("cornerInset", style.card.cornerInset);
		s.read("cornerRadius", style.card.cornerRadius);
		s.read("titleHeightRatio", style.card.titleHeightRatio, 0.f, 1.f);
		s.read("titleGemOffset", style.card.titleGemOffset);
		s.read("titleGemRadius", style.card.titleGemRadius);
		s.read("nameInset", style.card.nameInset);
		s.read("nameFontSize", style.card.nameFontSize, 1, 256);
		s.read("ruleHeight", style.card.ruleHeight);
		s.read("ruleEnd", style.card.ruleEnd);
	}
	const auto loadPortrait = [&](const char* key, BattleUiStyle::Portrait& portrait) {
		const auto s = root.child(key);
		s.read("widthRatio", portrait.widthRatio, 0.01f, 0.8f);
		const auto defaultDirection = portrait.direction;
		s.read("direction", portrait.direction);
		s.read("animation", portrait.animation);
		s.read("frameIndex", portrait.frameIndex, 0, 65535);
		s.read("crop", portrait.crop);
		s.read("titleAbovePortrait", portrait.titleAbovePortrait);
		s.read("titleOffset", portrait.titleOffset);
		s.read("headerPadding", portrait.headerPadding);
		s.read("barBottomGap", portrait.barBottomGap);
		if (portrait.direction != "up" && portrait.direction != "down" && portrait.direction != "left" && portrait.direction != "right")
		{
			Log::warning(s.path + ": invalid direction " + portrait.direction);
			portrait.direction = defaultDirection;
		}
	};
	loadPortrait("actor", style.actor);
	loadPortrait("target", style.target);
	{
		const auto s = root.child("status");
		s.read("size", style.status.size, 1.f, 512.f);
		s.read("gap", style.status.gap);
		s.read("background", style.status.background);
		s.read("hover", style.status.hover);
		s.read("stroke", style.status.stroke);
		s.read("hoverStroke", style.status.hoverStroke);
		s.read("wait", style.status.wait);
		s.read("cover", style.status.cover);
	}
	{
		const auto s = root.child("gauge");
		s.read("bottomPadding", style.gauge.bottomPadding);
		s.read("maxHeight", style.gauge.maxHeight);
		s.read("heightRatio", style.gauge.heightRatio, 0.01f, 0.8f);
		s.read("numberGap", style.gauge.numberGap);
		s.read("groupSeparator", style.gauge.groupSeparator);
		s.read("valueSeparator", style.gauge.valueSeparator);
		s.read("track", style.gauge.track);
		s.read("border", style.gauge.border);
		s.read("stroke", style.gauge.stroke);
		s.read("bottomTint", style.gauge.bottomTint);
		s.read("highlight", style.gauge.highlight);
		s.read("highlightHeight", style.gauge.highlightHeight);
		s.read("allyHp", style.gauge.allyHp);
		s.read("enemyHp", style.gauge.enemyHp);
		s.read("st", style.gauge.st);
		s.read("mp", style.gauge.mp);
	}
	{
		const auto s = root.child("context");
		s.read("top", style.context.top);
		s.read("bottom", style.context.bottom);
		s.read("textPadding", style.context.textPadding);
		s.read("gemGap", style.context.gemGap);
		s.read("gemRadius", style.context.gemRadius);
	}
	{
		const auto s = root.child("command");
		s.read("fontSize", style.command.fontSize, 1, 256);
		s.read("cut", style.command.cut);
		s.read("stroke", style.command.stroke);
		s.read("selectedStroke", style.command.selectedStroke);
		s.read("edge", style.command.edge);
		s.read("disabledEdge", style.command.disabledEdge);
		s.read("selected", style.command.selected);
		s.read("hoverEdge", style.command.hoverEdge);
		s.read("hover", style.command.hover);
		s.read("hoverInset", style.command.hoverInset);
		s.read("iconSize", style.command.iconSize);
		s.read("iconHeightRatio", style.command.iconHeightRatio, 0.f, 1.f);
		s.read("iconWidthRatio", style.command.iconWidthRatio, 0.f, 1.f);
		s.read("iconGapRatio", style.command.iconGapRatio, 0.f, 5.f);
		s.read("padding", style.command.padding);
	}
	{
		const auto s = root.child("hint");
		s.read("visible", style.hint.visible);
		s.read("offset", style.hint.offset);
		s.read("width", style.hint.width, 1.f, 4096.f);
		s.read("heightPadding", style.hint.heightPadding);
		s.read("rowGap", style.hint.rowGap);
		s.read("capWidth", style.hint.capWidth, 1.f, 4096.f);
		s.read("inset", style.hint.inset);
		s.read("capPadding", style.hint.capPadding);
		s.read("textGap", style.hint.textGap);
		s.read("rightPadding", style.hint.rightPadding);
		s.read("top", style.hint.top);
		s.read("bottom", style.hint.bottom);
		s.read("capTop", style.hint.capTop);
		s.read("capBottom", style.hint.capBottom);
		s.read("keyColor", style.hint.keyColor);
	}
	{
		const auto s = root.child("skills");
		s.read("maxRows", style.skills.maxRows, 1, 128);
		s.read("rowHeight", style.skills.rowHeight, 1.f, 4096.f);
		s.read("width", style.skills.width, 1.f, 4096.f);
		s.read("padding", style.skills.padding);
		s.read("focusInset", style.skills.focusInset);
		s.read("focusStroke", style.skills.focusStroke);
		s.read("labelPadding", style.skills.labelPadding);
	}
	{
		const auto s = root.child("tooltip");
		s.read("margin", style.tooltip.margin);
		s.read("padding", style.tooltip.padding);
		s.read("gap", style.tooltip.gap);
		s.read("minTextWidth", style.tooltip.minTextWidth);
		s.read("maxTextWidth", style.tooltip.maxTextWidth, 1.f, 4096.f);
		s.read("lineSpacing", style.tooltip.lineSpacing);
		s.read("detailSpacing", style.tooltip.detailSpacing);
		s.read("sectionGap", style.tooltip.sectionGap);
		s.read("topOffset", style.tooltip.topOffset, -4096.f, 4096.f);
		s.read("tipInset", style.tooltip.tipInset);
		s.read("tipWidth", style.tooltip.tipWidth);
		s.read("tipHalfHeight", style.tooltip.tipHalfHeight);
	}
	const auto shapes = root.child("icons");
	loadIcon(shapes.child("attack"), style.icons.attack);
	loadIcon(shapes.child("skill"), style.icons.skill);
	loadIcon(shapes.child("defend"), style.icons.defend);
	loadIcon(shapes.child("wait"), style.icons.wait);
	loadIcon(shapes.child("cover"), style.icons.cover);
	battleHud.style = std::move(style);
	Log::info("loaded battle UI " + file.generic_string());
}
}
