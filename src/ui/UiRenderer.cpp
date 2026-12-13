#include "FieldMenu.hpp"
#include "../field/FieldView.hpp"
#include "../manager/CharacterManager.hpp"
#include "../manager/MapManger.hpp"
#include "../model/Character.hpp"
#include <algorithm>
#include <cmath>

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

float textWidth(const sf::Font& font, const std::string& text, unsigned size)
{
	sf::Text probe(font, sf::String::fromUtf8(text.begin(), text.end()), size);
	return probe.getLocalBounds().size.x;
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
	sf::Text shape(font, sf::String::fromUtf8(text.begin(), text.end()), size);
	shape.setFillColor(color);
	shape.setPosition(snap(position));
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

	const Live live = liveData(maps, characters, playerId);
	auto liveStat = [&](const std::string& id) {
		int value = 0;
		const auto found = live.base.find(id);
		if (found != live.base.end()) value = found->second;
		for (const auto& item : live.items)
		{
			if (!item.equipped) continue;
			const auto bonus = item.bonus.find(id);
			if (bonus != item.bonus.end()) value += bonus->second;
		}
		return value;
	};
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
		const auto geom = menuGeom();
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
		else if (screen_ == UiScreen::Status)
		{
			const float portrait = resources_.status.portraitSize;
			sf::FloatRect portraitRect{ { panel.position.x + resources_.padding, body }, { portrait, portrait } };
			bool drewPortrait = false;
			if (characters.contains(playerId))
			{
				const auto& character = characters.character(playerId);
				if (const auto* animation = character.findAnimation(resources_.status.animation, resources_.status.direction))
				{
					auto& texture = portraits_[animation->image.generic_string()];
					if (texture.getSize().x == 0)
						(void)texture.loadFromFile(animation->image);
					if (texture.getSize().x > 0)
					{
					texture.setSmooth(false);
					const int frames = std::max(1, animation->frames);
					const int frameWidth = characters.config().frameWidth > 0 ? characters.config().frameWidth : static_cast<int>(texture.getSize().x) / frames;
					const int frameHeight = characters.config().frameHeight > 0 ? characters.config().frameHeight : static_cast<int>(texture.getSize().y);
					const int frame = std::clamp(resources_.status.frame, 0, frames - 1);
					sf::IntRect crop = resources_.status.crop;
					const bool cropFits = crop.size.x > 0 && crop.size.y > 0 && crop.position.x >= 0 && crop.position.y >= 0
						&& crop.position.x + crop.size.x <= frameWidth && crop.position.y + crop.size.y <= frameHeight;
					if (!cropFits) crop = { { 0, 0 }, { frameWidth, frameHeight } };
					crop.position.x += frame * frameWidth;
					sf::Sprite sprite(texture);
					sprite.setTextureRect(crop);
					sprite.setPosition(snap(portraitRect.position));
					const float scale = std::min(portrait / static_cast<float>(crop.size.x), portrait / static_cast<float>(crop.size.y));
					sprite.setScale({ scale, scale });
					target.draw(sprite);
					drewPortrait = texture.getSize().x > 0;
					}
				}
			}
			if (!drewPortrait)
				drawText(target, resources_.font(), unknown, static_cast<unsigned>(resources_.fontSmall), portraitRect.position, muted);
			const float infoX = panel.position.x + resources_.padding + portrait + resources_.sectionGap;
			drawText(target, resources_.font(), live.name.empty() ? unknown : live.name, static_cast<unsigned>(resources_.fontHeading), { infoX, body }, ink);
			const auto level = live.knownStats ? tokenFill(resources_.status.levelLabel, { { "value", std::to_string(liveStat("level")) } }) : unknown;
			drawText(target, resources_.font(), level, static_cast<unsigned>(resources_.fontSmall), { infoX, body + 48.f }, gold);
			float gaugeY = body + 96.f;
			for (const auto& gauge : resources_.status.gauges)
			{
				drawText(target, resources_.font(), gauge.label, static_cast<unsigned>(resources_.fontSmall), { infoX, gaugeY }, muted);
				const sf::FloatRect bar{ { infoX + 70.f, gaugeY + 8.f }, { panel.position.x + panel.size.x - resources_.padding - infoX - 70.f, resources_.status.gaugeHeight } };
				sf::RectangleShape back(bar.size);
				back.setPosition(snap(bar.position));
				back.setFillColor(resources_.color("gaugeBack").sf());
				target.draw(back);
				if (live.knownStats)
				{
					const int current = liveStat(gauge.id);
					const int maximum = liveStat(gauge.max);
					if (maximum > 0)
					{
						const float ratio = std::clamp(static_cast<float>(current) / static_cast<float>(maximum), 0.f, 1.f);
						sf::RectangleShape fill({ bar.size.x * ratio, bar.size.y });
						fill.setPosition(snap(bar.position));
						fill.setFillColor(resources_.color(gauge.color).sf());
						target.draw(fill);
					}
					drawText(target, resources_.font(), std::to_string(current) + " / " + std::to_string(maximum), static_cast<unsigned>(resources_.fontHint), { infoX + 70.f, gaugeY + 24.f }, ink);
				}
				else
					drawText(target, resources_.font(), unknown, static_cast<unsigned>(resources_.fontHint), { infoX + 70.f, gaugeY + 24.f }, muted);
				gaugeY += 64.f;
			}
			const int columns = std::max(1, resources_.status.columns);
			const float columnWidth = (panel.size.x - resources_.padding * 2.f) / static_cast<float>(columns);
			for (int i = 0; i < static_cast<int>(resources_.status.stats.size()); ++i)
			{
				const auto& stat = resources_.status.stats[static_cast<std::size_t>(i)];
				const float x = panel.position.x + resources_.padding + static_cast<float>(i % columns) * columnWidth;
				const float y = gaugeY + 24.f + static_cast<float>(i / columns) * 48.f;
				drawText(target, resources_.font(), stat.label, static_cast<unsigned>(resources_.fontSmall), { x, y }, muted);
				const auto value = live.knownStats ? std::to_string(liveStat(stat.id)) : unknown;
				drawText(target, resources_.font(), value, static_cast<unsigned>(resources_.fontBody), { x + 140.f, y }, ink);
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
				const auto place = tokenFill(labelOf(labels, "chapter"), { { "chapter", std::to_string(maps.currentChapter()) }, { "map", maps.current().name } });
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
}
