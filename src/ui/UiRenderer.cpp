#include "FieldMenu.hpp"
#include "../model/Localization.hpp"
#include "../battle/SkillNames.hpp"
#include "../field/FieldView.hpp"
#include "../manager/CharacterManager.hpp"
#include "../manager/MapManger.hpp"
#include "../model/Character.hpp"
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
sf::Text& shapedText(const sf::Font& font, const std::string& text, unsigned size)
{
	static std::unordered_map<std::string, sf::Text> cache;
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

std::vector<std::string> wrapText(const sf::Font& font, const std::string& text, unsigned size, float width)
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
			lines.push_back(line);
			line.clear();
		}
		line += point;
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

void drawPanel(sf::RenderTarget& target, const UiResources& resources, const std::string& id, sf::FloatRect rect)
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
	return UiScreen::Closed;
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
	if (id == "st") { current = member.st; maximum = member.maxSt; return true; }
	if (id == "mp") { current = member.mp; maximum = member.maxMp; return true; }
	return false;
}
}

void FieldMenu::draw(sf::RenderTarget& target, const MapManger& maps, CharacterManager& characters, const std::string& playerId, bool paintMenuFocus) const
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
	const auto onSelect = resources_.color("onSelect").sf();
	auto wash = [&](const std::string& id, sf::FloatRect rect) {
		if (hoverId_ != id) return;
		sf::RectangleShape mark({ snap(rect.size.x), snap(rect.size.y) });
		mark.setPosition(snap(rect.position));
		mark.setFillColor(resources_.color("hover").sf());
		target.draw(mark);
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
		for (const auto& item : resources_.menuItems)
			if (pageOf(item.id) == screen_) return item.label;
		return resources_.menuTitle;
	};
	auto drawBack = [&](sf::FloatRect panel) {
		const sf::FloatRect button{ { panel.position.x + panel.size.x - resources_.padding - resources_.backSize.x, panel.position.y + resources_.padding }, resources_.backSize };
		drawPanel(target, resources_, "key", button);
		wash("back", button);
		const auto label = keyHints_ ? cancelLabel_ : labelOf(resources_.labels, "close");
		const auto width = textWidth(resources_.font(), label, static_cast<unsigned>(resources_.fontHint));
		drawText(target, resources_.font(), label, static_cast<unsigned>(resources_.fontHint),
			{ button.position.x + (button.size.x - width) * 0.5f, button.position.y + 12.f }, gold);
	};

	if (screen_ == UiScreen::Menu)
	{
		const auto& geom = menuGeom();
		drawPanel(target, resources_, "window", geom.panel);
		drawText(target, resources_.font(), resources_.menuTitle, static_cast<unsigned>(resources_.fontTitle),
			{ geom.panel.position.x + resources_.padding, geom.panel.position.y + resources_.padding }, gold);
		sf::RectangleShape rule({ geom.panel.size.x - resources_.padding * 2.f, resources_.ruleWidth });
		rule.setPosition(snap({ geom.panel.position.x + resources_.padding, geom.panel.position.y + resources_.padding + resources_.titleHeight }));
		rule.setFillColor(resources_.color("rule").sf());
		target.draw(rule);
		for (const auto& row : geom.rows)
		{
			if (row.rule)
			{
				sf::RectangleShape line({ row.rect.size.x, resources_.ruleWidth });
				line.setPosition(snap({ row.rect.position.x, row.rect.position.y - resources_.groupGap * 0.5f }));
				line.setFillColor(resources_.color("rule").sf());
				target.draw(line);
			}
			const UiMenuItem* item = nullptr;
			for (const auto& candidate : resources_.menuItems)
				if (candidate.id == row.id) item = &candidate;
			if (!item) continue;
			paintMenuRow(target, row.rect, *item, paintMenuFocus && row.id == selectedId_);
		}
		if (geom.hasFooter)
		{
			drawIcon(target, resources_, "location", { { geom.footer.position.x, geom.footer.position.y + 18.f }, { resources_.iconSize, resources_.iconSize } }, gold);
			const auto mapName = live.map.empty() ? labelOf(resources_.labels, "unknown") : live.map;
			drawText(target, resources_.font(), ellipsis(resources_.font(), mapName, static_cast<unsigned>(resources_.fontSmall), geom.footer.size.x - resources_.iconSize - resources_.iconGap),
				static_cast<unsigned>(resources_.fontSmall), { geom.footer.position.x + resources_.iconSize + resources_.iconGap, geom.footer.position.y + 22.f }, muted);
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
		drawText(target, resources_.font(), pageTitle(), static_cast<unsigned>(resources_.fontHeading),
			{ panel.position.x + resources_.padding, panel.position.y + resources_.padding }, gold);
		drawBack(panel);
		sf::RectangleShape rule({ panel.size.x - resources_.padding * 2.f, resources_.ruleWidth });
		rule.setPosition(snap({ panel.position.x + resources_.padding, panel.position.y + resources_.padding + resources_.titleHeight }));
		rule.setFillColor(resources_.color("rule").sf());
		target.draw(rule);
		if (live.preview)
			drawText(target, resources_.font(), labelOf(resources_.labels, "preview"), static_cast<unsigned>(resources_.fontHint),
				{ panel.position.x + resources_.padding + 220.f, panel.position.y + resources_.padding + 8.f }, muted);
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
				drawText(target, resources_.font(), resources_.inventory.tabs[static_cast<std::size_t>(i)].label, static_cast<unsigned>(resources_.fontSmall),
					{ tab.position.x + 24.f, tab.position.y + 20.f }, i == tabIndex_ ? onSelect : ink);
				x += 180.f + resources_.buttonGap;
			}
			const auto rows = [&] {
				std::vector<const UiItem*> list;
				if (resources_.inventory.tabs.empty() || !live.knownStats) return list;
				const auto& tab = resources_.inventory.tabs[static_cast<std::size_t>(std::clamp(tabIndex_, 0, static_cast<int>(resources_.inventory.tabs.size()) - 1))].id;
				for (const auto& item : live.items)
					if (item.tab == tab && item.count > 0) list.push_back(&item);
				return list;
			}();
			const float listY = body + resources_.buttonHeight + resources_.titleGap;
			if (rows.empty())
				drawText(target, resources_.font(), labelOf(resources_.inventory.labels, "empty"), static_cast<unsigned>(resources_.fontBody), { panel.position.x + resources_.padding, listY }, muted);
			for (int i = 0; i < resources_.inventory.rowsPerPage; ++i)
			{
				const int index = listScroll_ + i;
				if (index < 0 || index >= static_cast<int>(rows.size())) break;
				const sf::FloatRect row{ { panel.position.x + resources_.padding, listY + i * (resources_.rowHeight + resources_.rowGap) }, { resources_.inventory.listWidth, resources_.rowHeight } };
				if (index == listIndex_) drawPanel(target, resources_, "selected", row);
				const auto* item = rows[static_cast<std::size_t>(index)];
				drawIcon(target, resources_, item->icon, { { row.position.x + resources_.rowInset, row.position.y + 26.f }, { resources_.iconSize, resources_.iconSize } }, gold);
				const auto count = tokenFill(labelOf(resources_.inventory.labels, "quantity"), { { "count", std::to_string(item->count) } });
				const float countWidth = textWidth(resources_.font(), count, static_cast<unsigned>(resources_.fontSmall));
				drawText(target, resources_.font(), ellipsis(resources_.font(), item->name, static_cast<unsigned>(resources_.fontBody), row.size.x - countWidth - 120.f),
					static_cast<unsigned>(resources_.fontBody), { row.position.x + resources_.rowInset + resources_.iconSize + resources_.iconGap, row.position.y + 26.f }, index == listIndex_ ? onSelect : ink);
				drawText(target, resources_.font(), count, static_cast<unsigned>(resources_.fontSmall), { row.position.x + row.size.x - resources_.rowInset - countWidth, row.position.y + 30.f }, muted);
			}
			if (!rows.empty() && listIndex_ >= 0 && listIndex_ < static_cast<int>(rows.size()))
			{
				const auto* item = rows[static_cast<std::size_t>(listIndex_)];
				const float detailX = panel.position.x + resources_.padding + resources_.inventory.listWidth + resources_.sectionGap;
				const float detailW = panel.position.x + panel.size.x - resources_.padding - detailX;
				drawIcon(target, resources_, item->icon, { { detailX, listY }, { resources_.inventory.detailIconSize, resources_.inventory.detailIconSize } }, gold);
				drawText(target, resources_.font(), item->name, static_cast<unsigned>(resources_.fontHeading), { detailX, listY + resources_.inventory.detailIconSize + 16.f }, ink);
				float lineY = listY + resources_.inventory.detailIconSize + 64.f;
				for (const auto& line : wrapText(resources_.font(), item->description, static_cast<unsigned>(resources_.fontSmall), detailW))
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
				drawText(target, resources_.font(), actionLabel, static_cast<unsigned>(resources_.fontSmall), { action.position.x + 28.f, action.position.y + 20.f }, item->key ? muted : ink);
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
				drawText(target, resources_.font(), labelOf(labels, "empty"), static_cast<unsigned>(resources_.fontBody), { panel.position.x + resources_.padding, body }, muted);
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
					drawText(target, resources_.font(), item->name, static_cast<unsigned>(resources_.fontBody), { row.position.x + resources_.rowInset, row.position.y + 26.f }, index == listIndex_ ? onSelect : ink);
					if (item->equipped)
						drawText(target, resources_.font(), labelOf(resources_.inventory.labels, "equipped"), static_cast<unsigned>(resources_.fontSmall), { row.position.x + row.size.x - 160.f, row.position.y + 30.f }, gold);
				}
				else
					drawText(target, resources_.font(), live.records[static_cast<std::size_t>(index)].title, static_cast<unsigned>(resources_.fontBody), { row.position.x + resources_.rowInset, row.position.y + 26.f }, index == listIndex_ ? onSelect : ink);
			}
			if (equipment && listIndex_ >= 0 && listIndex_ < static_cast<int>(gear.size()))
			{
				const auto* item = gear[static_cast<std::size_t>(listIndex_)];
				const sf::FloatRect action{ { panel.position.x + panel.size.x - resources_.padding - 220.f, panel.position.y + panel.size.y - resources_.padding - resources_.buttonHeight }, { 220.f, resources_.buttonHeight } };
				drawPanel(target, resources_, "button", action);
				wash("action", action);
				const auto actionLabel = item->equipped ? labelOf(labels, "unequip") : (item->useLabel.empty() ? labelOf(labels, "equip") : item->useLabel);
				drawText(target, resources_.font(), actionLabel, static_cast<unsigned>(resources_.fontSmall), { action.position.x + 28.f, action.position.y + 20.f }, ink);
			}
			if (!equipment && listIndex_ >= 0 && listIndex_ < static_cast<int>(live.records.size()))
			{
				const auto& record = live.records[static_cast<std::size_t>(listIndex_)];
				const float textX = panel.position.x + resources_.padding + width + resources_.sectionGap;
				const float textW = panel.position.x + panel.size.x - resources_.padding - textX;
				const auto place = tokenFill(labelOf(labels, "chapter"), { { "chapter", std::to_string(live.chapter) }, { "map", live.map } });
				drawText(target, resources_.font(), place, static_cast<unsigned>(resources_.fontSmall), { textX, body }, gold);
				float lineY = body + 40.f;
				for (const auto& line : wrapText(resources_.font(), record.body, static_cast<unsigned>(resources_.fontSmall), textW))
				{
					drawText(target, resources_.font(), line, static_cast<unsigned>(resources_.fontSmall), { textX, lineY }, ink);
					lineY += resources_.fontSmall * resources_.lineHeight;
				}
				const bool held = !record.itemId.empty() && std::any_of(live.items.begin(), live.items.end(), [&](const UiItem& item) { return item.id == record.itemId && item.count > 0; });
				if (held)
				{
					std::string heldName = record.itemId;
					for (const auto& item : live.items)
						if (item.id == record.itemId) heldName = item.name;
					drawText(target, resources_.font(), tokenFill(labelOf(labels, "item"), { { "name", heldName } }), static_cast<unsigned>(resources_.fontSmall), { textX, lineY + 8.f }, gold);
				}
			}
		}
		else if (screen_ == UiScreen::SaveLoad)
		{
			if (!live.preview)
				drawText(target, resources_.font(), labelOf(resources_.saveLoad.labels, "offline"), static_cast<unsigned>(resources_.fontBody), { panel.position.x + resources_.padding, body }, muted);
			else
			{
				const auto slot = live.slot.used
					? tokenFill(labelOf(resources_.saveLoad.labels, "slot"), { { "number", "1" } })
					: labelOf(resources_.saveLoad.labels, "empty");
				drawText(target, resources_.font(), slot, static_cast<unsigned>(resources_.fontBody), { panel.position.x + resources_.padding, body }, ink);
				if (live.slot.used)
					drawText(target, resources_.font(), live.name, static_cast<unsigned>(resources_.fontSmall), { panel.position.x + resources_.padding, body + 48.f }, muted);
				drawText(target, resources_.font(), labelOf(resources_.saveLoad.labels, "temporary"), static_cast<unsigned>(resources_.fontHint), { panel.position.x + resources_.padding, body + 96.f }, muted);
				const sf::FloatRect save{ { panel.position.x + resources_.padding, panel.position.y + panel.size.y - resources_.padding - resources_.buttonHeight }, { 220.f, resources_.buttonHeight } };
				drawPanel(target, resources_, "button", save);
				wash("save", save);
				drawText(target, resources_.font(), labelOf(resources_.saveLoad.labels, "save"), static_cast<unsigned>(resources_.fontSmall), { save.position.x + 28.f, save.position.y + 20.f }, ink);
				if (live.slot.used)
				{
					const sf::FloatRect load{ { save.position.x + 232.f, save.position.y }, { 220.f, resources_.buttonHeight } };
					drawPanel(target, resources_, "button", load);
					wash("load", load);
					drawText(target, resources_.font(), labelOf(resources_.saveLoad.labels, "load"), static_cast<unsigned>(resources_.fontSmall), { load.position.x + 28.f, load.position.y + 20.f }, ink);
				}
			}
		}
		else if (screen_ == UiScreen::Settings)
		{
			drawText(target, resources_.font(), resources_.shadeLabel, static_cast<unsigned>(resources_.fontSmall), { panel.position.x + resources_.padding, body - 8.f }, muted);
			float x = panel.position.x + resources_.padding;
			const float buttons = body + 36.f;
			for (const auto& choice : resources_.shades)
			{
				const sf::FloatRect button{ { x, buttons }, { 180.f, resources_.buttonHeight } };
				drawPanel(target, resources_, choice.id == shadeId_ ? "selected" : "button", button);
				if (choice.id != shadeId_) wash("shade:" + choice.id, button);
				drawText(target, resources_.font(), choice.label, static_cast<unsigned>(resources_.fontSmall), { button.position.x + 28.f, button.position.y + 20.f }, choice.id == shadeId_ ? onSelect : ink);
				x += 192.f;
			}
			const sf::FloatRect hints{ { panel.position.x + resources_.padding, buttons + resources_.buttonHeight + resources_.sectionGap }, { panel.size.x - resources_.padding * 2.f, resources_.rowHeight } };
			drawPanel(target, resources_, "button", hints);
			wash("hints", hints);
			drawText(target, resources_.font(), resources_.keyHintLabel, static_cast<unsigned>(resources_.fontBody), { hints.position.x + resources_.rowInset, hints.position.y + 26.f }, ink);
			drawText(target, resources_.font(), keyHints_ ? resources_.keyHintOn : resources_.keyHintOff, static_cast<unsigned>(resources_.fontSmall),
				{ hints.position.x + hints.size.x - 120.f, hints.position.y + 30.f }, gold);
			for (const auto& hit : hits(live))
			{
				if (hit.id != "language") continue;
				const auto& rect = hit.rect;
				drawPanel(target, resources_, "button", rect);
				wash(hit.id, rect);
				drawText(target, resources_.font(), localizedText("ui.settings.language", "언어"), static_cast<unsigned>(resources_.fontBody),
					{ rect.position.x + resources_.rowInset, rect.position.y + 13.f }, ink);
				const auto name = std::string(pendingLanguage().name);
				const auto nameSize = static_cast<unsigned>(resources_.fontSmall);
				const auto nameWidth = textWidth(resources_.font(), name, nameSize);
				drawText(target, resources_.font(), name, nameSize,
					{ rect.position.x + rect.size.x - nameWidth - resources_.rowInset, rect.position.y + 18.f }, gold);
				const auto note = languageSaveFailed_ ? localizedText("ui.settings.languageSaveError", "언어를 저장하지 못했습니다.")
					: pendingLanguage().code != activeLanguage().code ? localizedText("ui.settings.languageRestart", "재시작 후 적용됩니다.")
					: localizedText("ui.settings.languageHint", "클릭 또는 Space로 변경");
				drawText(target, resources_.font(), note, static_cast<unsigned>(resources_.fontHint),
					{ rect.position.x + resources_.rowInset, rect.position.y + 52.f }, muted);
			}
		}
		}
	}

	if (confirm_)
	{
		const sf::FloatRect dialog{ { (resources_.canvas.x - 720.f) * 0.5f, (resources_.canvas.y - 320.f) * 0.5f }, { 720.f, 320.f } };
		drawPanel(target, resources_, "window", dialog);
		const auto message = labelOf(resources_.saveLoad.labels, confirmLoad_ ? "loadPrompt" : "overwritePrompt");
		drawText(target, resources_.font(), message, static_cast<unsigned>(resources_.fontBody), { dialog.position.x + resources_.padding, dialog.position.y + 80.f }, ink);
		const float y = dialog.position.y + dialog.size.y - resources_.padding - resources_.buttonHeight;
		const sf::FloatRect no{ { dialog.position.x + resources_.padding, y }, { 180.f, resources_.buttonHeight } };
		const sf::FloatRect yes{ { dialog.position.x + dialog.size.x - resources_.padding - 180.f, y }, { 180.f, resources_.buttonHeight } };
		drawPanel(target, resources_, "button", no);
		drawPanel(target, resources_, "button", yes);
		wash("no", no);
		wash("yes", yes);
		drawText(target, resources_.font(), labelOf(resources_.saveLoad.labels, "no"), static_cast<unsigned>(resources_.fontSmall), { no.position.x + 28.f, no.position.y + 20.f }, ink);
		drawText(target, resources_.font(), labelOf(resources_.saveLoad.labels, "yes"), static_cast<unsigned>(resources_.fontSmall), { yes.position.x + 28.f, yes.position.y + 20.f }, ink);
	}
	target.setView(previous);
}

