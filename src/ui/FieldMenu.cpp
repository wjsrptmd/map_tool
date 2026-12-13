#include "FieldMenu.hpp"
#include "../field/FieldView.hpp"
#include "../manager/CharacterManager.hpp"
#include "../manager/KeyManager.hpp"
#include "../manager/MapManger.hpp"
#include "../model/MapFile.hpp"
#include "../util/Log.hpp"
#include <nlohmann/json.hpp>
#include <algorithm>
#include <fstream>

namespace maptool
{
namespace
{
std::string screenPage(UiScreen screen)
{
	switch (screen)
	{
	case UiScreen::Inventory: return "inventory";
	case UiScreen::Status: return "status";
	case UiScreen::Equipment: return "equipment";
	case UiScreen::Journal: return "journal";
	case UiScreen::SaveLoad: return "saveLoad";
	case UiScreen::Settings: return "settings";
	default: return {};
	}
}

UiScreen screenFor(const std::string& id)
{
	if (id == "inventory") return UiScreen::Inventory;
	if (id == "status") return UiScreen::Status;
	if (id == "equipment") return UiScreen::Equipment;
	if (id == "journal") return UiScreen::Journal;
	if (id == "saveLoad") return UiScreen::SaveLoad;
	if (id == "settings") return UiScreen::Settings;
	return UiScreen::Closed;
}

bool isDetail(UiScreen screen)
{
	return screen != UiScreen::Closed && screen != UiScreen::Menu;
}

int mapInt(const std::unordered_map<std::string, int>& values, const std::string& key)
{
	const auto found = values.find(key);
	return found == values.end() ? 0 : found->second;
}
}

std::string FieldMenu::pageId(UiScreen screen) const { return screenPage(screen); }

std::string FieldMenu::labelOf(const std::unordered_map<std::string, std::string>& labels, const std::string& key) const
{
	const auto found = labels.find(key);
	if (found != labels.end()) return found->second;
	const auto shared = resources_.labels.find(key);
	return shared == resources_.labels.end() ? key : shared->second;
}

std::string FieldMenu::fill(std::string text, const std::unordered_map<std::string, std::string>& tokens) const
{
	for (const auto& [key, value] : tokens)
	{
		const std::string token = "{" + key + "}";
		for (auto at = text.find(token); at != std::string::npos; at = text.find(token, at))
		{
			text.replace(at, token.size(), value);
			at += value.size();
		}
	}
	return text;
}

std::vector<const UiMenuItem*> FieldMenu::visibleItems() const
{
	std::vector<const UiMenuItem*> items;
	for (const auto& item : resources_.menuItems)
		if (item.enabled) items.push_back(&item);
	return items;
}

FieldMenu::MenuGeom FieldMenu::menuGeom() const
{
	const auto items = visibleItems();
	float gaps = 0.f;
	for (std::size_t i = 1; i < items.size(); ++i)
	{
		gaps += resources_.rowGap;
		if (items[i]->group != items[i - 1]->group) gaps += resources_.groupGap;
	}
	float height = resources_.padding * 2.f + resources_.titleHeight + resources_.titleGap
		+ static_cast<float>(items.size()) * resources_.rowHeight + gaps;
	if (resources_.showLocation) height += resources_.sectionGap + resources_.footerHeight;
	MenuGeom geom;
	geom.panel = { { resources_.menuLeft, (resources_.canvas.y - height) * 0.5f }, { resources_.menuWidth, height } };
	float cursor = geom.panel.position.y + resources_.padding + resources_.titleHeight + resources_.titleGap;
	const float x = geom.panel.position.x + resources_.padding;
	const float width = geom.panel.size.x - resources_.padding * 2.f;
	for (std::size_t i = 0; i < items.size(); ++i)
	{
		MenuRow row;
		row.rect = { { x, cursor }, { width, resources_.rowHeight } };
		row.id = items[i]->id;
		row.rule = i > 0 && items[i]->group != items[i - 1]->group;
		geom.rows.push_back(row);
		cursor += resources_.rowHeight;
		if (i + 1 < items.size())
		{
			cursor += resources_.rowGap;
			if (items[i + 1]->group != items[i]->group) cursor += resources_.groupGap;
		}
	}
	if (resources_.showLocation)
	{
		cursor += resources_.sectionGap;
		geom.footer = { { x, cursor }, { width, resources_.footerHeight } };
		geom.hasFooter = true;
	}
	return geom;
}

sf::FloatRect FieldMenu::pageRect(UiScreen screen) const
{
	sf::Vector2f size = resources_.inventory.window;
	if (screen == UiScreen::Status) size = resources_.status.window;
	else if (screen == UiScreen::Equipment) size = resources_.equipment.window;
	else if (screen == UiScreen::Journal) size = resources_.journal.window;
	else if (screen == UiScreen::SaveLoad) size = resources_.saveLoad.window;
	else if (screen == UiScreen::Settings) size = resources_.settings.window;
	return { { (resources_.canvas.x - size.x) * 0.5f, (resources_.canvas.y - size.y) * 0.5f }, size };
}

void FieldMenu::loadPreview(Live& live, const std::filesystem::path& file) const
{
	std::ifstream in(file);
	if (!in) throw std::runtime_error("missing " + file.generic_string());
	const auto json = nlohmann::json::parse(in);
	if (json.value("version", 0) != 1) throw std::runtime_error("preview version");
	const auto& character = json.at("character");
	live.name = character.at("name").get<std::string>();
	live.knownStats = true;
	live.preview = true;
	for (auto it = character.begin(); it != character.end(); ++it)
	{
		if (it.value().is_number_integer()) live.base[it.key()] = it.value().get<int>();
	}
	for (const auto& item : json.at("items"))
	{
		UiItem row;
		row.id = item.at("id").get<std::string>();
		row.name = item.at("name").get<std::string>();
		row.description = item.value("description", "");
		row.icon = item.at("icon").get<std::string>();
		row.tab = item.at("tab").get<std::string>();
		row.count = item.at("count").get<int>();
		row.equipped = item.value("equipped", false);
		row.key = row.tab == "keyItem";
		if (item.contains("restore"))
		{
			row.usable = !row.key;
			row.effect[item.at("restore").at("stat").get<std::string>()] = item.at("restore").at("amount").get<int>();
		}
		if (item.contains("bonus"))
		{
			row.category = "equipment";
			row.bonus[item.at("bonus").at("stat").get<std::string>()] = item.at("bonus").at("amount").get<int>();
		}
		if (row.tab == "equipment") row.category = "equipment";
		live.items.push_back(std::move(row));
	}
	for (const auto& entry : json.at("journal"))
	{
		UiRecord record;
		record.title = entry.at("title").get<std::string>();
		record.body = entry.at("body").get<std::string>();
		record.itemId = entry.value("itemId", "");
		live.records.push_back(std::move(record));
	}
}

bool FieldMenu::load(const sf::Font& fallback)
{
	if (!resources_.load(fallback)) return false;
	keyHints_ = resources_.showShortcuts;
	shadeId_ = resources_.shadeDefault;
	if (resources_.previewEnabled)
	{
		try
		{
			loadPreview(preview_, projectDirectory() / "ui" / resources_.previewFile);
			previewLoaded_ = true;
			Log::info("field menu preview copy loaded");
		}
		catch (const std::exception& error)
		{
			previewLoaded_ = false;
			Log::error(std::string("field menu preview rejected: ") + error.what());
		}
	}
	const auto geom = menuGeom();
	Log::info("field menu rect " + std::to_string(static_cast<int>(geom.panel.position.x)) + ","
		+ std::to_string(static_cast<int>(geom.panel.position.y)) + " "
		+ std::to_string(static_cast<int>(geom.panel.size.x)) + "x"
		+ std::to_string(static_cast<int>(geom.panel.size.y)));
	if (geom.rows.size() == 6 && resources_.menuItems.size() == 6)
	{
		const auto& row = geom.rows.front().rect;
		const bool expected = geom.panel.position.x == 110.f && geom.panel.position.y == 90.f
			&& geom.panel.size.x == 440.f && geom.panel.size.y == 820.f
			&& row.position.x == 144.f && row.position.y == 204.f
			&& row.size.x == 372.f && row.size.y == 88.f;
		if (!expected) Log::error("field menu default geometry drifted");
	}
	return true;
}

void FieldMenu::runPreviewSelfTest()
{
	try
	{
		Live live;
		loadPreview(live, projectDirectory() / "ui" / "samples" / "field_preview.json");
		preview_ = live;
		previewLoaded_ = true;
		const int defenseBefore = [&] {
			int value = mapInt(preview_.base, "defense");
			for (const auto& item : preview_.items)
				if (item.equipped) value += mapInt(item.bonus, "defense");
			return value;
		}();
		for (auto& item : preview_.items)
			if (item.id == "cloak") item.equipped = false;
		int defenseAfter = mapInt(preview_.base, "defense");
		for (const auto& item : preview_.items)
			if (item.equipped) defenseAfter += mapInt(item.bonus, "defense");
		screen_ = UiScreen::Inventory;
		tabIndex_ = 0;
		listIndex_ = 0;
		const auto rows = tabItems();
		for (int i = 0; i < static_cast<int>(rows.size()); ++i)
			if (rows[static_cast<std::size_t>(i)]->id == "herb") listIndex_ = i;
		const int hpBefore = mapInt(preview_.base, "hp");
		useSelected();
		const auto herb = std::find_if(preview_.items.begin(), preview_.items.end(), [](const UiItem& item) { return item.id == "herb"; });
		const bool herbOk = hpBefore == 26 && mapInt(preview_.base, "hp") == 46 && herb != preview_.items.end() && herb->count == 4;
		const bool cloakOk = defenseBefore == 4 && defenseAfter == 2;
		screen_ = UiScreen::Closed;
		listIndex_ = 0;
		preview_ = {};
		previewLoaded_ = false;
		if (resources_.previewEnabled)
		{
			loadPreview(preview_, projectDirectory() / "ui" / resources_.previewFile);
			previewLoaded_ = true;
		}
		if (!herbOk || !cloakOk) Log::error("field menu preview self-test failed");
		else Log::info("field menu preview self-test passed");
	}
	catch (const std::exception& error)
	{
		screen_ = UiScreen::Closed;
		preview_ = {};
		previewLoaded_ = false;
		Log::error(std::string("field menu preview self-test failed: ") + error.what());
	}
}

FieldMenu::Live FieldMenu::liveData(const MapManger& maps, CharacterManager& characters, const std::string& playerId) const
{
	if (resources_.previewEnabled && previewLoaded_) return preview_;
	Live live;
	live.chapter = maps.currentChapter();
	live.map = maps.current().name;
	if (characters.contains(playerId)) live.name = characters.character(playerId).name;
	return live;
}

int FieldMenu::statValue(const std::string& id) const
{
	int value = mapInt(preview_.base, id);
	if (!resources_.previewEnabled || !previewLoaded_) return value;
	for (const auto& item : preview_.items)
		if (item.equipped) value += mapInt(item.bonus, id);
	return value;
}

std::vector<const UiItem*> FieldMenu::tabItems() const
{
	std::vector<const UiItem*> rows;
	if (!previewLoaded_ || resources_.inventory.tabs.empty()) return rows;
	const auto& tab = resources_.inventory.tabs[static_cast<std::size_t>(std::clamp(tabIndex_, 0, static_cast<int>(resources_.inventory.tabs.size()) - 1))].id;
	for (const auto& item : preview_.items)
		if (item.tab == tab && item.count > 0) rows.push_back(&item);
	return rows;
}

std::vector<const UiItem*> FieldMenu::equipmentItems() const
{
	std::vector<const UiItem*> rows;
	if (!previewLoaded_) return rows;
	for (const auto& item : preview_.items)
		if (item.category == "equipment" && item.count > 0) rows.push_back(&item);
	return rows;
}

void FieldMenu::rememberPage()
{
	const auto id = pageId(screen_);
	if (id.empty()) return;
	pageIndex_[id] = listIndex_;
	pageScroll_[id] = listScroll_;
}

void FieldMenu::restorePage(const std::string& page)
{
	listIndex_ = pageIndex_[page];
	listScroll_ = pageScroll_[page];
	refreshSelection();
}

void FieldMenu::refreshSelection()
{
	int count = 0;
	if (screen_ == UiScreen::Inventory) count = static_cast<int>(tabItems().size());
	else if (screen_ == UiScreen::Equipment) count = static_cast<int>(equipmentItems().size());
	else if (screen_ == UiScreen::Journal) count = resources_.previewEnabled && previewLoaded_ ? static_cast<int>(preview_.records.size()) : 0;
	else if (screen_ == UiScreen::SaveLoad) count = 1;
	if (count <= 0) { listIndex_ = 0; listScroll_ = 0; return; }
	listIndex_ = std::clamp(listIndex_, 0, count - 1);
	const int page = screen_ == UiScreen::Inventory ? resources_.inventory.rowsPerPage
		: screen_ == UiScreen::Equipment ? resources_.equipment.rowsPerPage
		: screen_ == UiScreen::Journal ? resources_.journal.rowsPerPage : 1;
	if (listIndex_ < listScroll_) listScroll_ = listIndex_;
	if (listIndex_ >= listScroll_ + page) listScroll_ = listIndex_ - page + 1;
	listScroll_ = std::max(0, listScroll_);
}

void FieldMenu::playMove(const std::string& id)
{
	if (id.empty() || id == lastMoveId_) return;
	lastMoveId_ = id;
	pendingMove_ = true;
}

void FieldMenu::flushPointerSound()
{
	if (!pendingMove_) return;
	pendingMove_ = false;
	resources_.play("move");
}

std::optional<sf::Vector2f> FieldMenu::designPoint(sf::Vector2i pixel, sf::Vector2u window) const
{
	if (window.x == 0 || window.y == 0) return std::nullopt;
	const auto viewport = FieldViewTransform::fitViewport(window, resources_.canvas);
	const float nx = static_cast<float>(pixel.x) / static_cast<float>(window.x);
	const float ny = static_cast<float>(pixel.y) / static_cast<float>(window.y);
	if (nx < viewport.position.x || ny < viewport.position.y
		|| nx >= viewport.position.x + viewport.size.x || ny >= viewport.position.y + viewport.size.y)
		return std::nullopt;
	return sf::Vector2f{
		(nx - viewport.position.x) / viewport.size.x * resources_.canvas.x,
		(ny - viewport.position.y) / viewport.size.y * resources_.canvas.y
	};
}

std::string FieldMenu::hitId(sf::Vector2f point) const
{
	if (screen_ == UiScreen::Menu)
	{
		const auto geom = menuGeom();
		if (!geom.rows.empty()
			&& point.x >= geom.panel.position.x
			&& point.x <= geom.panel.position.x + geom.panel.size.x)
		{
			const float top = geom.rows.front().rect.position.y;
			const auto& last = geom.rows.back().rect;
			const float bottom = last.position.y + last.size.y;
			if (point.y >= top && point.y <= bottom)
			{
				const MenuRow* best = &geom.rows.front();
				float bestDist = point.y - (best->rect.position.y + best->rect.size.y * 0.5f);
				if (bestDist < 0.f) bestDist = -bestDist;
				for (const auto& row : geom.rows)
				{
					float dist = point.y - (row.rect.position.y + row.rect.size.y * 0.5f);
					if (dist < 0.f) dist = -dist;
					if (dist < bestDist)
					{
						best = &row;
						bestDist = dist;
					}
				}
				return "item:" + best->id;
			}
		}
	}
	const Live probe = resources_.previewEnabled && previewLoaded_ ? preview_ : Live{};
	std::string found;
	for (const auto& hit : hits(probe))
		if (hit.rect.contains(point)) found = hit.id;
	return found;
}

void FieldMenu::trackPointer(sf::Vector2i pixel, sf::Vector2u window)
{
	if (!isOpen() || !available()) return;
	const auto point = designPoint(pixel, window);
	const auto id = point ? hitId(*point) : std::string{};
	focusPointer(id);
	hoverId_ = id;
}

int FieldMenu::listCount() const
{
	if (screen_ == UiScreen::Inventory) return static_cast<int>(tabItems().size());
	if (screen_ == UiScreen::Equipment) return static_cast<int>(equipmentItems().size());
	if (screen_ == UiScreen::Journal && previewLoaded_) return static_cast<int>(preview_.records.size());
	return 0;
}

void FieldMenu::focusPointer(const std::string& id)
{
	if (id.rfind("item:", 0) == 0)
	{
		const auto next = id.substr(5);
		if (next == selectedId_)
		{
			lastMoveId_ = next;
			return;
		}
		selectedId_ = next;
		playMove(next);
		return;
	}
	if (id.rfind("list:", 0) == 0)
	{
		int index = -1;
		try
		{
			index = std::stoi(id.substr(5));
		}
		catch (const std::exception&)
		{
			return;
		}
		if (index < 0 || index >= listCount()) return;
		if (index == listIndex_)
		{
			lastMoveId_ = "list:" + std::to_string(index);
			return;
		}
		listIndex_ = index;
		refreshSelection();
		playMove("list:" + std::to_string(listIndex_));
		return;
	}
	const bool pointed = id.rfind("tab:", 0) == 0 || id.rfind("shade:", 0) == 0
		|| id == "back" || id == "action" || id == "save" || id == "load"
		|| id == "hints" || id == "yes" || id == "no";
	if (pointed) playMove(id);
	else lastMoveId_.clear();
}

void FieldMenu::openMenu()
{
	screen_ = UiScreen::Menu;
	returnTo_ = UiScreen::Closed;
	confirm_ = false;
	armed_.clear();
	if (selectedId_.empty())
	{
		const auto items = visibleItems();
		if (!items.empty()) selectedId_ = items.front()->id;
	}
	lastMoveId_.clear();
	resources_.play("open");
}

void FieldMenu::openPage(const std::string& id, bool fromField)
{
	const auto next = screenFor(id);
	if (next == UiScreen::Closed) return;
	if (isDetail(screen_) && next != screen_)
	{
		rememberPage();
	}
	else if (screen_ == UiScreen::Menu)
	{
		returnTo_ = UiScreen::Menu;
	}
	else
	{
		returnTo_ = UiScreen::Closed;
	}
	if (fromField) returnTo_ = UiScreen::Closed;
	screen_ = next;
	confirm_ = false;
	armed_.clear();
	lastMoveId_.clear();
	restorePage(id);
	resources_.play("open");
}

void FieldMenu::closeLayer()
{
	if (confirm_)
	{
		confirm_ = false;
		resources_.play("back");
		return;
	}
	rememberPage();
	if (screen_ == UiScreen::Menu || returnTo_ == UiScreen::Closed) screen_ = UiScreen::Closed;
	else screen_ = UiScreen::Menu;
	confirm_ = false;
	armed_.clear();
	lastMoveId_.clear();
	resources_.play("back");
}

void FieldMenu::confirmCurrent()
{
	if (confirm_)
	{
		activate("yes");
		return;
	}
	if (screen_ == UiScreen::Menu)
	{
		const auto items = visibleItems();
		const auto found = std::find_if(items.begin(), items.end(), [&](const UiMenuItem* item) { return item->id == selectedId_; });
		if (found == items.end()) return;
		resources_.play("confirm");
		openPage((*found)->id, false);
		return;
	}
	useSelected();
}

void FieldMenu::moveSelection(int delta)
{
	if (screen_ == UiScreen::Menu)
	{
		const auto items = visibleItems();
		if (items.empty()) return;
		int index = 0;
		for (int i = 0; i < static_cast<int>(items.size()); ++i)
			if (items[static_cast<std::size_t>(i)]->id == selectedId_) index = i;
		index = std::clamp(index + delta, 0, static_cast<int>(items.size()) - 1);
		selectedId_ = items[static_cast<std::size_t>(index)]->id;
		playMove(selectedId_);
		return;
	}
	const int before = listIndex_;
	listIndex_ += delta;
	refreshSelection();
	if (listIndex_ != before) playMove("list:" + std::to_string(listIndex_));
}

void FieldMenu::changeTab(int delta)
{
	if (screen_ != UiScreen::Inventory || resources_.inventory.tabs.empty()) return;
	const int count = static_cast<int>(resources_.inventory.tabs.size());
	const int next = std::clamp(tabIndex_ + delta, 0, count - 1);
	if (next == tabIndex_) return;
	tabIndex_ = next;
	listIndex_ = 0;
	listScroll_ = 0;
	playMove(resources_.inventory.tabs[static_cast<std::size_t>(tabIndex_)].id);
}

void FieldMenu::useSelected()
{
	if (!previewLoaded_) return;
	if (screen_ == UiScreen::Inventory)
	{
		const auto rows = tabItems();
		if (rows.empty() || listIndex_ < 0 || listIndex_ >= static_cast<int>(rows.size())) return;
		auto* item = const_cast<UiItem*>(rows[static_cast<std::size_t>(listIndex_)]);
		if (!item->usable || item->key || item->count <= 0)
		{
			if (item->category == "equipment" && !item->key)
			{
				item->equipped = !item->equipped;
				resources_.play("confirm");
			}
			return;
		}
		bool changed = false;
		for (const auto& [stat, amount] : item->effect)
		{
			const std::string maxId = "max" + std::string(1, static_cast<char>(std::toupper(static_cast<unsigned char>(stat[0])))) + stat.substr(1);
			const int maxValue = mapInt(preview_.base, maxId);
			const int current = mapInt(preview_.base, stat);
			if (maxValue <= 0 || current >= maxValue || amount == 0) continue;
			preview_.base[stat] = std::min(maxValue, current + amount);
			changed = true;
		}
		if (!changed) return;
		item->count -= 1;
		resources_.play("confirm");
		refreshSelection();
		return;
	}
	if (screen_ == UiScreen::Equipment)
	{
		const auto rows = equipmentItems();
		if (rows.empty() || listIndex_ < 0 || listIndex_ >= static_cast<int>(rows.size())) return;
		const_cast<UiItem*>(rows[static_cast<std::size_t>(listIndex_)])->equipped =
			!rows[static_cast<std::size_t>(listIndex_)]->equipped;
		resources_.play("confirm");
	}
}

void FieldMenu::activate(const std::string& id)
{
	if (id == "back") { closeLayer(); return; }
	if (id == "no") { confirm_ = false; resources_.play("back"); return; }
	if (id == "yes")
	{
		if (confirmLoad_)
		{
			if (preview_.slot.used)
			{
				preview_.base = preview_.slot.stats;
				preview_.items = preview_.slot.items;
			}
		}
		else if (resources_.previewEnabled && previewLoaded_)
		{
			preview_.slot.used = true;
			preview_.slot.stats = preview_.base;
			preview_.slot.items = preview_.items;
		}
		confirm_ = false;
		resources_.play("confirm");
		return;
	}
	if (id.rfind("item:", 0) == 0)
	{
		selectedId_ = id.substr(5);
		resources_.play("confirm");
		openPage(selectedId_, false);
		return;
	}
	if (id.rfind("list:", 0) == 0)
	{
		listIndex_ = std::stoi(id.substr(5));
		refreshSelection();
		playMove(id);
		return;
	}
	if (id.rfind("tab:", 0) == 0)
	{
		tabIndex_ = std::stoi(id.substr(4));
		listIndex_ = 0;
		listScroll_ = 0;
		playMove(id);
		return;
	}
	if (id == "action") { useSelected(); return; }
	if (id.rfind("shade:", 0) == 0)
	{
		shadeId_ = id.substr(6);
		resources_.play("confirm");
		return;
	}
	if (id == "hints")
	{
		keyHints_ = !keyHints_;
		resources_.play("confirm");
		return;
	}
	if (id == "save")
	{
		if (!resources_.previewEnabled || !previewLoaded_) return;
		if (preview_.slot.used) { confirm_ = true; confirmLoad_ = false; resources_.play("open"); return; }
		preview_.slot.used = true;
		preview_.slot.stats = preview_.base;
		preview_.slot.items = preview_.items;
		resources_.play("confirm");
		return;
	}
	if (id == "load")
	{
		if (!preview_.slot.used) return;
		confirm_ = true;
		confirmLoad_ = true;
		resources_.play("open");
	}
}

bool FieldMenu::shortcutBlocked(sf::Keyboard::Key key, const KeyManager& keys)
{
	for (std::size_t i = 0; i < static_cast<std::size_t>(KeyAction::Count); ++i)
	{
		if (keys.binding(static_cast<KeyAction>(i)) != key) continue;
		if (blockedLogged_.insert(static_cast<int>(key)).second)
			Log::warning(std::string("menu shortcut disabled, conflicts with ") + KeyManager::actionName(static_cast<KeyAction>(i)));
		return true;
	}
	return false;
}

bool FieldMenu::tryOpenFromKeys(const KeyManager& keys)
{
	if (!available() || isOpen() || !keys.pressed(KeyAction::Cancel)) return false;
	openMenu();
	return true;
}

bool FieldMenu::onShortcut(sf::Keyboard::Key key, const KeyManager& keys)
{
	if (!available()) return false;
	const UiMenuItem* item = nullptr;
	for (const auto& row : resources_.menuItems)
		if (row.enabled && row.key && *row.key == key) item = &row;
	if (!item || shortcutBlocked(key, keys)) return false;
	if (screen_ == UiScreen::Closed)
	{
		openPage(item->id, true);
		return true;
	}
	if (screen_ == screenFor(item->id))
	{
		closeLayer();
		return true;
	}
	const bool fromField = returnTo_ == UiScreen::Closed && screen_ != UiScreen::Menu;
	openPage(item->id, fromField && screen_ == UiScreen::Closed);
	return true;
}

void FieldMenu::updateOpen(const KeyManager& keys)
{
	if (!isOpen()) return;
	if (keys.pressed(KeyAction::Cancel)) { closeLayer(); return; }
	if (keys.pressed(KeyAction::MoveUp)) moveSelection(-1);
	if (keys.pressed(KeyAction::MoveDown)) moveSelection(1);
	if (keys.pressed(KeyAction::MoveLeft)) changeTab(-1);
	if (keys.pressed(KeyAction::MoveRight)) changeTab(1);
	if (keys.pressed(KeyAction::Interact)) confirmCurrent();
}

void FieldMenu::onFocusLost()
{
	armed_.clear();
	hoverId_.clear();
	lastMoveId_.clear();
}

void FieldMenu::noteKeys(const KeyManager& keys)
{
	if (!available()) return;
	const auto name = KeyManager::keyName(keys.binding(KeyAction::Cancel));
	const auto found = resources_.keyLabels.find(name);
	cancelLabel_ = found == resources_.keyLabels.end() ? name : found->second;
}

bool FieldMenu::handleMouse(const sf::Event& event, sf::Vector2u window)
{
	if (!isOpen() || !available()) return false;
	if (const auto* wheel = event.getIf<sf::Event::MouseWheelScrolled>())
	{
		if (screen_ == UiScreen::Inventory || screen_ == UiScreen::Equipment || screen_ == UiScreen::Journal)
			moveSelection(wheel->delta > 0.f ? -1 : 1);
		return true;
	}
	if (const auto* press = event.getIf<sf::Event::MouseButtonPressed>())
	{
		if (press->button == sf::Mouse::Button::Right && resources_.rightClickBack)
		{
			closeLayer();
			return true;
		}
		if (press->button != sf::Mouse::Button::Left) return true;
		const auto point = designPoint(press->position, window);
		armed_ = point ? hitId(*point) : "";
		return true;
	}
	if (const auto* release = event.getIf<sf::Event::MouseButtonReleased>())
	{
		if (release->button != sf::Mouse::Button::Left) return true;
		const auto point = designPoint(release->position, window);
		const auto id = point ? hitId(*point) : "";
		if (!armed_.empty() && id == armed_) activate(armed_);
		armed_.clear();
		return true;
	}
	if (const auto* moved = event.getIf<sf::Event::MouseMoved>())
		trackPointer(moved->position, window);
	return true;
}

std::vector<UiHit> FieldMenu::hits(const Live& live) const
{
	std::vector<UiHit> list;
	auto add = [&](const std::string& id, sf::FloatRect rect) { list.push_back({ id, rect }); };
	if (confirm_)
	{
		const sf::FloatRect dialog{ { (resources_.canvas.x - 720.f) * 0.5f, (resources_.canvas.y - 320.f) * 0.5f }, { 720.f, 320.f } };
		const float y = dialog.position.y + dialog.size.y - resources_.padding - resources_.buttonHeight;
		add("no", { { dialog.position.x + resources_.padding, y }, { 180.f, resources_.buttonHeight } });
		add("yes", { { dialog.position.x + dialog.size.x - resources_.padding - 180.f, y }, { 180.f, resources_.buttonHeight } });
		return list;
	}
	if (screen_ == UiScreen::Menu)
	{
		for (const auto& row : menuGeom().rows) add("item:" + row.id, row.rect);
		return list;
	}
	const auto panel = pageRect(screen_);
	add("back", { { panel.position.x + panel.size.x - resources_.padding - resources_.backSize.x, panel.position.y + resources_.padding }, resources_.backSize });
	const float body = panel.position.y + resources_.padding + resources_.titleHeight + resources_.titleGap;
	if (screen_ == UiScreen::Inventory)
	{
		float x = panel.position.x + resources_.padding;
		for (int i = 0; i < static_cast<int>(resources_.inventory.tabs.size()); ++i)
		{
			add("tab:" + std::to_string(i), { { x, body }, { 180.f, resources_.buttonHeight } });
			x += 180.f + resources_.buttonGap;
		}
		const float listY = body + resources_.buttonHeight + resources_.titleGap;
		const int page = std::max(1, resources_.inventory.rowsPerPage);
		int inventoryCount = 0;
		if (!resources_.inventory.tabs.empty())
		{
			const auto& tab = resources_.inventory.tabs[static_cast<std::size_t>(std::clamp(tabIndex_, 0, static_cast<int>(resources_.inventory.tabs.size()) - 1))].id;
			for (const auto& item : live.items)
				if (item.tab == tab && item.count > 0) ++inventoryCount;
		}
		for (int i = 0; i < page; ++i)
		{
			const int index = listScroll_ + i;
			if (index >= inventoryCount) break;
			add("list:" + std::to_string(index), { { panel.position.x + resources_.padding, listY + i * (resources_.rowHeight + resources_.rowGap) }, { resources_.inventory.listWidth, resources_.rowHeight } });
		}
		if (inventoryCount > 0)
			add("action", { { panel.position.x + panel.size.x - resources_.padding - 220.f, panel.position.y + panel.size.y - resources_.padding - resources_.buttonHeight }, { 220.f, resources_.buttonHeight } });
	}
	else if (screen_ == UiScreen::Equipment || screen_ == UiScreen::Journal)
	{
		const int page = std::max(1, screen_ == UiScreen::Equipment ? resources_.equipment.rowsPerPage : resources_.journal.rowsPerPage);
		const float width = screen_ == UiScreen::Equipment ? panel.size.x - resources_.padding * 2.f : 360.f;
		const int rowCount = screen_ == UiScreen::Equipment
			? static_cast<int>(std::count_if(live.items.begin(), live.items.end(), [](const UiItem& item) { return item.category == "equipment" && item.count > 0; }))
			: static_cast<int>(live.records.size());
		for (int i = 0; i < page; ++i)
		{
			const int index = listScroll_ + i;
			if (index >= rowCount) break;
			add("list:" + std::to_string(index), { { panel.position.x + resources_.padding, body + i * (resources_.rowHeight + resources_.rowGap) }, { width, resources_.rowHeight } });
		}
		if (screen_ == UiScreen::Equipment && rowCount > 0)
			add("action", { { panel.position.x + panel.size.x - resources_.padding - 220.f, panel.position.y + panel.size.y - resources_.padding - resources_.buttonHeight }, { 220.f, resources_.buttonHeight } });
	}
	else if (screen_ == UiScreen::SaveLoad && resources_.previewEnabled && previewLoaded_)
	{
		add("save", { { panel.position.x + resources_.padding, panel.position.y + panel.size.y - resources_.padding - resources_.buttonHeight }, { 220.f, resources_.buttonHeight } });
		if (live.slot.used)
			add("load", { { panel.position.x + resources_.padding + 232.f, panel.position.y + panel.size.y - resources_.padding - resources_.buttonHeight }, { 220.f, resources_.buttonHeight } });
	}
	else if (screen_ == UiScreen::Settings)
	{
		float x = panel.position.x + resources_.padding;
		const float buttons = body + 36.f;
		for (const auto& shade : resources_.shades)
		{
			add("shade:" + shade.id, { { x, buttons }, { 180.f, resources_.buttonHeight } });
			x += 192.f;
		}
		add("hints", { { panel.position.x + resources_.padding, buttons + resources_.buttonHeight + resources_.sectionGap }, { panel.size.x - resources_.padding * 2.f, resources_.rowHeight } });
	}
	return list;
}
}
