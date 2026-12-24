#include "FieldMenu.hpp"
#include "../model/Localization.hpp"
#include "../battle/SkillNames.hpp"
#include "../battle/BattleCharacterAssets.hpp"
#include "../battle/BattleController.hpp"
#include "../battle/BattleRenderer.hpp"
#include "../field/FieldView.hpp"
#include "../manager/CharacterManager.hpp"
#include "../manager/MapManger.hpp"
#include "../model/Character.hpp"
#include "../render/CharacterFrame.hpp"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <unordered_map>

namespace maptool
{
namespace
{
float snap(float value) { return std::round(value); }

sf::Vector2f snap(sf::Vector2f value) { return { snap(value.x), snap(value.y) }; }

std::vector<std::string> codepoints(const std::string& text)
{
	std::vector<std::string> out;
	for (std::size_t i = 0; i < text.size();)
	{
		const unsigned char lead = static_cast<unsigned char>(text[i]);
		std::size_t length = 1;
		if ((lead & 0xE0) == 0xC0) length = 2;
		else if ((lead & 0xF0) == 0xE0) length = 3;
		else if ((lead & 0xF8) == 0xF0) length = 4;
		if (i + length > text.size()) length = 1;
		out.push_back(text.substr(i, length));
		i += length;
	}
	return out;
}

// SFML 3.1 runs HarfBuzz shaping whenever a text's geometry is built, which costs milliseconds per string
// with the Korean fonts. Shaped texts are kept and reused; only color and position change per draw.
auto& shapedTextCache()
{
	static std::unordered_map<std::string, sf::Text> cache;
	return cache;
}

sf::Text& shapedText(const sf::Font& font, const std::string& text, unsigned size)
{
	auto& cache = shapedTextCache();
	std::string key = std::to_string(reinterpret_cast<std::uintptr_t>(&font)) + ':' + std::to_string(size) + ':' + text;
	auto found = cache.find(key);
	if (found != cache.end()) return found->second;
	if (cache.size() >= 4096) cache.clear();
	found = cache.emplace(std::move(key), sf::Text(font, sf::String::fromUtf8(text.begin(), text.end()), size)).first;
	(void)found->second.getLocalBounds();
	return found->second;
}

float textWidth(const sf::Font& font, const std::string& text, unsigned size)
{
	return shapedText(font, text, size).getLocalBounds().size.x;
}

std::string ellipsis(const sf::Font& font, const std::string& text, unsigned size, float width)
{
	if (textWidth(font, text, size) <= width) return text;
	const auto points = codepoints(text);
	std::string kept;
	for (const auto& point : points)
	{
		const std::string next = kept + point + "…";
		if (textWidth(font, next, size) > width) break;
		kept += point;
	}
	return kept.empty() ? "…" : kept + "…";
}

std::vector<std::string> wrapText(const sf::Font& font, const std::string& text, unsigned size, float width, bool words = false)
{
	std::vector<std::string> lines;
	std::string line;
	for (const auto& point : codepoints(text))
	{
		if (point == "\n")
		{
			lines.push_back(line);
			line.clear();
			continue;
		}
		if (!line.empty() && textWidth(font, line + point, size) > width)
		{
			const auto split = words ? line.find_last_of(' ') : std::string::npos;
			if (split != std::string::npos && split > 0 && point != " "
				&& textWidth(font, line.substr(split + 1) + point, size) <= width)
			{
				lines.push_back(line.substr(0, split));
				line.erase(0, split + 1);
			}
			else
			{
				lines.push_back(line);
				line.clear();
			}
		}
		if (!words || !line.empty() || point != " ") line += point;
	}
	if (!line.empty() || lines.empty()) lines.push_back(line);
	return lines;
}

void drawText(sf::RenderTarget& target, const sf::Font& font, const std::string& text, unsigned size, sf::Vector2f position, sf::Color color)
{
	auto& shape = shapedText(font, text, size);
	shape.setFillColor(color);
	shape.setPosition(snap(position));
	target.draw(shape);
}

void drawCenteredText(sf::RenderTarget& target, const sf::Font& font, const std::string& text, unsigned size, sf::FloatRect rect, sf::Color color)
{
	auto& shape = shapedText(font, text, size);
	shape.setFillColor(color);
	const auto bounds = shape.getLocalBounds();
	shape.setPosition(snap({
		rect.position.x + (rect.size.x - bounds.size.x) * 0.5f - bounds.position.x,
		rect.position.y + (rect.size.y - bounds.size.y) * 0.5f - bounds.position.y
	}));
	target.draw(shape);
}

void drawGradient(sf::RenderTarget& target, sf::FloatRect rect, sf::Color top, sf::Color bottom)
{
	sf::Vertex vertices[4];
	const sf::Vector2f p = { snap(rect.position.x), snap(rect.position.y) };
	const sf::Vector2f s = { snap(rect.size.x), snap(rect.size.y) };
	vertices[0].position = p;
	vertices[1].position = { p.x + s.x, p.y };
	vertices[2].position = { p.x, p.y + s.y };
	vertices[3].position = { p.x + s.x, p.y + s.y };
	vertices[0].color = vertices[1].color = top;
	vertices[2].color = vertices[3].color = bottom;
	target.draw(vertices, 4, sf::PrimitiveType::TriangleStrip);
}

void drawNine(sf::RenderTarget& target, const sf::Texture& texture, sf::FloatRect rect, int slice)
{
	const auto size = texture.getSize();
	const float s = static_cast<float>(std::max(1, slice));
	if (size.x < static_cast<unsigned>(slice * 2) || size.y < static_cast<unsigned>(slice * 2)) return;
	const float x = snap(rect.position.x);
	const float y = snap(rect.position.y);
	const float w = std::max(s * 2.f, snap(rect.size.x));
	const float h = std::max(s * 2.f, snap(rect.size.y));
	auto blit = [&](float dx, float dy, float dw, float dh, int sx, int sy, int sw, int sh) {
		sf::Sprite sprite(texture);
		sprite.setTextureRect({ { sx, sy }, { sw, sh } });
		sprite.setPosition({ dx, dy });
		sprite.setScale({ dw / static_cast<float>(sw), dh / static_cast<float>(sh) });
		target.draw(sprite);
	};
	const int edgeX = static_cast<int>(size.x) - slice * 2;
	const int edgeY = static_cast<int>(size.y) - slice * 2;
	blit(x, y, s, s, 0, 0, slice, slice);
	blit(x + w - s, y, s, s, static_cast<int>(size.x) - slice, 0, slice, slice);
	blit(x, y + h - s, s, s, 0, static_cast<int>(size.y) - slice, slice, slice);
	blit(x + w - s, y + h - s, s, s, static_cast<int>(size.x) - slice, static_cast<int>(size.y) - slice, slice, slice);
	blit(x + s, y, w - s * 2.f, s, slice, 0, edgeX, slice);
	blit(x + s, y + h - s, w - s * 2.f, s, slice, static_cast<int>(size.y) - slice, edgeX, slice);
	blit(x, y + s, s, h - s * 2.f, 0, slice, slice, edgeY);
	blit(x + w - s, y + s, s, h - s * 2.f, static_cast<int>(size.x) - slice, slice, slice, edgeY);
}

bool tintable(const UiResources& resources, const std::string& icon)
{
	return std::find(resources.tintable.begin(), resources.tintable.end(), icon) != resources.tintable.end();
}

void drawIcon(sf::RenderTarget& target, const UiResources& resources, const std::string& icon, sf::FloatRect rect, sf::Color tint)
{
	const auto texture = resources.iconTexture();
	const auto region = resources.icons.find(icon);
	if (!texture || region == resources.icons.end()) return;
	sf::Sprite sprite(*texture);
	sprite.setTextureRect(region->second);
	sprite.setPosition(snap(rect.position));
	const float scale = std::min(rect.size.x / static_cast<float>(region->second.size.x), rect.size.y / static_cast<float>(region->second.size.y));
	sprite.setScale({ scale, scale });
	if (tintable(resources, icon)) sprite.setColor(tint);
	target.draw(sprite);
}

void drawTexturePanel(sf::RenderTarget& target, const UiResources& resources, const std::string& id, sf::FloatRect rect)
{
	const auto found = resources.panels.find(id);
	if (found == resources.panels.end()) return;
	const auto& panel = found->second;
	const float slice = static_cast<float>(panel.slice);
	sf::FloatRect shadow = rect;
	shadow.position += resources.shadowOffset;
	sf::RectangleShape shade(shadow.size);
	shade.setPosition(snap(shadow.position));
	shade.setFillColor(resources.color("shadow").sf());
	target.draw(shade);
	sf::FloatRect inner{ { rect.position.x + slice, rect.position.y + slice }, { std::max(0.f, rect.size.x - slice * 2.f), std::max(0.f, rect.size.y - slice * 2.f) } };
	drawGradient(target, inner, resources.color(panel.top).sf(), resources.color(panel.bottom).sf());
	if (panel.pattern)
	{
		if (const auto grain = resources.grain())
		{
			sf::Sprite pattern(*grain);
			pattern.setPosition(snap(inner.position));
			pattern.setTextureRect({ { 0, 0 }, { static_cast<int>(inner.size.x), static_cast<int>(inner.size.y) } });
			const auto alpha = static_cast<std::uint8_t>(std::clamp(resources.patternOpacity, 0.f, 1.f) * 255.f);
			pattern.setColor({ 255, 255, 255, alpha });
			target.draw(pattern);
		}
	}
	if (const auto texture = resources.panelTexture(id)) drawNine(target, *texture, rect, panel.slice);
}

sf::Color selectedText(const UiResources& ui)
{
	return ui.fieldStyle.usePanelTextures ? ui.color("onSelect").sf() : ui.fieldStyle.selectedText;
}

void drawPanel(sf::RenderTarget& target, const UiResources& ui, const std::string& id, sf::FloatRect rect)
{
	const auto& theme = ui.fieldStyle;
	if (theme.usePanelTextures)
	{
		drawTexturePanel(target, ui, id, rect);
		return;
	}
	const auto& panel = id == "window" ? theme.window : id == "selected" ? theme.selected
		: id == "key" ? theme.key : id == "inset" ? theme.inset : theme.button;
	drawUiFrame(target, panel, rect, panel.cut, panel.trim, panel.stroke);
	if (id != "window" || !theme.gem.showCorners) return;
	const float corner = panel.cut * 0.5f;
	for (float x : { corner, rect.size.x - corner })
		for (float y : { corner, rect.size.y - corner })
			drawUiGem(target, theme.gem, rect.position + sf::Vector2f{ x, y }, theme.cornerRadius, theme.gem.accent);
}

// A thin rule with transparent ends keeps the texture of the panel visible.
void drawRule(sf::RenderTarget& target, const UiResources& ui, float left, float right, float y)
{
	if (right <= left || ui.ruleWidth <= 0.f) return;
	const auto tint = ui.fieldStyle.rule;
	auto clear = tint;
	clear.a = 0;
	const float mid = snap((left + right) * 0.5f);
	const float top = snap(y - ui.ruleWidth * 0.5f), bottom = top + ui.ruleWidth;
	const sf::Vertex strip[] = {
		{ { left, top }, clear }, { { left, bottom }, clear }, { { mid, top }, tint },
		{ { mid, bottom }, tint }, { { right, top }, clear }, { { right, bottom }, clear }
	};
	target.draw(strip, 6, sf::PrimitiveType::TriangleStrip);
}

void drawLeftText(sf::RenderTarget& target, const sf::Font& font, const std::string& text, unsigned size,
	sf::FloatRect rect, sf::Color color)
{
	if (rect.size.x <= 0.f) return;
	const auto label = ellipsis(font, text, size, rect.size.x);
	const auto bounds = shapedText(font, label, size).getLocalBounds();
	drawText(target, font, label, size, { rect.position.x - bounds.position.x,
		rect.position.y + (rect.size.y - bounds.size.y) * 0.5f - bounds.position.y }, color);
}

void drawListLabel(sf::RenderTarget& target, const UiResources& ui, sf::FloatRect row, const std::string& label,
	sf::Color tint, const std::string& value, sf::Color valueTint, const std::string& icon = {})
{
	float left = row.position.x + ui.rowInset;
	float right = row.position.x + row.size.x - ui.rowInset;
	if (!icon.empty())
	{
		drawIcon(target, ui, icon, { { left, row.position.y + (row.size.y - ui.iconSize) * 0.5f },
			{ ui.iconSize, ui.iconSize } }, ui.fieldStyle.icon);
		left += ui.iconSize + ui.iconGap;
	}
	if (!value.empty())
	{
		const auto size = static_cast<unsigned>(ui.fontSmall);
		const float width = std::min(textWidth(ui.font(), value, size), (right - left) * 0.5f);
		drawLeftText(target, ui.font(), value, size, { { right - width, row.position.y }, { width, row.size.y } }, valueTint);
		right -= width + ui.iconGap;
	}
	drawLeftText(target, ui.font(), label, static_cast<unsigned>(ui.fontBody),
		{ { left, row.position.y }, { right - left, row.size.y } }, tint);
}

void drawButtonHover(sf::RenderTarget& target, const UiResources& ui, sf::FloatRect rect)
{
	auto overlay = ui.fieldStyle.button;
	overlay.top = ui.color("hover").sf();
	overlay.bottom = sf::Color::Transparent;
	overlay.shadow = overlay.shadowOutline = sf::Color::Transparent;
	drawUiFrame(target, overlay, rect, overlay.cut, ui.fieldStyle.window.trim, overlay.stroke);
}

std::string tokenFill(std::string text, const std::unordered_map<std::string, std::string>& tokens)
{
	for (const auto& [key, value] : tokens)
	{
		const std::string token = "{" + key + "}";
		for (auto at = text.find(token); at != std::string::npos; at = text.find(token, at + value.size()))
			text.replace(at, token.size(), value);
	}
	return text;
}

UiScreen pageOf(const std::string& id)
{
	if (id == "inventory") return UiScreen::Inventory;
	if (id == "status") return UiScreen::Status;
	if (id == "equipment") return UiScreen::Equipment;
	if (id == "journal") return UiScreen::Journal;
	if (id == "saveLoad") return UiScreen::SaveLoad;
	if (id == "settings") return UiScreen::Settings;
	if (id == "keySettings") return UiScreen::KeySettings;
	return UiScreen::Closed;
}

void drawStyledIcon(sf::RenderTarget& out, const UiResources& ui, const UiIconStyle& icon,
	sf::Vector2f origin, float size, sf::Color tint);

void drawMenuIcon(sf::RenderTarget& out, const UiResources& ui, const std::string& id,
	sf::Vector2f origin, float size, sf::Color tint)
{
	const auto it = ui.fieldStyle.icons.find(id);
	if (it != ui.fieldStyle.icons.end() && !it->second.empty())
		drawStyledIcon(out, ui, it->second, origin, size, tint);
	else
		drawIcon(out, ui, id, { origin, { size, size } }, tint);
}

void drawEmptyPage(sf::RenderTarget& out, const UiResources& ui, UiScreen screen, sf::FloatRect panel,
	float top, const std::string& message)
{
	const auto& theme = ui.fieldStyle;
	const float width = panel.size.x - ui.padding * 2.f;
	const float center = panel.position.x + panel.size.x * 0.5f;
	const float mid = (top + panel.position.y + panel.size.y - ui.padding) * 0.5f;
	const float size = ui.iconSize * 1.5f;
	const float y = mid - ui.sectionGap;
	for (const auto& item : ui.menuItems)
		if (pageOf(item.id) == screen)
		{
			drawMenuIcon(out, ui, item.icon, { center - size * 0.5f, y - size * 0.5f }, size, theme.icon);
			break;
		}
	for (float side : { -1.f, 1.f })
	{
		const float star = center + side * size;
		const float end = center + side * std::min(width * 0.4f, size * 3.f);
		drawRule(out, ui, std::min(star, end), std::max(star, end), y);
		drawUiStar(out, { star, y }, theme.starRadius * 0.72f, theme.gem.accent);
	}
	const auto textSize = static_cast<unsigned>(ui.fontBody);
	const float lineHeight = ui.lineHeight * ui.fontBody;
	float lineY = y + size * 0.5f + ui.iconGap;
	for (const auto& line : wrapText(ui.font(), message, textSize, width))
	{
		drawCenteredText(out, ui.font(), line, textSize, { { panel.position.x + ui.padding, lineY }, { width, lineHeight } }, ui.color("muted").sf());
		lineY += lineHeight;
	}
}

bool memberAttribute(const PartyMember& member, const std::string& id, int& value)
{
	if (!member.profile) return false;
	if (id == "str") value = member.strength;
	else if (id == "agi") value = member.agility;
	else if (id == "vit") value = member.vitality;
	else if (id == "end") value = member.endurance;
	else if (id == "int") value = member.intelligence;
	else if (id == "wil") value = member.willpower;
	else return false;
	return true;
}

bool memberPool(const PartyMember& member, const std::string& id, int& current, int& maximum)
{
	if (!member.profile) return false;
	if (id == "hp") { current = member.hp; maximum = member.maxHp; return true; }
	if (id == "mp") { current = member.mp; maximum = member.maxMp; return true; }
	return false;
}
}

void FieldMenu::drawHud(sf::RenderTarget& target, const MapManger& maps, sf::Vector2i pointer) const
{
	const auto& style = resources_.fieldStyle;
	const auto& hud = style.hud;
	if (!available() || isOpen()) return;
	const auto previous = target.getView();
	sf::View view(resources_.canvas * 0.5f, resources_.canvas);
	view.setViewport(FieldViewTransform::fitViewport(target.getSize(), resources_.canvas));
	target.setView(view);
	const auto& font = resources_.font();
	const auto size = static_cast<unsigned>(resources_.fontSmall);
	const auto ink = resources_.color("ink").sf();
	const auto gold = resources_.color("gold").sf();
	const auto menu = hudMenuRect();
	const float middle = hud.margin + hud.height * 0.5f;
	if (hud.showLocation)
	{
		const auto name = mapLabel(maps);
		const float locationX = menu.position.x + menu.size.x + hud.padding;
		const float space = resources_.canvas.x - hud.margin - locationX;
		const float badge = hud.height;
		const float width = std::min({ space, hud.maxLocationWidth, badge + textWidth(font, name, size) + hud.padding * 2.f });
		if (!name.empty() && width > badge + hud.padding)
		{
			const sf::FloatRect location{ { locationX, hud.margin }, { width, hud.height } };
			drawUiFrame(target, style.window, location, hud.cut, style.window.trim, style.window.stroke);
			const sf::Vector2f compass{ locationX + badge * 0.5f, middle };
			drawUiGem(target, style.gem, compass, badge * 0.31f, style.key.bottom);
			drawUiStar(target, compass, std::min(style.starRadius, badge * 0.3f), gold);
			if (style.gem.showAccent)
				drawUiGem(target, style.gem, compass, badge * 0.075f, style.gem.accent);
			drawLeftText(target, font, name, size, { { locationX + badge, hud.margin }, { width - badge - hud.padding, hud.height } }, ink);
		}
	}
	const bool hover = overHudMenu(pointer, target.getSize());
	const auto& panel = hover ? style.selected : style.window;
	drawUiFrame(target, panel, menu, hud.cut, panel.trim, panel.stroke);
	const auto tint = hover ? style.selectedText : gold;
	const float right = menu.position.x + menu.size.x - hud.padding;
	const float left = menu.position.x + hud.padding;
	const auto hintSize = static_cast<unsigned>(resources_.fontHint);
	const float keyWidth = std::min(menu.size.x * 0.45f, std::max(resources_.keySize.x, textWidth(font, cancelLabel_, hintSize) + hud.padding));
	const float keyHeight = std::min(resources_.keySize.y, hud.height * 0.75f);
	const bool hint = resources_.showShortcuts && !cancelLabel_.empty() && right - left - keyWidth > resources_.fontSmall;
	if (hint)
	{
		const sf::FloatRect key{ { right - keyWidth, middle - keyHeight * 0.5f }, { keyWidth, keyHeight } };
		drawPanel(target, resources_, "key", key);
		drawCenteredText(target, font, ellipsis(font, cancelLabel_, hintSize, keyWidth - style.key.cut * 2.f), hintSize, key, ink);
	}
	const float width = right - left - (hint ? keyWidth + hud.padding * 0.5f : 0.f);
	drawCenteredText(target, font, ellipsis(font, resources_.menuTitle, size, width), size,
		{ { left, hud.margin }, { width, hud.height } }, tint);
	if (loadNoticeSeconds_ > 0.f)
	{
		const auto message = labelOf(resources_.saveLoad.labels, "restoreDone");
		const float noticeWidth = textWidth(font, message, size) + hud.padding * 4.f;
		const sf::FloatRect notice{ { (resources_.canvas.x - noticeWidth) * 0.5f,
			resources_.canvas.y - hud.margin - hud.height }, { noticeWidth, hud.height } };
		drawPanel(target, resources_, "window", notice);
		drawCenteredText(target, font, message, size, notice, ink);
	}
	target.setView(previous);
}

std::string FieldMenu::headingBackLabel() const
{
	return labelOf(resources_.labels, "close");
}

sf::FloatRect FieldMenu::headingBackRect(sf::FloatRect panel, const std::string& label) const
{
	const auto& ui = resources_;
	const float width = std::max(ui.backSize.x, textWidth(ui.font(), label, static_cast<unsigned>(ui.fontHint)) + ui.iconGap * 2.f);
	return { { panel.position.x + panel.size.x - ui.padding - width, panel.position.y + ui.padding }, { width, ui.backSize.y } };
}

void FieldMenu::drawHeading(sf::RenderTarget& target, sf::FloatRect panel, const std::string& title, bool preview) const
{
	const auto& ui = resources_;
	const auto& theme = ui.fieldStyle;
	const auto& font = ui.font();
	const auto heading = static_cast<unsigned>(ui.fontHeading);
	const auto hint = static_cast<unsigned>(ui.fontHint);
	const auto gold = ui.color("gold").sf();
	const float top = panel.position.y + ui.padding;
	const float middle = top + ui.backSize.y * 0.5f;
	const auto label = headingBackLabel();
	const auto button = headingBackRect(panel, label);
	drawPanel(target, ui, "button", button);
	if (hoverId_ == "back") drawButtonHover(target, ui, button);
	drawCenteredText(target, font, label, hint, button, gold);
	float end = button.position.x - ui.iconGap;
	if (preview)
	{
		const auto note = labelOf(ui.labels, "preview");
		const float width = textWidth(font, note, hint);
		drawLeftText(target, font, note, hint, { { end - width, top }, { width, ui.backSize.y } }, ui.color("muted").sf());
		end -= width + ui.iconGap;
	}
	const float x = panel.position.x + ui.padding;
	const auto shown = ellipsis(font, title, heading, end - x - ui.iconGap * 2.f - theme.starRadius * 2.f);
	const float mark = x + textWidth(font, shown, heading) + ui.iconGap + theme.starRadius;
	drawLeftText(target, font, shown, heading, { { x, top }, { end - x, ui.backSize.y } }, gold);
	drawUiStar(target, { mark, middle }, theme.starRadius, gold);
	drawRule(target, ui, mark + theme.starRadius, end, middle);
}

void FieldMenu::draw(sf::RenderTarget& target, const MapManger& maps, CharacterManager& characters, const std::string& playerId, const KeyManager& keys, bool paintMenuFocus) const
{
	if (!available() || !isOpen()) return;
	const auto previous = target.getView();
	sf::View view;
	view.setSize(resources_.canvas);
	view.setCenter(resources_.canvas * 0.5f);
	view.setViewport(FieldViewTransform::fitViewport(target.getSize(), resources_.canvas));
	target.setView(view);

	Live scratch;
	const Live& live = liveData(maps, characters, playerId, scratch);
	const auto ink = resources_.color("ink").sf();
	const auto gold = resources_.color("gold").sf();
	const auto muted = resources_.color("muted").sf();
	const auto onSelect = selectedText(resources_);
	auto wash = [&](const std::string& id, sf::FloatRect rect) {
		if (hoverId_ == id) drawButtonHover(target, resources_, rect);
	};
	float shade = 0.24f;
	for (const auto& choice : resources_.shades)
		if (choice.id == shadeId_) shade = screen_ == UiScreen::Menu ? choice.menu : choice.detail;
	sf::RectangleShape dimmer(resources_.canvas);
	auto dim = resources_.color("dimmer").sf();
	dim.a = static_cast<std::uint8_t>(std::clamp(shade, 0.f, 1.f) * 255.f);
	dimmer.setFillColor(dim);
	target.draw(dimmer);

	auto pageTitle = [&] {
		if (screen_ == UiScreen::SaveLoad && loadOnly_) return labelOf(resources_.saveLoad.labels, "load");
		for (const auto& item : resources_.menuItems)
			if (pageOf(item.id) == screen_) return item.label;
		return resources_.menuTitle;
	};

	if (screen_ == UiScreen::Menu)
	{
		const auto view = menuView(target.getSize());
		target.setView(view);
		const auto& geom = menuGeom();
		const auto& theme = resources_.fieldStyle;
		const auto& frame = theme.window;
		const float top = view.getCenter().y - view.getSize().y * 0.5f;
		const float bottom = top + view.getSize().y;
		const float right = geom.panel.size.x;
		const sf::Vertex background[] = {
			{ { 0.f, top }, frame.top }, { { right, top }, frame.top },
			{ { 0.f, bottom }, frame.bottom }, { { right, bottom }, frame.bottom }
		};
		target.draw(background, 4, sf::PrimitiveType::TriangleStrip);
		sf::RectangleShape edge({ frame.stroke, view.getSize().y });
		edge.setPosition({ right - frame.stroke, top });
		edge.setFillColor(frame.trim);
		target.draw(edge);
		const auto titleSize = static_cast<unsigned>(resources_.fontTitle);
		const float gap = resources_.iconGap;
		const sf::FloatRect titleBox{ geom.panel.position + sf::Vector2f{ resources_.padding, resources_.padding },
			{ geom.panel.size.x - resources_.padding * 2.f, resources_.titleHeight } };
		const auto title = ellipsis(resources_.font(), resources_.menuTitle, titleSize,
			titleBox.size.x - 2.f * gap);
		drawCenteredText(target, resources_.font(), title, titleSize, titleBox, gold);
		const auto center = titleBox.position + titleBox.size * 0.5f;
		const float offset = textWidth(resources_.font(), title, titleSize) * 0.5f + gap;
		for (float side : { -1.f, 1.f })
		{
			const float inner = center.x + side * offset;
			const float outer = center.x + side * titleBox.size.x * 0.5f;
			drawRule(target, resources_, std::min(inner, outer), std::max(inner, outer), center.y);
		}
		for (const auto& row : geom.rows)
		{
			if (row.rule)
			{
				const float y = row.rect.position.y - resources_.groupGap * 0.5f;
				drawRule(target, resources_, row.rect.position.x, row.rect.position.x + row.rect.size.x, y);
				if (theme.gem.showAccent)
					drawUiGem(target, theme.gem, { center.x, y }, std::min(theme.cornerRadius, resources_.groupGap * 0.35f), theme.gem.accent);
			}
			const UiMenuItem* item = nullptr;
			for (const auto& candidate : resources_.menuItems)
				if (candidate.id == row.id) item = &candidate;
			if (!item) continue;
			paintMenuRow(target, row.rect, *item, (paintMenuFocus || confirmation_ == Confirmation::Quit) && row.id == selectedId_, keys);
		}
		if (geom.hasFooter)
		{
			const auto& footer = geom.footer;
			drawRule(target, resources_, footer.position.x, footer.position.x + footer.size.x, footer.position.y);
			const auto mapName = live.preview ? mapLabel(maps) : live.map;
			const float icon = resources_.iconSize;
			const float offset = resources_.rowInset + icon + resources_.iconGap;
			drawIcon(target, resources_, "location", { footer.position + sf::Vector2f{ resources_.rowInset, (footer.size.y - icon) * 0.5f },
				{ icon, icon } }, theme.gem.accent);
			drawLeftText(target, resources_.font(), mapName, static_cast<unsigned>(resources_.fontSmall),
				{ { footer.position.x + offset, footer.position.y }, { footer.size.x - offset, footer.size.y } }, muted);
		}
	}
	else
	{
		const auto panel = pageRect(screen_);
		drawPanel(target, resources_, "window", panel);
		if (screen_ == UiScreen::Status)
		{
			drawStatus(target, characters, panel);
		}
		else
		{
		drawHeading(target, panel, pageTitle(), live.preview && screen_ != UiScreen::SaveLoad);
		const float body = panel.position.y + resources_.padding + resources_.titleHeight + resources_.titleGap;
		const auto unknown = labelOf(resources_.labels, "unknown");
		if (screen_ == UiScreen::Inventory)
		{
			float x = panel.position.x + resources_.padding;
			for (int i = 0; i < static_cast<int>(resources_.inventory.tabs.size()); ++i)
			{
				const sf::FloatRect tab{ { x, body }, { 180.f, resources_.buttonHeight } };
				drawPanel(target, resources_, i == tabIndex_ ? "selected" : "button", tab);
				if (i != tabIndex_) wash("tab:" + std::to_string(i), tab);
				drawCenteredText(target, resources_.font(), resources_.inventory.tabs[static_cast<std::size_t>(i)].label, static_cast<unsigned>(resources_.fontSmall), tab, i == tabIndex_ ? onSelect : ink);
				x += 180.f + resources_.buttonGap;
			}
			const auto rows = [&] {
				std::vector<const UiItem*> list;
				if (resources_.inventory.tabs.empty()) return list;
				const auto& tab = resources_.inventory.tabs[static_cast<std::size_t>(std::clamp(tabIndex_, 0, static_cast<int>(resources_.inventory.tabs.size()) - 1))].id;
				for (const auto& item : live.items)
					if (item.tab == tab && item.count > 0) list.push_back(&item);
				return list;
			}();
			const float listY = body + resources_.buttonHeight + resources_.titleGap;
			if (rows.empty())
				drawEmptyPage(target, resources_, screen_, panel, listY, labelOf(resources_.inventory.labels, "empty"));
			for (int i = 0; i < resources_.inventory.rowsPerPage; ++i)
			{
				const int index = listScroll_ + i;
				if (index < 0 || index >= static_cast<int>(rows.size())) break;
				const sf::FloatRect row{ { panel.position.x + resources_.padding, listY + i * (resources_.rowHeight + resources_.rowGap) }, { resources_.inventory.listWidth, resources_.rowHeight } };
				if (index == listIndex_) drawPanel(target, resources_, "selected", row);
				const auto* item = rows[static_cast<std::size_t>(index)];
				const auto count = tokenFill(labelOf(resources_.inventory.labels, "quantity"), { { "count", std::to_string(item->count) } });
				drawListLabel(target, resources_, row, localizedText(item->name), index == listIndex_ ? onSelect : ink, count, muted, item->icon);
			}
			if (!rows.empty() && listIndex_ >= 0 && listIndex_ < static_cast<int>(rows.size()))
			{
				const auto* item = rows[static_cast<std::size_t>(listIndex_)];
				const float detailX = panel.position.x + resources_.padding + resources_.inventory.listWidth + resources_.sectionGap;
				const float detailW = panel.position.x + panel.size.x - resources_.padding - detailX;
				drawIcon(target, resources_, item->icon, { { detailX, listY }, { resources_.inventory.detailIconSize, resources_.inventory.detailIconSize } }, gold);
				drawText(target, resources_.font(), localizedText(item->name), static_cast<unsigned>(resources_.fontHeading), { detailX, listY + resources_.inventory.detailIconSize + 16.f }, ink);
				float lineY = listY + resources_.inventory.detailIconSize + 64.f;
				for (const auto& line : wrapText(resources_.font(), localizedText(item->description), static_cast<unsigned>(resources_.fontSmall), detailW))
				{
					drawText(target, resources_.font(), line, static_cast<unsigned>(resources_.fontSmall), { detailX, lineY }, muted);
					lineY += resources_.fontSmall * resources_.lineHeight;
				}
				auto statName = [&](const std::string& id) -> std::string {
					for (const auto& gauge : resources_.status.gauges)
						if (gauge.id == id || gauge.max == id) return gauge.label;
					for (const auto& stat : resources_.status.stats)
						if (stat.id == id) return stat.label;
					for (const auto& stat : resources_.status.aliases)
						if (stat.id == id) return stat.label;
					return id;
				};
				for (const auto& [stat, amount] : item->effect)
				{
					const auto line = tokenFill(labelOf(resources_.inventory.labels, "effectRestore"), { { "stat", statName(stat) }, { "amount", std::to_string(amount) } });
					drawText(target, resources_.font(), line, static_cast<unsigned>(resources_.fontSmall), { detailX, lineY }, gold);
					lineY += resources_.fontSmall * resources_.lineHeight;
				}
				for (const auto& [stat, amount] : item->bonus)
				{
					const auto line = tokenFill(labelOf(resources_.inventory.labels, "bonus"), { { "stat", statName(stat) }, { "amount", std::to_string(amount) } });
					drawText(target, resources_.font(), line, static_cast<unsigned>(resources_.fontSmall), { detailX, lineY }, gold);
					lineY += resources_.fontSmall * resources_.lineHeight;
				}
				const sf::FloatRect action{ { panel.position.x + panel.size.x - resources_.padding - 220.f, panel.position.y + panel.size.y - resources_.padding - resources_.buttonHeight }, { 220.f, resources_.buttonHeight } };
				drawPanel(target, resources_, "button", action);
				wash("action", action);
				std::string actionLabel = labelOf(resources_.inventory.labels, "use");
				if (item->key) actionLabel = labelOf(resources_.inventory.labels, "keyItem");
				else if (item->effect.empty() && item->category == "equipment")
					actionLabel = item->equipped ? labelOf(resources_.inventory.labels, "unequip") : labelOf(resources_.inventory.labels, "equip");
				drawCenteredText(target, resources_.font(), actionLabel, static_cast<unsigned>(resources_.fontSmall), action, item->key ? muted : ink);
			}
		}
		else if (screen_ == UiScreen::Equipment || screen_ == UiScreen::Journal)
		{
			const bool equipment = screen_ == UiScreen::Equipment;
			const int page = equipment ? resources_.equipment.rowsPerPage : resources_.journal.rowsPerPage;
			const auto& labels = equipment ? resources_.equipment.labels : resources_.journal.labels;
			const float width = equipment ? panel.size.x - resources_.padding * 2.f : 360.f;
			const int count = equipment
				? static_cast<int>(std::count_if(live.items.begin(), live.items.end(), [](const UiItem& item) { return item.category == "equipment" && item.count > 0; }))
				: static_cast<int>(live.records.size());
			if (count == 0)
				drawEmptyPage(target, resources_, screen_, panel, body, labelOf(labels, "empty"));
			std::vector<const UiItem*> gear;
			for (const auto& item : live.items)
				if (item.category == "equipment" && item.count > 0) gear.push_back(&item);
			for (int i = 0; i < page; ++i)
			{
				const int index = listScroll_ + i;
				if (index < 0 || index >= count) break;
				const sf::FloatRect row{ { panel.position.x + resources_.padding, body + i * (resources_.rowHeight + resources_.rowGap) }, { width, resources_.rowHeight } };
				if (index == listIndex_) drawPanel(target, resources_, "selected", row);
				if (equipment)
				{
					const auto* item = gear[static_cast<std::size_t>(index)];
					const auto equipped = item->equipped ? labelOf(resources_.inventory.labels, "equipped") : std::string{};
					drawListLabel(target, resources_, row, localizedText(item->name), index == listIndex_ ? onSelect : ink, equipped, gold, item->icon);
				}
				else
					drawListLabel(target, resources_, row, localizedText(live.records[static_cast<std::size_t>(index)].title),
						index == listIndex_ ? onSelect : ink, {}, muted);
			}
			if (equipment && listIndex_ >= 0 && listIndex_ < static_cast<int>(gear.size()))
			{
				const auto* item = gear[static_cast<std::size_t>(listIndex_)];
				const sf::FloatRect action{ { panel.position.x + panel.size.x - resources_.padding - 220.f, panel.position.y + panel.size.y - resources_.padding - resources_.buttonHeight }, { 220.f, resources_.buttonHeight } };
				drawPanel(target, resources_, "button", action);
				wash("action", action);
				const auto actionLabel = item->equipped ? labelOf(labels, "unequip") : (item->useLabel.empty() ? labelOf(labels, "equip") : item->useLabel);
				drawCenteredText(target, resources_.font(), actionLabel, static_cast<unsigned>(resources_.fontSmall), action, ink);
			}
			if (!equipment && listIndex_ >= 0 && listIndex_ < static_cast<int>(live.records.size()))
			{
				const auto& record = live.records[static_cast<std::size_t>(listIndex_)];
				const float textX = panel.position.x + resources_.padding + width + resources_.sectionGap;
				const float textW = panel.position.x + panel.size.x - resources_.padding - textX;
				const auto place = tokenFill(labelOf(labels, "chapter"), { { "chapter", std::to_string(live.chapter) }, { "map", live.preview ? mapLabel(maps) : live.map } });
				float lineY = body;
				const auto paragraph = [&](const std::string& value, sf::Color color) {
					const auto size = static_cast<unsigned>(resources_.fontSmall);
					for (const auto& line : wrapText(resources_.font(), value, size, textW, true))
					{
						drawText(target, resources_.font(), line, size, { textX, lineY }, color);
						lineY += resources_.fontSmall * resources_.lineHeight;
					}
					lineY += resources_.rowGap;
				};
				paragraph(place, gold);
				paragraph(localizedText(record.body), ink);
				const bool held = !record.itemId.empty() && std::any_of(live.items.begin(), live.items.end(), [&](const UiItem& item) { return item.id == record.itemId && item.count > 0; });
				if (held)
				{
					std::string heldName = record.itemId;
					for (const auto& item : live.items)
						if (item.id == record.itemId) heldName = localizedText(item.name);
					paragraph(tokenFill(labelOf(labels, "item"), { { "name", heldName } }), gold);
				}
			}
		}
		else if (screen_ == UiScreen::SaveLoad)
		{
			const auto& labels = resources_.saveLoad.labels;
			if (saveSlots_.empty())
				drawEmptyPage(target, resources_, screen_, panel, body, labelOf(labels, "unavailable"));
			else
			{
				const auto small = static_cast<unsigned>(resources_.fontSmall);
				for (const auto& [id, rect] : saveLoadHits())
				{
					if (id.starts_with("list:"))
					{
						const int index = std::stoi(id.substr(5));
						const auto& slot = saveSlots_[index];
						const bool selected = index == listIndex_;
						drawPanel(target, resources_, selected ? "selected" : "button", rect);
						if (!selected) wash(id, rect);
						const float inset = resources_.iconGap;
						const auto title = fill(labelOf(labels, "slot"), { { "number", std::to_string(index + 1) } });
						const auto rowInk = selected ? onSelect : ink;
						const float x = rect.position.x + inset * 2.f;
						const float width = rect.size.x - inset * 4.f;
						const float half = rect.size.y * 0.5f;
						drawLeftText(target, resources_.font(), title, static_cast<unsigned>(resources_.fontBody),
							{ { x, rect.position.y }, { width, half } }, rowInk);
						auto detail = labelOf(labels, slot.status == SlotStatus::Empty ? "empty" : "damaged");
						if (slot.summary)
						{
							const auto& date = slot.summary->savedAt;
							const float dateWidth = textWidth(resources_.font(), date, small);
							drawCenteredText(target, resources_.font(), date, small,
								{ { x + width - dateWidth, rect.position.y }, { dateWidth, half } }, selected ? onSelect : muted);
							detail = fill(labelOf(labels, "summary"), {
								{ "chapter", std::to_string(slot.summary->chapter) },
								{ "map", localizedText(slot.summary->mapName) }
							});
						}
						drawLeftText(target, resources_.font(), ellipsis(resources_.font(), detail, small, width), small,
							{ { x, rect.position.y + half }, { width, half } }, selected ? onSelect : muted);
					}
					else
					{
						const bool selected = loadOnly_ || (loadButtonSelected_ ? id != "save" : id == "save");
						drawPanel(target, resources_, selected ? "selected" : "button", rect);
						wash(id, rect);
						drawCenteredText(target, resources_.font(), labelOf(labels, id), small, rect, selected ? onSelect : ink);
					}
				}
				const float footerY = panel.position.y + panel.size.y - resources_.padding - resources_.buttonHeight;
				if (loadOnly_ && loadAction().empty() && saveMessage_.empty())
				{
					const sf::FloatRect footer{ { panel.position.x, footerY }, { panel.size.x, resources_.buttonHeight } };
					drawCenteredText(target, resources_.font(), localizedText("ui.title.noRecord"), small, footer, muted);
				}
				if (!saveMessage_.empty())
				{
					const auto message = loadOnly_ ? localizedText("ui.title.loadFailed") : labelOf(labels, saveMessage_);
					drawText(target, resources_.font(), message, small,
						{ panel.position.x + resources_.padding, footerY - resources_.fontSmall * 1.6f }, gold);
				}
				if (saveSlots_.size() > static_cast<std::size_t>(saveVisibleRows()))
				{
					const auto position = std::to_string(listIndex_ + 1) + " / " + std::to_string(saveSlots_.size());
					drawText(target, resources_.font(), position, small, { panel.position.x + panel.size.x - resources_.padding
						- textWidth(resources_.font(), position, small), footerY - resources_.fontSmall * 1.6f }, muted);
				}
			}
		}
		else if (screen_ == UiScreen::KeySettings)
		{
			const auto layout = keySettingsLayout();
			const auto& font = resources_.font();
			const auto size = static_cast<unsigned>(resources_.fontSmall);
			for (std::size_t i = 0; i < layout.rows.size(); ++i)
			{
				const auto& row = layout.rows[i];
				const auto action = static_cast<KeyAction>(i);
				const bool selected = static_cast<int>(i) == keySettingsRow_;
				drawPanel(target, resources_, selected ? "selected" : "button", row.rect);
				if (!selected) wash(row.id, row.rect);
				const float inset = resources_.rowInset;
				const float keyWidth = 172.f;
				const sf::FloatRect name{ row.rect.position + sf::Vector2f{ inset, 0.f },
					{ row.rect.size.x - keyWidth - inset * 3.f, row.rect.size.y } };
				const auto prefix = action >= KeyAction::Inventory ? "ui.menu." : "ui.settings.keys.";
				const auto label = localizedText(std::string(prefix) + KeyManager::actionName(action));
				drawLeftText(target, font, label, size, name, selected ? onSelect : ink);
				const float height = resources_.keySize.y;
				const sf::FloatRect cap{ row.rect.position + sf::Vector2f{ row.rect.size.x - keyWidth - inset, (row.rect.size.y - height) * 0.5f },
					{ keyWidth, height } };
				drawPanel(target, resources_, "key", cap);
				const auto key = KeyManager::keyName(keys.binding(action));
				const auto display = labelOf(resources_.keyLabels, key);
				const auto value = selected && capturingKey_ ? localizedText("ui.settings.keys.press") : display;
				drawCenteredText(target, font, value, static_cast<unsigned>(resources_.fontHint), cap, gold);
			}
			const auto message = !keySettingsMessage_.empty() ? keySettingsMessage_ : capturingKey_
				? localizedText("ui.settings.keys.capture")
				: localizedText("ui.settings.keys.help");
			drawLeftText(target, font, message, static_cast<unsigned>(resources_.fontHint), layout.message, muted);
			const bool resetSelected = keySettingsRow_ == static_cast<int>(KeyAction::Count);
			drawPanel(target, resources_, resetSelected ? "selected" : "button", layout.reset);
			if (!resetSelected) wash("resetKeys", layout.reset);
			drawCenteredText(target, font, localizedText("ui.settings.keys.reset"), size, layout.reset, resetSelected ? onSelect : ink);
		}
		else if (screen_ == UiScreen::Settings)
		{
			const auto layout = settingsLayout();
			const auto size = static_cast<unsigned>(resources_.fontSmall);
			for (int g = 0; g < static_cast<int>(layout.groups.size()); ++g)
			{
				const auto& group = layout.groups[g];
				drawText(target, resources_.font(), group.title, size, group.titlePosition, muted);
				if (!group.sliderId.empty())
				{
					const auto& track = group.track;
					const auto tint = group.buttons.front().selected ? gold : muted;
					const float y = track.getCenter().y;
					const float fill = track.size.x * group.volume / 100.f;
					const sf::Vector2f start{ track.position.x, y - 3.f };
					auto background = muted;
					background.a = 70;
					drawGradient(target, { start, { track.size.x, 6.f } }, background, background);
					if (fill > 0.f) drawGradient(target, { start, { fill, 6.f } }, tint, tint);
					const bool active = armed_ == group.sliderId || hoverId_ == group.sliderId;
					const float radius = active ? 10.f : 8.f;
					sf::CircleShape handle(radius, 4);
					handle.setPosition(snap({ start.x + fill - radius, y - radius }));
					handle.setFillColor(active ? ink : tint);
					target.draw(handle);
					const float right = track.position.x + track.size.x;
					const sf::FloatRect value{ { right + 4.f, track.position.y },
						{ group.buttons.back().rect.position.x - right - 4.f, track.size.y } };
					drawCenteredText(target, resources_.font(), std::to_string(group.volume) + "%", size, value, tint);
				}
				for (int i = 0; i < static_cast<int>(group.buttons.size()); ++i)
				{
					const auto& button = group.buttons[i];
					drawPanel(target, resources_, button.selected ? "selected" : "button", button.rect);
					if (!button.selected) wash(button.id, button.rect);
					const auto label = ellipsis(resources_.font(), button.label, size, button.rect.size.x - 24.f);
					drawCenteredText(target, resources_.font(), label, size, button.rect, button.selected ? onSelect : ink);
					if (settingsKeyboardFocus_ && settingsGroup_ == g && settingsButton_ == i)
					{
						const auto& style = resources_.fieldStyle;
						drawButtonHover(target, resources_, button.rect);
						const float y = button.rect.position.y + button.rect.size.y * 0.5f;
						drawUiStar(target, { button.rect.position.x, y }, style.starRadius, gold);
						drawUiStar(target, { button.rect.position.x + button.rect.size.x, y }, style.starRadius, gold);
					}
				}
			}
			if (!settingsError_.empty())
				drawText(target, resources_.font(), localizedText(settingsError_),
					static_cast<unsigned>(resources_.fontHint), layout.message, muted);
		}
		}
	}

	if (confirmation_ != Confirmation::None)
	{
		target.setView(view);
		const auto layout = confirmationLayout();
		const bool quitting = confirmation_ == Confirmation::Quit;
		drawPanel(target, resources_, "window", layout.panel);
		const char* savePrompt = confirmation_ == Confirmation::Save ? "overwritePrompt"
			: confirmation_ == Confirmation::LoadBackup ? "loadBackupPrompt" : "restorePrompt";
		const auto message = quitting ? localizedText("ui.menu.quitPrompt")
			: labelOf(resources_.saveLoad.labels, savePrompt);
		const auto& panel = layout.panel;
		const sf::FloatRect prompt{ panel.position, { panel.size.x, panel.size.y - resources_.buttonHeight - resources_.padding } };
		const auto fontSize = static_cast<unsigned>(resources_.fontBody);
		const auto lines = wrapText(resources_.font(), message, fontSize, prompt.size.x - resources_.padding * 2.f);
		const float lineHeight = resources_.fontBody * resources_.lineHeight;
		float lineY = prompt.position.y + (prompt.size.y - lines.size() * lineHeight) * 0.5f;
		for (const auto& line : lines)
		{
			drawCenteredText(target, resources_.font(), line, fontSize, { { prompt.position.x, lineY }, { prompt.size.x, lineHeight } }, ink);
			lineY += lineHeight;
		}
		const auto button = [&](const std::string& id, sf::FloatRect bounds, const std::string& label, bool selected) {
			drawPanel(target, resources_, selected ? "selected" : "button", bounds);
			if (!selected) wash(id, bounds);
			drawCenteredText(target, resources_.font(), label, static_cast<unsigned>(resources_.fontSmall), bounds, selected ? onSelect : ink);
		};
		button("no", layout.cancel, quitting ? localizedText("ui.menu.quitCancel") : labelOf(resources_.saveLoad.labels, "no"),
			!confirmButtonSelected_);
		button("yes", layout.accept, quitting ? localizedText("ui.menu.quitConfirm") : labelOf(resources_.saveLoad.labels, "yes"),
			confirmButtonSelected_);
	}
	target.setView(previous);
}

void FieldMenu::drawLanguageLoading(sf::RenderTarget& target) const
{
	const auto previous = target.getView();
	sf::View view(resources_.canvas * 0.5f, resources_.canvas);
	view.setViewport(FieldViewTransform::fitViewport(target.getSize(), resources_.canvas));
	target.setView(view);

	sf::RectangleShape backdrop(resources_.canvas);
	backdrop.setFillColor({ 0, 0, 0, 150 });
	target.draw(backdrop);
	const sf::Vector2f size{ 520.f, 144.f };
	const sf::FloatRect panel{ (resources_.canvas - size) * 0.5f, size };
	drawPanel(target, resources_, "window", panel);
	drawCenteredText(target, resources_.font(), localizedText("ui.settings.languageLoading"),
		static_cast<unsigned>(resources_.fontHeading), panel, resources_.color("ink").sf());
	target.setView(previous);
}

// The bevel follows the bounds used for input, even when the HUD is resized.
void drawUiFrame(sf::RenderTarget& out, const UiFrameStyle& frame, sf::FloatRect rect, float cut, sf::Color border, float stroke)
{
	const auto p = snap(rect.position);
	const auto s = snap(rect.size);
	cut = std::min({ cut, s.x * 0.45f, s.y * 0.49f });
	const sf::Vector2f corners[] = {
		{ cut, 0.f }, { s.x - cut, 0.f }, { s.x, cut }, { s.x, s.y - cut },
		{ s.x - cut, s.y }, { cut, s.y }, { 0.f, s.y - cut }, { 0.f, cut }
	};
	sf::ConvexShape rim(8);
	for (std::size_t i = 0; i < 8; ++i) rim.setPoint(i, corners[i]);
	if (frame.shadow.a || (frame.shadowStroke > 0.f && frame.shadowOutline.a))
	{
		rim.setPosition(p + frame.shadowOffset);
		rim.setFillColor(frame.shadow);
		rim.setOutlineColor(frame.shadowOutline);
		rim.setOutlineThickness(frame.shadowStroke);
		out.draw(rim);
	}
	const auto top = frame.top, bottom = frame.bottom;
	const sf::Vertex fill[] = {
		{ p + corners[0], top }, { p + corners[1], top }, { p + corners[7], top }, { p + corners[2], top },
		{ p + corners[6], bottom }, { p + corners[3], bottom }, { p + corners[5], bottom }, { p + corners[4], bottom }
	};
	out.draw(fill, 8, sf::PrimitiveType::TriangleStrip);
	rim.setPosition(p);
	rim.setFillColor(sf::Color::Transparent);
	rim.setOutlineColor(border);
	rim.setOutlineThickness(-stroke);
	out.draw(rim);
}

void drawUiGem(sf::RenderTarget& out, const UiGemStyle& gem, sf::Vector2f center, float radius, sf::Color tint)
{
	if (!gem.visible || radius <= 0.f) return;
	sf::ConvexShape diamond(4);
	diamond.setPoint(0, { 0.f, -radius });
	diamond.setPoint(1, { radius, 0.f });
	diamond.setPoint(2, { 0.f, radius });
	diamond.setPoint(3, { -radius, 0.f });
	diamond.setPosition(snap(center));
	diamond.setFillColor(tint);
	diamond.setOutlineThickness(-gem.stroke);
	diamond.setOutlineColor(gem.border);
	out.draw(diamond);
	diamond.setOutlineThickness(0.f);
	diamond.setScale({ gem.highlightScale, gem.highlightScale });
	diamond.setPosition(snap(center - sf::Vector2f{ 0.f, radius * gem.highlightLift }));
	diamond.setFillColor(gem.highlight);
	out.draw(diamond);
}

void drawUiStar(sf::RenderTarget& out, sf::Vector2f center, float radius, sf::Color tint)
{
	if (radius <= 0.f) return;
	center = snap(center);
	const sf::Vector2f ray[] = { { 0.f, -1.f }, { 0.23f, -0.23f }, { 0.8f, 0.f }, { 0.23f, 0.23f },
		{ 0.f, 1.f }, { -0.23f, 0.23f }, { -0.8f, 0.f }, { -0.23f, -0.23f } };
	sf::Vertex points[10];
	points[0] = { center, tint };
	for (int i = 0; i <= 8; ++i) points[i + 1] = { center + ray[i % 8] * radius, tint };
	out.draw(points, 10, sf::PrimitiveType::TriangleFan);
}

namespace
{
void drawStyledIcon(sf::RenderTarget& out, const UiResources& ui, const UiIconStyle& icon,
	sf::Vector2f origin, float size, sf::Color tint)
{
	if (size <= 0.f) return;
	if (!icon.sprite.empty())
	{
		drawIcon(out, ui, icon.sprite, { origin, { size, size } }, tint);
		return;
	}
	const float scale = size / icon.viewBox;
	// Submit the entire outline once, including icons with several independent paths.
	std::vector<sf::Vertex> strokes;
	for (const auto& path : icon.paths)
	{
		if (icon.stroke == 0.f)
		{
			sf::ConvexShape shape(path.size());
			for (std::size_t i = 0; i < path.size(); ++i) shape.setPoint(i, path[i] * scale);
			shape.setPosition(origin);
			shape.setFillColor(tint);
			out.draw(shape);
			continue;
		}
		const float thickness = std::max(1.f, icon.stroke * scale);
		const float cap = thickness * 0.325f;
		for (std::size_t i = 1; i < path.size(); ++i)
		{
			const auto direction = (path[i] - path[i - 1]).normalized();
			const auto side = direction.perpendicular() * (thickness * 0.5f);
			const auto a = origin + path[i - 1] * scale - direction * cap;
			const auto b = origin + path[i] * scale + direction * cap;
			strokes.insert(strokes.end(), {
				{ a - side, tint }, { b - side, tint }, { b + side, tint },
				{ a - side, tint }, { b + side, tint }, { a + side, tint }
			});
		}
	}
	if (!strokes.empty()) out.draw(strokes.data(), strokes.size(), sf::PrimitiveType::Triangles);
}
}

void BattleRenderer::drawHud(sf::RenderTarget& out, const BattleController& battle, const UiResources& ui,
	const sf::Font& fallback, const std::string& selectKey, const std::string& cancelKey,
	const std::string& commandKey, std::optional<sf::Vector2f> pointer)
{
	const auto layout = hudLayout(battle, ui);
	const auto hover = pointer ? hudHit(battle, ui, *pointer) : std::nullopt;
	const auto state = battle.inputState();
	const auto& theme = ui.battleHud.style;
	const auto& frameStyle = theme.frame;
	const auto& gem = theme.gem;
	const auto& phaseStyle = theme.phase;
	const auto& card = theme.card;
	const auto& gaugeStyle = theme.gauge;
	const auto& command = theme.command;
	const auto& hint = theme.hint;
	const auto& font = ui.available() ? ui.font() : fallback;
	const auto color = [&](const std::string& key, sf::Color otherwise) {
		return ui.available() && ui.colors.contains(key) ? ui.color(key).sf() : otherwise;
	};
	const auto ink = color("text", { 255, 247, 233 });
	const auto gold = color("gold", { 244, 215, 144 });
	const auto muted = color("secondary", { 214, 207, 192 });
	const auto trim = frameStyle.trim;
	const auto dark = color("onSelect", { 51, 36, 14 });
	const auto hintSize = static_cast<unsigned>(ui.fontHint);
	const auto smallSize = static_cast<unsigned>(ui.fontSmall);
	const auto headingSize = static_cast<unsigned>(ui.fontBody);
	const auto fitSize = [&](const std::string& text, unsigned size, float width) {
		const float measured = textWidth(font, text, size);
		if (measured <= width || measured == 0.f) return size;
		size = std::max(1u, static_cast<unsigned>(size * std::max(0.f, width) / measured));
		// Font hinting can round individual digits up after resizing.
		while (size > 1 && textWidth(font, text, size) > width) --size;
		return size;
	};
	const auto alignedText = [&](sf::FloatRect area, const std::string& text, unsigned size, sf::Color tint, bool right = false) {
		if (area.size.x <= 0.f) return;
		size = fitSize(text, size, area.size.x);
		const float width = textWidth(font, text, size);
		if (right) area.position.x += area.size.x - width;
		area.size.x = width;
		drawCenteredText(out, font, text, size, area, tint);
	};
	const auto panel = [&](const sf::FloatRect& rect, const char* style, bool selected = false) {
		if (ui.available()) drawTexturePanel(out, ui, selected ? "selected" : style, rect);
		else
		{
			sf::RectangleShape base(rect.size);
			base.setPosition(rect.position);
			base.setFillColor(selected ? gold : frameStyle.bottom);
			base.setOutlineColor(gold);
			base.setOutlineThickness(-1.f);
			out.draw(base);
		}
	};
	const auto label = [&](const sf::FloatRect& rect, const std::string& text, unsigned size, sf::Color fill) {
		drawCenteredText(out, font, ellipsis(font, text, size, rect.size.x - theme.skills.labelPadding * 2.f), size, rect, fill);
	};
	const auto button = [&](const sf::FloatRect& rect, const std::string& text, BattleHudHit hit, bool selected, bool enabled) {
		panel(rect, "button", selected && enabled);
		if (selected && !enabled)
		{
			const float pad = std::min({ theme.skills.focusInset, rect.size.x * 0.5f, rect.size.y * 0.5f });
			const sf::Vector2f inset{ pad, pad };
			sf::RectangleShape focus(rect.size - inset * 2.f);
			focus.setPosition(rect.position + inset);
			focus.setFillColor(sf::Color::Transparent);
			focus.setOutlineColor(muted);
			focus.setOutlineThickness(-theme.skills.focusStroke);
			out.draw(focus);
		}
		else if (enabled && hover && *hover == hit && !selected)
		{
			sf::RectangleShape glow(rect.size);
			glow.setPosition(rect.position);
			glow.setFillColor(color("hover", { 246, 206, 121, 27 }));
			out.draw(glow);
		}
		label(rect, text, smallSize, !enabled ? color("disabled", { 163, 157, 145 }) : selected ? dark : ink);
	};

	if (layout.phase.size.x > 0.f)
	{
		const auto phaseCenter = layout.phase.position + layout.phase.size * 0.5f;
		drawUiFrame(out, frameStyle, layout.phase, layout.phase.size.y * frameStyle.phaseCutRatio, trim, frameStyle.stroke);
		for (float side : { -1.f, 1.f })
			drawUiGem(out, gem, phaseCenter + sf::Vector2f{ side * (layout.phase.size.x * 0.5f - phaseStyle.endInset), 0.f },
				phaseStyle.endRadius, gem.inner);
		if (state == BattleInputState::BattleEnded)
			label(layout.phase, localizedText(battle.outcome() == BattleController::Outcome::Victory
				? "battle.victory" : "battle.defeat"), headingSize, gold);
		else
		{
			const auto& session = battle.session();
			const bool player = session.phase() == BattlePhase::PlayerPhase;
			const auto side = player ? Team::Player : Team::Enemy;
			int remaining = 0;
			for (const auto& unit : session.units())
				if (unit.team == side && (unit.turnState == UnitTurnState::Ready || unit.turnState == UnitTurnState::Moved))
					++remaining;
			const auto text = tokenFill(localizedText("battle.hud.round"), { { "number", std::to_string(session.round()) } })
				+ "   /   " + localizedText(player ? "battle.playerPhase" : "battle.enemyPhase")
				+ "   ·   " + localizedText("battle.hud.remaining") + " " + std::to_string(remaining);
			drawCenteredText(out, font, text, fitSize(text, smallSize, layout.phase.size.x - phaseStyle.padding * 2.f),
				layout.phase, player ? gold : theme.unitHp.enemy);
		}
	}

	const auto formatAmount = [&](int value) {
		auto digits = std::to_string(value);
		const std::size_t sign = value < 0 ? 1 : 0;
		for (std::size_t i = digits.size(); i > sign + 3;)
		{
			i -= 3;
			digits.insert(i, gaugeStyle.groupSeparator);
		}
		return digits;
	};
	enum class StatusEffect { Waiting, Cover };
	struct StatusTooltip
	{
		StatusEffect effect;
		sf::FloatRect card;
		sf::FloatRect icon;
		sf::Color tint;
	};
	std::optional<StatusTooltip> statusTooltip;
	const auto unitCard = [&](const BattleUnit& unit, const sf::FloatRect& rect, bool rightSide) {
		const auto& portrait = theme.actor;
		drawUiFrame(out, frameStyle, rect, frameStyle.cardCut, trim, frameStyle.stroke);
		const float inset = std::min(card.padding, rect.size.x * card.maxPaddingRatio);
		const float portraitWidth = std::min(rect.size.x * portrait.widthRatio, rect.size.y);
		const float portraitHeight = std::max(1.f, rect.size.y - 2.f * card.portraitInset.y);
		const sf::FloatRect portraitRect{ rect.position + card.portraitInset, { portraitWidth, portraitHeight } };
		const auto& body = assets_.character(unit.actorDefinitionId);
		auto pose = assets_.resolveAnimation(unit.actorDefinitionId, "battle_idle", portrait.direction);
		if (const auto* animation = body.findAnimation(portrait.animation, pose.facingKey))
			pose.animation = animation;
		else if (const auto* directional = body.findAnimation(portrait.animation, portrait.direction))
		{
			pose.animation = directional;
			pose.mirrored = false;
		}
		const auto& faceTexture = assets_.spriteSheet(*pose.animation).texture;
		const auto size = CharacterFrame(assets_.sheet(), *pose.animation, faceTexture.getSize()).size;
		// Crop is relative to a single frame, independent of the game's sprite resolution.
		const int frameIndex = std::clamp(portrait.frameIndex, 0, std::max(0, pose.animation->frames - 1));
		// Low enemies can sit entirely below the portrait's face crop.
		const auto region = unit.team == Team::Enemy ? sf::FloatRect{ { 0.f, 0.f }, { 1.f, 1.f } } : portrait.crop;
		const int x = std::min(size.x - 1, static_cast<int>(region.position.x * size.x));
		const int y = std::min(size.y - 1, static_cast<int>(region.position.y * size.y));
		const sf::IntRect crop{ { x + frameIndex * size.x, y },
			{ std::clamp(static_cast<int>(region.size.x * size.x), 1, size.x - x),
			  std::clamp(static_cast<int>(region.size.y * size.y), 1, size.y - y) } };
		sf::Sprite face(faceTexture, crop);
		const float scale = std::min(portraitRect.size.x / crop.size.x, portraitRect.size.y / crop.size.y);
		face.setOrigin({ crop.size.x * 0.5f, static_cast<float>(crop.size.y) });
		face.setScale({ pose.mirrored != rightSide ? -scale : scale, scale });
		face.setPosition(snap(portraitRect.position + sf::Vector2f{ portraitWidth * 0.5f, portraitRect.size.y }));
		out.draw(face);
		if (gem.showCorners)
		{
			for (float cornerX : { card.cornerInset, rect.size.x - card.cornerInset })
				for (float cornerY : { card.cornerInset, rect.size.y - card.cornerInset })
					drawUiGem(out, gem, rect.position + sf::Vector2f{ cornerX, cornerY }, card.cornerRadius, gem.accent);
		}

		const float left = snap(rect.position.x + portraitWidth + inset);
		const float right = snap(rect.position.x + rect.size.x - inset);
		const float barWidth = std::max(0.f, right - left);
		const float titleLeft = (portrait.titleAbovePortrait ? snap(rect.position.x + inset) : left) + portrait.titleOffset.x;
		const float headerHeight = ui.fontSmall + portrait.headerPadding;
		const float titleY = rect.position.y + headerHeight * card.titleHeightRatio + portrait.titleOffset.y;
		const float ruleY = rect.position.y + headerHeight;
		drawGradient(out, { { left, ruleY }, { barWidth, card.ruleHeight } }, trim, card.ruleEnd);
		drawUiGem(out, gem, { titleLeft + card.titleGemOffset, titleY }, card.titleGemRadius, gem.inner);
		const auto& session = battle.session();
		const auto* guardedAlly = unit.coverAlly ? session.unit(*unit.coverAlly) : nullptr;
		const bool covered = (guardedAlly && coversAlly(unit, *guardedAlly))
			|| std::any_of(session.units().begin(), session.units().end(), [&](const BattleUnit& guard) {
				return coversAlly(guard, unit);
			});
		const float statusSize = theme.status.size;
		const float statusGap = theme.status.gap;
		const int statusCount = static_cast<int>(unit.defending) + static_cast<int>(covered);
		const float statusWidth = statusCount * (statusSize + statusGap);
		const float nameLeft = titleLeft + card.nameInset;
		const unsigned nameSize = static_cast<unsigned>(card.nameFontSize);
		const auto name = ellipsis(font, localizedText("character." + unit.actorDefinitionId + ".name"),
			nameSize, right - nameLeft - statusWidth);
		const float nameWidth = textWidth(font, name, nameSize);
		drawCenteredText(out, font, name, nameSize, { { nameLeft, titleY - headerHeight * 0.5f }, { nameWidth, headerHeight } }, ink);
		float statusX = nameLeft + nameWidth + statusGap;
		const auto statusIcon = [&](StatusEffect effect, sf::Color tint, const BattleUiStyle::Icon& symbol) {
			const sf::Vector2f position{ statusX, titleY - statusSize * 0.5f };
			const sf::FloatRect icon{ position, { statusSize, statusSize } };
			const bool highlighted = pointer && icon.contains(*pointer);
			sf::RectangleShape frame(icon.size);
			frame.setPosition(position);
			frame.setFillColor(highlighted ? theme.status.hover : theme.status.background);
			frame.setOutlineColor(tint);
			frame.setOutlineThickness(highlighted ? -theme.status.hoverStroke : -theme.status.stroke);
			out.draw(frame);
			if (symbol.empty()) drawUiGem(out, gem, position + icon.size * 0.5f, statusSize * 0.3f, tint);
			else drawStyledIcon(out, ui, symbol, position, statusSize, tint);
			if (highlighted) statusTooltip.emplace(StatusTooltip{ effect, rect, icon, tint });
			statusX += statusSize + statusGap;
		};
		if (unit.defending) statusIcon(StatusEffect::Waiting, theme.status.wait, theme.icons.wait);
		if (covered) statusIcon(StatusEffect::Cover, theme.status.cover, theme.icons.cover);

		const float rowHeight = (rect.size.y - headerHeight - gaugeStyle.bottomPadding) / 2.f;
		const float barHeight = std::min(gaugeStyle.maxHeight, rowHeight * gaugeStyle.heightRatio);
		const auto resourceName = [&](const char* id, const char* fallbackLabel) -> std::string {
			for (const auto& entry : ui.status.gauges)
				if (entry.id == id) return entry.label;
			return fallbackLabel;
		};
		const auto hp = resourceName("hp", "HP");
		const auto mp = resourceName("mp", "MP");
		const float labelWidth = std::min(barWidth * 0.4f, std::max({ textWidth(font, hp, hintSize),
			textWidth(font, mp, hintSize) }));
		const float numberLeft = left + labelWidth + gaugeStyle.numberGap;
		const auto gauge = [&](const std::string& id, int value, int maximum, int row, sf::Color fill) {
			const float y = ruleY + rowHeight * row;
			const float textHeight = rowHeight - barHeight - portrait.barBottomGap;
			alignedText({ { left, y }, { labelWidth, textHeight } }, id, hintSize, ink);
			const std::string numbers = formatAmount(value) + gaugeStyle.valueSeparator + formatAmount(maximum);
			alignedText({ { numberLeft, y }, { right - numberLeft, textHeight } }, numbers, hintSize, ink, true);
			const sf::Vector2f bar{ left, snap(y + textHeight) };
			sf::RectangleShape track({ barWidth, barHeight });
			track.setPosition(bar);
			track.setFillColor(gaugeStyle.track);
			track.setOutlineColor(gaugeStyle.border);
			track.setOutlineThickness(gaugeStyle.stroke);
			out.draw(track);
			const float ratio = maximum > 0 ? std::clamp(static_cast<float>(value) / maximum, 0.f, 1.f) : 0.f;
			if (ratio > 0.f && barWidth > 0.f)
			{
				const float width = std::max(1.f, snap(barWidth * ratio));
				drawGradient(out, { bar, { width, barHeight } }, fill, fill * gaugeStyle.bottomTint);
				drawGradient(out, { bar, { width, std::min(barHeight, gaugeStyle.highlightHeight) } },
					gaugeStyle.highlight, sf::Color::Transparent);
			}
		};
		const auto* visual = battle.presentation().visual(unit.id);
		gauge(hp, visual ? visual->hp : unit.hp, unit.base.maxHp, 0, unit.team == Team::Enemy ? gaugeStyle.enemyHp : gaugeStyle.allyHp);
		if (unit.team == Team::Player)
		{
			gauge(mp, unit.mp, unit.base.maxMp, 1, gaugeStyle.mp);
		}
	};
	if (const auto* unit = battle.selectedUnit()) unitCard(*unit, layout.actor, false);
	if (const auto* unit = previewTarget(battle)) unitCard(*unit, layout.target, true);

	if (state == BattleInputState::BattleEnded)
		button(layout.returnButton, battle.contextText(), { BattleHudControl::Return }, true, true);
	else
	{
		const auto& rect = layout.context;
		const auto text = battle.contextText();
		const auto size = fitSize(text, smallSize, rect.size.x - 2.f * theme.context.textPadding);
		const auto center = rect.position + rect.size * 0.5f;
		const float offset = textWidth(font, text, size) * 0.5f + theme.context.gemGap;
		drawGradient(out, rect, theme.context.top, theme.context.bottom);
		for (float side : { -1.f, 1.f })
			drawUiGem(out, gem, center + sf::Vector2f{ side * offset, 0.f }, theme.context.gemRadius, gem.inner);
		drawCenteredText(out, font, text, size, rect, ink);
	}
	if (layout.commands.front().size.x > 0.f)
	{
		constexpr std::array controls{ BattleHudControl::Attack, BattleHudControl::SkillMenu, BattleHudControl::Defend };
		const std::array symbols{ &theme.icons.attack, &theme.icons.skill, &theme.icons.defend };
		const std::array names{ localizedText("battle.attack"), localizedText("battle.hud.skills"),
			localizedText("battle.wait") };
		for (std::size_t i = 0; i < controls.size(); ++i)
		{
			const auto action = static_cast<BattleMenuAction>(i);
			const auto& rect = layout.commands[i];
			const bool selected = battle.menuAction() == action;
			const bool enabled = battle.actionAvailable(action) && (state == BattleInputState::UnitCommand || selected);
			const bool hot = enabled && hover && hover->control == controls[i];
			const auto tint = !enabled ? color("disabled", { 163, 157, 145 }) : selected ? command.selected : ink;
			const auto edge = selected ? command.selected : hot ? command.hoverEdge : enabled ? command.edge : command.disabledEdge;
			drawUiFrame(out, frameStyle, rect, command.cut, edge, selected ? command.selectedStroke : command.stroke);
			if (hot)
			{
				const float pad = std::min({ command.hoverInset, rect.size.x * 0.5f, rect.size.y * 0.5f });
				const sf::Vector2f inset{ pad, pad };
				drawGradient(out, { rect.position + inset, rect.size - inset * 2.f }, command.hover, sf::Color::Transparent);
			}
			const auto& symbol = *symbols[i];
			const float icon = symbol.empty() ? 0.f : std::min({ command.iconSize,
				rect.size.y * command.iconHeightRatio, rect.size.x * command.iconWidthRatio });
			const float gap = icon * command.iconGapRatio;
			const auto size = fitSize(names[i], static_cast<unsigned>(command.fontSize), rect.size.x - icon - gap - 2.f * command.padding);
			const float width = textWidth(font, names[i], size);
			const float left = rect.position.x + (rect.size.x - icon - gap - width) * 0.5f;
			drawStyledIcon(out, ui, symbol, { left, rect.position.y + (rect.size.y - icon) * 0.5f }, icon, tint);
			drawCenteredText(out, font, names[i], size, { { left + icon + gap, rect.position.y }, { width, rect.size.y } }, tint);
		}
	}
	if (!layout.skillRows.empty())
	{
		panel(layout.skills, "window");
		const auto& skills = battle.selectedUnit()->skills;
		for (std::size_t i = 0; i < layout.skillRows.size(); ++i)
		{
			const auto index = layout.firstSkill + i;
			const auto& id = skills[index];
			const auto* skill = findSkillDefinition(id);
			const auto cost = skill ? tokenFill(localizedText("ui.status.labels.skillCost"),
				{ { "resource", localizedText("ui.status.gauges.mp") }, { "cost", std::to_string(skill->cost) } }) : std::string{};
			button(layout.skillRows[i], skillDisplayName(id) + "   " + cost, { BattleHudControl::Skill, index },
				index == battle.skillIndex(), battle.skillAvailable(id));
		}
	}
	const auto shortcut = [&](const sf::FloatRect& rect, const std::string& key, const std::string& text) {
		if (rect.size.x <= 0.f) return;
		drawGradient(out, rect, hint.top, hint.bottom);
		const float pad = std::min({ hint.inset, rect.size.x * 0.45f, rect.size.y * 0.45f });
		const sf::FloatRect cap{ rect.position + sf::Vector2f{ pad, pad },
			{ std::min(hint.capWidth, rect.size.x - 2.f * pad), rect.size.y - 2.f * pad } };
		drawGradient(out, cap, hint.capTop, hint.capBottom);
		drawCenteredText(out, font, key, fitSize(key, hintSize, cap.size.x - 2.f * hint.capPadding), cap, hint.keyColor);
		const float textX = pad + cap.size.x + hint.textGap;
		alignedText({ rect.position + sf::Vector2f{ textX, 0.f }, { rect.size.x - textX - hint.rightPadding, rect.size.y } },
			text, hintSize, ink);
	};
	shortcut(layout.commandHint, commandKey, localizedText(state == BattleInputState::FreeCursor
		? "battle.hud.nextAlly" : "battle.hud.nextCommand"));
	shortcut(layout.selectHint, selectKey, localizedText("battle.hud.select"));
	const bool undo = state == BattleInputState::UnitCommand && battle.selectedUnit()
		&& battle.selectedUnit()->turnState == UnitTurnState::Moved;
	shortcut(layout.cancelHint, cancelKey, localizedText(undo ? "battle.hud.undoMove" : "battle.hud.cancel"));
	if (statusTooltip)
	{
		const auto& status = *statusTooltip;
		const bool waiting = status.effect == StatusEffect::Waiting;
		const auto title = waiting ? localizedText("battle.wait") : localizedText("battle.hud.tooltip.coverTitle");
		const auto effect = waiting
			? localizedText("battle.hud.tooltip.waitEffect")
			: localizedText("battle.hud.tooltip.coverEffect");
		const auto releaseOnHit = waiting
			? localizedText("battle.hud.tooltip.waitOnHit")
			: localizedText("battle.hud.tooltip.coverOnHit");
		const auto releaseOnPhase = waiting
			? localizedText("battle.hud.tooltip.waitOnPhase")
			: localizedText("battle.hud.tooltip.coverOnPhase");
		const auto& tooltip = theme.tooltip;
		const float margin = tooltip.margin;
		const float padding = tooltip.padding;
		const float gap = tooltip.gap;
		const float maxTextWidth = std::max(1.f, std::min(tooltip.maxTextWidth, ui.canvas.x - 2.f * (margin + padding)));
		const float width = 2.f * padding + std::min(maxTextWidth, std::max({ tooltip.minTextWidth,
			textWidth(font, title, smallSize), textWidth(font, effect, smallSize),
			textWidth(font, releaseOnHit, hintSize), textWidth(font, releaseOnPhase, hintSize) }));
		const float bodyWidth = width - 2.f * padding;
		const auto effectLines = wrapText(font, effect, smallSize, bodyWidth);
		const auto hitLines = wrapText(font, releaseOnHit, hintSize, bodyWidth);
		const auto phaseLines = wrapText(font, releaseOnPhase, hintSize, bodyWidth);
		const float height = 2.f * padding + (smallSize + tooltip.lineSpacing) * (1 + effectLines.size()) + tooltip.sectionGap
			+ (hintSize + tooltip.detailSpacing) * (hitLines.size() + phaseLines.size());
		const float toRight = status.card.position.x + status.card.size.x + gap;
		const float toLeft = status.card.position.x - gap - width;
		const bool fitsRight = toRight + width <= ui.canvas.x - margin;
		const bool fitsLeft = toLeft >= margin;
		const float x = fitsRight ? toRight : fitsLeft ? toLeft
			: std::clamp(status.icon.position.x, margin, std::max(margin, ui.canvas.x - margin - width));
		const float top = fitsRight || fitsLeft ? status.icon.position.y + tooltip.topOffset : status.card.position.y - height - gap;
		const float y = std::clamp(top, margin, std::max(margin, ui.canvas.y - margin - height));
		panel({ { x, y }, { width, height } }, "window");
		if (fitsRight || fitsLeft)
		{
			const float edge = fitsRight ? x : x + width;
			const float inset = std::min(tooltip.tipInset, height * 0.5f);
			const float center = std::clamp(status.icon.position.y + status.icon.size.y * 0.5f, y + inset, y + height - inset);
			sf::ConvexShape tip(3);
			tip.setPoint(0, { edge, center - tooltip.tipHalfHeight });
			tip.setPoint(1, { edge + (fitsRight ? -tooltip.tipWidth : tooltip.tipWidth), center });
			tip.setPoint(2, { edge, center + tooltip.tipHalfHeight });
			tip.setFillColor(status.tint);
			out.draw(tip);
		}
		float lineY = y + padding;
		drawText(out, font, ellipsis(font, title, smallSize, bodyWidth), smallSize, { x + padding, lineY }, status.tint);
		lineY += smallSize + tooltip.lineSpacing;
		const auto lines = [&](const std::vector<std::string>& content, unsigned size, float spacing, sf::Color fill) {
			for (const auto& line : content)
			{
				drawText(out, font, line, size, { x + padding, lineY }, fill);
				lineY += size + spacing;
			}
		};
		lines(effectLines, smallSize, tooltip.lineSpacing, ink);
		lineY += tooltip.sectionGap;
		lines(hitLines, hintSize, tooltip.detailSpacing, muted);
		lines(phaseLines, hintSize, tooltip.detailSpacing, muted);
	}
}

void FieldMenu::finishLanguageChange(bool applied, const sf::Font* languageFont)
{
	settingsError_ = applied ? "" : "ui.settings.languageError";
	onFocusLost();
	if (!applied) return;
	shapedTextCache().clear();
	resources_.setLanguageFont(languageFont);
	resources_.refreshText();
	keySettingsMessage_.clear();
	resources_.play("confirm");
}

void FieldMenu::paintMenuRow(sf::RenderTarget& target, sf::FloatRect rect, const UiMenuItem& item, bool selected, const KeyManager& keys) const
{
	const auto& theme = resources_.fieldStyle;
	const auto ink = resources_.color("ink").sf();
	const auto onSelect = selectedText(resources_);
	const auto tint = selected ? onSelect : theme.icon;
	const float mid = rect.position.y + rect.size.y * 0.5f;
	if (selected)
	{
		drawPanel(target, resources_, "selected", rect);
		if (theme.gem.showAccent)
			drawUiGem(target, theme.gem, { rect.position.x, mid }, theme.cornerRadius, theme.gem.accent);
	}
	const float icon = resources_.iconSize;
	float x = rect.position.x + resources_.rowInset;
	if (resources_.marker == "diamond")
	{
		drawIcon(target, resources_, "diamond", { { x, mid - icon * 0.5f }, { icon, icon } }, tint);
		x += icon + resources_.iconGap;
	}
	if (!item.icon.empty())
	{
		drawMenuIcon(target, resources_, item.icon, { x, mid - icon * 0.5f }, icon, tint);
		x += icon + resources_.iconGap;
	}
	float right = rect.position.x + rect.size.x - resources_.rowInset;
	if (const auto binding = shortcutKey(item, keys); resources_.showShortcuts && binding)
	{
		const auto shortcut = labelOf(resources_.keyLabels, KeyManager::keyName(*binding));
		const auto size = static_cast<unsigned>(resources_.fontHint);
		const float width = std::max(resources_.keySize.x, textWidth(resources_.font(), shortcut, size) + resources_.iconGap);
		const sf::FloatRect key{ { right - width, mid - resources_.keySize.y * 0.5f }, { width, resources_.keySize.y } };
		drawPanel(target, resources_, "key", key);
		drawCenteredText(target, resources_.font(), shortcut, size, key, selected ? resources_.color("gold").sf() : resources_.color("muted").sf());
		right = key.position.x - resources_.iconGap;
	}
	drawLeftText(target, resources_.font(), item.label, static_cast<unsigned>(resources_.fontBody),
		{ { x, rect.position.y }, { right - x, rect.size.y } }, selected ? onSelect : ink);
}

void FieldMenu::drawMenuFocus(sf::RenderTarget& target, const KeyManager& keys) const
{
	if (!available() || !rootMenu() || confirmation_ != Confirmation::None || selectedId_.empty()) return;
	const UiMenuItem* item = nullptr;
	for (const auto& candidate : resources_.menuItems)
		if (candidate.id == selectedId_) item = &candidate;
	if (!item) return;
	const auto previous = target.getView();
	target.setView(menuView(target.getSize()));
	for (const auto& row : menuGeom().rows)
		if (row.id == selectedId_)
			paintMenuRow(target, row.rect, *item, true, keys);
	target.setView(previous);
}

void FieldMenu::drawStatus(sf::RenderTarget& target, CharacterManager& characters, sf::FloatRect panel) const
{
	const auto ink = resources_.color("ink").sf();
	const auto gold = resources_.color("gold").sf();
	const auto muted = resources_.color("muted").sf();
	const auto onSelect = selectedText(resources_);
	const auto unknown = labelOf(resources_.labels, "unknown");
	auto wash = [&](const std::string& id, sf::FloatRect rect) {
		if (hoverId_ == id) drawButtonHover(target, resources_, rect);
	};
	auto drawFooter = [&](sf::FloatRect rect, const std::string& label, const std::string& id, bool selected = false) {
		drawPanel(target, resources_, selected ? "selected" : "button", rect);
		if (!selected) wash(id, rect);
		drawCenteredText(target, resources_.font(), label, static_cast<unsigned>(resources_.fontSmall), rect, selected ? onSelect : ink);
	};
	auto memberName = [&](const std::string& id) {
		if (!characters.contains(id)) return unknown;
		return localizedText("character." + id + ".name");
	};
	auto paintPortrait = [&](const std::string& id, sf::FloatRect rect) {
		sf::FloatRect border = rect;
		border.position.x -= 6.f;
		border.position.y -= 6.f;
		border.size.x += 12.f;
		border.size.y += 12.f;
		drawPanel(target, resources_, "key", border);
		if (!characters.contains(id)) return false;
		const auto& character = characters.character(id);
		const auto* animation = character.findAnimation(resources_.status.animation, resources_.status.direction);
		if (!animation) return false;
		auto& texture = portraits_[animation->image.generic_string()];
		if (texture.getSize().x == 0) (void)texture.loadFromFile(animation->image);
		if (texture.getSize().x == 0) return false;
		texture.setSmooth(false);
		const auto& sheet = characters.config();
		const CharacterFrame layout(sheet, *animation, texture.getSize());
		const int frameIndex = std::clamp(resources_.status.frame, 0, animation->frames - 1);
		sf::IntRect crop = resources_.status.crop;
		const bool cropFits = crop.size.x > 0 && crop.size.y > 0 && crop.position.x >= 0 && crop.position.y >= 0
			&& crop.position.x <= sheet.frameWidth - crop.size.x && crop.position.y <= sheet.frameHeight - crop.size.y;
		if (!cropFits) crop = layout.rect(frameIndex);
		else
		{
			crop.position = layout.rect(frameIndex).position + crop.position * layout.scaleFactor;
			crop.size *= layout.scaleFactor;
		}
		sf::Sprite sprite(texture);
		sprite.setTextureRect(crop);
		sprite.setPosition(snap(rect.position));
		const float scale = std::min(rect.size.x / static_cast<float>(crop.size.x), rect.size.y / static_cast<float>(crop.size.y));
		sprite.setScale({ scale, scale });
		target.draw(sprite);
		return true;
	};

	if (!statusDetail_)
	{
		drawHeading(target, panel, resources_.status.title);
		const auto layout = statusListLayout(panel);
		if (party_.empty())
			drawEmptyPage(target, resources_, screen_, panel, panel.position.y + resources_.padding + resources_.titleHeight + resources_.titleGap,
				labelOf(resources_.status.labels, "empty"));
		const int gauges = std::max(1, static_cast<int>(resources_.status.gauges.size()));
		for (const auto& row : layout.rows)
		{
			if (row.rule)
			{
				drawRule(target, resources_, row.row.position.x, row.row.position.x + row.row.size.x,
					row.row.position.y - resources_.rowGap * 0.5f);
			}
			const auto& member = party_[static_cast<std::size_t>(row.index)];
			const float portrait = resources_.status.portraitSize;
			const sf::FloatRect face{ { row.row.position.x, row.row.position.y + (row.row.size.y - portrait) * 0.5f }, { portrait, portrait } };
			if (!paintPortrait(member.id, face))
				drawText(target, resources_.font(), unknown, static_cast<unsigned>(resources_.fontSmall), face.position, muted);
			const float nameX = face.position.x + portrait + resources_.sectionGap;
			const float nameY = face.position.y + 8.f;
			drawText(target, resources_.font(), ellipsis(resources_.font(), memberName(member.id), static_cast<unsigned>(resources_.fontBody), resources_.status.nameWidth),
				static_cast<unsigned>(resources_.fontBody), { nameX, nameY }, row.index == listIndex_ ? gold : ink);
			drawText(target, resources_.font(), ellipsis(resources_.font(), classLabel(member), static_cast<unsigned>(resources_.fontSmall), resources_.status.nameWidth),
				static_cast<unsigned>(resources_.fontSmall), { nameX, nameY + 40.f }, muted);
			const float gaugesX = nameX + resources_.status.nameWidth;
			const float gaugesW = std::max(0.f, row.button.position.x - resources_.sectionGap - gaugesX);
			const float slot = gaugesW / static_cast<float>(gauges);
			const float barW = std::max(0.f, slot - 18.f);
			const float gaugeY = row.row.position.y + (row.row.size.y - (resources_.fontSmall + resources_.status.gaugeHeight + 10.f)) * 0.5f;
			for (int i = 0; i < static_cast<int>(resources_.status.gauges.size()); ++i)
			{
				const auto& gauge = resources_.status.gauges[static_cast<std::size_t>(i)];
				const float x = gaugesX + static_cast<float>(i) * slot;
				int current = 0;
				int maximum = 0;
				const bool known = memberPool(member, gauge.id, current, maximum);
				const auto value = known ? poolText(true, current, maximum) : unknown;
				drawText(target, resources_.font(), gauge.label, static_cast<unsigned>(resources_.fontSmall), { x, gaugeY }, muted);
				const float valueW = textWidth(resources_.font(), value, static_cast<unsigned>(resources_.fontSmall));
				drawText(target, resources_.font(), value, static_cast<unsigned>(resources_.fontSmall), { x + std::max(0.f, barW - valueW), gaugeY }, known ? ink : muted);
				if (barW > 0.f)
				{
					const sf::FloatRect bar{ { x, gaugeY + resources_.fontSmall + 6.f }, { barW, resources_.status.gaugeHeight } };
					sf::RectangleShape back(bar.size);
					back.setPosition(snap(bar.position));
					back.setFillColor(resources_.color("gaugeBack").sf());
					target.draw(back);
					const float ratio = known ? gaugeRatio(true, current, maximum) : 0.f;
					if (ratio > 0.f)
					{
						const auto color = resources_.color(gauge.color).sf();
						const sf::FloatRect fill{ snap(bar.position), { bar.size.x * ratio, bar.size.y } };
						drawGradient(target, fill, color, color * resources_.fieldStyle.gaugeBottom);
						drawGradient(target, { fill.position, { fill.size.x, std::min(fill.size.y, resources_.ruleWidth) } },
							resources_.fieldStyle.gaugeHighlight, sf::Color::Transparent);
					}
				}
			}
			drawFooter(row.button, labelOf(resources_.status.labels, "detail"), "detail:" + std::to_string(row.index), row.index == listIndex_);
		}
		drawFooter(layout.footer, labelOf(resources_.status.labels, "back"), "pageBack");
		return;
	}

	const auto* member = statusMember();
	std::string tabLabel;
	if (statusTab_ >= 0 && statusTab_ < static_cast<int>(resources_.status.tabs.size()))
		tabLabel = resources_.status.tabs[static_cast<std::size_t>(statusTab_)].label;
	const auto name = member ? memberName(member->id) : unknown;
	drawHeading(target, panel, fill(labelOf(resources_.status.labels, "memberTitle"), { { "name", name }, { "tab", tabLabel } }));
	const auto layout = statusDetailLayout(panel);
	const float headerY = panel.position.y + resources_.padding + resources_.titleHeight + resources_.titleGap;
	const float portrait = resources_.status.detailPortrait;
	const sf::FloatRect face{ { panel.position.x + resources_.padding, headerY }, { portrait, portrait } };
	if (!member || !paintPortrait(member->id, face))
		drawText(target, resources_.font(), unknown, static_cast<unsigned>(resources_.fontSmall), face.position, muted);
	if (member)
	{
		const auto klass = classLabel(*member);
		const float chipW = textWidth(resources_.font(), klass, static_cast<unsigned>(resources_.fontSmall)) + 36.f;
		const sf::FloatRect chip{ { face.position.x + portrait + resources_.sectionGap, headerY + 52.f }, { chipW, 42.f } };
		drawPanel(target, resources_, "key", chip);
		drawCenteredText(target, resources_.font(), klass, static_cast<unsigned>(resources_.fontSmall), chip, muted);
	}
	for (int i = 0; i < static_cast<int>(layout.tabs.size()); ++i)
	{
		const auto& tab = resources_.status.tabs[static_cast<std::size_t>(i)];
		const bool selected = i == statusTab_;
		drawPanel(target, resources_, selected ? "selected" : "button", layout.tabs[static_cast<std::size_t>(i)]);
		if (!selected) wash("stab:" + std::to_string(i), layout.tabs[static_cast<std::size_t>(i)]);
		const auto& rect = layout.tabs[static_cast<std::size_t>(i)];
		drawCenteredText(target, resources_.font(), tab.label, static_cast<unsigned>(resources_.fontSmall), rect, selected ? onSelect : ink);
	}

	const std::string tabId = statusTab_ >= 0 && statusTab_ < static_cast<int>(resources_.status.tabs.size())
		? resources_.status.tabs[static_cast<std::size_t>(statusTab_)].id : std::string{};
	const float contentX = panel.position.x + resources_.padding;
	const float contentW = panel.size.x - resources_.padding * 2.f;
	if (!member)
		drawText(target, resources_.font(), labelOf(resources_.status.labels, "empty"), static_cast<unsigned>(resources_.fontBody), { contentX, layout.contentTop }, muted);
	else if (tabId == "skills")
	{
		drawPanel(target, resources_, "inset", layout.skills);
		drawPanel(target, resources_, "inset", layout.info);
		if (member->skills.empty())
			drawText(target, resources_.font(), labelOf(resources_.status.labels, "emptySkills"), static_cast<unsigned>(resources_.fontBody),
				{ layout.skills.position.x + 24.f, layout.skills.position.y + 24.f }, muted);
		for (int i = 0; i < static_cast<int>(layout.skillRows.size()); ++i)
		{
			const int index = skillScroll_ + i;
			if (index < 0 || index >= static_cast<int>(member->skills.size())) break;
			const auto& rect = layout.skillRows[static_cast<std::size_t>(i)];
			const bool selected = index == skillIndex_;
			if (selected) drawPanel(target, resources_, "selected", rect);
			else wash("skill:" + std::to_string(index), rect);
			const auto& skillId = member->skills[static_cast<std::size_t>(index)];
			const auto* skill = findSkillDefinition(skillId);
			const auto skillName = skillDisplayName(skillId);
			const auto cost = skill ? skillCostText(*skill) : unknown;
			drawListLabel(target, resources_, rect, skillName, selected ? onSelect : ink, cost, selected ? onSelect : muted);
		}
		if (!member->skills.empty())
		{
			const int index = std::clamp(skillIndex_, 0, static_cast<int>(member->skills.size()) - 1);
			const auto& skillId = member->skills[static_cast<std::size_t>(index)];
			const auto* skill = findSkillDefinition(skillId);
			float lineY = layout.info.position.y + 20.f;
			const float textX = layout.info.position.x + 24.f;
			const float textW = std::max(40.f, layout.info.size.x - 48.f);
			if (!skill)
				drawText(target, resources_.font(), unknown, static_cast<unsigned>(resources_.fontBody), { textX, lineY }, muted);
			else
			{
				drawText(target, resources_.font(), skillDisplayName(skillId), static_cast<unsigned>(resources_.fontHeading), { textX, lineY }, ink);
				lineY += 52.f;
				const std::string lines[] = {
					fill(labelOf(resources_.status.labels, "costLine"), { { "resource", gaugeLabel("mp") }, { "cost", std::to_string(skill->cost) } }),
					fill(labelOf(resources_.status.labels, "rangeLine"), { { "range", std::to_string(skill->range) } }),
					fill(labelOf(resources_.status.labels, "primaryLine"), { { "stat", primaryLabel(skill->primary) } })
				};
				for (const auto& line : lines)
				{
					drawText(target, resources_.font(), line, static_cast<unsigned>(resources_.fontSmall), { textX, lineY }, muted);
					lineY += resources_.fontSmall * resources_.lineHeight;
				}
				lineY += 12.f;
				for (const auto& line : wrapText(resources_.font(), skillEffectText(*skill), static_cast<unsigned>(resources_.fontSmall), textW))
				{
					drawText(target, resources_.font(), line, static_cast<unsigned>(resources_.fontSmall), { textX, lineY }, ink);
					lineY += resources_.fontSmall * resources_.lineHeight;
				}
			}
		}
	}
	else if (tabId == "gear")
		drawText(target, resources_.font(), labelOf(resources_.status.labels, "emptyGear"), static_cast<unsigned>(resources_.fontBody), { contentX, layout.contentTop }, muted);
	else
	{
		const int columns = std::max(1, resources_.status.columns);
		const float columnW = contentW / static_cast<float>(columns);
		if (member->points > 0)
			drawText(target, resources_.font(), localizedText("ui.status.points") + " " + std::to_string(member->points),
				static_cast<unsigned>(resources_.fontBody), { face.position.x + portrait + resources_.sectionGap, headerY }, gold);
		for (int i = 0; i < statCount(); ++i)
		{
			const float x = contentX + static_cast<float>(i % columns) * columnW;
			const float y = layout.contentTop + static_cast<float>(i / columns) * 52.f;
			if (i == static_cast<int>(resources_.status.stats.size()))
				drawText(target, resources_.font(), localizedText("stat.heart.name") + ": ???",
					static_cast<unsigned>(resources_.fontSmall), { x, y }, gold);
			else
			{
				const auto& stat = resources_.status.stats[i];
				int value = 0;
				const bool known = memberAttribute(*member, stat.id, value);
				drawText(target, resources_.font(), stat.label, static_cast<unsigned>(resources_.fontSmall), { x, y }, muted);
				drawText(target, resources_.font(), known ? std::to_string(value) : unknown, static_cast<unsigned>(resources_.fontBody), { x + 150.f, y }, known ? ink : muted);
			}
			if (!layout.statButtons.empty())
				drawFooter(layout.statButtons[i], "+", "spend:" + std::to_string(i), statIndex_ == i);
		}
		const int rows = (statCount() + columns - 1) / columns;
		float y = layout.contentTop + static_cast<float>(rows) * 52.f + 8.f;
		for (const auto& gauge : resources_.status.gauges)
		{
			int current = 0;
			int maximum = 0;
			const bool known = memberPool(*member, gauge.id, current, maximum);
			const auto line = fill(labelOf(resources_.status.labels, "resourceLine"), {
				{ "label", gauge.label },
				{ "current", known ? std::to_string(current) : unknown },
				{ "max", known ? std::to_string(maximum) : unknown }
			});
			drawText(target, resources_.font(), line, static_cast<unsigned>(resources_.fontSmall), { contentX, y }, ink);
			y += 40.f;
		}
		const auto regen = fill(labelOf(resources_.status.labels, "regenLine"), {
			{ "value", member->profile ? std::to_string(member->mpRegen) : unknown }
		});
		drawText(target, resources_.font(), regen, static_cast<unsigned>(resources_.fontSmall), { contentX, y }, ink);
	}
	drawFooter(layout.footer, labelOf(resources_.status.labels, "toList"), "toList");
}
}