void FieldMenu::paintMenuRow(sf::RenderTarget& target, sf::FloatRect rect, const UiMenuItem& item, bool selected) const
{
	const auto ink = resources_.color("ink").sf();
	const auto gold = resources_.color("gold").sf();
	const auto onSelect = resources_.color("onSelect").sf();
	if (selected) drawPanel(target, resources_, "selected", rect);
	const auto tint = selected ? onSelect : gold;
	float textX = rect.position.x + resources_.rowInset;
	if (resources_.marker == "diamond")
	{
		drawIcon(target, resources_, "diamond", { { textX, rect.position.y + (rect.size.y - resources_.iconSize) * 0.5f }, { resources_.iconSize, resources_.iconSize } }, tint);
		textX += resources_.iconSize + resources_.iconGap;
	}
	else if (resources_.marker == "icon")
	{
		drawIcon(target, resources_, item.icon, { { textX, rect.position.y + (rect.size.y - resources_.iconSize) * 0.5f }, { resources_.iconSize, resources_.iconSize } }, tint);
		textX += resources_.iconSize + resources_.iconGap;
	}
	if (!item.icon.empty() && resources_.marker != "icon")
	{
		drawIcon(target, resources_, item.icon, { { textX, rect.position.y + (rect.size.y - resources_.iconSize) * 0.5f }, { resources_.iconSize, resources_.iconSize } }, tint);
		textX += resources_.iconSize + resources_.iconGap;
	}
	float reserve = resources_.rowInset;
	std::string shortcut;
	if (keyHints_ && item.shortcut)
	{
		const auto named = resources_.keyLabels.find(*item.shortcut);
		shortcut = named == resources_.keyLabels.end() ? *item.shortcut : named->second;
		reserve += resources_.keySize.x + resources_.iconGap;
	}
	const float labelWidth = rect.position.x + rect.size.x - reserve - textX;
	drawText(target, resources_.font(), ellipsis(resources_.font(), item.label, static_cast<unsigned>(resources_.fontBody), labelWidth),
		static_cast<unsigned>(resources_.fontBody), { textX, rect.position.y + 26.f }, selected ? onSelect : ink);
	if (!shortcut.empty())
	{
		const sf::FloatRect key{ { rect.position.x + rect.size.x - resources_.rowInset - resources_.keySize.x, rect.position.y + (rect.size.y - resources_.keySize.y) * 0.5f }, resources_.keySize };
		drawPanel(target, resources_, "key", key);
		const auto width = textWidth(resources_.font(), shortcut, static_cast<unsigned>(resources_.fontHint));
		drawText(target, resources_.font(), shortcut, static_cast<unsigned>(resources_.fontHint),
			{ key.position.x + (key.size.x - width) * 0.5f, key.position.y + 8.f }, gold);
	}
}

