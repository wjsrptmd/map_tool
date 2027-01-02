#include "FieldMenu.hpp"
#include "../model/Localization.hpp"
#include "../battle/SkillNames.hpp"
#include "../battle/BattleSkills.hpp"
#include "../battle/BattleCharacterAssets.hpp"
#include "../battle/BattleController.hpp"
#include "../battle/BattleRules.hpp"
#include "../battle/BattleResolver.hpp"
#include "../battle/BattleRenderer.hpp"
#include "../field/FieldView.hpp"
#include "../field/FieldController.hpp"
#include "../manager/CharacterManager.hpp"
#include "../manager/MapManger.hpp"
#include "../model/Character.hpp"
#include "../render/CharacterFrame.hpp"
#include "../render/ArtPalette.hpp"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <unordered_map>

namespace maptool
{
namespace
{
std::string goldAmount(int amount)
{
	auto value = std::to_string(amount);
	for (int i=static_cast<int>(value.size())-3;i>0;i-=3) value.insert(i,",");
	return value;
}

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
	const bool item = resources.itemSheet && resources.itemIcons.contains(icon);
	const auto* texture = item ? &*resources.itemSheet : resources.iconTexture();
	const auto& regions = item ? resources.itemIcons : resources.icons;
	const auto region = regions.find(icon);
	if (!texture || region == regions.end()) return;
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

std::string skillLevelText(const std::string& actorId, const std::string& skillId, const CharacterGrowth& growth)
{
	const auto level = skillLevelFor(actorId, skillId, growth);
	return tokenFill(localizedText("ui.status.skillLevel", "Lv.{level}/{max}"),
		{{"level", std::to_string(level.current)}, {"max", std::to_string(level.maximum)}});
}

void statusSymbol(sf::RenderTarget& out, const UiResources& ui, const std::string& key, sf::Vector2f center, float size);

std::string elementName(const std::string& id)
{
	return id.empty() ? localizedText("battle.element.none") : localizedText("element." + id + ".name", id);
}

std::string multiplier(int percent)
{
	auto text = "×" + std::to_string(percent / 100);
	if (percent % 100) text += "." + std::to_string(percent / 10 % 10);
	if (percent % 10) text += std::to_string(percent % 10);
	return text;
}

std::string statusSummary(const std::string& tag, const StatusEffect& effect)
{
	auto text = localizedText("status." + tag + ".name", tag);
	if (!effect.removable) text += " · " + localizedText("battle.remove.locked");
	if (effect.maxStacks > 1)
		text += "  " + tokenFill(localizedText("battle.modifier.stacks"),
			{{"count",std::to_string(effect.stacks)}, {"max",std::to_string(effect.maxStacks)}});
	return text + "  ·  " + tokenFill(localizedText("battle.status.turns"), {{"turns",std::to_string(effect.turns)}});
}

std::string statusDetail(const std::string& tag, const StatusEffect& effect)
{
	return tokenFill(localizedText("status." + tag + ".description", tag), {
		{"damage",std::to_string(effect.damagePerTurn)}, {"penalty",std::to_string(effect.movePenalty)},
		{"modifiers",modifierText(effect)}, {"maxStacks",std::to_string(effect.maxStacks)}});
}

std::string traitText(const std::string& id, const TraitDefinition& d)
{
	const auto description = localizedText("trait."+id+".description");
	std::string movement;
	if (description.find("{movement}") != std::string::npos)
		movement = localizedText(!d.moved ? "battle.trait.anyMovement"
			: *d.moved ? "battle.trait.afterMove" : "battle.trait.stationary");
	return tokenFill(description,{
		{"damagePercent",std::to_string(d.damagePercent)}, {"movement",movement},
		{"dealtPercent",std::to_string(d.dealtPercent)}, {"receivedPercent",std::to_string(d.receivedPercent)},
		{"hpPercent",std::to_string(d.hpPercent)}, {"mpPercent",std::to_string(d.mpPercent)},
		{"mpBoost",std::to_string(d.mpBoost)}, {"terrainDiscount",std::to_string(d.terrainDiscount)}, {"move",std::to_string(d.move)},
		{"power",std::to_string(d.power)}, {"healing",std::to_string(d.healing)},
		{"statusAccuracy",std::to_string(d.statusAccuracy)}, {"statusResistance",std::to_string(d.statusResistance)},
		{"uses",std::to_string(d.uses)}, {"targetHpMax",std::to_string(d.targetHpMax)},
		{"critical",std::to_string(d.critical)}, {"accuracy",std::to_string(d.accuracy)}});
}

UiScreen pageOf(const std::string& id)
{
	if (id == "inventory") return UiScreen::Inventory;
	if (id == "status") return UiScreen::Status;
	if (id == "equipment") return UiScreen::Equipment;
	if (id == "journal") return UiScreen::Journal;
	if (id == "map") return UiScreen::Map;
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
	else if (id == "ward") value = member.ward;
	else if (id == "wil") value = member.willpower;
	else if (id == "heart" && member.heartUnlocked) value = member.heart;
	else return false;
	return true;
}

std::string skillRangeText(const SkillDefinition& skill)
{
	const int first = skill.minimumRange();
	if (first <= 1 || first == skill.range) return std::to_string(skill.range);
	return std::to_string(first) + "~" + std::to_string(skill.range);
}

bool memberPool(const PartyMember& member, const std::string& id, int& current, int& maximum)
{
	if (!member.profile) return false;
	if (id == "hp") { current = member.hp; maximum = member.maxHp; return true; }
	if (id == "mp") { current = member.mp; maximum = member.maxMp; return true; }
	if (id == "exp" && !growthRules().expToNextLevel.empty())
	{
		current = member.growth.exp;
		maximum = growthRules().requiredExperience(member.growth.level);
		return true;
	}
	return false;
}
}

std::string UiResources::skillEffectText(const SkillDefinition& skill, const BattleRules* rules, const BattleUnit& caster) const
{
	const auto kind = status.effectKinds.find(skillEffectKey(skill.effect));
	const auto fallback = kind == status.effectKinds.end()
		? (labels.contains("unknown") ? labels.at("unknown") : "unknown") : kind->second;
	const auto text = skill.id.empty() ? fallback : localizedText(
		skill.descriptionKey.empty() ? "skill." + skill.id + ".description" : skill.descriptionKey, fallback);
	int power = skill.power;
	int chance = 0, turns = 0, damage = 0, penalty = 0, stacks = 1;
	std::string changes;
	if (rules)
	{
		if (const auto it = rules->statuses.find(skill.statusTag); it != rules->statuses.end())
		{
			chance = it->second.chance;
			turns = it->second.effect.turns;
			damage = it->second.effect.damagePerTurn;
			penalty = it->second.effect.movePenalty;
			stacks = it->second.effect.maxStacks;
			changes = modifierText(it->second.effect);
		}
		const auto action = rules->skill(skill);
		power = action.power;
		if (skill.effect == SkillEffect::Shield)
		{
			power = action.shieldPower(caster);
			turns = action.shieldTurns;
		}
		if (skill.effect == SkillEffect::Heal)
			power = static_cast<int>(std::min<std::int64_t>(INT32_MAX, action.healingPower(caster)));
	}
	return tokenFill(text, { { "cost", std::to_string(skill.cost) }, { "range", skillRangeText(skill) },
		{ "radius", std::to_string(skill.radius) }, { "chance", std::to_string(chance) },
		{ "modifiers", changes }, { "maxStacks", std::to_string(stacks) },
		{ "removeLimit", skill.removal.limit ? std::to_string(skill.removal.limit) : localizedText("battle.remove.all") },
		{ "removeStacks", skill.removal.stacks ? std::to_string(skill.removal.stacks) : localizedText("battle.remove.all") },
		{ "turns", std::to_string(turns) }, { "damage", std::to_string(damage) }, { "penalty", std::to_string(penalty) },
		{ "power", std::to_string(power) } });
}

void FieldMenu::drawLocationArrow(sf::RenderTarget& target, sf::Vector2f point, float radius, sf::Color color) const
{
	const auto& style = resources_.mapStyle;
	const float lift = style.bobHeight * (1.f + std::sin(6.2831853f * mapSeconds_ / style.bobPeriod));
	const auto edge = resources_.fieldStyle.inset.bottom;
	const auto trim = style.current.label;
	// Keep the dot at the exact tile. Only the arrow above it moves.
	sf::CircleShape dot(radius * .26f, 24);
	dot.setPosition(point - sf::Vector2f{radius,radius} * .26f);
	dot.setFillColor(trim);
	dot.setOutlineThickness(radius * .12f);
	dot.setOutlineColor(edge);
	target.draw(dot);

	const auto center = snap(point - sf::Vector2f{0.f, radius * 1.83f + lift});
	const auto arrow = [&](float border, sf::Color tint) {
		const float w = .38f + border, h = 1.08f + border;
		const float shoulder = 1.f + 2.f * border;
		const sf::Vector2f shape[] = {{-w,-h},{w,-h},{w,-border},{shoulder,-border},
			{0.f,1.f+border},{-shoulder,-border},{-w,-border}};
		sf::Vertex fan[9];
		fan[0] = {center - sf::Vector2f{0.f, radius * border}, tint};
		for (int i = 0; i <= 7; ++i) fan[i+1] = {center + shape[i%7] * radius, tint};
		target.draw(fan, 9, sf::PrimitiveType::TriangleFan);
	};
	arrow(.21f, edge);
	arrow(.11f, trim);
	arrow(0.f, color);
}

void FieldMenu::drawWorldMap(sf::RenderTarget& target, sf::FloatRect chart) const
{
	const auto& ui = resources_;
	const auto& layout = ui.panoramas.at(panorama_.chapter);
	const auto& style = ui.mapStyle;
	const auto& texture = panorama_.worldTexture;
	const sf::Vector2f pixels(texture.getSize());
	const float scale = std::min((chart.size.x - 2.f*layout.margin) / pixels.x,
		(chart.size.y - 2.f*layout.margin) / pixels.y);
	sf::Sprite image(texture);
	image.setScale({scale,scale});
	image.setPosition(snap(chart.getCenter() - pixels * (scale*.5f)));
	target.draw(image);

	const auto radius = layout.worldPinRadius;
	const auto size = static_cast<unsigned>(ui.fontSmall);
	const auto pad = style.labelPadding;
	auto plate = ui.fieldStyle.key;
	plate.top = plate.bottom = layout.plate;
	const auto pinFor = [&](const auto& marker) {
		return snap(image.getPosition() + marker.at.componentWiseMul(pixels) * scale);
	};

	// Only discovered places reserve space, even when labels are near each other.
	std::vector<sf::FloatRect> occupied;
	occupied.reserve(2 * panorama_.worldMarkers.size());
	for (const auto index : panorama_.worldMarkers)
	{
		const auto& marker = ui.worldMap.places[index];
		const auto pin = pinFor(marker);
		drawUiGem(target, ui.fieldStyle.gem, pin, radius, marker.color.value_or(layout.pinColor));
		occupied.push_back({pin - sf::Vector2f{radius,radius}, {2.f*radius,2.f*radius}});
	}
	for (const auto index : panorama_.worldMarkers)
	{
		const auto& marker = ui.worldMap.places[index];
		const auto pin = pinFor(marker);
		const auto name = ellipsis(ui.font(), localizedText(marker.label), size, style.labelClearance.x);
		const sf::Vector2f extent{textWidth(ui.font(), name, size) + 2.f*pad, style.labelHeight};
		const auto first = chart.position + sf::Vector2f{pad,pad};
		const auto last = chart.position + chart.size - extent - sf::Vector2f{pad,pad};
		const auto x = std::clamp(pin.x - extent.x*.5f, first.x, last.x);
		sf::FloatRect rect{{},extent};
		for (const float row : {-1.f,1.f,-2.f,2.f,-3.f,3.f})
		{
			const float y = pin.y + row * (extent.y + pad) + (row < 0 ? -radius : radius - extent.y);
			rect.position = snap({x,std::clamp(y, first.y, last.y)});
			if (std::none_of(occupied.begin(), occupied.end(), [&](const auto& box) {
				return box.findIntersection(rect).has_value();
			})) break;
		}
		occupied.push_back(rect);
		drawUiFrame(target, plate, rect, plate.cut, layout.trim, plate.stroke);
		drawCenteredText(target, ui.font(), name, size, rect, style.current.label);
	}
}

void FieldMenu::drawPanorama(sf::RenderTarget& target, sf::FloatRect panel, sf::FloatRect chart) const
{
	const auto& ui = resources_;
	const auto& cache = panorama_;
	const auto& layout = ui.panoramas.at(cache.chapter);
	const auto& style = ui.mapStyle;
	const auto& current = diagram_.places.front();
	const bool single = indoorMap();
	auto background = ui.fieldStyle.inset;
	background.top = single ? layout.indoorTop : layout.backgroundTop;
	background.bottom = single ? layout.indoorBottom : layout.backgroundBottom;
	drawUiFrame(target, background, chart, background.cut, background.trim, background.stroke);

	for (const bool world : {false,true})
	{
		if (world && !hasWorldMap()) continue;
		const auto tab = mapScaleTab(panel, world);
		const bool selected = world == cache.world;
		drawPanel(target, ui, selected ? "selected" : "button", tab);
		if (hoverId_ == (world ? "mapWorld" : "mapLocal")) drawButtonHover(target, ui, tab);
		const auto& icon = world ? layout.worldIcon : current.indoor ? layout.indoorIcon : layout.chapterIcon;
		const auto half = layout.iconSize * .5f;
		drawStyledIcon(target, ui, icon, tab.getCenter() - sf::Vector2f{half,half}, layout.iconSize,
			selected ? selectedText(ui) : style.outdoor.label);
	}

	if (cache.world)
	{
		drawWorldMap(target, chart);
		return;
	}

	if (single)
	{
		// Ordinary rooms share the facade, even when the player is upstairs.
		for (const auto& sheet : cache.sheets)
			for (const auto j : sheet.visible)
			{
				const auto& layer = layout.sheets[sheet.index].layers[j];
				if (layer.site.position != current.position) continue;
				const auto& image = cache.textures.at(layer.image);
				const sf::Vector2f pixels(image.getSize());
				const auto margin = layout.margin;
				const float height = chart.size.y - 2.f*margin - ui.fontBody - ui.iconGap;
				const auto zoom = std::min({layout.houseScale, (chart.size.x - 2.f*margin)/pixels.x, height/pixels.y});
				const auto mid = chart.getCenter();
				sf::Sprite sprite(image);
				sprite.setOrigin(pixels * .5f);
				sprite.setScale({zoom, zoom});
				sprite.setPosition(snap({mid.x, mid.y - (ui.fontBody + ui.iconGap)*.5f}));
				target.draw(sprite);
				drawCenteredText(target, ui.font(), localizedText(current.label), static_cast<unsigned>(ui.fontBody),
					{{chart.position.x,mid.y + pixels.y*zoom*.5f - ui.fontBody*.5f},{chart.size.x,ui.fontBody+ui.iconGap}},
					style.indoor.label);
				return;
			}
		return;
	}

	// Only the center changes when panning or discovering another district.
	const float zoom = layout.chapterScale;
	const auto origin = chart.getCenter() - cache.center * zoom;
	const auto position = [&](sf::Vector2f p) { return origin + p * zoom; };
	const auto radius = layout.pinRadius;
	const auto cursor = snap(position(cache.focus));
	// Reserve the full travel of the arrow so captions stay put while it bobs.
	const float top = radius * 3.3f + 2.f * style.bobHeight;
	const sf::FloatRect pin{cursor - sf::Vector2f{radius*1.6f,top}, {radius*3.2f,top + radius*.55f}};
	const auto previous = target.getView();
	auto clipped = previous;
	const auto viewport = previous.getViewport();
	const sf::Vector2f ratio{viewport.size.x / ui.canvas.x, viewport.size.y / ui.canvas.y};
	clipped.setScissor({viewport.position + chart.position.componentWiseMul(ratio), chart.size.componentWiseMul(ratio)});
	target.setView(clipped);

	for (const auto& sheet : cache.sheets)
		for (const auto j : sheet.visible)
		{
			const auto& layer = layout.sheets[sheet.index].layers[j];
			sf::Sprite sprite(cache.textures.at(layer.image));
			sprite.setPosition(position(layer.offset));
			sprite.setScale({zoom,zoom});
			if (chart.findIntersection(sprite.getGlobalBounds())) target.draw(sprite);
		}

	auto plate = ui.fieldStyle.key;
	plate.top = plate.bottom = layout.plate;
	std::vector<sf::FloatRect> captions;
	const auto caption = [&](sf::Vector2f anchor, const std::string& key, bool indoor, bool here) {
		const auto size = static_cast<unsigned>(indoor ? layout.houseLabelSize : ui.fontSmall);
		const auto name = ellipsis(ui.font(), localizedText(key), size, style.labelClearance.x);
		const float pad = style.labelPadding;
		const sf::Vector2f extent{textWidth(ui.font(),name,size) + 2.f*pad,
			indoor ? layout.houseLabelSize + pad : style.labelHeight};
		auto p = position(anchor);
		if (!chart.contains(p)) return;
		const auto first = chart.position + sf::Vector2f{pad,pad};
		const auto last = chart.position + chart.size - extent - sf::Vector2f{pad,pad};
		p = {std::clamp(p.x-extent.x*.5f,first.x,last.x),std::clamp(p.y-extent.y*.5f,first.y,last.y)};

		sf::FloatRect rect{snap(p),extent};
		const auto clear = [&](const sf::FloatRect& box) {
			return !box.findIntersection(pin) && std::none_of(captions.begin(),captions.end(),
				[&](const auto& other) { return box.findIntersection(other).has_value(); });
		};
		for (float step : {0.f,-1.f,1.f,-2.f,2.f,-3.f,3.f})
		{
			rect.position.y = std::clamp(p.y + step * (extent.y + pad*.5f),first.y,last.y);
			if (clear(rect)) break;
		}
		captions.push_back(rect);
		drawUiFrame(target, plate, rect, plate.cut, here ? layout.pinColor : indoor ? background.trim : layout.trim, plate.stroke);
		drawCenteredText(target, ui.font(), name, size, rect,
			here ? style.current.label : indoor ? style.indoor.label : style.outdoor.label);
	};
	for (const auto& sheet : cache.sheets)
	{
		const auto& page = layout.sheets[sheet.index];
		for (const auto j : sheet.visible)
		{
			const auto& layer = page.layers[j];
			caption(layer.label, layer.site.label, layer.site.indoor, layer.site.position == current.position);
		}
	}
	drawLocationArrow(target, cursor, radius, layout.arrowColor);
	target.setView(previous);
}

void FieldMenu::drawMap(sf::RenderTarget& target, sf::FloatRect panel, const MapManger& maps) const
{
	const auto& ui = resources_;
	const auto& font = ui.font();
	const auto& labels = ui.mapPage.labels;
	const auto gold = ui.color("gold").sf(), ink = ui.color("ink").sf();
	const auto muted = ui.color("muted").sf();
	const auto hint = static_cast<unsigned>(ui.fontHint);
	const float left = panel.position.x + ui.padding;
	const auto chart = mapChart(panel);
	const float width = chart.size.x;
	const float footer = chart.position.y + chart.size.y;
	if (panorama_.sheets.empty())
	{
		drawPanel(target, ui, "inset", chart);
		drawDiagram(target, chart);
	}
	else drawPanorama(target, panel, chart);
	if (indoorMap() || panorama_.world) return;
	const auto count = fill(labelOf(labels, "visited"), { { "count", std::to_string(diagram_.places.size()) } });
	const float countWidth = textWidth(font, count, hint) + 2.f;
	const auto here = labelOf(labels, "current");
	const float offset = textWidth(font, here, hint) + ui.iconGap;
	drawLeftText(target, font, here, hint, { { left, footer }, { offset, ui.footerHeight } }, gold);
	drawLeftText(target, font, diagram_.here.empty() ? mapLabel(maps) : localizedText(diagram_.here), ui.fontSmall,
		{ { left + offset, footer }, { width - offset - countWidth - ui.iconGap, ui.footerHeight } }, ink);
	drawLeftText(target, font, count, hint, { { left + width - countWidth, footer }, { countWidth, ui.footerHeight } }, muted);
}

void FieldMenu::drawDiagram(sf::RenderTarget& target, sf::FloatRect chart) const
{
	const auto& ui = resources_;
	const auto& font = ui.font();
	const auto& style = ui.mapStyle;
	// Only discovered places contribute to the scale and center of the chart.
	const auto span = diagram_.last - diagram_.first;
	const auto center = chart.position + chart.size * .5f + style.centerOffset;
	const auto area = chart.size - style.margin * 2.f;
	const float dx = std::min(style.maxSpacing.x, area.x / std::max(1, span.x));
	const float dy = std::min(style.maxSpacing.y, area.y / std::max(1, span.y));
	const auto project = [&](sf::Vector2i point) {
		const auto p = point - diagram_.first;
		return snap(center + sf::Vector2f{ (p.x - span.x * .5f) * dx, (p.y - span.y * .5f) * dy });
	};
	const auto position = [&](std::size_t i) { return project(diagram_.places[i].position); };
	if (diagram_.local)
	{
		// One mark per actual landing. Do not infer a line between teleports or adjacent trails.
		const float r = style.road.width * .5f;
		sf::CircleShape dot(r);
		dot.setOrigin({r, r});
		dot.setFillColor(style.road.color);
		for (auto tile : diagram_.trail)
		{
			dot.setPosition(project(tile));
			target.draw(dot);
		}
	}
	const auto stroke = [&](sf::Vector2f a, sf::Vector2f b, float thickness, sf::Color color) {
		sf::RectangleShape edge({ (b - a).length(), thickness });
		edge.setOrigin({ 0.f, thickness * .5f });
		edge.setPosition(a);
		edge.setRotation((b - a).angle());
		edge.setFillColor(color);
		target.draw(edge);
	};
	for (const auto& [a, b] : diagram_.paths)
	{
		auto start = position(a), end = position(b);
		if (start.y > end.y) std::swap(start, end);
		const auto delta = end - start;
		const float length = delta.length();
		if (length == 0.f) continue;
		const auto step = delta / length;
		float begin = style.pathInset;
		if (step.y > 0.f)
		{
			// A descending line leaves the upper label's box at its bottom or its side.
			float clear = style.labelClearance.y / step.y;
			if (step.x != 0.f) clear = std::min(clear, style.labelClearance.x / std::abs(step.x));
			begin = std::max(begin, clear);
		}
		const float distance = length - begin - style.pathInset;
		if (distance <= 0.f) continue;
		const auto& line = diagram_.places[a].indoor || diagram_.places[b].indoor ? style.door : style.road;
		const auto origin = start + step * begin;
		const float dash = line.dash > 0.f ? line.dash : distance;
		for (float d = 0.f; d < distance; d += dash + line.gap)
			stroke(origin + d * step, origin + std::min(d + dash, distance) * step, line.width, line.color);
	}

	const auto paint = [&](const UiMapStyle::Marker& marker, sf::Vector2f point, bool current) {
		for (const auto& layer : marker.layers)
		{
			const auto p = point + layer.offset;
			const float radius = layer.size * .5f;
			const auto origin = p - sf::Vector2f{ radius, radius };
			const auto color = current ? layer.currentColor : layer.color;
			using Shape = UiMapStyle::Layer::Shape;
			switch (layer.shape)
			{
			case Shape::Icon: drawStyledIcon(target, ui, layer.icon, origin, layer.size, color); break;
			case Shape::Gem: drawUiGem(target, ui.fieldStyle.gem, p, radius, color); break;
			case Shape::Star: drawUiStar(target, p, radius, color); break;
			case Shape::Arrow: drawLocationArrow(target, p, radius, color); break;
			case Shape::Circle:
			{
				sf::CircleShape circle(radius, layer.segments);
				circle.setPosition(origin);
				circle.setFillColor(color);
				circle.setOutlineColor(layer.outline);
				circle.setOutlineThickness(layer.outlineWidth);
				target.draw(circle);
				break;
			}
			}
		}
	};
	if (diagram_.cursor) paint(style.current, project(*diagram_.cursor), true);
	for (std::size_t i = 0; i < diagram_.places.size(); ++i)
	{
		const auto& place = diagram_.places[i];
		const auto p = position(i);
		const auto& marker = place.indoor ? style.indoor : style.outdoor;
		const bool current = diagram_.local ? diagram_.here == place.label : i == 0;
		if (current && !diagram_.local) paint(style.current, p, true);
		paint(marker, p, current);
		const auto size = static_cast<unsigned>(diagram_.local || (place.indoor && !current) ? ui.fontHint : ui.fontSmall);
		const float box = diagram_.local ? style.labelClearance.x : dx;
		const auto name = ellipsis(font, localizedText(place.label), size, box - style.labelPadding * 2.f);
		const float w = diagram_.local ? textWidth(font, name, size) + style.labelPadding * 2.f : box;
		const sf::FloatRect label{{p.x - w * .5f, p.y + style.labelTop}, {w, style.labelHeight}};
		if (diagram_.local)
		{
			sf::RectangleShape backing(label.size);
			backing.setPosition(label.position);
			backing.setFillColor(style.door.color);
			target.draw(backing);
		}
		drawCenteredText(target, font, name, size, label, current ? style.current.label : marker.label);
	}
}

void FieldMenu::showPickup(const Pickup& reward, bool collected, float delay)
{
	if (!collected) pickupNotice_ = { localizedText("ui.pickup.full"), {} };
	else
	{
		const auto amount = std::to_string(reward.amount);
		if (reward.item.empty())
			pickupNotice_ = { tokenFill(localizedText("ui.pickup.gold"), {{"amount", amount}}), "coins" };
		else
			pickupNotice_ = { tokenFill(localizedText("ui.pickup.item"),
				{{"item", localizedText("item." + reward.item + ".name")}, {"amount", amount}}),
				catalog_ ? catalog_->get(reward.item).icon : std::string{} };
	}
	noticeSeconds_ = noticeDuration + delay;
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
	if (noticeSeconds_ > 0.f && noticeSeconds_ <= noticeDuration)
	{
		const auto& icon = pickupNotice_.icon;
		const bool hasIcon = !icon.empty() && (resources_.itemIcons.contains(icon) || resources_.icons.contains(icon));
		const float side = std::min(hud.pickupIconSize, hud.height);
		const float advance = hasIcon ? side + hud.padding * 0.5f : 0.f;
		const float inset = hud.padding * (hasIcon ? 1.5f : 2.f);
		const auto message = ellipsis(font, pickupNotice_.text.empty() ? labelOf(resources_.saveLoad.labels, "restoreDone") : pickupNotice_.text,
			size, resources_.canvas.x - (inset + hud.margin) * 2.f - advance);
		const float noticeWidth = textWidth(font, message, size) + inset * 2.f + advance;
		const float bottom = resources_.canvas.y - hud.margin - hud.height;
		const float y = pickupNotice_.text.empty() ? bottom :
			std::clamp(resources_.canvas.y * hud.pickupCenterY - hud.height * 0.5f, hud.margin, bottom);
		const sf::FloatRect notice{ { (resources_.canvas.x - noticeWidth) * 0.5f, y }, { noticeWidth, hud.height } };
		drawPanel(target, resources_, "window", notice);
		if (hasIcon)
			drawIcon(target, resources_, icon, { { notice.position.x + inset, notice.getCenter().y - side * 0.5f },
				{ side, side } }, icon == "coins" ? gold : ink);
		auto label = notice;
		label.position.x += advance;
		label.size.x -= advance;
		drawCenteredText(target, font, message, size, label, ink);
	}
	target.setView(previous);
}

std::string FieldMenu::headingBackLabel() const
{
	if (screen_==UiScreen::Shop && shop_.confirming) return localizedText("ui.shop.cancel");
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
	if (screen_ != UiScreen::Map) drawUiStar(target, { mark, middle }, theme.starRadius, gold);
	drawRule(target, ui, mark + (screen_ == UiScreen::Map ? -theme.starRadius : theme.starRadius), end, middle);
	if (bagPage() || screen_ == UiScreen::Shop)
	{
		const auto value = goldAmount(bag_.gold);
		const auto caption = localizedText("ui.inventory.labels.gold");
		const float width = std::max(258.f,textWidth(font,value,ui.fontBody)+textWidth(font,caption,hint)+116.f);
		const sf::FloatRect wallet{{end-width,top},{width,ui.backSize.y}};
		drawPanel(target,ui,"key",wallet);
		drawIcon(target,ui,"coins",{{wallet.position.x+14.f,middle-18.f},{36.f,36.f}},gold);
		drawLeftText(target,font,caption,hint,{{wallet.position.x+62.f,top},{width-62.f,ui.backSize.y}},gold);
		const float amount = textWidth(font,value,ui.fontBody);
		drawLeftText(target,font,value,ui.fontBody,{{end-amount-20.f,top},{amount+6.f,ui.backSize.y}},ui.color("ink").sf());
	}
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
		if (screen_ == UiScreen::Shop)
		{
			drawShop(target,characters,keys);
		}
		else if (screen_ == UiScreen::Status)
		{
			drawStatus(target, characters, panel, keys);
		}
		else
		{
		drawHeading(target, panel, pageTitle(), live.preview && screen_ != UiScreen::SaveLoad);
		const float body = panel.position.y + resources_.padding + resources_.titleHeight + resources_.titleGap;
		const auto unknown = labelOf(resources_.labels, "unknown");
		if (bagPage()) drawBag(target, characters);
		else if (screen_ == UiScreen::Map) drawMap(target, panel, maps);
		else if (screen_ == UiScreen::Inventory)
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
		else if (screen_ == UiScreen::Equipment)
		{
			const int page = resources_.equipment.rowsPerPage;
			const auto& labels = resources_.equipment.labels;
			const float width = panel.size.x - resources_.padding * 2.f;
			std::vector<const UiItem*> gear;
			for (const auto& item : live.items)
				if (item.category == "equipment" && item.count > 0) gear.push_back(&item);
			const int count = static_cast<int>(gear.size());
			if (!count) drawEmptyPage(target, resources_, screen_, panel, body, labelOf(labels, "empty"));
			for (int i = 0; i < page; ++i)
			{
				const int index = listScroll_ + i;
				if (index < 0 || index >= count) break;
				const sf::FloatRect row{ { panel.position.x + resources_.padding, body + i * (resources_.rowHeight + resources_.rowGap) }, { width, resources_.rowHeight } };
				if (index == listIndex_) drawPanel(target, resources_, "selected", row);
				const auto* item = gear[static_cast<std::size_t>(index)];
				const auto equipped = item->equipped ? labelOf(resources_.inventory.labels, "equipped") : std::string{};
				drawListLabel(target, resources_, row, localizedText(item->name), index == listIndex_ ? onSelect : ink, equipped, gold, item->icon);
			}
			if (listIndex_ >= 0 && listIndex_ < count)
			{
				const auto* item = gear[static_cast<std::size_t>(listIndex_)];
				const sf::FloatRect action{ { panel.position.x + panel.size.x - resources_.padding - 220.f, panel.position.y + panel.size.y - resources_.padding - resources_.buttonHeight }, { 220.f, resources_.buttonHeight } };
				drawPanel(target, resources_, "button", action);
				wash("action", action);
				const auto actionLabel = item->equipped ? labelOf(labels, "unequip") : (item->useLabel.empty() ? labelOf(labels, "equip") : item->useLabel);
				drawCenteredText(target, resources_.font(), actionLabel, static_cast<unsigned>(resources_.fontSmall), action, ink);
			}
		}
		else if (screen_ == UiScreen::Journal)
		{
			const auto& labels = resources_.journal.labels;
			const int count = static_cast<int>(live.records.size());
			if (!count) drawEmptyPage(target, resources_, screen_, panel, body, labelOf(labels, "empty"));
			if (listIndex_ >= 0 && listIndex_ < count)
			{
				const auto& record = live.records[static_cast<std::size_t>(listIndex_)];
				const float textX = panel.position.x + resources_.padding;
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
				paragraph(record.id == "objective" ? place : localizedText(record.title), gold);
				lineY += resources_.iconGap;
				paragraph(localizedText(record.body), ink);
				const bool held = !record.itemId.empty() && std::any_of(live.items.begin(), live.items.end(), [&](const UiItem& item) { return item.id == record.itemId && item.count > 0; });
				if (held)
				{
					std::string heldName = record.itemId;
					for (const auto& item : live.items)
						if (item.id == record.itemId) heldName = localizedText(item.name);
					paragraph(tokenFill(labelOf(labels, "item"), { { "name", heldName } }), gold);
				}
				if (count > 1)
				{
					for (bool next : {false, true})
					{
						const auto box = journalButton(next);
						const bool enabled = next ? listIndex_+1 < count : listIndex_ > 0;
						const auto id = next ? "journalNext" : "journalPrev";
						drawPanel(target, resources_, enabled ? "button" : "inset", box);
						if (enabled) wash(id, box);
						drawCenteredText(target, resources_.font(), next ? ">" : "<", resources_.fontSmall, box, enabled ? gold : muted);
					}
					const auto pages = tokenFill(labelOf(labels, "page"),
						{{"current",std::to_string(listIndex_+1)},{"total",std::to_string(count)}});
					const auto left = journalButton(false), right = journalButton(true);
					const float x = left.position.x + left.size.x;
					drawCenteredText(target, resources_.font(), pages, resources_.fontSmall,
						{{x,left.position.y},{right.position.x-x,left.size.y}}, muted);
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

namespace
{
// Fade the ends of the ribbon into the battlefield without dimming the map as a whole.
void battleRibbon(sf::RenderTarget& out, sf::FloatRect rect, sf::Color top, sf::Color bottom)
{
	const auto p = snap(rect.position), s = snap(rect.size);
	const float fade = std::min(s.x * .22f, s.y * 1.6f);
	const sf::Vertex strip[] = {
		{ p, sf::Color::Transparent }, { p + sf::Vector2f{0.f, s.y}, sf::Color::Transparent },
		{ p + sf::Vector2f{fade, 0.f}, top }, { p + sf::Vector2f{fade, s.y}, bottom },
		{ p + sf::Vector2f{s.x - fade, 0.f}, top }, { p + sf::Vector2f{s.x - fade, s.y}, bottom },
		{ p + sf::Vector2f{s.x, 0.f}, sf::Color::Transparent }, { p + s, sf::Color::Transparent }
	};
	out.draw(strip, 8, sf::PrimitiveType::TriangleStrip);
}

void battlePortrait(sf::RenderTarget& out, BattleCharacterAssets& assets, const UiResources& ui, const BattleUnit& unit,
	sf::FloatRect box, bool rightSide, sf::Color edge, bool inactive)
{
	const auto& style = ui.battleHud.style;
	const auto& portrait = style.actor;
	const auto& art = ui.fieldStyle.dialogue.portraits;
	const auto found = art.find("character." + unit.actorDefinitionId + ".name");
	const sf::Texture* texture;
	sf::IntRect crop;
	bool mirror = false;
	const auto* outfit = assets.characters().equippedPortraits(unit.actorDefinitionId);
	const auto* bust = outfit && outfit->dialogue.getSize().x ? &outfit->dialogue : nullptr;
	if (portrait.useDialoguePortraits && (bust || found != art.end()))
	{
		texture = bust ? bust : &found->second;
		const auto size = sf::Vector2f(texture->getSize());
		const auto& region = portrait.dialogueCrop;
		const auto center = region.getCenter().componentWiseMul(size);
		const int side = std::max(1, static_cast<int>(std::min(size.x * region.size.x, size.y * region.size.y)));
		crop = { sf::Vector2i(center - sf::Vector2f{side * .5f, side * .5f}), { side, side } };
	}
	else
	{
		const auto& body = assets.character(unit.actorDefinitionId);
		auto pose = assets.resolveAnimation(unit.actorDefinitionId, "battle_idle", portrait.direction);
		if (const auto* animation = body.findAnimation(portrait.animation, pose.facingKey))
			pose.animation = animation;
		else if (const auto* directional = body.findAnimation(portrait.animation, portrait.direction))
		{
			pose.animation = directional;
			pose.mirrored = false;
		}
		const auto& sprites = assets.spriteSheet(*pose.animation);
		texture = &sprites.texture;
		const CharacterFrame frame(assets.sheet(), *pose.animation, texture->getSize());
		const int index = std::clamp(portrait.frameIndex, 0, pose.animation->frames - 1);
		crop = frame.rect(index);
		// Enemy bodies vary in height. Preserve the full width and remove only blank space above them.
		if (unit.team == Team::Enemy)
		{
			const int blank = std::clamp(static_cast<int>(sprites.topInsets.at(index) * frame.scaleFactor), 0, crop.size.y - 1);
			crop.position.y += blank;
			crop.size.y -= blank;
		}
		else
		{
			const auto& region = portrait.crop;
			const auto size = sf::Vector2f(frame.size);
			crop.position += sf::Vector2i(region.position.componentWiseMul(size));
			crop.size = sf::Vector2i(region.size.componentWiseMul(size));
			crop.size.x = std::max(1, crop.size.x);
			crop.size.y = std::max(1, crop.size.y);
		}
		mirror = pose.mirrored != rightSide;
	}
	box.position = snap(box.position);
	box.size = snap(box.size);
	drawGradient(out, box, style.frame.bottom, edge * style.gauge.bottomTint);
	sf::Sprite face(*texture, crop);
	const float scale = std::min(box.size.x / crop.size.x, box.size.y / crop.size.y);
	face.setOrigin(sf::Vector2f(crop.size) * .5f);
	face.setScale({ mirror ? -scale : scale, scale });
	face.setPosition(box.getCenter());
	if (inactive) face.setColor(style.roster.inactive);
	out.draw(face);
	sf::RectangleShape rim(box.size);
	rim.setPosition(box.position);
	rim.setFillColor(sf::Color::Transparent);
	rim.setOutlineColor(edge);
	rim.setOutlineThickness(-style.frame.stroke);
	out.draw(rim);
}
}

void BattleRenderer::drawHud(sf::RenderTarget& out, const BattleController& battle, const UiResources& ui,
	const sf::Font& fallback, const std::string& selectKey, const std::string& cancelKey,
	const std::string& commandKey, std::optional<sf::Vector2f> pointer)
{
	const auto layout = hudLayout(battle, ui);
	const auto state = battle.inputState();
	const auto hover = pointer ? layout.hit(*pointer, state) : std::nullopt;
	const auto& theme = ui.battleHud.style;
	const auto& frameStyle = theme.frame;
	const auto& gem = theme.gem;
	const auto& phaseStyle = theme.phase;
	const auto& panelStyle = theme.unitPanel;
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
	const auto buffInk = color("battleBuff", gaugeStyle.allyHp);
	const auto debuffInk = color("battleDebuff", gaugeStyle.enemyHp);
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
	const auto& roster = theme.roster;
	const auto& session = battle.session();
	const auto teamColor = [&](Team side) { return side == Team::Player ? roster.ally : roster.enemy; };
	const auto hpColor = [&](Team side) { return side == Team::Player ? gaugeStyle.allyHp : gaugeStyle.enemyHp; };
	const auto shownHp = [&](const BattleUnit& unit) {
		const auto* visual = battle.presentation().visual(unit.id);
		return visual ? visual->hp : unit.hp;
	};
	const auto portraitHot = [&](const BattleUnit& unit) {
		return hover && hover->control == BattleHudControl::Portrait && hover->unitId == unit.id;
	};
	const auto outline = [&](sf::FloatRect rect, float cut, sf::Color edge, float width) {
		auto line = frameStyle;
		line.top = line.bottom = line.shadow = line.shadowOutline = sf::Color::Transparent;
		drawUiFrame(out, line, rect, cut, edge, width);
	};
	const auto framed = [&](sf::FloatRect rect, float cut, sf::Color edge, float stroke) {
		drawUiFrame(out, frameStyle, rect, cut, edge, stroke);
		const sf::Vector2f inset{ 5.f, 5.f };
		edge.a = 95;
		outline({rect.position + inset, rect.size - inset * 2.f}, std::max(1.f,cut - 3.f), edge, 1.f);
	};

	if (layout.result.size.x>0.f)
	{
		const auto& box = layout.result;
		const auto& rewards = battle.rewards();
		const auto expInk = color("battleMp",gaugeStyle.mp);
		const auto caption = [](const std::string& id) { return localizedText("battle.result."+id); };
		const float cx = box.getCenter().x, top = box.position.y, width = box.size.x;
		const float clock = battle.rewardTime();
		const float shine = std::clamp(clock/.45f,0.f,1.f);
		drawGradient(out,{{0,0},ui.canvas},{5,9,22,125},{6,9,22,174});
		framed(box,26.f,trim,2.f);
		const auto heading = localizedText("battle.victory");
		const float gap = textWidth(font,heading,54u)*.5f+38.f;
		for (float sign : {-1.f,1.f})
		{
			const float cy = top+58.f;
			const float end = cx+sign*(width*.5f-55.f);
			const float start = cx+sign*(gap+18.f);
			drawRule(out,ui,std::min(start,end),std::max(start,end),cy);
			drawUiGem(out,gem,{cx+sign*gap,cy},16.f,gem.accent);
			drawUiStar(out,{cx+sign*gap,cy},12.f,gold);
			drawUiStar(out,{end,cy},6.f,gold);
			const float twinkle = 8.f*std::sin(shine*3.14159f);
			if (twinkle>.1f) drawUiStar(out,{start+(end-start)*shine,cy},twinkle,ink);
		}
		drawCenteredText(out,font,heading,54u,{{box.position.x,top+13.f},{width,85.f}},gold);
		drawCenteredText(out,font,caption("experience"),smallSize,{{box.position.x,top+90.f},{width,35.f}},muted);
		const float row = layout.rewardRowHeight;
		const float scale = std::min({1.f,row/156.f,width/904.f});
		for (std::size_t i=0;i<rewards.size();++i)
		{
			const auto& reward = rewards[i];
			const auto& unit = *session.unit(reward.unit);
			const auto view = reward.at(clock);
			const int firstLevel = reward.bars.front().level;
			const int levels = view.level-firstLevel;
			const auto& rules = growthRules();
			const sf::FloatRect area{{box.position.x+32.f,top+139.f+i*row},{width-64.f,row-12.f*scale}};
			auto style = frameStyle;
			style.top = levels ? sf::Color{61,52,47} : sf::Color{35,44,67};
			style.bottom = sf::Color{18,22,38};
			drawUiFrame(out,style,area,12.f*scale,levels ? trim : command.disabledEdge,scale);
			const float y = area.position.y;
			const auto rect = [&](float x,float dy,float w,float h) {
				return sf::FloatRect{{area.position.x+x*scale,y+dy*scale},{w*scale,h*scale}};
			};
			const float span = area.size.x/scale;
			const float barWidth = span-166.f;
			const auto small = static_cast<unsigned>(22*scale);
			battlePortrait(out,assets_,ui,unit,rect(16,16,112,112),false,levels ? gold : trim,false);
			const auto name = localizedText("character."+unit.actorDefinitionId+".name",unit.actorDefinitionId);
			alignedText(rect(146,11,166,42),name,static_cast<unsigned>(31*scale),ink);
			const auto level = "Lv. "+std::to_string(firstLevel)+(levels ? " → "+std::to_string(view.level) : "");
			alignedText(rect(314,11,146,42),level,static_cast<unsigned>(25*scale),gold);
			if (levels)
			{
				const auto levelBox = rect(470,14,126,37);
				drawUiFrame(out,style,levelBox,8.f,gold,1.f);
				const auto up = caption("levelUp");
				drawCenteredText(out,font,up,fitSize(up,static_cast<unsigned>((23+view.flash*4)*scale),levelBox.size.x-8.f),
					levelBox,view.flash>.36f ? ink : gold);
				drawUiStar(out,levelBox.position+sf::Vector2f{0,levelBox.size.y*.5f},(5.f+8.f*view.flash)*scale,gold);
			}
			alignedText(rect(604,10,span-624,44),"+"+std::to_string(view.earned)+" EXP",static_cast<unsigned>(29*scale),expInk,true);
			const auto track = rect(146,66,barWidth,18);
			const float fraction = view.threshold ? std::clamp(float(view.exp)/view.threshold,0.f,1.f) : 1.f;
			const float fill = track.size.x*fraction;
			drawGradient(out,track,gaugeStyle.track,gaugeStyle.track);
			outline(track,1.f,command.disabledEdge,1.f);
			if (fill>=1.f)
			{
				drawGradient(out,{track.position,{fill,track.size.y}},expInk,expInk*gaugeStyle.bottomTint);
				drawGradient(out,{track.position,{fill,4.f*scale}},gaugeStyle.highlight,sf::Color::Transparent);
				if (battle.countingRewards()) drawUiStar(out,track.position+sf::Vector2f{fill,track.size.y*.5f},10.f*scale,ink);
			}
			if (view.flash>0.f)
				drawGradient(out,track,{expInk.r,expInk.g,expInk.b,static_cast<std::uint8_t>(view.flash*205)},sf::Color::Transparent);
			const auto line = view.threshold ? std::to_string(view.exp)+" / "+std::to_string(view.threshold)+" EXP" : caption("max");
			alignedText(rect(146,93,294,38),line,small,muted);
			if (levels)
			{
				const auto bonus = tokenFill(caption("bonus"),{{"stats",std::to_string(levels*rules.statPointsPerLevel)},
					{"points",std::to_string(levels*rules.pointsPerLevel)}});
				alignedText(rect(448,93,span-468,38),bonus,small,gold,true);
			}
		}
		if (!layout.rewardCells.empty())
		{
			const auto& loot = battle.victoryLoot();
			const auto& label = layout.rewardHeading;
			const auto title = caption(loot.gold > 0 ? "loot" : "items");
			const unsigned size = static_cast<unsigned>(smallSize*scale);
			const float half = textWidth(font,title,size)*.5f+18.f*scale;
			drawRule(out,ui,label.position.x,cx-half,label.getCenter().y);
			drawRule(out,ui,cx+half,label.position.x+label.size.x,label.getCenter().y);
			drawCenteredText(out,font,title,size,label,muted);
			std::size_t index = 0;
			const auto drawLoot = [&](const std::string& icon, const std::string& name,
				const std::string& amount, bool key, bool money) {
				const auto& cell = layout.rewardCells[index++];
				auto style = frameStyle;
				style.top = key ? sf::Color{61,52,47} : sf::Color{35,44,67};
				style.bottom = sf::Color{18,22,38};
				drawUiFrame(out,style,cell,10.f*scale,key ? trim : command.disabledEdge,scale);
				const float side = (money ? 38.f : 48.f)*scale;
				drawIcon(out,ui,icon,{{cell.position.x+40.f*scale-side*.5f,cell.getCenter().y-side*.5f},{side,side}},money ? gold : ink);
				const auto fontSize = static_cast<unsigned>(26*scale);
				const float right = cell.position.x+cell.size.x-18.f*scale;
				const float start = cell.position.x+72.f*scale;
				const float amountWidth = std::min(textWidth(font,amount,fontSize)+2.f,(right-start)*.65f);
				alignedText({{start,cell.position.y},{right-amountWidth-12.f*scale-start,cell.size.y}},name,fontSize,ink);
				alignedText({{right-amountWidth,cell.position.y},{amountWidth,cell.size.y}},amount,fontSize,gold,true);
			};
			if (loot.gold > 0)
				drawLoot("coins",localizedText("ui.inventory.labels.gold"),"+"+goldAmount(loot.gold),false,true);
			for (const auto& item : loot.items)
			{
				const auto icon = item.key && !ui.itemIcons.contains(item.icon) && !ui.icons.contains(item.icon)
					? "letter" : item.icon;
				drawLoot(icon,localizedText("item."+item.id+".name",item.id),"× "+std::to_string(item.count),item.key,false);
			}
		}
		const auto& button = layout.returnButton;
		const bool hot = hover && hover->control==BattleHudControl::Return;
		framed(button,command.cut,hot ? command.hoverEdge : gold,command.selectedStroke);
		const auto action = caption(battle.countingRewards() ? "skip" : "confirm");
		const auto text = selectKey+"     "+action;
		drawCenteredText(out,font,text,fitSize(text,smallSize,button.size.x-24.f),button,hot ? ink : gold);
		return;
	}

	const bool ended = state == BattleInputState::BattleEnded;
	const bool player = session.phase() == BattlePhase::PlayerPhase;
	const auto side = player ? Team::Player : Team::Enemy;
	const auto phaseInk = ended ? gold : teamColor(side);
	if (layout.phaseDetail.size.x > 0.f)
	{
		const auto remaining = std::count_if(session.units().begin(), session.units().end(), [&](const BattleUnit& unit) {
			return unit.team == side && (unit.turnState == UnitTurnState::Ready || unit.turnState == UnitTurnState::Moved);
		});
		const auto line = localizedText(player ? "battle.playerPhase" : "battle.enemyPhase") + "   ·   "
			+ localizedText("battle.hud.remaining") + " " + std::to_string(remaining);
		battleRibbon(out, layout.phaseDetail, frameStyle.bottom, hint.bottom);
		drawCenteredText(out, font, line, fitSize(line, hintSize, layout.phaseDetail.size.x - phaseStyle.padding),
			layout.phaseDetail, phaseInk);
	}
	const auto& phase = layout.phase;
	const auto title = ended ? localizedText(battle.outcome() == BattleController::Outcome::Victory ? "battle.victory" : "battle.defeat")
		: tokenFill(localizedText("battle.hud.round"), { { "number", std::to_string(session.round()) } });
	framed(phase, phase.size.y * frameStyle.phaseCutRatio, trim, frameStyle.stroke);
	for (float sign : { -1.f, 1.f })
	{
		const auto point = phase.getCenter() + sf::Vector2f{ sign * (phase.size.x * .5f - phaseStyle.endInset), 0.f };
		drawUiGem(out, gem, point, phaseStyle.endRadius, frameStyle.bottom);
		drawUiStar(out, point, phaseStyle.centerRadius, phaseInk);
		drawUiStar(out, point - sf::Vector2f{sign * phaseStyle.textGap, 0.f}, phaseStyle.centerRadius * .48f, gold);
	}
	drawCenteredText(out, font, title, fitSize(title, headingSize, phase.size.x - 2.f * phaseStyle.padding), phase, ink);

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
		sf::FloatRect panel;
		sf::FloatRect icon;
		sf::Color tint;
	};
	std::optional<StatusTooltip> statusTooltip;
	const auto activeTraits = panelStyle.showTraits ? std::optional{battle.previewTraits()} : std::nullopt;
	struct TraitTooltip { sf::FloatRect row; std::string description; };
	std::optional<TraitTooltip> traitTip;
	const auto unitPanel = [&](const HudUnit& entry, bool rightSide) {
		if (!entry.unit) return;
		const auto& unit = *entry.unit;
		const auto& rect = entry.panel;
		const auto& portrait = theme.actor;
		if (entry.detailCount)
		{
			const float step = entry.details.size.y / entry.detailCount;
			sf::FloatRect badge{entry.details.position, {entry.details.size.x, std::max(1.f, step - 4.f)}};
			float y = entry.details.position.y;
			const auto nextRow = [&] {
				badge.position.y = y;
				y += step;
			};
			if (panelStyle.showStats)
			{
				const auto stat = [](const char* key, int amount) {
					return localizedText(std::string("battle.roll.") + key) + " " + std::to_string(amount);
				};
				const auto line = stat("attack", unit.stat(BattleStat::Attack)) + "   " + stat("defense", unit.stat(BattleStat::Defense))
					+ "   " + stat("magic", unit.stat(BattleStat::Magic)) + "   " + stat("resistance", unit.stat(BattleStat::Resistance))
					+ "   " + stat("agi", unit.stat(BattleStat::Agility));
				nextRow();
				drawUiFrame(out, frameStyle, badge, command.cut, command.edge, command.stroke);
				drawCenteredText(out, font, line, fitSize(line, hintSize, badge.size.x - 20.f), badge, ink);
			}
			const auto show = [&](const std::string& text, bool active, bool spent, std::optional<sf::Color> tint = {}) {
				nextRow();
				const bool over = pointer && badge.contains(*pointer);
				const auto edge = over ? command.selected : tint.value_or(active ? command.selected : command.edge);
				drawUiFrame(out, frameStyle, badge, command.cut, edge, active ? command.selectedStroke : command.stroke);
				drawCenteredText(out, font, text, fitSize(text, hintSize, badge.size.x - 24.f), badge,
					spent ? muted : over ? gold : tint.value_or(active ? gold : ink));
				return over;
			};
			for (const auto& [tag, effect] : unit.statuses)
			{
				auto caption = statusSummary(tag,effect);
				std::optional<sf::Color> tint;
				if (!effect.modifiers.empty())
				{
					caption += "   " + modifierText(effect);
					tint = effect.beneficial ? buffInk : debuffInk;
				}
				if (show(caption, true, false, tint))
					traitTip = TraitTooltip{badge, statusDetail(tag,effect)};
			}
			if (activeTraits) for (const auto& slot : unit.traits)
			{
				const auto& def = battle.session().tactics().rules->traits.definitionFor(slot);
				if (def.hidden) continue;
				const bool active = activeTraits->contains({unit.id,slot.id});
				const auto key = "trait." + slot.id;
				const bool spent = def.uses && slot.used >= def.uses;
				std::string title = localizedText("battle.trait." + slot.source) + "  ·  " + localizedText(key + ".name",slot.id);
				if (def.uses) title += "   " + std::to_string(def.uses - slot.used) + "/" + std::to_string(def.uses);
				if (active) title += "   " + localizedText("battle.trait.active");
				if (show(title, active, spent))
					traitTip = TraitTooltip{badge, traitText(slot.id,def)};
			}
		}
		const bool active = !rightSide && battle.selectedUnit() == &unit && unit.turnState != UnitTurnState::Defeated;
		const bool inactive = unit.turnState == UnitTurnState::Defeated || unit.turnState == UnitTurnState::Sleeping
			|| unit.turnState == UnitTurnState::Acted;
		const bool recipient = state == BattleInputState::ChoosingTarget && battle.targetUnit() == &unit;
		const auto edge = recipient && entry.itemTarget ? buffInk : active ? gold :
			entry.itemTarget ? roster.ally : inactive ? roster.inactive : portraitHot(unit) ? command.hoverEdge :
			recipient ? teamColor(unit.team) : rightSide ? roster.enemy : command.disabledEdge;
		if (active || recipient) framed(rect, frameStyle.panelCut, edge, command.selectedStroke);
		else drawUiFrame(out, frameStyle, rect, frameStyle.panelCut, edge, frameStyle.stroke);
		const float inset = std::min(panelStyle.padding, rect.size.x * panelStyle.maxPaddingRatio);
		const auto& portraitRect = entry.portrait;
		battlePortrait(out, assets_, ui, unit, portraitRect, rightSide, active ? gold : edge, inactive);
		if (active)
		{
			const auto marker = sf::Vector2f{rect.position.x,rect.getCenter().y};
			drawUiGem(out, gem, marker, panelStyle.cornerRadius * 1.7f, frameStyle.bottom);
			drawUiStar(out, marker, panelStyle.cornerRadius * 1.3f, gold);
		}
		if (gem.showCorners)
		{
			for (float cornerX : { panelStyle.cornerInset, rect.size.x - panelStyle.cornerInset })
				for (float cornerY : { panelStyle.cornerInset, rect.size.y - panelStyle.cornerInset })
					drawUiGem(out, gem, rect.position + sf::Vector2f{ cornerX, cornerY }, panelStyle.cornerRadius, gem.accent);
		}

		const float left = snap(portraitRect.position.x + portraitRect.size.x + inset);
		const float right = snap(rect.position.x + rect.size.x - inset);
		const float barWidth = std::max(0.f, right - left);
		const float titleLeft = (portrait.titleAbovePortrait ? snap(rect.position.x + inset) : left) + portrait.titleOffset.x;
		const float headerHeight = std::min(ui.fontSmall + portrait.headerPadding, rect.size.y * (rightSide ? .49f : .35f));
		const float titleY = rect.position.y + headerHeight * panelStyle.titleHeightRatio + portrait.titleOffset.y;
		const float ruleY = rect.position.y + headerHeight;
		drawGradient(out, { { left, ruleY }, { barWidth, panelStyle.ruleHeight } }, trim, panelStyle.ruleEnd);
		drawUiGem(out, gem, { titleLeft + panelStyle.titleGemOffset, titleY }, panelStyle.titleGemRadius, gem.inner);
		const auto* guardedAlly = unit.coverAlly ? session.unit(*unit.coverAlly) : nullptr;
		const bool covered = (guardedAlly && coversAlly(unit, *guardedAlly))
			|| std::any_of(session.units().begin(), session.units().end(), [&](const BattleUnit& guard) {
				return coversAlly(guard, unit);
			});
		const float statusSize = std::min(theme.status.size,headerHeight * .7f);
		const float statusGap = theme.status.gap;
		const int statusCount = static_cast<int>(unit.defending) + static_cast<int>(covered);
		const float statusWidth = statusCount * (statusSize + statusGap);
		const float nameLeft = titleLeft + panelStyle.nameInset;
		const unsigned nameSize = static_cast<unsigned>(panelStyle.nameFontSize);
		float elementWidth = 0.f;
		if (!unit.element.empty())
		{
			const auto text = elementName(unit.element);
			const auto symbol = ui.status.symbols.find(unit.element);
			const auto tint = symbol == ui.status.symbols.end() ? gold : symbol->second.tint;
			elementWidth = std::min((right-nameLeft)*.48f, textWidth(font,text,hintSize) + 44.f);
			statusSymbol(out, ui, unit.element, {right-elementWidth+18.f, titleY}, 26.f);
			alignedText({{right-elementWidth+36.f,titleY-headerHeight*.5f},{elementWidth-36.f, headerHeight}},text,hintSize,tint,true);
		}
		const auto fullName = localizedText("character." + unit.actorDefinitionId + ".name");
		const float nameRoom = right - nameLeft - statusWidth - elementWidth;
		const auto name = ellipsis(font, fullName, std::min(nameSize, hintSize), nameRoom);
		const auto titleSize = fitSize(name, nameSize, nameRoom);
		const float nameWidth = textWidth(font, name, titleSize);
		drawCenteredText(out, font, name, titleSize, { { nameLeft, titleY - headerHeight * 0.5f }, { nameWidth, headerHeight } }, active ? gold : inactive ? muted : ink);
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

		const float rowHeight = (rect.size.y - headerHeight - gaugeStyle.bottomPadding) / (unit.team == Team::Player ? 2.f : 1.f);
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
			const float textHeight = std::max(1.f, rowHeight - barHeight - portrait.barBottomGap);
			const unsigned amountSize = std::min(hintSize, static_cast<unsigned>(textHeight));
			alignedText({ { left, y }, { labelWidth, textHeight } }, id, amountSize, fill);
			const std::string numbers = formatAmount(value) + gaugeStyle.valueSeparator + formatAmount(maximum);
			float valueLeft = numberLeft;
			if (const auto changeBy = row == 0 ? entry.hpChange : entry.mpChange)
			{
				const auto delta = *changeBy;
				const auto change = (delta > 0 ? "+" : "") + std::to_string(delta);
				const float width = std::min((right - numberLeft) * .37f, textWidth(font, change, amountSize));
				alignedText({{numberLeft,y},{width,textHeight}},change,amountSize,delta > 0 ? buffInk : gold);
				valueLeft += width + gaugeStyle.numberGap * .5f;
			}
			alignedText({{valueLeft, y}, {right - valueLeft, textHeight}},numbers,amountSize,inactive ? muted : ink,true);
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
		gauge(hp, shownHp(unit), unit.base.maxHp, 0, hpColor(unit.team));
		if (unit.team == Team::Player)
		{
			const auto* visual = battle.presentation().visual(unit.id);
			gauge(mp,visual && visual->hitLabel == HitLabel::ItemMp ? visual->mp : unit.mp,unit.base.maxMp,1,gaugeStyle.mp);
		}
	};
	for (const auto& ally : layout.allies) unitPanel(ally, false);
	unitPanel(layout.target, true);

	if (ended)
	{
		const auto text = battle.contextText();
		const bool hot = hover && hover->control == BattleHudControl::Return;
		framed(layout.returnButton, command.cut, hot ? command.hoverEdge : gold, command.selectedStroke);
		drawCenteredText(out, font, text, fitSize(text, smallSize, layout.returnButton.size.x - 2.f * command.padding),
			layout.returnButton, hot ? ink : gold);
	}
	if (const auto* row = battle.targetingItem(); row && battle.targetUnit() && battle.selectedUnit())
	{
		const auto& target = *battle.targetUnit();
		const auto& item = row->item;
		const auto gain = row->recovery(*battle.selectedUnit(),target);
		const auto from = item.stat=="hp" ? target.hp : target.mp;
		const auto caption = localizedText("item."+item.id+".name") + "   ·   " +
			localizedText("character."+target.actorDefinitionId+".name") + "     " + localizedText("ui.status.gauges."+item.stat)
			+ "   " + std::to_string(from) + " → " + std::to_string(from+gain);
		const float width = std::min(ui.canvas.x-32.f,std::max(460.f,textWidth(font,caption,smallSize)+110.f));
		const sf::FloatRect box{{(ui.canvas.x-width)*.5f,ui.canvas.y-101.f},{width,81.f}};
		framed(box,frameStyle.panelCut,trim,frameStyle.stroke);
		drawIcon(out,ui,item.icon,{box.position+sf::Vector2f{21.f,17.f},{46.f,46.f}},ink);
		const auto start = box.position+sf::Vector2f{80.f,5.f};
		alignedText({start,{width-96.f,38.f}},caption,smallSize,ink);
		const auto hintText = tokenFill(localizedText("battle.hud.itemTarget"),{{"range",std::to_string(row->range)}});
		alignedText({start+sf::Vector2f{0,36.f},{width-96.f,32.f}},hintText,hintSize,gold);
	}
	if (state == BattleInputState::UnitCommand)
	{
		const std::array symbols{ &theme.icons.move, &theme.icons.attack, &theme.icons.skill, &theme.icons.item, &theme.icons.defend };
		const std::array names{ localizedText("ui.status.aliases.move"), localizedText("battle.attack"),
			localizedText("battle.hud.skills"), localizedText("battle.hud.items"), localizedText("battle.wait") };
		const std::array accents{ roster.ally, roster.enemy, gold, gaugeStyle.mp, gaugeStyle.allyHp };
		for (std::size_t i = 0; i < layout.commands.size(); ++i)
		{
			const auto& rect = layout.commands[i];
			if (rect.size.x <= 0.f) continue;
			const auto action = static_cast<BattleMenuAction>(i);
			const bool enabled = battle.actionAvailable(action);
			const bool selected = enabled && battle.menuAction() == action;
			const bool hot = selected && hover && hover->commandFocus == action;
			const auto tint = !enabled ? roster.inactive : selected ? dark : accents[i];
			const auto edge = hot ? command.hoverEdge : selected ? gold : enabled ? command.edge : command.disabledEdge;
			const auto stroke = selected ? command.selectedStroke : command.stroke;
			auto surface = frameStyle;
			if (selected) { surface.top = command.selected; surface.bottom = trim; }
			drawUiFrame(out, surface, rect, command.cut, edge, stroke);
			if (hot)
			{
				const sf::Vector2f inner{command.hoverInset, command.hoverInset};
				outline({rect.position + inner, rect.size - inner * 2.f}, std::max(0.f, command.cut - command.hoverInset), trim, 1.f);
			}
			const float icon = std::min({command.iconSize, rect.size.y * command.iconHeightRatio,
				rect.size.x * command.iconWidthRatio});
			const float inset = std::max(command.padding, (rect.size.y - icon) * .5f);
			const sf::Vector2f iconPos{rect.position.x + inset, rect.getCenter().y - icon * .5f};
			if (symbols[i]->empty()) drawUiStar(out, iconPos + sf::Vector2f{icon, icon} * .5f, icon * .45f, tint);
			else drawStyledIcon(out, ui, *symbols[i], iconPos, icon, tint);
			if (selected) drawUiStar(out, {rect.position.x, rect.getCenter().y}, panelStyle.cornerRadius, edge);
			const float start = inset + icon;
			const sf::FloatRect label{rect.position + sf::Vector2f{start, 0.f}, {rect.size.x - start - inset, rect.size.y}};
			const auto textSize = fitSize(names[i], static_cast<unsigned>(command.fontSize), label.size.x - command.padding);
			drawCenteredText(out, font, names[i], textSize, label, !enabled ? roster.inactive : selected ? dark : ink);
		}
	}
	if (!layout.skillRows.empty())
	{
		const auto& list = theme.skills;
		const auto& actor = *battle.selectedUnit();
		const auto* rules = session.tactics().rules.get();
		const auto focused = battle.choiceIndex();
		const bool items = state == BattleInputState::ChoosingItem;
		const auto disabled = color("disabled", { 163, 157, 145 });
		framed(layout.skills, frameStyle.panelCut, trim, frameStyle.stroke);
		if (items)
		{
			const auto caption = battle.contextText();
			const auto& heading = layout.itemHeading;
			drawCenteredText(out,font,caption,fitSize(caption,hintSize,heading.size.x-2.f*list.labelPadding),heading,gold);
			drawRule(out,ui,heading.position.x,heading.position.x+heading.size.x,heading.position.y+heading.size.y);
		}
		for (std::size_t i = 0; i < layout.skillRows.size(); ++i)
		{
			const auto index = layout.firstSkill + i;
			const auto& row = layout.skillRows[i];
			const auto* supply = items ? &session.supplies()[index] : nullptr;
			const bool enabled = supply ? !session.itemTargets(actor,*supply).empty() : battle.skillAvailable(actor.skills[index]);
			const bool active = index == focused;
			if (active)
			{
				const sf::Vector2f inset{list.focusInset, list.focusInset * .5f};
				const sf::FloatRect focus{row.position + inset, row.size - inset * 2.f};
				drawGradient(out, focus, command.hover, sf::Color::Transparent);
				outline(focus, command.cut, enabled ? gold : disabled, list.focusStroke);
			}
			const float pad = list.labelPadding + list.focusInset;
			const float icon = std::min({ command.iconSize, row.size.y * .6f, row.size.x * .10f });
			const auto origin = row.position + sf::Vector2f{pad, 0.f};
			const auto tint = !enabled ? disabled : active ? gold : ink;
			if (supply)
			{
				const auto& item = supply->item;
				const bool hpItem = item.stat == "hp";
				const auto title = localizedText("item."+item.id+".name");
				const auto qty = tokenFill(localizedText("ui.inventory.labels.quantity"),{{"count",std::to_string(supply->count)}});
				const auto pool = localizedText("ui.status.gauges."+item.stat);
				const auto preview = supply->count==0 ? localizedText("battle.hud.depleted")
					: enabled ? pool+"  +"+std::to_string(item.amount) : localizedText("battle.hud.noRecipient");
				drawIcon(out,ui,item.icon,{{origin.x,row.getCenter().y-icon*.5f},{icon,icon}},tint);
				const float x = origin.x+icon+list.labelPadding, width = row.size.x-2.f*pad-icon-list.labelPadding;
				alignedText({{x,origin.y},{width*.44f,row.size.y}},title,smallSize,tint);
				alignedText({{x+width*.46f,origin.y},{width*.14f,row.size.y}},qty,hintSize,tint);
				alignedText({{x+width*.60f,origin.y},{width*.40f,row.size.y}},preview,hintSize,
					!enabled ? disabled : hpItem ? gaugeStyle.allyHp : gaugeStyle.mp,true);
				continue;
			}
			const auto& id = actor.skills[index];
			const auto* skill = actorSkill(actor.actorDefinitionId, id, actor.growth);
			const auto element = rules ? rules->elements.skillElement(id) : "";
			const auto name = skillDisplayName(id);
			const auto level = skillLevelText(actor.actorDefinitionId, id, actor.growth);
			const auto cost = skill ? tokenFill(localizedText("ui.status.labels.skillCost"),
				{ { "resource", localizedText("ui.status.gauges.mp") }, { "cost", std::to_string(skill->cost) } }) : std::string{};
			if (!element.empty()) statusSymbol(out, ui, element, {origin.x + icon * .5f, row.getCenter().y}, icon);
			else drawStyledIcon(out, ui, theme.icons.skill, {origin.x, row.getCenter().y - icon * .5f}, icon, tint);
			const float x = origin.x + icon + list.labelPadding;
			const float end = row.position.x + row.size.x - pad;
			const float col = std::max(1.f, (end - x) * .23f);
			alignedText({{x, origin.y}, {end - x - 2.f * col - list.labelPadding, row.size.y}}, name, smallSize, tint);
			alignedText({{end - 2.f * col, origin.y}, {col, row.size.y}}, level, hintSize, enabled ? muted : disabled);
			alignedText({{end - col, origin.y}, {col, row.size.y}}, cost, hintSize, enabled ? roster.ally : disabled, true);
		}
	}
	const auto shortcut = [&](const sf::FloatRect& rect, const std::string& key, const std::string& text, bool rollback = false) {
		if (rect.size.x <= 0.f) return;
		const bool hot = rollback && hover && hover->control == BattleHudControl::Rollback;
		if (rollback)
		{
			drawUiFrame(out, frameStyle, rect, command.cut, hot ? command.hoverEdge : gold, command.selectedStroke);
			if (hot) drawGradient(out, rect, command.hover, sf::Color::Transparent);
		}
		else drawGradient(out, rect, hint.top, hint.bottom);
		const float pad = std::min({ hint.inset, rect.size.x * 0.45f, rect.size.y * 0.45f });
		const sf::FloatRect cap{ rect.position + sf::Vector2f{ pad, pad },
			{ std::min(hint.capWidth, rect.size.x - 2.f * pad), rect.size.y - 2.f * pad } };
		drawGradient(out, cap, hint.capTop, hint.capBottom);
		outline(cap, 0.f, command.edge, command.stroke);
		drawCenteredText(out, font, key, fitSize(key, hintSize, cap.size.x - 2.f * hint.capPadding), cap, hint.keyColor);
		float textX = pad + cap.size.x + hint.textGap;
		const auto tint = rollback && !hot ? gold : ink;
		if (rollback && !theme.icons.rollback.empty())
		{
			const float icon = std::min(command.iconSize, rect.size.y * command.iconHeightRatio);
			drawStyledIcon(out, ui, theme.icons.rollback, {rect.position.x + textX, rect.getCenter().y - icon * .5f}, icon, tint);
			textX += icon + command.padding;
		}
		alignedText({ rect.position + sf::Vector2f{ textX, 0.f }, { rect.size.x - textX - hint.rightPadding, rect.size.y } },
			text, hintSize, tint);
	};
	shortcut(layout.commandHint, commandKey, localizedText(state == BattleInputState::FreeCursor
		? "battle.hud.nextAlly" : "battle.hud.nextCommand"));
	shortcut(layout.selectHint, selectKey, localizedText("battle.hud.select"));
	shortcut(layout.cancelHint, cancelKey, localizedText("battle.hud.cancel"));
	shortcut(layout.rollback, cancelKey, localizedText("battle.hud.rollback", localizedText("battle.hud.cancel")), true);
	if (traitTip)
	{
		const auto& style = theme.tooltip;
		const auto& row = traitTip->row;
		const float width = row.size.x;
		const float body = width - 2.f * style.padding;
		const auto lines = wrapText(font, traitTip->description, hintSize, body);
		const float step = hintSize + style.detailSpacing;
		const float height = step * static_cast<float>(lines.size()) + 2.f * style.padding;
		const float top = row.position.y - height - style.gap;
		const float yTip = top >= style.margin ? top : std::min(row.position.y + row.size.y + style.gap, ui.canvas.y - height - style.margin);
		const sf::FloatRect tip{{row.position.x, std::max(style.margin, yTip)}, {width, height}};
		drawUiFrame(out, frameStyle, tip, command.cut, trim, command.stroke);
		float y = tip.position.y + style.padding;
		for (const auto& line : lines)
		{
			alignedText({{tip.position.x + style.padding,y},{body,step}}, line, hintSize, ink);
			y += step;
		}
	}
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
		const float toRight = status.panel.position.x + status.panel.size.x + gap;
		const float toLeft = status.panel.position.x - gap - width;
		const bool fitsRight = toRight + width <= ui.canvas.x - margin;
		const bool fitsLeft = toLeft >= margin;
		const float x = fitsRight ? toRight : fitsLeft ? toLeft
			: std::clamp(status.icon.position.x, margin, std::max(margin, ui.canvas.x - margin - width));
		const float top = fitsRight || fitsLeft ? status.icon.position.y + tooltip.topOffset : status.panel.position.y - height - gap;
		const float y = std::clamp(top, margin, std::max(margin, ui.canvas.y - margin - height));
		framed({ { x, y }, { width, height } }, command.cut, trim, frameStyle.stroke);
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

namespace
{
std::string statusText(const std::string& id)
{
	return localizedText("ui.status."+id);
}

void statusSymbol(sf::RenderTarget& out, const UiResources& ui, const std::string& key, sf::Vector2f center, float size)
{
	const auto it = ui.status.symbols.find(key);
	if (it == ui.status.symbols.end() || it->second.icon.empty())
		drawUiStar(out,center,size*.36f,ui.color("gold").sf());
	else
		drawStyledIcon(out,ui,it->second.icon,center-sf::Vector2f{size,size}*.5f,size,it->second.tint);
}

std::string traitOrigin(const EquippedTrait& slot)
{
	if (!slot.origin.empty()) return localizedText(slot.source+"."+slot.origin+".name",slot.origin);
	return localizedText("battle.trait."+slot.source);
}

// Recovery is represented in hundredths before amplification and ten-thousandths after it.
std::string fraction(std::int64_t value, int denominator)
{
	std::string text = std::to_string(value/denominator);
	if (value%denominator)
	{
		text += "." + std::to_string(denominator+value%denominator).substr(1);
		while (text.back() == '0') text.pop_back();
	}
	return text;
}

struct StatBreakdown
{
	std::string title, value, totalLabel, sum;
	std::vector<std::pair<std::string,std::string>> rows;
};

std::string statTitleFor(const std::string& id)
{
	if (id=="hp" || id=="mp") return statusText("gauges."+id);
	if (id=="move" || id=="speed") return statusText("aliases."+id);
	return statusText("combat."+id);
}

StatBreakdown describeStat(const std::string& id, const BattleUnit& unit, const BattleRules* rules, bool known)
{
	StatBreakdown result;
	result.title = statTitleFor(id);
	result.totalLabel = tokenFill(statusText("final"),{{"name",result.title}});
	if (!known) { result.value = "?"; return result; }
	const auto contributionLabel = [rules](const std::string& name) {
		return rules && rules->revised ? tokenFill(statusText("allocated"),{{"stat",name}}) : name;
	};
	if (id=="hp" || id=="mp")
	{
		const bool hp = id=="hp";
		const auto maximum = hp ? unit.base.maxHp : unit.base.maxMp;
		result.value = result.sum = std::to_string(maximum);
		result.totalLabel = tokenFill(statusText("maximum"),{{"pool",result.title}});
		if (rules)
		{
			const auto& base = rules->profile(unit.actorDefinitionId).base;
			if (base)
			{
				const int initial = hp ? base->maxHp : base->maxMp;
				const auto invested = rules->contributions(unit.actorDefinitionId, unit.attributes);
				const int points = hp ? invested.vitality : invested.willpower;
				const int perPoint = hp ? rules->hpPerVit : rules->mpPerWil;
				const auto stat = localizedText(hp ? "stat.vit.name" : "stat.wil.name");
				result.rows.emplace_back(tokenFill(statusText("base"),{{"name",result.title}}),std::to_string(initial));
				result.rows.emplace_back(contributionLabel(stat)+" "+std::to_string(points)+" × "+std::to_string(perPoint),
					"+"+std::to_string(maximum-initial));
			}
		}
		return result;
	}
	if (id=="move" || id=="speed")
	{
		if (id=="move")
		{
			const int move = battleStatsFor(Team::Player,unit.actorDefinitionId).move;
			result.rows.emplace_back(tokenFill(statusText("base"),{{"name",result.title}}),std::to_string(move));
			const int extra = rules ? rules->movementBonus(unit.attributes.investedAgility) : 0;
			if (extra) result.rows.emplace_back(localizedText("stat.agi.name"),"+"+std::to_string(extra));
			if (rules && unit.traitMove)
				for (const auto& slot : unit.traits)
					if (const int bonus = rules->traits.definitionFor(slot).move)
						result.rows.emplace_back(localizedText("trait."+slot.id+".name"),"+"+std::to_string(bonus));
			if (unit.base.move!=move+extra)
				result.rows.emplace_back(statusText("tabs.gear"),"+"+std::to_string(unit.base.move-move-extra));
		}
		else result.rows.emplace_back(localizedText("stat.agi.name"),std::to_string(unit.attributes.agility));
		result.value = result.sum = std::to_string(id=="move" ? unit.movement() : unit.base.agility);
		return result;
	}
	if (id == "hpRegen" || id == "mpRegen")
	{
		const bool mp = id == "mpRegen";
		const auto pool = statusText(mp ? "gauges.mp" : "gauges.hp");
		const auto r = rules ? rules->traits.recovery(unit,mp)
			: TurnRecovery{mp ? unit.mpRegen : 0,mp ? unit.base.maxMp : unit.base.maxHp};
		result.totalLabel = statusText("recovered");
		result.rows.emplace_back(tokenFill(statusText("maximum"),{{"pool",pool}}),std::to_string(r.maximum));
		if (r.fixed) result.rows.emplace_back(statusText("fixed"),std::to_string(r.fixed));
		for (const auto& slot : unit.traits)
		{
			const auto& d = rules->traits.definitionFor(slot);
			const int percent = mp ? d.mpPercent : d.hpPercent;
			if (!percent) continue;
			const auto label = localizedText("trait."+slot.id+".name");
			const auto formula = std::to_string(r.maximum)+" × "+std::to_string(percent)+"% = "
				+ fraction(std::int64_t(r.maximum)*percent,100);
			result.rows.emplace_back(label,formula);
		}
		if (r.boost && r.hundredths())
		{
			std::string source;
			for (const auto& slot : unit.traits)
				if (rules->traits.definitionFor(slot).mpBoost)
					source += (source.empty() ? "" : " + ") + localizedText("trait."+slot.id+".name");
			result.rows.emplace_back(source+" +"+std::to_string(r.boost)+"%",fraction(r.hundredths(),100)
				+" × "+fraction(100+r.boost,100)+" = "+fraction(r.scaled(),10000));
		}
		result.value = (r.amount() ? "+" : "") + std::to_string(r.amount());
		result.sum = (r.scaled()%10000 ? fraction(r.scaled(),10000)+" → " : "") + std::to_string(r.amount());
		return result;
	}
	const auto baseLabel = tokenFill(statusText("base"),{{"name",result.title}});
	if (rules && rules->profile(unit.actorDefinitionId).base)
		for (const auto& c : rules->components(*rules->profile(unit.actorDefinitionId).base,
			rules->contributions(unit.actorDefinitionId,unit.attributes)))
		{
			if (id != c.id) continue;
			const std::string attribute = localizedText(std::string("stat.")+c.attribute+".name");
			const auto extra = std::to_string(c.total()-c.base);
			const int value = id=="magic" ? unit.stat(BattleStat::Magic) : equipmentStat(unit.base,id);
			const int equipment = equipmentStat(unit.base,id) - c.total();
			result.value = std::to_string(value);
			result.rows.emplace_back(baseLabel,std::to_string(c.base));
			auto source = contributionLabel(attribute)+" "+std::to_string(c.input);
			if (c.divisor>1) source += " ÷ "+std::to_string(c.divisor)+" ("+statusText("floor")+")";
			else if (c.scale!=1) source += " × "+std::to_string(c.scale);
			result.rows.emplace_back(source,"+"+extra);
			result.sum = std::to_string(c.base)+" + "+extra;
			if (equipment)
			{
				result.rows.emplace_back(statusText("tabs.gear"),"+"+std::to_string(equipment));
				result.sum+=" + "+std::to_string(equipment);
			}
			if (id=="magic" && unit.magicBonus)
			{
				result.rows.emplace_back(statusText("traits"),"+"+std::to_string(unit.magicBonus));
				result.sum+=" + "+std::to_string(unit.magicBonus);
			}
			result.sum+=" = "+result.value;
			return result;
		}
	const auto& b = unit.base;
	result.value = result.sum = std::to_string(id=="attack" ? b.attack : id=="defense" ? b.defense : id=="magic" ? b.magic : b.resistance);
	result.rows.emplace_back(baseLabel,result.value);
	return result;
}
}

void FieldMenu::layoutStatusHelp(StatusDetailLayout& layout, const BattleUnit& unit, bool known) const
{
	auto& content = layout.tipContent;
	const auto& box = layout.tip;
	const auto rules = battleTactics().rules;
	const bool trait = layout.help.starts_with("trait:");
	const bool pinned = !pinnedHelp_.empty();
	const float pad = resources_.status.tooltipPadding;
	const float header = trait ? 88.f : 48.f;
	content.close = {{box.position.x+box.size.x-52.f,box.position.y+6.f},{44.f,44.f}};
	content.body = {box.position+sf::Vector2f{pad,pad+header},box.size-sf::Vector2f{2*pad,2*pad+header}};
	auto& body = content.body;
	if (body.size.x <= 0.f || body.size.y <= 0.f) return;
	std::string description;
	if (layout.help.starts_with("basic:"))
		description = localizedText("stat."+layout.help.substr(6)+".description");
	else if (trait)
	{
		const auto id = layout.help.substr(6);
		description = traitText(id,rules->traits.atLevel(id, 1 + unit.growth.spentRanks(true, id)));
	}
	else
	{
		const auto info = describeStat(layout.help.substr(7),unit,rules.get(),known);
		for (const auto& [label,value] : info.rows) content.lines.push_back({label,value});
		if (!info.sum.empty()) content.lines.push_back({info.totalLabel,info.sum,true});
	}
	// Measure at full width first. A scrollbar must never cause its own overflow.
	const auto measure = [&] {
		if (!description.empty())
		{
			content.lines.clear();
			for (const auto& line : wrapText(resources_.font(),description,content.fontSize,body.size.x,true))
				content.lines.push_back({line,{}});
		}
		content.step = content.fontSize+6.f;
		content.visible = std::min(static_cast<int>(content.lines.size()),static_cast<int>(body.size.y/content.step));
	};
	content.fontSize = resources_.fontSmall;
	measure();
	// Hover and keyboard previews stay compact. A pinned description keeps the normal font.
	while (!pinned && content.limit()>0 && content.fontSize>16)
	{
		--content.fontSize;
		measure();
	}
	if (pinned && content.limit()>0 && content.visible>0)
	{
		const float gutter = 20.f;
		body.size.x -= gutter;
		measure();
		content.first = std::clamp(helpScroll_,0,content.limit());
		content.track = {{body.position.x+body.size.x+4.f,body.position.y},{gutter,body.size.y}};
		const float height = std::max(20.f,body.size.y*content.visible/static_cast<float>(content.lines.size()));
		const float offset = (body.size.y-height)*content.first/content.limit();
		content.thumb = {content.track.position+sf::Vector2f{0,offset},{gutter,height}};
	}
	if (!trait && content.visible>0)
		content.step = std::min(46.f,body.size.y/content.visible);
}

void FieldMenu::drawOrderButton(sf::RenderTarget& target, sf::FloatRect rect) const
{
	if (rect.size.x <= 0.f) return;
	const auto& ui = resources_;
	const auto& font = ui.font();
	const auto gold = ui.color("gold").sf();
	if (orderEdit_)
	{
		drawCenteredText(target,font,statusText("traitEditing"),ui.fontHint,rect,gold);
		return;
	}
	const bool active = hoverId_=="skillEdit" || hoverId_=="growthEdit" || hoverId_=="traitEdit" || keyHelp_=="traitEdit";
	drawPanel(target,ui,active?"selected":"button",rect);
	const auto label = statusText("traitEdit");
	const float left = rect.getCenter().x-(textWidth(font,label,ui.fontHint)+30.f)*.5f;
	statusSymbol(target,ui,"traitOrder",{left+11.f,rect.getCenter().y},22.f);
	drawLeftText(target,font,label,ui.fontHint,{{left+30.f,rect.position.y},{rect.size.x-35.f,rect.size.y}},
		active?gold:ui.color("ink").sf());
}

void FieldMenu::drawOverview(sf::RenderTarget& target, const PartyMember& member, const StatusDetailLayout& layout) const
{
	const auto& ui = resources_;
	const auto& cfg = ui.status;
	const auto& font = ui.font();
	const auto ink = ui.color("ink").sf(), muted = ui.color("muted").sf(), gold = ui.color("gold").sf();
	const auto unit = statusUnit(member);
	const auto rules = battleTactics().rules;
	const auto rightText = [&](sf::FloatRect rect, const std::string& value, unsigned size, sf::Color color) {
		const float w = std::min(rect.size.x,textWidth(font,value,size)+2.f);
		drawLeftText(target,font,value,size,{{rect.position.x+rect.size.x-w,rect.position.y},{w,rect.size.y}},color);
	};
	const auto title = [&](sf::FloatRect rect, const std::string& label, const std::string& right = "") {
		const auto size = static_cast<unsigned>(ui.fontSmall);
		drawLeftText(target,font,label,size,rect,gold);
		const float end = rect.position.x+rect.size.x;
		const float start = rect.position.x+textWidth(font,label,size)+16.f;
		drawRule(target,ui,start,end-textWidth(font,right,ui.fontHint)-12.f,rect.position.y+rect.size.y*.5f);
		if (!right.empty()) rightText(rect,right,ui.fontHint,muted);
	};
	const auto heading = [&](const sf::FloatRect& row) {
		return sf::FloatRect{{row.position.x,layout.contentTop},{row.size.x,34.f}};
	};
	title(heading(layout.basic.front()),statusText("basic"),
		member.availablePoints()>0 ? statusText("points")+" "+std::to_string(member.availablePoints()) : "");
	title(heading(layout.combat.front()),statusText("combat"));
	std::string statTitle;
	sf::Color accent = gold;
	sf::Vector2f anchor;
	for (std::size_t i=0;i<layout.basic.size();++i)
	{
		auto rect = layout.basic[i];
		const float x = rect.position.x, y = rect.position.y;
		const bool heart = i==cfg.stats.size();
		const auto key = basicStatId(i);
		const auto name = heart ? localizedText("stat.heart.name") : cfg.stats[i].label;
		int value = 0;
		const bool known = memberAttribute(member,key,value);
		const bool spend = !layout.statButtons.empty(), selected = spend && statIndex_==static_cast<int>(i);
		const bool preview = layout.help=="basic:"+key;
		if (preview)
		{
			drawPanel(target,ui,"selected",rect);
			statTitle = name;
			anchor = rect.getCenter();
		}
		else drawRule(target,ui,x,x+rect.size.x,y+rect.size.y);
		rect.position.x += 12.f;
		rect.size.x -= 24.f;
		if (spend)
		{
			const auto button = layout.statButtons[i];
			drawPanel(target,ui,selected?"selected":"button",button);
			if (hoverId_=="spend:"+std::to_string(i)) drawButtonHover(target,ui,button);
			drawCenteredText(target,font,"+",ui.fontSmall,button,selected?selectedText(ui):ink);
			rect.size.x = button.position.x - rect.position.x - 16.f;
		}
		drawLeftText(target,font,name,ui.fontSmall,rect,preview||selected||heart?gold:muted);
		rightText(rect,known?std::to_string(value):labelOf(ui.labels,"unknown"),ui.fontSmall,known?ink:muted);
	}
	for (std::size_t i=0;i<layout.combat.size();++i)
	{
		auto row = layout.combat[i];
		const auto& id = cfg.combatStats[i];
		const auto help = "combat:"+id;
		const bool selected = layout.help==help;
		if (selected) drawPanel(target,ui,"selected",row);
		else
		{
			drawRule(target,ui,row.position.x,row.position.x+row.size.x,row.position.y+row.size.y);
			if (hoverId_==help) drawButtonHover(target,ui,row);
		}
		auto info = describeStat(id,unit,rules.get(),member.profile);
		row.position.x += 14.f;
		row.size.x -= 28.f;
		drawLeftText(target,font,info.title,ui.fontSmall,row,selected?gold:ink);
		const float center = row.position.y+row.size.y*.5f;
		rightText(row,info.value,ui.fontSmall,ink);
		if (selected)
		{
			statTitle = std::move(info.title);
			accent = gold;
			anchor = {layout.combat[i].position.x,center};
		}
	}
	const auto count = static_cast<int>(layout.traits.size());
	const auto total = fill(statusText("count"),{{"count",std::to_string(count)}});
	const auto headingText = statusText("traits");
	auto countBox = layout.traitHeading;
	const auto start = countBox.position.x;
	countBox.position.x += textWidth(font,headingText,ui.fontSmall)+15.f;
	countBox.size.x = textWidth(font,total,ui.fontHint)+4.f;
	drawLeftText(target,font,headingText,ui.fontSmall,layout.traitHeading,gold);
	drawLeftText(target,font,total,ui.fontHint,countBox,muted);
	drawRule(target,ui,countBox.position.x+countBox.size.x+14.f,start+layout.traitHeading.size.x,countBox.getCenter().y);
	drawOrderButton(target,layout.orderButton);
	if (layout.pageCount>1)
	{
		const int page = layout.firstTrait/traitsPerPage+1;
		const auto arrow = [&](sf::FloatRect box, const char* id, const char* glyph, bool enabled) {
			const bool hot = enabled && hoverId_==id;
			drawPanel(target,ui,!enabled?"inset":hot?"selected":"button",box);
			drawCenteredText(target,font,glyph,ui.fontSmall,box,enabled?gold:muted);
		};
		arrow(layout.traitPrev,"traitPrev","<",page>1);
		arrow(layout.traitNext,"traitNext",">",page<layout.pageCount);
		const auto pageText = std::to_string(page)+" / "+std::to_string(layout.pageCount);
		drawCenteredText(target,font,pageText,ui.fontHint,layout.traitPages,gold);
	}
	if (!count) drawLeftText(target,font,statusText("noTraits"),ui.fontSmall,
		{layout.traitHeading.position+sf::Vector2f{0,45.f},layout.traitHeading.size},muted);
	const EquippedTrait* focused = nullptr;
	for (std::size_t i=0;i<layout.cards.size();++i)
	{
		const auto& slot = layout.traits[layout.firstTrait+i];
		const auto& card = layout.cards[i];
		const auto id = "trait:"+slot.id;
		const int index = layout.firstTrait+static_cast<int>(i);
		const bool picked = orderEdit_ && index == orderEdit_->picked;
		const bool active = orderEdit_ ? picked || index == orderEdit_->cursor || index == orderEdit_->moved
			|| (orderEdit_->cursor<0 && hoverId_==id) : id==layout.help;
		drawPanel(target,ui,active?"selected":"button",card);
		if (!orderEdit_ && !active && hoverId_==id) drawButtonHover(target,ui,card);
		const float x = card.position.x, y = card.getCenter().y;
		if (orderEdit_)
			drawCenteredText(target,font,std::to_string(index+1),18,{{x+3.f,card.position.y},{32.f,card.size.y}},active?gold:muted);
		const auto name = localizedText("trait."+slot.id+".name",slot.id);
		const float icon = std::min(29.f,card.size.y-6.f);
		const float inset = orderEdit_ ? 36.f : std::clamp(card.size.x-52.f-textWidth(font,name,ui.fontHint),12.f,31.f);
		statusSymbol(target,ui,slot.id,{x+inset+icon*.5f,y},icon);
		const float offset = inset+icon+10.f;
		const float available = card.size.x-offset-10.f;
		unsigned size = ui.fontHint;
		while (size>16 && textWidth(font,name,size)>available) --size;
		drawLeftText(target,font,name,size,{{x+offset,card.position.y},{available,card.size.y}},active?gold:ink);
		if (picked) drawUiStar(target,{x+card.size.x-10.f,y},6.f,gold);
		if (active && !orderEdit_)
		{
			focused = &slot;
			anchor = {x+card.size.x*.5f,card.position.y};
		}
	}
	if (focused || !statTitle.empty()) drawStatusHelp(target,layout,statTitle,accent,anchor,focused);
}

void FieldMenu::drawStatusHelp(sf::RenderTarget& target, const StatusDetailLayout& layout, const std::string& statTitle,
	sf::Color accent, sf::Vector2f anchor, const EquippedTrait* focused) const
{
	const auto& ui = resources_;
	const auto& cfg = ui.status;
	const auto& font = ui.font();
	const auto ink = ui.color("ink").sf(), muted = ui.color("muted").sf(), gold = ui.color("gold").sf();
	const auto box = layout.tip;
	const auto& frame = ui.fieldStyle.window;
	sf::RectangleShape shadow(box.size);
	shadow.setPosition(box.position+ui.shadowOffset);
	shadow.setFillColor(ui.color("shadow").sf());
	target.draw(shadow);
	drawUiFrame(target,frame,box,12.f,gold,2.f);
	const float pad = cfg.tooltipPadding, left = box.position.x+pad, width = box.size.x-2*pad;
	const float top = box.position.y+pad;
	const auto& content = layout.tipContent;
	if (!pinnedHelp_.empty())
		drawCenteredText(target,font,"×",ui.fontBody,content.close,gold);
	if (focused)
	{
		drawUiStar(target,{anchor.x,box.position.y+box.size.y},9.f,gold);
		statusSymbol(target,ui,focused->id,{left+29.f,top+30.f},56.f);
		const auto title = localizedText("trait."+focused->id+".name",focused->id);
		const auto level = "Lv." + std::to_string(focused->level);
		const float right = left+width-(!pinnedHelp_.empty()?38.f:0.f);
		const float levelW = textWidth(font,level,ui.fontHint)+4.f;
		drawLeftText(target,font,title,ui.fontBody,{{left+76.f,top},{right-levelW-left-86.f,36.f}},ink);
		drawLeftText(target,font,level,ui.fontHint,{{right-levelW,top},{levelW,36.f}},gold);
		drawLeftText(target,font,traitOrigin(*focused),ui.fontHint,{{left+76.f,top+36.f},{width-80.f,30.f}},gold);
		drawRule(target,ui,left,left+width,top+77.f);
	}
	else
	{
		const bool leftEdge = bagPage() || layout.help.starts_with("basic:");
		drawUiStar(target,{leftEdge ? box.position.x : box.position.x+box.size.x,anchor.y},9.f,gold);
		drawUiStar(target,{left+12.f,top+18.f},12.f,accent);
		drawLeftText(target,font,statTitle,ui.fontBody,{{left+40.f,top},{width-90.f,36.f}},accent);
	}
	for (int i=0; i<content.visible; ++i)
	{
		const auto& line = content.lines[content.first+i];
		sf::FloatRect row{{left,content.body.position.y+i*content.step},{content.body.size.x,content.step}};
		unsigned size = content.fontSize;
		if (!line.value.empty())
		{
			if (line.total) drawRule(target,ui,left,left+row.size.x,row.position.y);
			while (size>14 && textWidth(font,line.text,size)+textWidth(font,line.value,size)+18.f>row.size.x) --size;
			const float valueWidth = textWidth(font,line.value,size)+2.f;
			drawLeftText(target,font,line.value,size,{{left+row.size.x-valueWidth,row.position.y},{valueWidth,row.size.y}},
				line.total ? accent : ink);
			row.size.x -= valueWidth+10.f;
		}
		drawLeftText(target,font,line.text,size,row,focused || line.total ? ink : muted);
	}
	if (content.track.size.y>0.f)
	{
		const auto x = content.track.getCenter().x;
		const auto rail = sf::Color(gold.r,gold.g,gold.b,75);
		drawGradient(target,{{x-1.f,content.track.position.y},{2.f,content.track.size.y}},rail,rail);
		drawGradient(target,{{x-3.f,content.thumb.position.y},{6.f,content.thumb.size.y}},gold,gold);
	}
}

bool FieldMenu::drawMemberPortrait(sf::RenderTarget& target, CharacterManager& characters,
	const std::string& id, sf::FloatRect rect, bool disabled) const
{
	sf::FloatRect border = rect;
	border.position.x -= 6.f;
	border.position.y -= 6.f;
	border.size.x += 12.f;
	border.size.y += 12.f;
	if (disabled)
	{
		const FieldUiStyle::Panel frame{{43,43,46},{30,30,33},{107,109,115},6.f};
		drawUiFrame(target,frame,border,frame.cut,frame.trim,1.f);
	}
	else drawPanel(target, resources_, "key", border);
	if (!characters.contains(id)) return false;
	const auto& character = characters.character(id);
	const auto* animation = character.findAnimation(resources_.status.animation, resources_.status.direction);
	if (!animation) return false;
	auto& texture = portraits_[animation->image.generic_string()];
	if (texture.getSize().x == 0) (void)loadArtTexture(texture,animation->image);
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
	if (disabled) sprite.setColor({255,255,255,125});
	sprite.setPosition(snap(rect.position));
	const float scale = std::min(rect.size.x / static_cast<float>(crop.size.x), rect.size.y / static_cast<float>(crop.size.y));
	sprite.setScale({ scale, scale });
	target.draw(sprite);
	return true;
}

namespace
{
std::string itemStatName(const std::string& stat)
{
	if (stat == "hp" || stat == "mp") return localizedText("ui.status.gauges." + stat);
	if (stat == "move") return localizedText("ui.status.aliases.move");
	return localizedText("battle.roll." + stat);
}

std::string itemEffect(const ItemDefinition& item)
{
	return tokenFill(localizedText(item.equipment() ? "ui.inventory.labels.bonus" : "ui.inventory.labels.effectRestore"),
		{{"stat",itemStatName(item.stat)}, {"amount",std::to_string(item.amount)}});
}
}

void FieldMenu::drawShop(sf::RenderTarget& target, CharacterManager& characters, const KeyManager& keys) const
{
	const auto& ui = resources_;
	const auto& font = ui.font();
	const auto& s = shop_;
	const auto& shop = *s.event->shop;
	const auto panel = pageRect(UiScreen::Shop);
	const auto box = shopLayout();
	const auto ink = ui.color("ink").sf(), gold = ui.color("gold").sf(), muted = ui.color("muted").sf();
	const auto accent = ui.color("hp").sf(), blue = ui.color("mp").sf(), selected = selectedText(ui);
	const auto label = [](const std::string& key) { return localizedText("ui.shop."+key); };
	const auto name = [](const std::string& id) { return localizedText("item."+id+".name",id); };
	const auto money = [](int value) { return goldAmount(value)+" G"; };
	const auto text = [&](const std::string& value, sf::FloatRect rect, unsigned size, sf::Color color, int align=0) {
		while (size>16 && textWidth(font,value,size)>rect.size.x) --size;
		if (align==1) { drawCenteredText(target,font,ellipsis(font,value,size,rect.size.x),size,rect,color); return; }
		if (align==2) rect.position.x += std::max(0.f, rect.size.x-textWidth(font,value,size));
		drawLeftText(target,font,value,size,rect,color);
	};
	const auto button = [&](const std::string& id, sf::FloatRect rect, const std::string& title, bool active=false, bool enabled=true) {
		drawPanel(target,ui,enabled ? active ? "selected" : "button" : "inset",rect);
		if (enabled && hoverId_==id) drawButtonHover(target,ui,rect);
		text(title,{{rect.position.x+8.f,rect.position.y},{rect.size.x-16.f,rect.size.y}},ui.fontSmall,
			!enabled ? muted : active ? selected : ink,1);
	};
	drawHeading(target,panel,localizedText(shop.title));
	drawPanel(target,ui,"inset",box.welcome);
	const auto at = box.welcome.position;
	drawMemberPortrait(target,characters,shop.merchant,{{at.x+20.f,at.y+15.f},{74.f,74.f}});
	const float lineWidth = box.welcome.size.x-148.f;
	const auto speaker = s.event->actor.empty() ? "character." + shop.merchant + ".name" : s.event->label;
	text(localizedText(speaker),{{at.x+116.f,at.y+10.f},{lineWidth,36.f}},ui.fontHint,gold);
	button("shopBuy",box.buy,label("buy"),!s.selling);
	button("shopSell",box.sell,label("sell"),s.selling);
	const float left = box.buy.position.x, width = ui.inventory.shop.listWidth;
	const float head = box.buy.position.y + box.buy.size.y;
	auto message = s.receipt.empty() ? (s.selling ? label("sellPrompt") : localizedText(shop.greeting)) : s.receipt;
	if (s.offers.empty())
	{
		text(s.receipt.empty() ? label("emptyPrompt") : s.receipt,
			{{at.x+116.f,at.y+43.f},{lineWidth,50.f}},ui.fontSmall,s.receipt.empty() ? ink : accent);
		const float top = head + 18.f;
		const sf::FloatRect empty{{left,top},{box.welcome.size.x,box.detail.position.y+box.detail.size.y-top}};
		drawPanel(target,ui,"inset",empty);
		const auto center = empty.getCenter();
		drawIcon(target,ui,"inventory",{{center.x-32.f,center.y-106.f},{64.f,64.f}},gold);
		text(label("empty"),{{left,center.y-18.f},{empty.size.x,54.f}},ui.fontHeading,gold,1);
		text(label("emptyHint"),{{left,center.y+44.f},{empty.size.x,44.f}},ui.fontSmall,muted,1);
		return;
	}
	const auto& offer = s.offer();
	const auto& item = catalog_->get(offer.item);
	const int limit = bag_.tradeLimit(offer,s.selling);
	const bool allowed = limit >= s.quantity;
	const int unit = s.selling ? offer.sell : offer.buy;
	const int total = unit * s.quantity;
	if (s.confirming)
		message = fill(label(s.selling ? "askSell" : "askBuy"),
			{{"item",name(item.id)},{"count",std::to_string(s.quantity)},{"total",goldAmount(total)}});
	text(message,{{at.x+116.f,at.y+43.f},{lineWidth,50.f}},ui.fontSmall,s.receipt.empty() ? ink : accent);

	text(label(s.selling ? "bag" : "item"),{{left+24.f,head},{width-310.f,48.f}},ui.fontHint,s.selling ? gold : muted);
	text(label(s.selling ? "spare" : "owned"),{{left+width-296.f,head},{144.f,48.f}},ui.fontHint,muted,1);
	text(label("price"),{{left+width-154.f,head},{132.f,48.f}},ui.fontHint,muted,2);
	for (int row=0; row<static_cast<int>(box.rows.size()); ++row)
	{
		const auto& rect = box.rows[row];
		const int i = box.first + row;
		const auto& entry = *s.offers.at(i);
		const bool active = i==s.index;
		const bool enabled = bag_.tradeLimit(entry,s.selling)>0;
		drawPanel(target,ui,active ? "selected" : "button",rect);
		if (!s.confirming && hoverId_=="shopRow:"+std::to_string(i)) drawButtonHover(target,ui,rect);
		const float mid = rect.getCenter().y;
		const float side = std::min(60.f,rect.size.y-8.f);
		const auto tone = active ? selected : ink;
		drawIcon(target,ui,catalog_->get(entry.item).icon,{{left+18.f,mid-side*.5f},{side,side}},tone);
		text(name(entry.item),{{left+94.f,mid-25.f},{width-390.f,50.f}},ui.fontSmall,tone);
		const int count = s.selling ? bag_.spare(entry.item) : bag_.count(entry.item);
		text(std::to_string(count),{{left+width-296.f,mid-25.f},{144.f,50.f}},ui.fontSmall,tone,1);
		text(money(s.selling ? entry.sell : entry.buy),{{left+width-154.f,mid-25.f},{132.f,50.f}},ui.fontSmall,
			active ? selected : enabled ? gold : muted,2);
	}
	if (box.previous.size.x > 0.f)
	{
		button("shopPrev",box.previous,"<");
		button("shopNext",box.next,">");
		const int capacity = ui.inventory.shop.rows;
		const int pages = (static_cast<int>(s.offers.size()) + capacity-1) / capacity;
		text(std::to_string(box.first/capacity+1)+" / "+std::to_string(pages),
			{{left,box.previous.position.y},{width,42.f}},ui.fontHint,gold,1);
	}

	drawPanel(target,ui,"inset",box.detail);
	const float x=box.action.position.x, y=box.detail.position.y+24.f, w=box.action.size.x;
	drawPanel(target,ui,"key",{{x,y},{120.f,120.f}});
	drawIcon(target,ui,item.icon,{{x+12.f,y+12.f},{96.f,96.f}},ink);
	text(name(item.id),{{x+148.f,y+7.f},{w-148.f,52.f}},ui.fontHeading,gold);
	text(itemEffect(item),{{x+148.f,y+60.f},{w-148.f,49.f}},ui.fontSmall,
		item.equipment() ? ink : item.stat=="hp" ? accent : blue);
	const float qty = box.quantity.position.y;
	const auto lines = wrapText(font,localizedText("item."+item.id+".description"),ui.fontSmall,w,true);
	const float descriptionEnd = qty - (s.selling ? 70.f : 20.f);
	for (int i=0; i<static_cast<int>(lines.size()) && y+175.f+34.f*i<=descriptionEnd; ++i)
		text(lines[i],{{x,y+140.f+34.f*i},{w,34.f}},ui.fontSmall,ink);
	if (s.selling)
	{
		const int spare = bag_.spare(offer.item);
		text(label("remaining"),{{x,qty-68.f},{w*.6f,42.f}},ui.fontHint,muted);
		text(std::to_string(spare)+"  →  "+std::to_string(spare-s.quantity),
			{{x+w*.6f,qty-68.f},{w*.4f,42.f}},ui.fontBody,ink,2);
	}
	drawRule(target,ui,x,x+w,qty-18.f);
	text(label(s.selling ? "sellQty" : "quantity"),{{x,qty},{box.minus.position.x-x-8.f,52.f}},ui.fontSmall,muted);
	button("shopLess",box.minus,"-",false,!s.confirming && s.quantity>1);
	drawPanel(target,ui,"key",box.quantity);
	text(std::to_string(s.quantity),box.quantity,ui.fontBody,ink,1);
	button("shopMore",box.plus,"+",false,!s.confirming && s.quantity<limit);
	button("shopMax",box.maximum,label("max"),false,!s.confirming && s.quantity<limit);
	const auto line = [&](float offset, const std::string& title, const std::string& value, sf::Color color) {
		text(title,{{x,qty+offset},{w*.45f,44.f}},ui.fontHint,muted);
		text(value,{{x+w*.45f,qty+offset},{w*.55f,44.f}},ui.fontSmall,color,2);
	};
	line(69.f,label(s.selling ? "totalSell" : "totalBuy"),s.selling ? "+"+money(total) : money(total),gold);
	line(115.f,label("balance"),allowed ? money(bag_.gold+(s.selling ? total : -total)) : "—",s.selling ? accent : ink);
	if (s.confirming)
	{
		button("shopCancel",box.cancel,label("cancel"));
		button("shopAccept",box.accept,label(s.selling ? "confirmSell" : "confirmBuy"),true);
	}
	else
	{
		std::string action = s.selling ? "sellNow" : "buyNow";
		if (!allowed)
		{
			if (!s.selling) action = bag_.gold < offer.buy ? "insufficient" : "full";
			else action = !bag_.count(item.id) ? "noStock" : !bag_.spare(item.id) ? "equipped" : "goldLimit";
		}
		button("shopAction",box.action,label(action),true,allowed);
	}
	const auto key = [&](KeyAction action) {
		const auto code = KeyManager::keyName(keys.binding(action));
		return ui.keyLabels.contains(code) ? ui.keyLabels.at(code) : code;
	};
	const auto hint = fill(label(s.confirming ? "confirmKeys" : "keys"),
		{{"tab",key(KeyAction::BattleCommandNext)},{"up",key(KeyAction::MoveUp)},{"down",key(KeyAction::MoveDown)},
		 {"left",key(KeyAction::MoveLeft)},{"right",key(KeyAction::MoveRight)},{"ok",key(KeyAction::Interact)},{"back",key(KeyAction::Cancel)}});
	text(hint,{{left,box.detail.position.y+box.detail.size.y+9.f},{box.welcome.size.x,42.f}},ui.fontHint,muted,1);
}

void FieldMenu::drawBag(sf::RenderTarget& target, CharacterManager& characters) const
{
	const auto& ui = resources_;
	const auto& font = ui.font();
	const auto& theme = ui.fieldStyle;
	const auto ink = ui.color("ink").sf(), muted = ui.color("muted").sf(), gold = ui.color("gold").sf();
	const auto trim = ui.color("trim").sf(), mint = ui.color("hp").sf(), blue = ui.color("mp").sf();
	const auto layout = bagLayout();
	const auto rows = screen_ == UiScreen::Inventory ? tabItems() : equipmentItems();
	const int count = static_cast<int>(rows.size()), capacity = static_cast<int>(layout.rows.size());
	const auto* member = bagMember_ < party_.size() ? &party_[bagMember_] : nullptr;
	const auto* selected = listIndex_>=0 && listIndex_<count ? rows[listIndex_] : nullptr;
	const auto* def = selected && !selected->key ? &catalog_->get(selected->id) : nullptr;
	const auto name = [](const std::string& id) { return localizedText("character."+id+".name",id); };
	const auto label = [](const std::string& id) { return localizedText("ui.inventory.labels."+id); };
	const auto slot = [](const std::string& id) { return localizedText("ui.inventory.slot."+id,id); };
	const auto icon = [&](const UiItem& item) -> std::string {
		if (!item.key) return item.icon;
		return ui.itemIcons.contains(item.id) || ui.icons.contains(item.id) ? item.id : "letter";
	};
	const auto text = [&](const std::string& value,sf::FloatRect area,unsigned size,sf::Color color,int align=0) {
		if (area.size.x<=0) return;
		while (size>16 && textWidth(font,value,size)>area.size.x) --size;
		const auto line = ellipsis(font,value,size,area.size.x);
		if (align==1) return drawCenteredText(target,font,line,size,area,color);
		if (align==2) area.position.x+=area.size.x-textWidth(font,line,size);
		drawLeftText(target,font,line,size,area,color);
	};
	const auto button = [&](const std::string& id,sf::FloatRect box,const std::string& caption,bool active=false,bool enabled=true) {
		drawPanel(target,ui,active ? "selected" : enabled ? "button" : "inset",box);
		if (enabled && !active && id==hoverId_) drawButtonHover(target,ui,box);
		text(caption,{{box.position.x+7.f,box.position.y},{box.size.x-14.f,box.size.y}},id.starts_with("tab:") ? 19 : ui.fontSmall,
			active ? selectedText(ui) : enabled ? ink : muted,1);
	};
	const auto arrow = [&](const std::string& id,sf::FloatRect box,sf::Vector2f dir,bool enabled) {
		button(id,box,"",false,enabled);
		const sf::Vector2f cross{-dir.y,dir.x};
		const auto mid = box.getCenter();
		const auto c = enabled ? gold : sf::Color{111,102,93};
		const sf::Vertex tri[] = {{mid+dir*10.f,c},{mid-dir*8.f+cross*11.f,c},{mid-dir*8.f-cross*11.f,c}};
		target.draw(tri,3,sf::PrimitiveType::Triangles);
	};
	const auto disc = [&](sf::Vector2f center,float radius,float aspect,sf::Color fill,sf::Color edge={},float stroke=0.f) {
		sf::CircleShape shape(radius,96);
		shape.setOrigin({radius,radius});
		shape.setScale({1.f,aspect});
		shape.setPosition(center);
		shape.setFillColor(fill);
		shape.setOutlineThickness(stroke);
		shape.setOutlineColor(edge);
		target.draw(shape);
	};
	const auto tile = [&](sf::FloatRect rect,const std::string& sprite,bool chosen,bool hovered,sf::Color accent,float caption=0.f) {
		auto style = theme.inset;
		style.top = chosen ? sf::Color{112,75,40} : sprite.empty() ? sf::Color{30,28,31} : accent;
		style.bottom = chosen ? sf::Color{57,39,32} : sf::Color{21,19,25};
		const auto border = chosen ? gold : hovered ? ink : sprite.empty() ? sf::Color{68,58,52} : sf::Color{147,116,75};
		drawUiFrame(target,style,rect,8.f,border,chosen ? 3.f : 1.5f);
		if (chosen) drawUiStar(target,rect.position+sf::Vector2f{7,7},8.f,gold);
		if (sprite.empty()) return;
		const float side = std::min({96.f,rect.size.x-18.f,rect.size.y-16.f-caption});
		const auto origin = rect.getCenter()-sf::Vector2f{side,side+caption}*.5f;
		drawIcon(target,ui,sprite,{snap(origin),{side,side}},ink);
	};

	// Both panels compare the same projected loadout. Only a confirmed request changes the bag.
	const auto action = member && def ? catalog_->action(bag_,*member,*def) : ItemAction::Unavailable;
	const auto current = member ? statusUnit(*member) : BattleUnit{};
	auto projected = current.base;
	const bool compare = action==ItemAction::Equip && !showAppliedGear_;
	if (compare)
	{
		auto change = *member;
		auto clone = bag_;
		if (catalog_->apply(clone,change,def->id)) projected = statusUnit(change).base;
	}
	const auto gearValue = [&](const BattleStats& stats, const std::string& stat) {
		return stat=="move" ? equipmentStat(stats,stat) + current.traitMove : equipmentStat(stats,stat);
	};
	const auto deltaColor = [&](int before,int after) {
		return after>before ? ui.color("battleMp").sf() : after<before ? ui.color("battleDebuff").sf() : muted;
	};

	const auto& stage = layout.stage;
	const auto center = stage.getCenter();
	const float top = stage.position.y;
	drawPanel(target,ui,"inset",stage);
	drawPanel(target,ui,"inset",layout.stats);
	if (member)
	{
		const float available = std::min(stage.size.x*.7f,stage.size.y-92.f);
		const float radius = available*.436f;
		const sf::Vector2f mid{center.x,top+available*.52f};
		for (int i=20;i>0;--i) disc(mid,radius*i/20.f,1.f,{236,174,102,5});
		disc(mid,radius*.94f,1.f,sf::Color::Transparent,{219,182,116,85},1.f);
		disc(mid,radius*.88f,1.f,sf::Color::Transparent,{219,182,116,40},1.f);
		for (int n=0;n<16;++n)
		{
			const float angle = n*.39269908f;
			const auto p = mid+sf::Vector2f{std::cos(angle),std::sin(angle)}*radius*.94f;
			drawUiStar(target,p,n%4==0 ? 10.f : n%2==0 ? 5.f : 3.f,{246,210,144,190});
		}
		const auto* outfit = characters.equippedPortraits(member->id);
		const auto* portrait = outfit && outfit->inventory.getSize().x
			? &outfit->inventory : ui.inventoryPortrait(member->id);
		if (portrait)
		{
			const auto size = sf::Vector2f(portrait->getSize());
			const float scale = std::min(available/size.x,(available-14.f)/size.y);
			sf::Sprite image(*portrait);
			image.setOrigin({size.x*.5f,size.y});
			image.setScale({scale,scale});
			image.setPosition(snap({center.x,top+available}));
			target.draw(image);
			drawRule(target,ui,center.x-radius,center.x+radius,top+available);
		}
		else
		{
			const sf::Vector2f foot{center.x,top+available*.95f};
			disc(foot,radius*.78f,.18f,{35,27,33,240},{208,169,109,174},2.f);
			disc(foot,radius*.68f,.18f,{90,74,64,150},{208,169,109,110},2.f);
			disc(foot,radius*.42f,.17f,{14,11,18,210});
			if (characters.contains(member->id))
			{
				const auto& character = characters.character(member->id);
				const auto* anim = character.findAnimation("battle_idle",ui.status.direction);
				if (!anim) anim = character.findAnimation(ui.status.animation,ui.status.direction);
				if (anim)
				{
					auto& texture = portraits_[anim->image.generic_string()];
					if (!texture.getSize().x) (void)loadArtTexture(texture,anim->image);
					if (texture.getSize().x)
					{
						texture.setSmooth(false);
						const CharacterFrame sheet(characters.config(),*anim,texture.getSize());
						const auto crop = sheet.rect(0);
						sf::Sprite body(texture,crop);
						body.setOrigin({crop.size.x*.5f,crop.size.y*.94f});
						body.setPosition(snap(foot));
						const float scale = available/std::max(crop.size.x,crop.size.y);
						body.setScale({scale,scale});
						target.draw(body);
					}
				}
			}
		}
		for (const auto& [key,box] : layout.slots)
		{
			const auto id = bag_.equipped(member->id,key);
			const bool highlight = !id.empty() && selected && selected->id==id;
			tile(box,id.empty() ? "" : catalog_->get(id).icon,highlight,hoverId_=="slot:"+key,{64,53,51},32.f);
			text(slot(key),{{box.position.x+5.f,box.position.y+box.size.y-39.f},{box.size.x-10.f,34.f}},ui.fontHint,gold,1);
			if (id.empty()) text("–",{box.position,{box.size.x,box.size.y-32.f}},ui.fontHeading,muted,1);
		}
		const bool cycle = party_.size()>1;
		arrow("bagBack",layout.memberPrev,{-1,0},cycle);
		arrow("bagForward",layout.memberNext,{1,0},cycle);
		button("bagMember",layout.member,"Lv. "+std::to_string(member->growth.level)+"    "+name(member->id),false,true);

		const auto& panel = layout.stats;
		const float x = layout.statRows.front().second.position.x;
		const float w = panel.size.x-2.f*(x-panel.position.x);
		const float y = panel.position.y+53.f;
		const sf::FloatRect header{{x,y-47.f},{w,42.f}};
		text(statusText("combat"),header,ui.fontSmall,gold);
		if (compare)
			text(label("onEquip")+"  ·  "+localizedText(selected->name),
				{{x+w*.39f,header.position.y},{w*.61f,header.size.y}},ui.fontHint,ink,2);
		drawRule(target,ui,x,x+w,y-4.f);
		const auto rules = battleTactics().rules;
		for (const auto& [id,rect] : layout.statRows)
		{
			const auto [left,line] = rect.position;
			const auto [width,height] = rect.size;
			const bool hovered = hoverId_=="bagStat:"+id;
			const auto title = statTitleFor(id);
			const auto titleColor = hovered ? gold : muted;
			const bool gauge = id=="hp" || id=="mp";
			if (hovered)
			{
				const float pad = gauge ? 3.f : 0.f;
				drawButtonHover(target,ui,{{left-10.f,line-pad},{width+20.f,height+3.f*pad}});
			}
			if (gauge)
			{
				const bool hp = id=="hp";
				const int value = hp ? member->hp : member->mp, maximum = hp ? member->maxHp : member->maxMp;
				const auto tint = hp ? mint : blue;
				text(title,{{left,line},{62.f,36.f}},ui.fontSmall,tint);
				text(std::to_string(value)+" / "+std::to_string(maximum),{{left+64.f,line},{width-64.f,36.f}},ui.fontSmall,ink,2);
				const sf::FloatRect track{{left,line+39.f},{width,9.f}};
				const auto back = ui.color("gaugeBack").sf();
				drawGradient(target,track,back,back);
				if (maximum>0 && value>0)
					drawGradient(target,{track.position,{width*value/maximum,9.f}},tint,tint*theme.gaugeBottom);
				continue;
			}

			std::string value;
			auto color = ink;
			if (id=="hpRegen" || id=="mpRegen")
			{
				value = describeStat(id,current,rules.get(),member->profile).value;
			}
			else
			{
				const auto amount = [&](const BattleStats& b) { return id=="speed" ? b.agility : gearValue(b,id); };
				const int before = amount(current.base), after = amount(projected);
				value = std::to_string(after);
				if (before!=after)
				{
					color = deltaColor(before,after);
					value = std::to_string(before)+" → "+value;
					const sf::FloatRect band{{left-8.f,line+2.f},{width+16.f,height-4.f}};
					drawGradient(target,band,{color.r,color.g,color.b,17},{color.r,color.g,color.b,34});
				}
			}
			if (line>layout.statRows[2].second.position.y) drawRule(target,ui,left,left+width,line);
			text(title,{{left,line},{width*.56f,height}},ui.fontSmall,titleColor);
			text(value,{{left+width*.56f,line},{width*.44f,height}},ui.fontSmall,color,2);
		}
	}

	for (std::size_t i=0;i<layout.tabs.size();++i)
		button("tab:"+std::to_string(i),layout.tabs[i],ui.inventory.tabs[i].label,static_cast<int>(i)==tabIndex_);
	if (screen_==UiScreen::Equipment)
		text(label("gearList"),{layout.grid.position-sf::Vector2f{0.f,64.f},{layout.grid.size.x,54.f}},ui.fontBody,gold,1);
	drawPanel(target,ui,"inset",layout.grid);
	for (int i=0;i<capacity;++i)
	{
		const int index = listScroll_+i;
		const auto box = layout.rows[i];
		if (index>=count) { tile(box,"",false,false,{}); continue; }
		const auto& item = *rows[index];
		const auto* gear = item.category=="equipment" ? &catalog_->get(item.id) : nullptr;
		const bool worn = gear && member && bag_.equipped(member->id,gear->slot)==item.id;
		const auto accent = gear ? sf::Color{55,52,78} : item.key ? sf::Color{78,57,38} : sf::Color{35,68,66};
		tile(box,icon(item),index==listIndex_,hoverId_=="list:"+std::to_string(index),accent);
		if (worn || (!item.key && (!gear || item.count>1)))
		{
			const std::string amount = worn ? label("wornShort") : std::to_string(item.count);
			const float w = textWidth(font,amount,19)+14.f;
			const sf::FloatRect tag{box.position+box.size-sf::Vector2f{w+3.f,28.f},{w,25.f}};
			drawGradient(target,tag,{15,15,20,208},{15,15,20,245});
			text(amount,tag,19,worn ? gold : ink,1);
		}
	}
	arrow("bagPrev",layout.previous,{-1,0},listScroll_>0);
	arrow("bagNext",layout.next,{1,0},listScroll_+capacity<count);
	const int page = listScroll_/capacity+1;
	const auto position = tokenFill(label("page"),{{"current",std::to_string(page)},{"total",std::to_string(std::max(1,(count+capacity-1)/capacity))}});
	text(position,{{layout.grid.getCenter().x-62.f,layout.previous.getCenter().y-20.f},{124.f,40.f}},ui.fontHint,gold,1);

	// A hover preview covers only the lower grid, leaving the stat and the item visible.
	if (member && hoverId_.starts_with("bagStat:") && helpTime_>=ui.status.hoverDelay)
	{
		for (const auto& [id,row] : layout.statRows)
		{
			if (hoverId_!="bagStat:"+id) continue;
			StatusDetailLayout help;
			help.help = "combat:"+id;
			help.tip = {{layout.grid.position.x,layout.stats.position.y},{layout.grid.size.x,layout.stats.size.y}};
			auto shown = current;
			shown.base = projected;
			layoutStatusHelp(help,shown,member->profile);
			const auto accent = id=="hp" ? mint : id=="mp" ? blue : gold;
			drawStatusHelp(target,help,statTitleFor(id),accent,row.getCenter());
			break;
		}
	}

	const auto panel = layout.details;
	drawPanel(target,ui,"inset",panel);
	if (!selected) { text(label("empty"),panel,ui.fontSmall,muted,1); return; }
	const bool gear = def && def->equipment();
	const bool wearing = gear && member && bag_.equipped(member->id,def->slot)==def->id;
	const float x = panel.position.x+26.f, y = panel.position.y, w = panel.size.x-52.f;
	const float mx = panel.getCenter().x;
	const auto state = wearing ? label("equipped") : tokenFill(label("owned"),{{"count",std::to_string(selected->count)}});
	drawUiStar(target,{x+8.f,y+37.f},10.f,gold);
	text(label("details"),{{x+29.f,y+15.f},{w*.55f,44.f}},ui.fontSmall,gold);
	text(state,{{x+w*.63f,y+15.f},{w*.37f,44.f}},21,wearing ? gold : muted,2);
	drawRule(target,ui,x,x+w,y+71.f);

	const float radius = std::min({90.f,w*.3f,panel.size.y*.115f});
	const sf::Vector2f origin{mx,y+99.f+radius};
	const auto glow = gear ? sf::Color{235,165,76,6} : sf::Color{84,191,145,6};
	for (int i=18;i>0;--i) disc(origin,radius*i/15.f,1.f,glow);
	disc(origin,radius,1.f,sf::Color::Transparent,{208,174,105,125},1.5f);
	disc(origin,radius-8.f,1.f,sf::Color::Transparent,{208,174,105,54},1.f);
	for (int d : {-1,1})
	{
		drawUiStar(target,{mx+d*radius,origin.y},8.f,gold);
		drawUiStar(target,{mx,origin.y+d*radius},6.f,gold);
		const float a = mx+d*(radius+13.f), b = mx+d*(w*.435f);
		drawRule(target,ui,std::min(a,b),std::max(a,b),origin.y);
	}
	const float iconSize = std::min(ui.inventory.detailIconSize,radius*1.5f);
	drawIcon(target,ui,icon(*selected),{snap(origin-sf::Vector2f{iconSize,iconSize}*.5f),{iconSize,iconSize}},ink);

	const float titleY = origin.y+radius+16.f;
	auto kind = selected->key ? label("keyItem") : gear ? slot(def->slot) : localizedText("ui.inventory.tabs.consumable");
	if (gear && !def->owner.empty())
		kind += "   ·   "+tokenFill(label("only"),{{"name",name(def->owner)}});
	text(localizedText(selected->name),{{x-6.f,titleY},{w+12.f,47.f}},32,gold,1);
	text(kind,{{x,titleY+48.f},{w,36.f}},ui.fontHint,muted,1);
	const float bodyTop = titleY+102.f;
	const float bodyBottom = def ? layout.action.position.y-129.f : panel.position.y+panel.size.y-24.f;
	drawRule(target,ui,x,x+w,bodyTop);
	const auto description = localizedText(selected->description);
	auto linesFor = [&](unsigned size) {
		// Prefer sentence breaks, but keep the full width if a shorter line would add a row.
		std::vector<std::string> lines;
		std::size_t begin = 0;
		while (begin<description.size())
		{
			const auto end = description.find(". ",begin);
			const auto sentence = description.substr(begin,end==std::string::npos ? end : end+1-begin);
			auto part = wrapText(font,sentence,size,w,true);
			if (part.size()>1)
			{
				auto balanced = wrapText(font,sentence,size,w*.79f,true);
				if (balanced.size()==part.size()) part = std::move(balanced);
			}
			lines.insert(lines.end(),part.begin(),part.end());
			if (end==std::string::npos) break;
			begin = end+2;
		}
		return lines;
	};
	const float space = bodyBottom-bodyTop-10.f;
	unsigned size = ui.fontSmall;
	auto lines = linesFor(size);
	while (size>16 && lines.size()*(size+5.f)>space)
	{
		--size;
		lines = wrapText(font,description,size,w,true);
	}
	const int visible = std::min(static_cast<int>(lines.size()),std::max(0,static_cast<int>(space/(size+5.f))));
	const float stride = std::min(size+12.f,space/std::max(1,visible));
	const float start = bodyTop+(bodyBottom-bodyTop-visible*stride)*.5f;
	for (int i=0; i<visible; ++i)
	{
		if (i==visible-1 && visible<static_cast<int>(lines.size())) lines[i] = ellipsis(font,lines[i]+"…",size,w);
		text(lines[i],{{x,start+i*stride},{w,stride}},size,ink);
	}
	if (!def || !member) return;

	drawRule(target,ui,x,x+w,bodyBottom);
	const auto detail = [&](float offset, const std::string& title, const std::string& value, sf::Color color) {
		text(title,{{x,bodyBottom+offset},{w*.39f,44.f}},ui.fontHint,muted);
		text(value,{{x+w*.4f,bodyBottom+offset},{w*.6f,44.f}},25,color,2);
	};
	// A consumable targets the whole party, independent of the bag portrait.
	const bool enabled = !gear || action==ItemAction::Equip || action==ItemAction::Remove;
	const auto worn = gear ? bag_.equipped(member->id,def->slot) : std::string{};
	const bool twoStats = compare && !worn.empty() && catalog_->get(worn).stat!=def->stat;
	const bool onlyEffect = gear && !compare && action!=ItemAction::InUse;
	const auto effectColor = gear ? ink : def->stat=="hp" ? mint : blue;
	detail(onlyEffect ? 38.f : twoStats ? 0.f : 13.f,label(gear ? "gearEffect" : "useEffect"),itemEffect(*def),effectColor);
	std::string caption = label("unavailable");
	if (gear)
	{
		if (wearing) caption = label("unequip");
		else if (action==ItemAction::Equip) caption = label(worn.empty() ? "equip" : "replace");
		if (compare)
		{
			const auto delta = [&](const std::string& stat, float offset) {
				const int a = gearValue(current.base,stat), b = gearValue(projected,stat);
				const auto value = itemStatName(stat)+"   "+std::to_string(a)+" → "+std::to_string(b);
				detail(offset,label("onEquip"),value,deltaColor(a,b));
			};
			delta(def->stat,twoStats ? 39.f : 64.f);
			if (twoStats) delta(catalog_->get(worn).stat,78.f);
		}
		else if (action==ItemAction::InUse)
			text(label("inUse"),{{x,bodyBottom+64.f},{w,44.f}},ui.fontHint,muted,1);
	}
	else
	{
		caption = label("use");
		const bool hp = def->stat=="hp";
		const int currentValue = hp ? member->hp : member->mp, maximum = hp ? member->maxHp : member->maxMp;
		const int gain = def->recoverable(currentValue,maximum);
		auto value = itemStatName(def->stat)+"   "+std::to_string(currentValue);
		if (gain) value += " → "+std::to_string(currentValue+gain);
		detail(64.f,name(member->id),value+" / "+std::to_string(maximum),effectColor);
	}
	button("action",layout.action,caption,enabled,enabled);
}

namespace
{
constexpr sf::Color healGain{145,255,184};
constexpr sf::Color healMana{150,206,255};
constexpr sf::Color inactiveInk{165,167,174};
constexpr sf::Color inactiveBar{132,135,143};

enum class RowFocus { Party, Recovery, Disabled };

void drawRowFocus(sf::RenderTarget& target, sf::FloatRect row, RowFocus focus, float flash)
{
	auto frame = FieldUiStyle::Panel{{62,51,37},{42,36,31},{237,191,108},12.f};
	if (focus == RowFocus::Recovery) frame = {{36,53,45},{32,43,39},{120,224,160},12.f};
	if (focus == RowFocus::Disabled) frame = {{53,54,58},{39,40,44},{141,144,152},12.f};
	const auto light = static_cast<std::uint8_t>(flash * 24.f);
	frame.top += sf::Color{static_cast<std::uint8_t>(light/2),light,light,0};
	drawUiFrame(target,frame,row,frame.cut,frame.trim,2.f);
}

void drawHealSparkles(sf::RenderTarget& target, const sf::FloatRect& row, float elapsed)
{
	constexpr float x[] = {0.04f,0.17f,0.42f,0.67f,0.86f,0.94f};
	for (int i = 0; i < 6; ++i)
	{
		const float t = (elapsed - (i%3)*0.08f) / 0.66f;
		if (t <= 0.f || t >= 1.f) continue;
		const float brightness = std::min(t/0.36f,(1.f-t)/0.64f);
		auto tint = healGain;
		tint.a = static_cast<std::uint8_t>(210.f * brightness);
		const float y = row.size.y * ((i%2 ? 0.29f : 0.87f) - 0.2f*t);
		drawUiStar(target,row.position + sf::Vector2f{row.size.x*x[i],y},2.f+4.f*brightness,tint);
	}
}

void drawHealChange(sf::RenderTarget& target, const sf::Font& font, sf::FloatRect slot,
	int delta, float progress, sf::Color tint)
{
	const float fadeIn = std::min(1.f,progress / 0.14f);
	const float fadeOut = std::min(1.f,(1.f-progress) / 0.33f);
	tint.a = static_cast<std::uint8_t>(255.f * fadeIn * fadeOut);
	slot.position.y += 4.f + 8.f * (fadeOut - fadeIn);
	slot.size.y = 32.f;
	drawCenteredText(target,font,(delta > 0 ? "+" : "") + std::to_string(delta),26,slot,tint);
}
}

void FieldMenu::drawStatus(sf::RenderTarget& target, CharacterManager& characters, sf::FloatRect panel, const KeyManager& keys) const
{
	const auto ink = resources_.color("ink").sf();
	const auto gold = resources_.color("gold").sf();
	const auto muted = resources_.color("muted").sf();
	const auto onSelect = selectedText(resources_);
	const auto unknown = labelOf(resources_.labels, "unknown");
	const auto growthBalance = [](const PartyMember& member) {
		return tokenFill(statusText("growth.balance"), {{"level", std::to_string(member.growth.level)},
			{"points", std::to_string(member.growth.sp)}});
	};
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
		return drawMemberPortrait(target,characters,id,rect);
	};

	if (!statusDetail_)
	{
		const auto* selection = choosingHeal_ ? &*choosingHeal_ : nullptr;
		const auto* caster = selection && selection->caster ? &party_.at(*selection->caster) : nullptr;
		const auto* heal = caster ? actorSkill(caster->id,selection->id,caster->growth) : nullptr;
		const auto* item = selection && !caster ? &catalog_->get(selection->id) : nullptr;
		const auto* effect = selection && selection->animating() ? selection : nullptr;
		const float fillProgress = effect ? std::min(1.f,effect->elapsed / HealSelection::fillTime) : 1.f;
		const float remaining = (1.f-fillProgress) * (1.f-fillProgress) * (1.f-fillProgress);
		const float flash = std::min(fillProgress / 0.3f, (1.f-fillProgress) / 0.7f);
		const auto source = item ? localizedText("item."+item->id+".name") : heal ? skillDisplayName(heal->id) : "";
		drawHeading(target,panel,selection ? source+"   ·   "+statusText("healTarget") : resources_.status.title);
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
			const auto index = static_cast<std::size_t>(row.index);
			const auto& member = party_[index];
			const bool gaining = effect && effect->target == index;
			const bool paying = effect && effect->caster == index;
			const bool focused = effect ? gaining : row.index == listIndex_ &&
				(statusKeyFocus_ || hoverId_ == "detail:" + std::to_string(row.index));
			const bool disabled = selection && focused && !effect && !canRecover(index);
			const auto labelInk = disabled ? inactiveInk : muted;
			if (focused)
			{
				const auto focus = !selection ? RowFocus::Party : disabled ? RowFocus::Disabled : RowFocus::Recovery;
				drawRowFocus(target,row.bounds(),focus,flash);
			}
			const float portrait = resources_.status.portraitSize;
			const sf::FloatRect face{ { row.row.position.x, row.row.position.y + (row.row.size.y - portrait) * 0.5f }, { portrait, portrait } };
			if (!drawMemberPortrait(target,characters,member.id,face,disabled))
				drawText(target, resources_.font(), unknown, static_cast<unsigned>(resources_.fontSmall), face.position, muted);
			const float nameX = face.position.x + portrait + resources_.sectionGap;
			const float nameY = face.position.y + 8.f;
			const auto title = memberName(member.id) + (member.profile ? "    " + growthBalance(member) : "");
			unsigned titleSize = resources_.fontBody;
			while (titleSize > 15 && textWidth(resources_.font(),title,titleSize) > resources_.status.nameWidth-12.f) --titleSize;
			drawLeftText(target, resources_.font(), title, titleSize,
				{{nameX,nameY},{resources_.status.nameWidth-12.f,36.f}}, disabled ? inactiveInk : focused ? gold : ink);
			drawText(target, resources_.font(), ellipsis(resources_.font(), classLabel(member), static_cast<unsigned>(resources_.fontSmall), resources_.status.nameWidth),
				static_cast<unsigned>(resources_.fontSmall), { nameX, nameY + 40.f }, labelInk);
			const float gaugesX = nameX + resources_.status.nameWidth;
			constexpr float gaugeGap = 18.f;
			const float right = row.row.position.x + row.row.size.x;
			const float slot = std::max(0.f, right - gaugesX + gaugeGap) / static_cast<float>(gauges);
			const float barW = std::max(0.f, slot - gaugeGap);
			const float gaugeY = row.row.position.y + (row.row.size.y - (resources_.fontSmall + resources_.status.gaugeHeight + 10.f)) * 0.5f;
			for (int i = 0; i < static_cast<int>(resources_.status.gauges.size()); ++i)
			{
				const auto& gauge = resources_.status.gauges[static_cast<std::size_t>(i)];
				const float x = gaugesX + static_cast<float>(i) * slot;
				int current = 0;
				int maximum = 0;
				const bool known = memberPool(member, gauge.id, current, maximum);
				const bool mana = gauge.id == "mp";
				const int delta = mana ? (gaining ? effect->mpGain : 0) - (paying ? effect->spent : 0)
					: gaining && gauge.id == "hp" ? effect->hpGain : 0;
				const auto gainColor = mana ? healMana : healGain;
				const float displayed = current - delta * remaining;
				if (delta)
				{
					current = static_cast<int>(std::lround(displayed));
					drawHealChange(target,resources_.font(),{{x,row.row.position.y},{barW,0.f}},delta,
						effect->elapsed / HealSelection::duration,gainColor);
				}
				const bool capped = known && gauge.id == "exp" && !maximum;
				const auto value = capped ? statusText("growth.expMax") : poolText(known, current, maximum);
				drawText(target, resources_.font(), gauge.label, static_cast<unsigned>(resources_.fontSmall), { x, gaugeY }, labelInk);
				const float valueW = textWidth(resources_.font(), value, static_cast<unsigned>(resources_.fontSmall));
				const auto valueInk = disabled || !known ? labelInk : delta > 0 ? gainColor : ink;
				drawText(target, resources_.font(), value, static_cast<unsigned>(resources_.fontSmall),
					{ x + std::max(0.f, barW - valueW), gaugeY }, valueInk);
				if (barW > 0.f)
				{
					const sf::FloatRect bar{ { x, gaugeY + resources_.fontSmall + 6.f }, { barW, resources_.status.gaugeHeight } };
					sf::RectangleShape back(bar.size);
					back.setPosition(snap(bar.position));
					back.setFillColor(resources_.color("gaugeBack").sf());
					target.draw(back);
					const float ratio = delta && maximum > 0 ? std::clamp(displayed / maximum,0.f,1.f) :
						capped ? 1.f : gaugeRatio(known, current, maximum);
					if (ratio > 0.f)
					{
						const auto color = disabled ? inactiveBar : delta > 0 ? gainColor : resources_.color(gauge.color).sf();
						const sf::FloatRect fill{ snap(bar.position), { bar.size.x * ratio, bar.size.y } };
						if (delta > 0 && flash > 0.f)
						{
							auto glow = gainColor;
							glow.a = static_cast<std::uint8_t>(95.f * flash);
							const sf::Vector2f edge{0.f,8.f};
							drawGradient(target,{fill.position-edge,{fill.size.x,edge.y}},sf::Color::Transparent,glow);
							drawGradient(target,{fill.position+sf::Vector2f{0.f,fill.size.y},{fill.size.x,edge.y}},glow,sf::Color::Transparent);
						}
						drawGradient(target, fill, color, color * resources_.fieldStyle.gaugeBottom);
						drawGradient(target, { fill.position, { fill.size.x, std::min(fill.size.y, resources_.ruleWidth) } },
							resources_.fieldStyle.gaugeHighlight, sf::Color::Transparent);
					}
				}
			}
			if (gaining) drawHealSparkles(target,row.row,effect->elapsed);
		}
		if (item || heal)
		{
			std::string info;
			if (item)
			{
				const auto owned = tokenFill(localizedText("ui.inventory.labels.owned"),
					{{"count",std::to_string(bag_.count(item->id))}});
				info = owned + "     ·     " + itemEffect(*item);
			}
			else
			{
				const int displayedMp = caster->mp + (effect ? static_cast<int>(std::lround(effect->spent * remaining)) : 0);
				info = memberName(caster->id) + "    MP " + std::to_string(displayedMp) + "/" +
					std::to_string(caster->maxMp) + "     ·     " + statusText("growth.cost") + " " + std::to_string(heal->cost);
			}
			drawLeftText(target,resources_.font(),info,resources_.fontSmall,
				{{panel.position.x + resources_.padding,layout.footer.position.y},
				{panel.size.x - layout.footer.size.x - resources_.padding*3,layout.footer.size.y}},ink);
		}
		drawFooter(layout.footer, labelOf(resources_.status.labels, "back"), "pageBack");
		return;
	}

	const auto* member = statusMember();
	const auto name = member ? memberName(member->id) : unknown;
	drawHeading(target,panel,statusText("overview"));
	const auto layout = statusDetailLayout(panel);
	const float headerY = panel.position.y + resources_.padding + resources_.titleHeight + resources_.titleGap;
	const float portrait = resources_.status.detailPortrait;
	const sf::FloatRect face{ { panel.position.x + resources_.padding, headerY }, { portrait, portrait } };
	if (!member || !paintPortrait(member->id, face))
		drawText(target, resources_.font(), unknown, static_cast<unsigned>(resources_.fontSmall), face.position, muted);
	if (member)
	{
		const auto& ui=resources_;
		const auto& font=ui.font();
		const auto rules=battleTactics().rules;
		const TraitSlots fallback;
		const auto& profile=rules ? rules->traits.slots(member->id) : fallback;
		const float left=face.position.x+portrait+ui.sectionGap;
		const float right=party_.size()>1 ? layout.switchMember.position.x-ui.sectionGap : panel.position.x+panel.size.x-ui.padding;
		const float nameWidth = (right-left)*.46f;
		const float gaugeX=left+nameWidth+ui.sectionGap;
		const float width=right-gaugeX;
		const auto element = rules ? rules->elements.actorElement(member->id) : "";
		const float titleWidth=element.empty() ? nameWidth : nameWidth-162.f;
		drawLeftText(target,font,name,ui.fontHeading,{{left,headerY},{titleWidth,42.f}},ink);
		if (!element.empty())
		{
			const float mark=left+std::min(titleWidth,textWidth(font,name,ui.fontHeading))+38.f;
			statusSymbol(target,ui,element,{mark,headerY+22.f},34.f);
			const auto sym=ui.status.symbols.find(element);
			drawLeftText(target,font,elementName(element),ui.fontSmall,
				{{mark+24.f,headerY},{nameWidth+left-mark-24.f,42.f}},sym==ui.status.symbols.end()?gold:sym->second.tint);
		}
		auto subheading = profile.race.empty() ? std::string{} : localizedText("race."+profile.race+".name",profile.race);
		if (member->profile) subheading += (subheading.empty() ? "" : "     ") + growthBalance(*member);
		drawLeftText(target,font,subheading,ui.fontHint,{{left,headerY+43.f},{nameWidth,31.f}},muted);
		auto classes=classLabel(*member);
		for (const auto& job : profile.additionalClasses)
			if (job!=member->classId) classes+=" · "+localizedText("class."+job+".name",job);
		drawLeftText(target,font,classes,ui.fontSmall,{{left,headerY+75.f},{nameWidth,38.f}},gold);
		const float step=portrait/static_cast<float>(ui.status.gauges.size());
		float y=headerY;
		for (const auto& gauge : ui.status.gauges)
		{
			int current=0,maximum=0;
			const bool known=memberPool(*member,gauge.id,current,maximum);
			const bool capped = known && gauge.id == "exp" && !maximum;
			const auto value = capped ? statusText("growth.expMax") : poolText(known,current,maximum);
			const auto color=ui.color(gauge.color).sf();
			const float barHeight = std::min(ui.status.gaugeHeight,step*.21f);
			const float lineHeight = step - barHeight - 5.f;
			const auto size = step < 48.f ? ui.fontHint : ui.fontSmall;
			const float w=textWidth(font,value,size)+4.f;
			drawLeftText(target,font,gauge.label,size,{{gaugeX,y},{width-w,lineHeight}},color);
			drawLeftText(target,font,value,size,{{right-w,y},{w,lineHeight}},ink);
			sf::FloatRect bar{{gaugeX,y+lineHeight+1.f},{width,barHeight}};
			const auto bg=ui.color("gaugeBack").sf();
			drawGradient(target,bar,bg,bg);
			bar.size.x*=capped ? 1.f : gaugeRatio(known,current,maximum);
			if (bar.size.x>0) drawGradient(target,bar,color,color*ui.fieldStyle.gaugeBottom);
			y+=step;
		}
		if (party_.size()>1)
		{
			const auto& next=party_[(listIndex_+1)%party_.size()];
			const auto box=layout.switchMember;
			drawPanel(target,ui,"button",box);
			wash("switchMember",box);
			const float size=std::min(58.f,box.size.y-48.f);
			paintPortrait(next.id,{{box.position.x+(box.size.x-size)*.5f,headerY+12.f},{size,size}});
			drawCenteredText(target,font,ellipsis(font,memberName(next.id)+" →",ui.fontHint,box.size.x-12.f),ui.fontHint,
				{{box.position.x,headerY+box.size.y-36.f},{box.size.x,30.f}},gold);
		}
	}
	for (int i = 0; i < static_cast<int>(layout.tabs.size()); ++i)
	{
		const auto& tab = resources_.status.tabs[static_cast<std::size_t>(i)];
		const bool selected = i == statusTab_;
		drawPanel(target, resources_, selected ? "selected" : "button", layout.tabs[static_cast<std::size_t>(i)]);
		if (!selected) wash("stab:" + std::to_string(i), layout.tabs[static_cast<std::size_t>(i)]);
		const auto& rect = layout.tabs[static_cast<std::size_t>(i)];
		const auto color=selected ? onSelect : ink;
		const auto mark=rect.position+rect.size*.5f-sf::Vector2f{textWidth(resources_.font(),tab.label,resources_.fontSmall)*.5f+12.f,0.f};
		statusSymbol(target,resources_,tab.id,mark,28.f);
		drawCenteredText(target,resources_.font(),tab.label,resources_.fontSmall,
			{rect.position+sf::Vector2f{20.f,0.f},rect.size},color);
	}

	const std::string tabId = statusTab_ >= 0 && statusTab_ < static_cast<int>(resources_.status.tabs.size())
		? resources_.status.tabs[static_cast<std::size_t>(statusTab_)].id : std::string{};
	const float contentX = panel.position.x + resources_.padding;
	const auto orderRow = [&](int index, sf::FloatRect rect) {
		const bool picked = orderEdit_ && orderEdit_->picked == index;
		const bool selected = orderEdit_ ? picked || index == orderEdit_->cursor || index == orderEdit_->moved
			: index == skillIndex_;
		if (selected) drawPanel(target,resources_,"selected",rect);
		else wash("skill:"+std::to_string(index),rect);
		if (orderEdit_)
		{
			drawCenteredText(target,resources_.font(),std::to_string(index+1),resources_.fontHint,
				{{rect.position.x+6.f,rect.position.y},{36.f,rect.size.y}},selected ? gold : muted);
			if (picked) drawUiStar(target,{rect.position.x+rect.size.x-10.f,rect.getCenter().y},6.f,gold);
			rect.position.x += 34.f;
			rect.size.x -= 34.f;
		}
		return std::pair{rect,selected};
	};
	if (!member)
		drawText(target, resources_.font(), labelOf(resources_.status.labels, "empty"), static_cast<unsigned>(resources_.fontBody), { contentX, layout.contentTop }, muted);
	else if (tabId == "growth")
	{
		const auto& ui = resources_;
		const auto& font = ui.font();
		const auto& options = layout.growth;
		const auto rules = battleTactics().rules;
		const auto nameOf = [&](const GrowthOption& item) {
			return item.trait ? localizedText("trait."+item.id+".name", item.id) : skillDisplayName(item.id);
		};
		drawPanel(target,ui,"inset",layout.skills);
		drawPanel(target,ui,"inset",layout.info);
		auto header = layout.skillHeader;
		if (layout.orderButton.size.x > 0.f) header.size.x -= layout.orderButton.size.x + ui.buttonGap;
		drawListLabel(target,ui,header,statusText("growth.points"),gold,
			std::to_string(member->growth.sp) + " SP",gold);
		drawOrderButton(target,layout.orderButton);
		drawRule(target,ui,layout.skillHeader.position.x,layout.skillHeader.position.x+layout.skillHeader.size.x,
			layout.skillHeader.position.y+50.f);
		for (int i = 0; i < static_cast<int>(layout.skillRows.size()); ++i)
		{
			const int index = skillScroll_ + i;
			const auto& item = options.at(index);
			const auto [textRect,selected] = orderRow(index,layout.skillRows[i]);
			const auto rank = tokenFill(statusText("skillLevel"), {{"level", std::to_string(item.level)},
				{"max",std::to_string(item.maximum)}});
			const auto label = statusText(item.trait ? "growth.trait" : "growth.skill") + "    " + nameOf(item);
			drawListLabel(target,ui,textRect,label,selected ? onSelect : ink,rank,item.level == item.maximum ? gold : muted);
		}
		if (options.size() > layout.skillRows.size() && !layout.skillRows.empty())
		{
			const float top = layout.skillRows.front().position.y;
			const float step = (layout.skillRows.back().position.y + layout.skillRows.back().size.y - top) / options.size();
			sf::RectangleShape thumb({4.f,step * layout.skillRows.size()});
			thumb.setFillColor(gold);
			thumb.setPosition({layout.skills.position.x+layout.skills.size.x-9.f, top+step*skillScroll_});
			target.draw(thumb);
		}
		if (options.empty())
			drawCenteredText(target,font,statusText("growth.empty"),ui.fontSmall,layout.info,muted);
		else
		{
			const auto& item = options.at(orderEdit_ && orderEdit_->picked>=0 ? orderEdit_->picked : skillIndex_);
			const float x = layout.info.position.x + 24.f, w = layout.info.size.x - 48.f;
			float y = layout.info.position.y + 18.f;
			statusSymbol(target,ui,item.trait ? item.id : "skills",{x+18.f,y+22.f},36.f);
			drawLeftText(target,font,nameOf(item),ui.fontHeading,{{x+48.f,y},{w-48.f,44.f}},ink);
			y += 58.f;
			const float block = (layout.equip.position.y - y - 8.f) * .5f;
			for (int offset = 0; offset <= 1 && item.level + offset <= item.maximum; ++offset)
			{
				const int level = item.level + offset;
				const float bottom = y + block;
				drawRule(target,ui,x,x+w,y);
				drawLeftText(target,font,tokenFill(statusText(offset ? "growth.next" : "growth.now"),
					{{"level",std::to_string(level)}}),ui.fontSmall,{{x,y+5.f},{w,38.f}},offset ? gold : muted);
				y += 48.f;
				std::string detail;
				if (item.trait)
				{
					const auto& traits = rules->traits;
					const auto& definition = traits.atLevel(item.id,level);
					detail = traitText(item.id, definition);
					if (definition.trigger == TraitTrigger::TurnStart)
					{
						auto unit = statusUnit(*member);
						for (auto& slot : unit.traits) if (slot.id == item.id) slot.level = level;
						std::string amounts;
						for (bool mp : {false,true})
						{
							if (mp ? !(definition.mpPercent || definition.mpBoost) : !definition.hpPercent) continue;
							if (!amounts.empty()) amounts += "    ·    ";
							amounts += statusText(mp ? "combat.mpRegen" : "combat.hpRegen") +
								" +" + std::to_string(traits.recovery(unit,mp).amount());
						}
						const float width = std::min(w*.67f, textWidth(font,amounts,ui.fontHint)+4.f);
						drawLeftText(target,font,amounts,ui.fontHint,{{x+w-width,y-43.f},{width,38.f}},offset ? gold : ink);
					}
				}
				else
				{
					const auto& def = *skillAtLevel(item.id,level);
					const bool heal = def.effect == SkillEffect::Heal;
					std::string stats;
					if (heal || def.effect == SkillEffect::Spell || def.effect == SkillEffect::Strike || def.effect == SkillEffect::Shield)
					{
						std::int64_t power = def.power;
						if (rules)
						{
							const auto action = rules->skill(def);
							power = heal ? action.healingPower(statusUnit(*member)) :
								def.effect == SkillEffect::Shield ? action.shieldPower(statusUnit(*member)) : action.power;
						}
						stats = statusText(heal ? "growth.healing" : "growth.power") + " " + std::to_string(power) + "    ·    ";
					}
					stats += statusText("growth.cost")+" "+std::to_string(def.cost)+"    ·    "+
						statusText("growth.range")+" "+skillRangeText(def)+"    ·    "+
						statusText("growth.radius")+" "+std::to_string(def.radius);
					drawLeftText(target,font,stats,ui.fontSmall,{{x,y},{w,32.f}},offset ? gold : ink);
					y += 38.f;
					detail = skillEffectText(def);
				}
				for (const auto& line : wrapText(font,detail,ui.fontSmall,w,true))
				{
					if (y+ui.fontSmall > bottom-4.f) break;
					drawText(target,font,line,ui.fontSmall,{x,y},item.trait ? ink : muted);
					y += ui.fontSmall*ui.lineHeight;
				}
				y = bottom;
			}
			if (!orderEdit_)
			{
				const bool allowed = item.canUpgrade(member->growth);
				const auto caption = tokenFill(statusText(item.level == item.maximum ? "growth.max" :
					allowed ? "growth.spend" : "growth.need"), {{"cost",std::to_string(item.cost())}});
				if (allowed) drawFooter(layout.equip,caption,"upgrade",true);
				else drawCenteredText(target,font,caption,ui.fontSmall,layout.equip,muted);
			}
		}
	}
	else if (tabId == "skills")
	{
		drawPanel(target, resources_, "inset", layout.skills);
		drawPanel(target, resources_, "inset", layout.info);
		const auto& entries = layout.skillIds;
		const int equipped = static_cast<int>(layout.equipped.size());
		const auto slotOf = [&](const std::string& id) {
			const auto it = std::find(layout.equipped.begin(),layout.equipped.end(),id);
			return it == layout.equipped.end() ? 0 : static_cast<int>(it-layout.equipped.begin())+1;
		};
		const bool swapping = !replacingWith_.empty();
		const auto header = swapping ? statusText(openingRequired_ ? "requiredSkill" : "replaceWith")
			: tokenFill(statusText("loadout"), {{"count", std::to_string(equipped)}, {"max", std::to_string(maxEquippedSkills())}});
		const auto total = swapping ? skillDisplayName(replacingWith_)
			: tokenFill(statusText("learned"), {{"count",std::to_string(entries.size())}});
		if (layout.orderButton.size.x>0.f)
		{
			const auto& font = resources_.font();
			auto title = layout.skillHeader;
			title.position.x += resources_.rowInset;
			const float right = layout.orderButton.position.x-resources_.buttonGap;
			const float totalWidth = textWidth(font,total,resources_.fontHint)+3.f;
			title.size.x = right-totalWidth-title.position.x-resources_.buttonGap;
			unsigned size = resources_.fontSmall;
			while (size>16 && textWidth(font,header,size)>title.size.x) --size;
			drawLeftText(target,font,header,size,title,gold);
			drawLeftText(target,font,total,resources_.fontHint,
				{{right-totalWidth,title.position.y},{totalWidth,title.size.y}},muted);
			drawOrderButton(target,layout.orderButton);
		}
		else drawListLabel(target,resources_,layout.skillHeader,header,gold,total,swapping ? gold : muted);
		drawRule(target,resources_,layout.skillHeader.position.x,layout.skillHeader.position.x+layout.skillHeader.size.x,layout.skillHeader.position.y+50.f);
		if (entries.empty())
			drawText(target,resources_.font(),labelOf(resources_.status.labels,"emptySkills"),resources_.fontSmall,
				layout.info.position+sf::Vector2f{24.f,24.f},muted);
		for (int i = 0; i < static_cast<int>(layout.skillRows.size()); ++i)
		{
			const int index = skillScroll_ + i;
			const auto [rect,selected] = orderRow(index,layout.skillRows[i]);
			const auto& skillId = entries[static_cast<std::size_t>(index)];
			const int slot = slotOf(skillId);
			const std::string prefix = orderEdit_ ? "" : slot ? std::to_string(slot) + "   " : "–   ";
			const auto* skill = actorSkill(member->id, skillId, member->growth);
			const auto skillName = skillDisplayName(skillId);
			const auto cost = skill ? skillCostText(*skill) : unknown;
			const auto details = skillLevelText(member->id, skillId, member->growth) + "    " + cost;
			drawListLabel(target, resources_, rect, prefix+skillName, selected ? onSelect : slot ? ink : muted,
				details, resources_.color("mp").sf());
		}
		if (entries.size() > layout.skillRows.size() && !layout.skillRows.empty())
		{
			const auto top = layout.skillRows.front().position.y;
			const auto height = layout.skillRows.back().position.y + layout.skillRows.back().size.y - top;
			const float step = height / static_cast<float>(entries.size());
			sf::RectangleShape thumb({4.f,step * layout.skillRows.size()});
			thumb.setFillColor(gold);
			thumb.setPosition({layout.skills.position.x+layout.skills.size.x-9.f,top+step*skillScroll_});
			target.draw(thumb);
		}
		if (!entries.empty())
		{
			const int index = orderEdit_ && orderEdit_->picked >= 0 ? orderEdit_->picked
				: std::clamp(skillIndex_, 0, static_cast<int>(entries.size()) - 1);
			const auto& skillId = entries[static_cast<std::size_t>(index)];
			const int slotNumber = slotOf(skillId);
			if (!orderEdit_)
			{
				const auto command = swapping ? "confirmSwap" : slotNumber ? "unequip" :
					equipped == maxEquippedSkills() ? "swap" : "equip";
				const bool usable = layout.fieldUse.size.x > 0;
				if (usable) drawFooter(layout.fieldUse,statusText("fieldUse"),"fieldUse",true);
				drawFooter(layout.equip,statusText(command),"equip",!usable);
			}
			const auto* skill = actorSkill(member->id, skillId, member->growth);
			float lineY = layout.info.position.y + 20.f;
			const float textX = layout.info.position.x + 24.f;
			const float textW = std::max(40.f, layout.info.size.x - 48.f);
			if (!skill)
				drawText(target, resources_.font(), unknown, static_cast<unsigned>(resources_.fontBody), { textX, lineY }, muted);
			else
			{
				const auto slot = slotNumber ? tokenFill(statusText("slot"),{{"slot",std::to_string(slotNumber)}}) : statusText("reserve");
				const auto slotWidth = textWidth(resources_.font(),slot,resources_.fontSmall) + 4.f;
				drawLeftText(target,resources_.font(),slot,resources_.fontSmall,{{textX+textW-slotWidth,lineY},{slotWidth,42.f}},slotNumber ? gold : muted);
				drawLeftText(target,resources_.font(),skillDisplayName(skillId),resources_.fontHeading,{{textX,lineY},{textW-slotWidth-10.f,42.f}},ink);
				lineY += 52.f;
				auto primary = skill->primary;
				const auto rules = battleTactics().rules;
				if (rules && skill->effect == SkillEffect::Heal)
					primary = rules->skill(*skill).healPerMagic ? PrimaryStat::Intelligence
						: rules->skill(*skill).healPerWil ? PrimaryStat::Willpower : PrimaryStat::None;
				const auto element = rules ? rules->elements.skillElement(skillId) : "";
				if (rules && rules->elements.enabled)
				{
					const auto& table = rules->elements;
					auto label = elementName(element);
					if (!element.empty())
					{
						statusSymbol(target,resources_,element,{textX+14.f,lineY+16.f},28.f);
						if (element == table.actorElement(member->id) && table.sameElement != 100)
							label += "   ·   " + localizedText("battle.element.match") + " " + multiplier(table.sameElement);
					}
					drawText(target,resources_.font(),label,resources_.fontSmall,{textX+(element.empty()?0.f:38.f),lineY},gold);
					lineY += resources_.fontSmall * resources_.lineHeight;
				}
				const std::string lines[] = {
					fill(labelOf(resources_.status.labels, "costLine"), { { "resource", gaugeLabel("mp") }, { "cost", std::to_string(skill->cost) } }),
					fill(labelOf(resources_.status.labels, "rangeLine"), { { "range", skillRangeText(*skill) } }),
					fill(labelOf(resources_.status.labels, "primaryLine"), { { "stat", primaryLabel(primary) } })
				};
				for (const auto& line : lines)
				{
					drawText(target, resources_.font(), line, static_cast<unsigned>(resources_.fontSmall), { textX, lineY }, muted);
					lineY += resources_.fontSmall * resources_.lineHeight;
				}
				lineY += 12.f;
				const float bottom = layout.equip.position.y - 8.f;
				for (const auto& line : wrapText(resources_.font(), skillEffectText(*skill), static_cast<unsigned>(resources_.fontSmall), textW))
				{
					if (lineY + resources_.fontSmall > bottom) break;
					drawText(target, resources_.font(), line, static_cast<unsigned>(resources_.fontSmall), { textX, lineY }, ink);
					lineY += resources_.fontSmall * resources_.lineHeight;
				}
				if (rules && rules->elements.enabled && !element.empty())
				{
					lineY += 12.f;
					for (const bool weakness : {true,false})
					{
						std::string names;
						for (const auto& [id, percent] : rules->elements.chart.at(element))
							if (weakness ? percent > 100 : percent < 100)
								names += (names.empty() ? "" : " · ") + elementName(id) + " " + multiplier(percent);
						if (names.empty() || lineY+32.f > bottom) continue;
						const auto row = localizedText(weakness ? "battle.element.weak" : "battle.element.resist") + "    " + names;
						unsigned size = resources_.fontHint;
						while (size>14 && textWidth(resources_.font(),row,size)>textW) --size;
						drawLeftText(target,resources_.font(), row,size, {{textX,lineY},{textW,32.f}}, weakness?gold:muted);
						lineY += 34.f;
					}
				}
			}
		}
	}
	else if (tabId == "gear")
	{
		const auto& gear=statusEntries();
		drawPanel(target,resources_,"inset",layout.skills);
		drawPanel(target,resources_,"inset",layout.info);
		if (gear.empty()) drawText(target,resources_.font(),labelOf(resources_.status.labels,"emptyGear"),
			resources_.fontSmall,layout.skills.position+sf::Vector2f{24.f,24.f},muted);
		for (std::size_t i=0;i<layout.skillRows.size();++i)
		{
			const int index=skillScroll_+static_cast<int>(i);
			const auto prefix="gear."+gear[index]+".";
			const auto* item = catalog_ && !previewLoaded_ && !catalog_->items().empty() ? &catalog_->get(gear[index]) : nullptr;
			const auto name = item ? localizedText("item."+item->id+".name") : statusText(prefix+"name");
			const auto slot = item ? localizedText("ui.inventory.slot."+item->slot) : statusText(prefix+"slot");
			const auto description = item ? localizedText("item."+item->id+".description") : statusText(prefix+"description");
			const auto rect=layout.skillRows[i];
			const bool active=index==skillIndex_;
			if (active) drawPanel(target,resources_,"selected",rect);
			else wash("skill:"+std::to_string(index),rect);
			drawListLabel(target,resources_,rect,name,active?onSelect:ink,slot,active?onSelect:muted,item ? item->icon : "");
			if (!active) continue;
			auto pos=layout.info.position+sf::Vector2f{24.f,24.f};
			drawText(target,resources_.font(),name,resources_.fontHeading,pos,gold);
			pos.y+=62.f;
			if (item)
			{
				drawText(target,resources_.font(),itemEffect(*item),resources_.fontSmall,pos,gold);
				pos.y+=resources_.fontSmall*resources_.lineHeight;
			}
			for (const auto& line : wrapText(resources_.font(),description,resources_.fontSmall,layout.info.size.x-48.f,true))
			{
				drawText(target,resources_.font(),line,resources_.fontSmall,pos,ink);
				pos.y+=resources_.fontSmall*resources_.lineHeight;
			}
		}
	}
	else drawOverview(target,*member,layout);
	const auto footer=layout.footer;
	drawRule(target,resources_,contentX,footer.position.x+footer.size.x,footer.position.y-12.f);
	if (orderEdit_)
	{
		const auto& edit = *orderEdit_;
		const int index = edit.picked >= 0 ? edit.picked : edit.moved;
		auto message = statusText(!edit.skills.empty() ? "skills.pick" : !edit.growth.empty() ? "growth.pick" : "traitPick");
		float left = contentX;
		if (index >= 0)
		{
			const auto& id = !edit.skills.empty() ? edit.skills[index] :
				!edit.growth.empty() ? edit.growth[index].id : edit.traits[index].id;
			const bool trait = !edit.traits.empty() || (!edit.growth.empty() && edit.growth[index].trait);
			const auto name = trait ? localizedText("trait."+id+".name",id) : skillDisplayName(id);
			statusSymbol(target,resources_,trait ? id : "skills",{left+15.f,footer.getCenter().y},30.f);
			left += 39.f;
			message = fill(statusText(edit.picked>=0?"traitPlace":"traitMoved"),
				{{"name",name},{"position",std::to_string(index+1)}});
		}
		drawLeftText(target,resources_.font(),message,resources_.fontHint,
			{{left,footer.position.y},{layout.orderCancel.position.x-left-resources_.buttonGap,footer.size.y}},index>=0?gold:ink);
		drawFooter(layout.orderCancel,statusText("traitCancel"),"traitCancel");
		drawFooter(layout.orderDone,statusText("traitDone"),"traitDone",edit.cursor<0 || edit.cursor==edit.count());
		return;
	}
	std::string hint;
	if (party_.size()>1 && tabId != "growth")
		hint=fill(statusText("nextMember"),{{"key",resources_.status.switchKey}})+"        ";
	if (statusTabIs("stats") && !layout.help.starts_with("basic:"))
		hint+=statusText("pin")+"        "+fill(statusText("unpin"),{{"key",keys.binding(KeyAction::Cancel)==sf::Keyboard::Key::Escape ? "Esc" : KeyManager::keyName(keys.binding(KeyAction::Cancel))}});
	if (statusSkillsTab() && layout.equip.size.x > 0)
	{
		if (!replacingWith_.empty()) hint = statusText("chooseSwap");
		else
		{
			hint += fill(statusText("equipHint"),{{"key",KeyManager::keyName(keys.binding(KeyAction::Interact))}});
			if (layout.orderButton.size.x > 0)
				hint += "        " + fill(statusText("orderHint"),{{"key",KeyManager::keyName(keys.binding(KeyAction::BattleCommandNext))}});
		}
	}
	if (!hint.empty())
		drawLeftText(target,resources_.font(),hint,resources_.fontHint,{{contentX,footer.position.y},
			{footer.position.x-contentX-15.f,footer.size.y}},muted);
	if (!openingRequired_) drawFooter(footer,replacingWith_.empty() ? labelOf(resources_.status.labels,"toList") : statusText("cancelSwap"),"toList");
}
}