void FieldMenu::drawMenuFocus(sf::RenderTarget& target) const
{
	if (!available() || screen_ != UiScreen::Menu || selectedId_.empty()) return;
	const UiMenuItem* item = nullptr;
	for (const auto& candidate : resources_.menuItems)
		if (candidate.id == selectedId_) item = &candidate;
	if (!item) return;
	const auto previous = target.getView();
	sf::View view;
	view.setSize(resources_.canvas);
	view.setCenter(resources_.canvas * 0.5f);
	view.setViewport(FieldViewTransform::fitViewport(target.getSize(), resources_.canvas));
	target.setView(view);
	for (const auto& row : menuGeom().rows)
		if (row.id == selectedId_)
			paintMenuRow(target, row.rect, *item, true);
	target.setView(previous);
}

void FieldMenu::drawStatus(sf::RenderTarget& target, CharacterManager& characters, sf::FloatRect panel) const
{
	const auto ink = resources_.color("ink").sf();
	const auto gold = resources_.color("gold").sf();
	const auto muted = resources_.color("muted").sf();
	const auto onSelect = resources_.color("onSelect").sf();
	const auto unknown = labelOf(resources_.labels, "unknown");
	auto wash = [&](const std::string& id, sf::FloatRect rect) {
		if (hoverId_ != id) return;
		sf::RectangleShape mark({ snap(rect.size.x), snap(rect.size.y) });
		mark.setPosition(snap(rect.position));
		mark.setFillColor(resources_.color("hover").sf());
		target.draw(mark);
	};
	auto drawClose = [&] {
		const sf::FloatRect button{ { panel.position.x + panel.size.x - resources_.padding - resources_.backSize.x, panel.position.y + resources_.padding }, resources_.backSize };
		drawPanel(target, resources_, "key", button);
		wash("back", button);
		const auto label = keyHints_ ? cancelLabel_ : labelOf(resources_.labels, "close");
		const auto width = textWidth(resources_.font(), label, static_cast<unsigned>(resources_.fontHint));
		drawText(target, resources_.font(), label, static_cast<unsigned>(resources_.fontHint),
			{ button.position.x + (button.size.x - width) * 0.5f, button.position.y + 12.f }, gold);
	};
	auto drawFooter = [&](sf::FloatRect rect, const std::string& label, const std::string& id) {
		drawPanel(target, resources_, "button", rect);
		wash(id, rect);
		drawCenteredText(target, resources_.font(), label, static_cast<unsigned>(resources_.fontSmall), rect, ink);
	};
	auto memberName = [&](const std::string& id) {
		if (!characters.contains(id)) return unknown;
		const auto& name = characters.character(id).name;
		return localizedText("character." + id + ".name", name.empty() ? unknown : name);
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
		const int frames = std::max(1, animation->frames);
		const int frameWidth = characters.config().frameWidth > 0 ? characters.config().frameWidth : static_cast<int>(texture.getSize().x) / frames;
		const int frameHeight = characters.config().frameHeight > 0 ? characters.config().frameHeight : static_cast<int>(texture.getSize().y);
		const int frameIndex = std::clamp(resources_.status.frame, 0, frames - 1);
		sf::IntRect crop = resources_.status.crop;
		const bool cropFits = crop.size.x > 0 && crop.size.y > 0 && crop.position.x >= 0 && crop.position.y >= 0
			&& crop.position.x + crop.size.x <= frameWidth && crop.position.y + crop.size.y <= frameHeight;
		if (!cropFits) crop = { { 0, 0 }, { frameWidth, frameHeight } };
		crop.position.x += frameIndex * frameWidth;
		sf::Sprite sprite(texture);
		sprite.setTextureRect(crop);
		sprite.setPosition(snap(rect.position));
		const float scale = std::min(rect.size.x / static_cast<float>(crop.size.x), rect.size.y / static_cast<float>(crop.size.y));
		sprite.setScale({ scale, scale });
		target.draw(sprite);
		return true;
	};
	auto drawHeading = [&](const std::string& title) {
		const float maxWidth = panel.size.x - resources_.padding * 2.f - resources_.backSize.x - 96.f;
		const auto shown = ellipsis(resources_.font(), title, static_cast<unsigned>(resources_.fontHeading), std::max(40.f, maxWidth));
		const float x = panel.position.x + resources_.padding;
		const float y = panel.position.y + resources_.padding;
		drawText(target, resources_.font(), shown, static_cast<unsigned>(resources_.fontHeading), { x, y }, gold);
		const float textW = textWidth(resources_.font(), shown, static_cast<unsigned>(resources_.fontHeading));
		const float mark = 22.f;
		const float markX = x + textW + 16.f;
		drawIcon(target, resources_, "diamond", { { markX, y + 8.f }, { mark, mark } }, gold);
		const float lineX = markX + mark + 12.f;
		const float lineEnd = panel.position.x + panel.size.x - resources_.padding - resources_.backSize.x - 16.f;
		if (lineEnd > lineX)
		{
			sf::RectangleShape line({ lineEnd - lineX, resources_.ruleWidth });
			line.setPosition(snap({ lineX, y + 18.f }));
			line.setFillColor(gold);
			target.draw(line);
		}
		drawClose();
	};

	if (!statusDetail_)
	{
		drawHeading(resources_.status.title);
		const auto layout = statusListLayout(panel);
		if (party_.empty())
			drawText(target, resources_.font(), labelOf(resources_.status.labels, "empty"), static_cast<unsigned>(resources_.fontBody),
				{ panel.position.x + resources_.padding, panel.position.y + resources_.padding + resources_.titleHeight + resources_.titleGap }, muted);
		const int gauges = std::max(1, static_cast<int>(resources_.status.gauges.size()));
		for (const auto& row : layout.rows)
		{
			if (row.rule)
			{
				sf::RectangleShape line({ row.row.size.x, resources_.ruleWidth });
				line.setPosition(snap({ row.row.position.x, row.row.position.y - resources_.rowGap * 0.5f }));
				line.setFillColor(resources_.color("rule").sf());
				target.draw(line);
			}
			const auto& member = party_[static_cast<std::size_t>(row.index)];
			const float portrait = resources_.status.portraitSize;
			const sf::FloatRect face{ { row.row.position.x, row.row.position.y + (row.row.size.y - portrait) * 0.5f }, { portrait, portrait } };
			if (!paintPortrait(member.id, face))
				drawText(target, resources_.font(), unknown, static_cast<unsigned>(resources_.fontSmall), face.position, muted);
			const float nameX = face.position.x + portrait + resources_.sectionGap;
			const float nameY = face.position.y + 8.f;
			drawText(target, resources_.font(), ellipsis(resources_.font(), memberName(member.id), static_cast<unsigned>(resources_.fontBody), resources_.status.nameWidth),
				static_cast<unsigned>(resources_.fontBody), { nameX, nameY }, ink);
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
						sf::RectangleShape fill({ bar.size.x * ratio, bar.size.y });
						fill.setPosition(snap(bar.position));
						fill.setFillColor(resources_.color(gauge.color).sf());
						target.draw(fill);
					}
				}
			}
			drawFooter(row.button, labelOf(resources_.status.labels, "detail"), "detail:" + std::to_string(row.index));
		}
		drawFooter(layout.footer, labelOf(resources_.status.labels, "back"), "pageBack");
		return;
	}

	const auto* member = statusMember();
	std::string tabLabel;
	if (statusTab_ >= 0 && statusTab_ < static_cast<int>(resources_.status.tabs.size()))
		tabLabel = resources_.status.tabs[static_cast<std::size_t>(statusTab_)].label;
	const auto name = member ? memberName(member->id) : unknown;
	drawHeading(fill(labelOf(resources_.status.labels, "memberTitle"), { { "name", name }, { "tab", tabLabel } }));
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
		drawText(target, resources_.font(), klass, static_cast<unsigned>(resources_.fontSmall), { chip.position.x + 18.f, chip.position.y + 8.f }, muted);
	}
	for (int i = 0; i < static_cast<int>(layout.tabs.size()); ++i)
	{
		const auto& tab = resources_.status.tabs[static_cast<std::size_t>(i)];
		const bool selected = i == statusTab_;
		drawPanel(target, resources_, selected ? "selected" : "button", layout.tabs[static_cast<std::size_t>(i)]);
		if (!selected) wash("stab:" + std::to_string(i), layout.tabs[static_cast<std::size_t>(i)]);
		const auto width = textWidth(resources_.font(), tab.label, static_cast<unsigned>(resources_.fontSmall));
		const auto& rect = layout.tabs[static_cast<std::size_t>(i)];
		drawText(target, resources_.font(), tab.label, static_cast<unsigned>(resources_.fontSmall),
			{ rect.position.x + (rect.size.x - width) * 0.5f, rect.position.y + 20.f }, selected ? onSelect : ink);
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
			const float costW = textWidth(resources_.font(), cost, static_cast<unsigned>(resources_.fontSmall));
			drawText(target, resources_.font(), ellipsis(resources_.font(), skillName, static_cast<unsigned>(resources_.fontBody), rect.size.x - costW - 48.f),
				static_cast<unsigned>(resources_.fontBody), { rect.position.x + 16.f, rect.position.y + 16.f }, selected ? onSelect : ink);
			drawText(target, resources_.font(), cost, static_cast<unsigned>(resources_.fontSmall),
				{ rect.position.x + rect.size.x - 16.f - costW, rect.position.y + 18.f }, selected ? onSelect : muted);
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
					fill(labelOf(resources_.status.labels, "costLine"), { { "resource", skillResource(*skill) }, { "cost", std::to_string(skill->cost) } }),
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
		for (int i = 0; i < static_cast<int>(resources_.status.stats.size()); ++i)
		{
			const auto& stat = resources_.status.stats[static_cast<std::size_t>(i)];
			const float x = contentX + static_cast<float>(i % columns) * columnW;
			const float y = layout.contentTop + static_cast<float>(i / columns) * 52.f;
			int value = 0;
			const bool known = memberAttribute(*member, stat.id, value);
			drawText(target, resources_.font(), stat.label, static_cast<unsigned>(resources_.fontSmall), { x, y }, muted);
			drawText(target, resources_.font(), known ? std::to_string(value) : unknown, static_cast<unsigned>(resources_.fontBody), { x + 150.f, y }, known ? ink : muted);
		}
		const int rows = (static_cast<int>(resources_.status.stats.size()) + columns - 1) / columns;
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
			{ "value", member->profile ? std::to_string(member->stRegen) : unknown }
		});
		drawText(target, resources_.font(), regen, static_cast<unsigned>(resources_.fontSmall), { contentX, y }, ink);
	}
	drawFooter(layout.footer, labelOf(resources_.status.labels, "toList"), "toList");
}
}
