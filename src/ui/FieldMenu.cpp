#include "FieldMenu.hpp"
#include "../battle/BattleRules.hpp"
#include "../battle/BattleSession.hpp"
#include "../battle/BattleSkills.hpp"
#include "../battle/SkillNames.hpp"
#include "../field/FieldController.hpp"
#include "../field/FieldView.hpp"
#include "../manager/CharacterManager.hpp"
#include "../manager/MapManger.hpp"
#include "../model/MapFile.hpp"
#include "../model/UserSettings.hpp"
#include "../util/Log.hpp"
#include <nlohmann/json.hpp>
#include <algorithm>
#include <cmath>
#include <format>
#include <set>
#include <utility>
#include <fstream>

namespace maptool
{
namespace
{
struct AudioOption
{
	const char* id;
	const char* label;
	const char* fallback;
	bool AudioSettings::*enabled;
	int AudioSettings::*volume;
};
constexpr AudioOption audioOptions[] = {
	{ "audio:master", "ui.settings.masterVolume", "Master volume", &AudioSettings::masterEnabled, &AudioSettings::masterVolume },
	{ "audio:music", "ui.settings.music", "Background music", &AudioSettings::musicEnabled, &AudioSettings::musicVolume },
	{ "audio:effects", "ui.settings.effects", "Sound effects", &AudioSettings::effectsEnabled, &AudioSettings::effectsVolume },
	{ "audio:ambience", "ui.settings.ambience", "Ambience", &AudioSettings::ambienceEnabled, &AudioSettings::ambienceVolume }
};
constexpr int shadowGroup = 5;
constexpr int firstAudioGroup = shadowGroup + 1;

std::string growthKey(const GrowthOption& option)
{
	return (option.trait ? "trait:" : "skill:") + option.id;
}

int readIndex(const std::string& text, std::size_t from)
{
	try { return std::stoi(text.substr(from)); }
	catch (const std::exception&) { return -1; }
}

// Keep only current entries, ignore duplicate IDs and leave new grants in their natural order at the end.
template<class T, class Key>
void applyDisplayOrder(std::vector<T>& entries, const std::vector<std::string>& order, Key key)
{
	auto next = entries.begin();
	for (const auto& id : order)
	{
		const auto found = std::find_if(next, entries.end(), [&](const T& entry){ return key(entry) == id; });
		if (found == entries.end()) continue;
		std::rotate(next,found,found+1);
		++next;
	}
}

std::string screenPage(UiScreen screen)
{
	switch (screen)
	{
	case UiScreen::Inventory: return "inventory";
	case UiScreen::Status: return "status";
	case UiScreen::Equipment: return "equipment";
	case UiScreen::Journal: return "journal";
	case UiScreen::Map: return "map";
	case UiScreen::SaveLoad: return "saveLoad";
	case UiScreen::Settings: return "settings";
	case UiScreen::KeySettings: return "keySettings";
	default: return {};
	}
}

UiScreen screenFor(const std::string& id)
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

FieldMenu::MenuGeom FieldMenu::buildMenuGeom() const
{
	const auto items = visibleItems();
	float gaps = 0.f;
	for (std::size_t i = 1; i < items.size(); ++i)
	{
		gaps += resources_.rowGap;
		if (items[i]->group != items[i - 1]->group) gaps += resources_.groupGap;
	}
	float height = resources_.padding * 2.f + resources_.titleHeight + resources_.titleGap
		+ static_cast<float>(items.size()) * resources_.menuRowHeight + gaps;
	if (resources_.showLocation) height += resources_.sectionGap + resources_.footerHeight;
	MenuGeom geom;
	geom.panel = { { 0.f, (resources_.canvas.y - height) * 0.5f }, { resources_.menuWidth, height } };
	float cursor = geom.panel.position.y + resources_.padding + resources_.titleHeight + resources_.titleGap;
	const float x = geom.panel.position.x + resources_.padding;
	const float width = geom.panel.size.x - resources_.padding * 2.f;
	for (std::size_t i = 0; i < items.size(); ++i)
	{
		MenuRow row;
		row.rect = { { x, cursor }, { width, resources_.menuRowHeight } };
		row.id = items[i]->id;
		row.rule = i > 0 && items[i]->group != items[i - 1]->group;
		geom.rows.push_back(row);
		cursor += resources_.menuRowHeight;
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

sf::View FieldMenu::menuView(sf::Vector2u window) const
{
	const auto viewport = FieldViewTransform::fitViewport(window, resources_.canvas);
	// Use the entire window while keeping the same uniform scale as the other UI.
	const sf::Vector2f size{ resources_.canvas.x / viewport.size.x, resources_.canvas.y / viewport.size.y };
	const float remaining = 1.f - menuSlideProgress_;
	const float offset = resources_.menuWidth * remaining * remaining * remaining;
	return sf::View(sf::FloatRect{ { offset, (resources_.canvas.y - size.y) * 0.5f }, size });
}

sf::FloatRect FieldMenu::pageRect(UiScreen screen) const
{
	sf::Vector2f size = resources_.inventory.window;
	if (screen == UiScreen::Shop) size = resources_.inventory.shop.window;
	if (screen == UiScreen::Status) size = resources_.status.window;
	else if (screen == UiScreen::Equipment && !bagPage()) size = resources_.equipment.window;
	else if (screen == UiScreen::Journal) size = resources_.journal.window;
	else if (screen == UiScreen::Map)
	{
		if (!panorama_.sheets.empty())
		{
			size = indoorMap()
				? resources_.panoramas.at(panorama_.chapter).singleWindow : resources_.mapPage.window;
			return {(resources_.canvas - size) * .5f, size};
		}
		const auto span = diagram_.last - diagram_.first;
		const auto& style = resources_.mapStyle;
		size = resources_.mapPage.window;
		size.x = std::min(size.x, std::max(style.minWidth, style.baseWindow.x + span.x * style.windowStep.x));
		size.y = std::min(size.y, style.baseWindow.y + span.y * style.windowStep.y);
	}
	else if (screen == UiScreen::SaveLoad) size = resources_.saveLoad.window;
	else if (screen == UiScreen::Settings) return settingsLayout().panel;
	else if (screen == UiScreen::KeySettings) return keySettingsLayout().panel;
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

bool FieldMenu::load(const sf::Font& fallback, bool useLanguageFont)
{
	panorama_ = {};
	if (!resources_.load(fallback)) return false;
	if (useLanguageFont) resources_.setLanguageFont(&fallback);
	menuGeom_ = buildMenuGeom();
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
	const auto& geom = menuGeom();
	Log::info("field menu rect " + std::to_string(static_cast<int>(geom.panel.position.x)) + ","
		+ std::to_string(static_cast<int>(geom.panel.position.y)) + " "
		+ std::to_string(static_cast<int>(geom.panel.size.x)) + "x"
		+ std::to_string(static_cast<int>(geom.panel.size.y)));
	const auto end = geom.panel.position + geom.panel.size;
	if (geom.panel.position.x < 0.f || geom.panel.position.y < 0.f
		|| end.x > resources_.canvas.x || end.y > resources_.canvas.y)
		Log::warning("field menu extends outside the UI canvas");
	for (const auto& row : geom.rows)
	{
		const auto corner = row.rect.position + row.rect.size;
		if (row.rect.size.x <= 0.f || row.rect.size.y <= 0.f || !geom.panel.contains(row.rect.position)
			|| corner.x > end.x || corner.y > end.y)
			Log::warning("invalid field menu row bounds: " + row.id);
	}
	return true;
}

void FieldMenu::setStory(const StoryState& state, const std::string& journal)
{
	statusFlags_ = state.flags;
	story_ = {};
	for (const auto& id : state.items)
	{
		UiItem item;
		item.id = id;
		item.name = "item." + id + ".name";
		item.description = "item." + id + ".description";
		item.category = item.tab = "keyItem";
		item.count = 1;
		item.key = true;
		story_.items.push_back(std::move(item));
	}
	if (!journal.empty())
		story_.records.push_back({ "objective", "story.current", journal,
			state.items.empty() ? std::string{} : state.items.back() });
	for (const auto& item : story_.items)
		story_.records.push_back({ item.id, item.name, item.description, item.id });
}

void FieldMenu::setInventory(const ItemCatalog& catalog, const Inventory& bag)
{
	gearClickTarget_.clear();
	catalog_ = &catalog;
	bag_ = bag;
	if (screen_ == UiScreen::Shop && shop_.selling) refreshShopOffers();
	std::erase_if(story_.items, [](const UiItem& item) { return !item.key; });
	for (const auto& def : catalog.items())
	{
		if (!bag.count(def.id)) continue;
		auto& row = story_.items.emplace_back();
		row.id = def.id;
		row.icon = def.icon;
		row.tab = row.category = def.equipment() ? "equipment" : "consumable";
		row.count = bag.count(def.id);
		row.name = "item." + def.id + ".name";
		row.description = "item." + def.id + ".description";
	}
	if (bagPage()) refreshSelection();
}

void FieldMenu::openShop(const StoryEvent& event)
{
	if (!available() || !catalog_ || !event.shop) return;
	shop_ = {};
	shop_.event = &event;
	refreshShopOffers();
	screen_ = UiScreen::Shop;
	returnTo_ = UiScreen::Closed;
	confirmation_ = Confirmation::None;
	armed_.clear();
	hoverId_.clear();
	lastMoveId_.clear();
	stopRepeat();
	resources_.play("open");
}

void FieldMenu::refreshShopOffers()
{
	auto& s = shop_;
	const auto* selected = s.offers.empty() ? nullptr : &s.offer();
	s.offers.clear();
	for (const auto& offer : s.event->shop->stock)
	{
		// A merchant can buy only items it quotes. All saved loadouts reserve their copies.
		if (!s.selling || (offer.sell > 0 && bag_.spare(offer.item) > 0)) s.offers.push_back(&offer);
	}
	const auto found = std::find(s.offers.begin(), s.offers.end(), selected);
	if (found != s.offers.end()) s.index = static_cast<int>(found - s.offers.begin());
	else s.index = std::min(s.index, std::max(0, static_cast<int>(s.offers.size()) - 1));
	s.confirming = false;
	s.quantity = 1;
}

FieldMenu::ShopLayout FieldMenu::shopLayout() const
{
	const auto& ui = resources_;
	const auto& style = ui.inventory.shop;
	const auto panel = pageRect(UiScreen::Shop);
	const float x = panel.position.x + ui.padding, end = panel.position.x + panel.size.x - ui.padding;
	const float top = panel.position.y + ui.padding + ui.titleHeight + ui.titleGap;
	const float bottom = panel.position.y + panel.size.y - ui.padding - 46.f;
	const float y = top + 122.f;
	const float w = style.listWidth;
	const float right = x + w + ui.iconGap;
	ShopLayout s;
	s.welcome = {{x, top}, {end-x, 104.f}};
	s.buy = {{x, y}, {(w-10.f)*.5f, 58.f}};
	s.sell = {{x+(w+10.f)*.5f, y}, s.buy.size};
	const int count = static_cast<int>(shop_.offers.size());
	const bool pages = count > style.rows;
	s.first = shop_.index / style.rows * style.rows;
	const float listTop = y+108.f;
	const float stride = (bottom-listTop-(pages ? 50.f : 0.f)+8.f)/style.rows;
	for (int i=0; i<style.rows && i+s.first<count; ++i)
		s.rows.push_back({{x, listTop + i*stride}, {w, stride-8.f}});
	if (pages)
	{
		s.previous = {{x,bottom-42.f},{120.f,42.f}};
		s.next = {{x+w-120.f,bottom-42.f},s.previous.size};
	}
	s.detail = {{right,y},{end-right,bottom-y}};
	const float inset = 24.f;
	const float base = bottom-inset-66.f;
	s.action = {{right+inset,base},{s.detail.size.x-2.f*inset,66.f}};
	s.cancel = {s.action.position,{s.action.size.x*.37f,66.f}};
	const float accept = right+inset+s.cancel.size.x+12.f;
	s.accept = {{accept,base},{end-accept-inset,66.f}};
	const float qty = base-182.f;
	s.maximum = {{end-inset-100.f,qty},{100.f,52.f}};
	s.plus = {{s.maximum.position.x-62.f,qty},{52.f,52.f}};
	s.quantity = {{s.plus.position.x-101.f,qty},{94.f,52.f}};
	s.minus = {{s.quantity.position.x-59.f,qty},s.plus.size};
	return s;
}

void FieldMenu::finishTrade(const Trade& trade, bool done)
{
	shop_.confirming = false;
	shop_.quantity = 1;
	shop_.receipt = done ? fill(localizedText(trade.selling ? "ui.shop.sold" : "ui.shop.bought"),
		{{"item",localizedText("item."+trade.offer.item+".name")},{"count",std::to_string(trade.quantity)},
		 {"total",std::to_string(trade.quantity * (trade.selling ? trade.offer.sell : trade.offer.buy))}})
		: localizedText("ui.shop.changed");
	resources_.play(done ? "confirm" : "back");
}

void FieldMenu::shopAction(const std::string& id)
{
	auto& s = shop_;
	if (s.pending) return;
	if (id=="back" || id=="shopCancel") { closeLayer(); return; }
	if (s.confirming)
	{
		if (id=="shopAccept") s.pending = Trade{s.offer(),s.selling,s.quantity};
		return;
	}
	if (id=="shopBuy" || id=="shopSell")
	{
		s.selling = id=="shopSell";
		refreshShopOffers();
		s.receipt.clear();
		resources_.play("move");
		return;
	}
	if (s.offers.empty()) return;
	const int max = bag_.tradeLimit(s.offer(), s.selling);
	const int count = static_cast<int>(s.offers.size());
	const int rows = resources_.inventory.shop.rows;
	if (id=="shopAction")
	{
		if (max < s.quantity) { resources_.play("back"); return; }
		s.confirming = true;
		resources_.play("confirm");
	}
	else if (id=="shopMore" || id=="shopLess" || id=="shopMax")
	{
		const int n = id=="shopMax" ? max : s.quantity + (id=="shopMore" ? 1 : -1);
		if (n < 1 || n > max || n==s.quantity) return;
		s.quantity = n;
		resources_.play("move");
	}
	else
	{
		if (id=="shopUp") s.index = (s.index+count-1)%count;
		else if (id=="shopDown") s.index = (s.index+1)%count;
		else if (id=="shopNext") s.index = (s.index/rows+1)*rows<count ? (s.index/rows+1)*rows : 0;
		else if (id=="shopPrev") s.index = (s.index/rows ? s.index/rows-1 : (count-1)/rows)*rows;
		else if (id.starts_with("shopRow:")) s.index = std::clamp(readIndex(id,8),0,count-1);
		else return;
		s.quantity = 1;
		resources_.play("move");
	}
	s.receipt.clear();
}

void FieldMenu::updateShop(const KeyManager& keys, float seconds)
{
	if (keys.pressed(KeyAction::Interact)) shopAction(shop_.confirming ? "shopAccept" : "shopAction");
	else if (!shop_.confirming)
	{
		if (keys.pressed(KeyAction::BattleCommandNext)) shopAction(shop_.selling ? "shopBuy" : "shopSell");
		else if (stepped(keys,KeyAction::MoveUp,seconds)) shopAction("shopUp");
		else if (stepped(keys,KeyAction::MoveDown,seconds)) shopAction("shopDown");
		else if (stepped(keys,KeyAction::MoveLeft,seconds)) shopAction("shopLess");
		else if (stepped(keys,KeyAction::MoveRight,seconds)) shopAction("shopMore");
	}
}

bool FieldMenu::bagPage() const
{
	return !previewLoaded_ && catalog_ && !catalog_->items().empty()
		&& (screen_ == UiScreen::Inventory || screen_ == UiScreen::Equipment);
}

void FieldMenu::cycleBagMember(int direction)
{
	if (party_.size() < 2) return;
	resetStatusHelp();
	gearClickTarget_.clear();
	showAppliedGear_ = false;
	bagMember_ = (bagMember_ + (direction<0 ? party_.size()-1 : 1)) % party_.size();
	if (screen_ == UiScreen::Equipment) listIndex_ = listScroll_ = 0;
	refreshSelection();
	resources_.play("confirm");
}

FieldMenu::BagLayout FieldMenu::bagLayout() const
{
	BagLayout result;
	const auto panel = pageRect(screen_);
	const auto& ui = resources_;
	const auto& page = ui.inventory;
	const float left = panel.position.x+ui.padding, top = panel.position.y+ui.padding+ui.titleHeight+12.f;
	const float bottom = panel.position.y+panel.size.y-ui.padding, h = bottom-top;
	const float gap = ui.sectionGap*.75f;
	const auto [portrait, items, details] = page.columnWidths;
	const float scale = (panel.size.x-2*ui.padding-2*gap)/(portrait+items+details);
	const float stageWidth = portrait*scale, bagWidth = items*scale;
	const float x = left+stageWidth+gap, center = left+stageWidth*.5f;
	const float stageHeight = h*.60f;
	result.stage = {{left,top},{stageWidth,stageHeight}};
	result.stats = {{left,top+stageHeight+14.f},{stageWidth,h-stageHeight-14.f}};
	const float switchY = top+stageHeight-78.f;
	result.member = {{center-126.f,switchY},{252.f,54.f}};
	result.memberPrev = {{center-194.f,switchY},{54.f,54.f}};
	result.memberNext = {{center+140.f,switchY},{54.f,54.f}};

	// Slot order follows the equipment definitions. Empty slots remain visible.
	std::vector<std::string> slots;
	for (const auto& def : catalog_->items())
		if (def.equipment() && std::find(slots.begin(),slots.end(),def.slot)==slots.end()) slots.push_back(def.slot);
	const auto columns = (slots.size()+1)/2;
	const float band = stageHeight-116.f;
	const float side = std::min({stageWidth*.174f,138.f,band/std::max<std::size_t>(1,columns)-12.f});
	for (std::size_t i=0; i<slots.size(); ++i)
	{
		const bool right = (i%2==1);
		const int n = static_cast<int>(right ? slots.size()/2 : columns);
		const float cy = top+22.f+band*(.5f+(static_cast<float>(i/2)-(n-1)*.5f)*.84f/n);
		const float sx = right ? left+stageWidth-side-22.f : left+22.f;
		result.slots.push_back({slots[i],{{sx,cy-side*.5f},{side,side}}});
	}

	const float tabHeight = 54.f;
	if (screen_==UiScreen::Inventory && !page.tabs.empty())
	{
		const float contentWidth = bagWidth-4.f*(page.tabs.size()-1);
		const float equal = contentWidth/page.tabs.size();
		float minimum = 0.f, longest = 0.f;
		for (const auto& tab : page.tabs)
		{
			minimum += tab.minWidth;
			longest = std::max(longest,tab.minWidth);
		}
		float tabX = x;
		for (const auto& tab : page.tabs)
		{
			const float width = longest<=equal ? equal : tab.minWidth*contentWidth/minimum;
			result.tabs.push_back({{tabX,top},{width,tabHeight}});
			tabX += width+4.f;
		}
	}
	const float detailX = x+bagWidth+gap, detailWidth = details*scale;
	result.details = {{detailX,top},{detailWidth,h}};
	result.action = {{detailX+25.f,bottom-92.f},{detailWidth-50.f,66.f}};
	result.grid = {{x,top+tabHeight+10.f},{bagWidth,h-tabHeight-10.f}};
	const float mid = result.grid.getCenter().x;
	result.previous = {{mid-132.f,bottom-70.f},{54.f,54.f}};
	result.next = {{mid+78.f,bottom-70.f},{54.f,54.f}};
	const float dx = (bagWidth-24.f)/page.columns;
	const float dy = (result.grid.size.y-102.f)/page.gridRows;
	for (int i=0; i<page.pageSize(); ++i)
		result.rows.push_back({{x+16.f+(i%page.columns)*dx,result.grid.position.y+16.f+(i/page.columns)*dy},{dx-8.f,dy-8.f}});

	// Gauges and stat labels use the same rectangles for painting and pointer input.
	const auto& stats = ui.status.combatStats;
	const float half = (stageWidth-2*19.f-40.f)*.5f;
	const float rowY = result.stats.position.y+53.f;
	const float step = (result.stats.size.y-124.f)/((stats.size()+3)/2);
	for (int i=0; i<2; ++i)
		result.statRows.push_back({i==0 ? "hp" : "mp",{{left+19.f+i*(half+40.f),rowY},{half,50.f}}});
	for (std::size_t i=0; i<stats.size()+2; ++i)
	{
		const auto id = i<stats.size() ? stats[i] : i==stats.size() ? "move" : "speed";
		result.statRows.push_back({id,{{left+19.f+(i%2)*(half+40.f),rowY+58.f+(i/2)*step},{half,step}}});
	}
	return result;
}

void FieldMenu::setParty(std::vector<PartyMember> party)
{
	orderEdit_.reset();
	resetStatusHelp();
	traitPage_ = 0;
	choosingHeal_.reset();
	party_ = std::move(party);
	if (bagMember_ >= party_.size()) bagMember_ = 0;
}

std::optional<SaveRequest> FieldMenu::takeSaveRequest()
{
	return std::exchange(saveRequest_, std::nullopt);
}

void FieldMenu::openLoadOnly()
{
	openPage("saveLoad", true);
	loadOnly_ = true;
}

void FieldMenu::initializeDisplay(sf::WindowBase& window, const std::filesystem::path& resources)
{
	settingsRoot_ = resources;
	const UserSettings settings(settingsRoot_);
	resources_.setAudioSettings(settings.audio);
	field_.setShowFollowers(settings.showFollowers);
	field_.shadowSettings().setEnabled(settings.shadowsEnabled);
	for (const auto& shade : resources_.shades)
		if (shade.id == settings.shade) shadeId_ = shade.id;
	if (available() && !display_.setFullscreen(window, settings.fullscreen))
		Log::warning("could not apply saved window mode");
}

void FieldMenu::applyDisplayRequest(sf::WindowBase& window)
{
	// Preview a drag immediately, then persist and play the confirmation once on release.
	if (armed_.ends_with(":slider")) return;
	const auto request = std::exchange(fullscreenRequest_, std::nullopt);
	const bool savePreferences = std::exchange(preferencesChanged_, false) || request.has_value();
	const bool saveZoom = std::exchange(zoomChanged_, false);
	if (!savePreferences && !saveZoom) return;
	settingsError_.clear();
	if (request)
	{
		onFocusLost();
		if (!display_.setFullscreen(window, *request))
		{
			settingsError_ = "ui.settings.displayError";
			return;
		}
	}
	if (saveZoom && !settingsRoot_.empty() && !UserSettings::saveCameraZoom(settingsRoot_, field_.cameraZoom()))
		settingsError_ = "ui.settings.saveError";
	if (savePreferences && !settingsRoot_.empty())
	{
		UserSettings settings(settingsRoot_);
		settings.language = activeLanguage().code;
		settings.shade = shadeId_;
		settings.fullscreen = display_.fullscreen();
		settings.showFollowers = field_.showFollowers();
		settings.shadowsEnabled = field_.shadowSettings().allEnabled();
		settings.audio = resources_.audioSettings();
		if (!settings.save()) settingsError_ = "ui.settings.saveError";
	}
	resources_.play("confirm");
}

void FieldMenu::setSaveSlots(std::vector<SaveSlotInfo> slots)
{
	saveSlots_ = std::move(slots);
	if (screen_ == UiScreen::SaveLoad && loadOnly_)
	{
		const auto first = std::find_if(saveSlots_.begin(), saveSlots_.end(), [](const SaveSlotInfo& slot) {
			return slot.status == SlotStatus::Saved || slot.hasBackup;
		});
		listIndex_ = first == saveSlots_.end() ? 0 : static_cast<int>(first - saveSlots_.begin());
	}
	if (screen_ == UiScreen::SaveLoad) refreshSelection();
}

void FieldMenu::finishSaveRequest(const SaveRequest& request, bool succeeded)
{
	if (request.action == SaveAction::Refresh) return;
	if (request.action == SaveAction::Store)
	{
		saveMessage_ = succeeded ? "saveDone" : "saveFailed";
		return;
	}
	if (succeeded)
	{
		rememberPage();
		screen_ = UiScreen::Closed;
		returnTo_ = UiScreen::Closed;
		armed_.clear();
		hoverId_.clear();
		stopRepeat();
		loadOnly_ = false;
		pickupNotice_ = {};
		noticeSeconds_ = noticeDuration;
		return;
	}
	saveMessage_ = "loadFailed";
	if (request.slot < 1 || request.slot > static_cast<int>(saveSlots_.size())) return;
	auto& slot = saveSlots_[request.slot - 1];
	if (request.action == SaveAction::LoadBackup) slot.hasBackup = false;
	else
	{
		slot.status = SlotStatus::Damaged;
		slot.summary.reset();
	}
	loadButtonSelected_ = false;
}

void FieldMenu::tickHudNotice(float seconds) noexcept
{
	noticeSeconds_ = std::max(0.f, noticeSeconds_ - seconds);
}

int FieldMenu::saveVisibleRows() const
{
	const auto panel = pageRect(UiScreen::SaveLoad);
	const float rowsHeight = panel.size.y - resources_.padding * 2.f - resources_.titleHeight
		- resources_.titleGap - resources_.buttonHeight - resources_.fontSmall * 2.f;
	return std::max(1, static_cast<int>(rowsHeight / (resources_.rowHeight + resources_.rowGap)));
}

std::string FieldMenu::loadAction() const
{
	if (saveSlots_.empty()) return {};
	const auto& slot = saveSlots_[listIndex_];
	if (slot.status == SlotStatus::Saved) return "load";
	if (slot.hasBackup) return "loadBackup";
	return {};
}

int FieldMenu::statusVisibleRows() const
{
	const auto panel = pageRect(UiScreen::Status);
	const float top = panel.position.y + resources_.padding + resources_.titleHeight + resources_.titleGap;
	const float bottom = panel.position.y + panel.size.y - resources_.padding - resources_.status.footerButton.y - resources_.sectionGap;
	const float stride = resources_.status.rowHeight + resources_.rowGap;
	if (!(stride > 0.f) || bottom <= top) return 1;
	const int fit = static_cast<int>((bottom - top + resources_.rowGap) / stride);
	return std::max(1, std::min(std::max(1, resources_.status.rowsPerPage), std::max(1, fit)));
}

FieldMenu::StatusListLayout FieldMenu::statusListLayout(sf::FloatRect panel) const
{
	StatusListLayout layout;
	const float top = panel.position.y + resources_.padding + resources_.titleHeight + resources_.titleGap;
	const int page = statusVisibleRows();
	const float rowH = resources_.status.rowHeight;
	const float gap = resources_.rowGap;
	const float x = panel.position.x + resources_.padding;
	const float width = panel.size.x - resources_.padding * 2.f;
	const int count = static_cast<int>(party_.size());
	for (int i = 0; i < page; ++i)
	{
		const int index = listScroll_ + i;
		if (index >= count) break;
		StatusRowGeom row;
		row.index = index;
		row.row = { { x, top + static_cast<float>(i) * (rowH + gap) }, { width, rowH } };
		row.rule = i > 0;
		layout.rows.push_back(row);
	}
	layout.footer = {
		{ panel.position.x + panel.size.x - resources_.padding - resources_.status.footerButton.x,
			panel.position.y + panel.size.y - resources_.padding - resources_.status.footerButton.y },
		resources_.status.footerButton
	};
	return layout;
}

BattleUnit FieldMenu::statusUnit(const PartyMember& member) const
{
	auto unit = partyBattleUnit(member,statusFlags_);
	if (const auto rules = battleTactics().rules)
		std::erase_if(unit.traits,[&](const auto& slot){ return rules->traits.definitionFor(slot).hidden; });
	return unit;
}

void FieldMenu::resetStatusHelp()
{
	statusKeyFocus_ = false;
	hoverId_.clear();
	pinnedHelp_.clear();
	helpScroll_ = 0;
	dismissedHelp_.clear();
	keyHelp_.clear();
	helpTime_ = 0.f;
}

std::vector<GrowthOption> FieldMenu::growthEntries() const
{
	if (orderEdit_ && !orderEdit_->growth.empty()) return orderEdit_->growth;
	const auto* member = statusMember();
	if (!member) return {};
	auto options = growthOptions(*member, statusFlags_);
	applyDisplayOrder(options,member->growthOrder,growthKey);
	return options;
}

void FieldMenu::beginOrderEdit(bool keyboard)
{
	if (orderEdit_ || !statusDetail_ || openingRequired_ || upgrade_ || !replacingWith_.empty()) return;
	if (!statusTabIs("stats") && !statusTabIs("growth") && !statusSkillsTab()) return;
	auto layout = statusDetailLayout(pageRect(screen_));
	if (layout.orderButton.size.x <= 0.f) return;
	auto& edit = orderEdit_.emplace();
	edit.traits = std::move(layout.traits);
	edit.growth = std::move(layout.growth);
	edit.skills = std::move(layout.skillIds);
	edit.originalOffset = edit.isList() ? skillScroll_ : traitPage_;
	edit.originalIndex = skillIndex_;
	if (keyboard || keyHelp_ == "traitEdit")
		edit.cursor = edit.isList() ? skillIndex_ : traitPage_*traitsPerPage;
	resetStatusHelp();
	stopRepeat();
	resources_.play("confirm");
}

void FieldMenu::chooseOrderSlot(int index)
{
	auto& edit = *orderEdit_;
	if (index < 0 || index >= edit.count()) return;
	if (edit.isList()) focusSkill(index);
	const int from = std::exchange(edit.picked, -1);
	edit.moved = -1;
	if (from < 0) edit.picked = index;
	else if (from != index)
	{
		const auto moveTo = [&](auto first) {
			if (from < index) std::rotate(first+from,first+from+1,first+index+1);
			else std::rotate(first+index,first+from,first+from+1);
		};
		if (!edit.skills.empty()) moveTo(edit.skills.begin());
		else if (!edit.growth.empty()) moveTo(edit.growth.begin());
		else moveTo(edit.traits.begin());
		edit.moved = index;
	}
	resources_.play(from == index ? "back" : "confirm");
}

void FieldMenu::finishOrderEdit(bool commit)
{
	if (!orderEdit_) return;
	const auto& edit = *orderEdit_;
	if (commit && !edit.skills.empty())
	{
		party_.at(listIndex_).skillOrder = edit.skills;
		submitLoadout();
	}
	else if (commit && !edit.growth.empty())
	{
		auto& order = party_.at(listIndex_).growthOrder;
		order.clear();
		for (const auto& item : edit.growth) order.push_back(growthKey(item));
		growthOrderChange_.emplace(listIndex_, order);
	}
	else if (commit)
	{
		auto& order = party_.at(listIndex_).traitOrder;
		order.clear();
		for (const auto& trait : edit.traits) order.push_back(trait.id);
		traitOrderChange_.emplace(listIndex_, order);
	}
	else if (edit.isList())
	{
		skillIndex_ = edit.originalIndex;
		skillScroll_ = edit.originalOffset;
	}
	else traitPage_ = edit.originalOffset;
	orderEdit_.reset();
	armed_.clear();
	resetStatusHelp();
	stopRepeat();
	resources_.play(commit ? "confirm" : "back");
}

void FieldMenu::turnTraitPage(int delta)
{
	const int last = statusDetailLayout(pageRect(screen_)).pageCount - 1;
	const int page = std::clamp(traitPage_ + delta, 0, last);
	if (traitPage_ == page) return;
	traitPage_ = page;
	if (orderEdit_) orderEdit_->cursor = orderEdit_->moved = -1;
	resetStatusHelp();
	resources_.play("confirm");
}

void FieldMenu::updateOrderEdit(const KeyManager& keys, float seconds)
{
	auto& edit = *orderEdit_;
	const int count = edit.count();
	const int columns = edit.isList() ? 1 : traitColumns;
	int delta = 0;
	if (stepped(keys,KeyAction::MoveLeft,seconds)) delta = -1;
	if (stepped(keys,KeyAction::MoveRight,seconds)) delta = 1;
	if (stepped(keys,KeyAction::MoveUp,seconds)) delta = -columns;
	if (stepped(keys,KeyAction::MoveDown,seconds)) delta = columns;
	const int start = edit.isList() ? skillIndex_ : traitPage_*traitsPerPage;
	if (keys.pressed(KeyAction::BattleCommandNext))
		edit.cursor = edit.cursor == count ? start : count;
	else if (delta)
	{
		const int origin = edit.cursor < 0 || edit.cursor == count ? start : edit.cursor;
		const int next = edit.cursor < 0 && !edit.isList() ? start : origin+delta;
		edit.cursor = std::clamp(next,0,count-1);
		if (edit.isList())
		{
			focusSkill(edit.cursor);
			playMove("skill:"+std::to_string(edit.cursor));
		}
		else
		{
			traitPage_ = edit.cursor/traitsPerPage;
			playMove("trait:"+edit.traits[edit.cursor].id);
		}
	}
	if (!keys.pressed(KeyAction::Interact)) return;
	if (edit.cursor == count) { finishOrderEdit(true); return; }
	if (edit.cursor < 0) edit.cursor = start;
	chooseOrderSlot(edit.cursor);
}

void FieldMenu::cycleMember()
{
	if (party_.size() < 2) return;
	listIndex_ = (listIndex_ + 1) % static_cast<int>(party_.size());
	const int rows = statusVisibleRows();
	listScroll_ = std::clamp(listScroll_, std::max(0, listIndex_ - rows + 1), listIndex_);
	statIndex_ = skillIndex_ = skillScroll_ = traitPage_ = 0;
	resetStatusHelp();
	resources_.play("confirm");
}

std::vector<std::string> FieldMenu::statusEntries() const
{
	static const std::vector<std::string> empty;
	const auto* member = statusMember();
	if (!member) return empty;
	if (statusTabIs("growth"))
	{
		std::vector<std::string> entries;
		for (const auto& item : growthEntries()) entries.push_back(growthKey(item));
		return entries;
	}
	if (statusSkillsTab())
	{
		if (!replacingWith_.empty()) return member->equippedSkills;
		if (orderEdit_) return orderEdit_->skills;
		if (!member->skillOrder.empty())
		{
			auto entries = member->skills;
			applyDisplayOrder(entries,member->skillOrder,std::identity{});
			return entries;
		}
		auto entries = member->equippedSkills;
		for (const auto& id : member->skills)
			if (std::find(member->equippedSkills.begin(), member->equippedSkills.end(), id) == member->equippedSkills.end())
				entries.push_back(id);
		return entries;
	}
	if (catalog_ && !catalog_->items().empty() && !previewLoaded_ && statusTabIs("gear"))
	{
		std::vector<std::string> entries;
		for (const auto& item : catalog_->items())
			if (item.equipment() && bag_.equipped(member->id, item.slot) == item.id) entries.push_back(item.id);
		return entries;
	}
	const auto& gear = resources_.status.equipment;
	const auto it = gear.find(member->id);
	return statusTabIs("gear") && it != gear.end() ? it->second : empty;
}

int FieldMenu::skillPageSize() const
{
	const auto& ui = resources_;
	const auto& style = ui.status;
	const float height = pageRect(UiScreen::Status).size.y - 2.f * ui.padding - ui.titleHeight
		- 3.f * ui.titleGap - style.detailPortrait - ui.buttonHeight - style.footerButton.y - ui.sectionGap;
	const float available = height - (statusSkillsTab() || statusTabIs("growth") ? 70.f : 20.f);
	const int fit = static_cast<int>((available + ui.rowGap) / (style.skillRowHeight + ui.rowGap));
	return std::max(1, std::min(style.skillsPerPage, fit));
}

void FieldMenu::focusSkill(int index)
{
	const int page = skillPageSize();
	const int count = static_cast<int>(statusEntries().size());
	skillIndex_ = std::clamp(index, 0, std::max(0, count - 1));
	skillScroll_ = std::clamp(skillScroll_, std::max(0, skillIndex_ - page + 1), std::min(skillIndex_, std::max(0, count - page)));
}

void FieldMenu::requestOpeningSlot(const PartyMember& member, const std::string& skill)
{
	openPage("status", true);
	setParty({member});
	openStatusDetail(0);
	statusTab_ = 0;
	while (!statusSkillsTab() && statusTab_+1 < static_cast<int>(resources_.status.tabs.size())) ++statusTab_;
	if (!statusSkillsTab()) fail("story skill selection requires status.skills tab");
	openingRequired_ = true;
	replacingWith_ = skill;
}

void FieldMenu::requestUpgrade()
{
	if (orderEdit_ || upgrade_ || !statusDetail_ || !statusTabIs("growth") || !statusMember() || openingRequired_) return;
	const auto options = growthEntries();
	if (skillIndex_ < 0 || skillIndex_ >= static_cast<int>(options.size())) return;
	const auto& option = options[skillIndex_];
	if (!option.canUpgrade(statusMember()->growth)) return;
	upgrade_.emplace(listIndex_, option);
	resources_.play("confirm");
}

const SkillDefinition* FieldMenu::selectedHeal() const
{
	if (screen_ != UiScreen::Status || !statusDetail_ || !statusSkillsTab() || openingRequired_ || orderEdit_
		|| !replacingWith_.empty() || !statusMember()) return nullptr;
	const auto entries = statusEntries();
	if (skillIndex_ < 0 || skillIndex_ >= static_cast<int>(entries.size())) return nullptr;
	const auto& member = *statusMember();
	const auto* skill = actorSkill(member.id,entries[skillIndex_],member.growth);
	return skill && skill->effect == SkillEffect::Heal ? skill : nullptr;
}

bool FieldMenu::canRecover(std::size_t target) const
{
	if (!choosingHeal_ || target >= party_.size()) return false;
	const auto& selection = *choosingHeal_;
	if (selection.caster)
		return FieldHeal{*selection.caster,selection.id,target}.amount(party_,statusFlags_) > 0;
	return catalog_ && catalog_->action(bag_,party_[target],catalog_->get(selection.id)) == ItemAction::Use;
}

void FieldMenu::chooseHealTarget(bool keyboard, const std::string& item)
{
	if (party_.empty() || choosingHeal_ || healRequest_ || itemRequest_) return;
	if (item.empty())
	{
		const auto* skill = selectedHeal();
		if (!skill) return;
		choosingHeal_ = HealSelection{skill->id,static_cast<std::size_t>(listIndex_)};
	}
	else
	{
		// Reuse the party list without losing the inventory tab, page or selected stack.
		choosingHeal_ = HealSelection{item,std::nullopt};
		rememberPage();
		screen_ = UiScreen::Status;
		listIndex_ = static_cast<int>(bagMember_);
		listScroll_ = 0;
	}
	statusDetail_ = false;
	for (std::size_t i = 0; i < party_.size(); ++i)
	{
		if (canRecover(i)) { listIndex_ = static_cast<int>(i); break; }
	}
	resetStatusHelp();
	statusKeyFocus_ = keyboard;
	refreshSelection();
	armed_.clear();
	stopRepeat();
	resources_.play("confirm");
}

void FieldMenu::finishHeal(int target)
{
	if (!choosingHeal_) return;
	const auto& selection = *choosingHeal_;
	if (target >= 0)
	{
		const auto index = static_cast<std::size_t>(target);
		if (healRequest_ || itemRequest_ || selection.animating() || !canRecover(index)) return;
		if (selection.caster) healRequest_ = FieldHeal{*selection.caster,selection.id,index};
		else itemRequest_.emplace(index,selection.id);
		listIndex_ = target;
		refreshSelection();
		stopRepeat();
		return;
	}
	resources_.play("back");
	const auto caster = selection.caster;
	choosingHeal_.reset();
	if (caster)
	{
		listIndex_ = static_cast<int>(*caster);
		refreshSelection();
		statusDetail_ = true;
	}
	else
	{
		screen_ = UiScreen::Inventory;
		restorePage(pageId(screen_));
	}
	resetStatusHelp();
	armed_.clear();
	stopRepeat();
}

void FieldMenu::showRecovery(const std::vector<PartyMember>& party, std::size_t target,
	const std::string& id, std::optional<std::size_t> caster)
{
	if (!choosingHeal_ || choosingHeal_->caster != caster || choosingHeal_->id != id)
	{
		setParty(party);
		return;
	}
	// Only animate the actual change, including partial restores near the cap.
	auto& selection = *choosingHeal_;
	selection.target = target;
	selection.hpGain = party.at(target).hp - party_.at(target).hp;
	selection.mpGain = std::max(0,party.at(target).mp - party_.at(target).mp);
	selection.spent = caster ? party_.at(*caster).mp - party.at(*caster).mp : 0;
	selection.elapsed = 0.f;
	party_ = party;
}

void FieldMenu::submitLoadout()
{
	auto& member = party_.at(listIndex_);
	// A reserve may appear between two active rows. Only active skills occupy battle slots.
	applyDisplayOrder(member.equippedSkills,member.skillOrder,std::identity{});
	validateEquippedSkills(member.skills,member.equippedSkills,member.id);
	loadoutChange_ = LoadoutChange{static_cast<std::size_t>(listIndex_),member.equippedSkills,member.skillOrder};
}

void FieldMenu::editSkills()
{
	if (orderEdit_ || !statusDetail_ || !statusSkillsTab() || !statusMember()) return;
	const auto entries = statusEntries();
	if (skillIndex_ < 0 || skillIndex_ >= static_cast<int>(entries.size())) return;
	auto& member = party_[listIndex_];
	auto& slots = member.equippedSkills;
	auto selected = entries[skillIndex_];
	if (!replacingWith_.empty())
	{
		if (openingRequired_)
		{
			openingSlot_ = skillIndex_;
			openingRequired_ = false;
			replacingWith_.clear();
			statusDetail_ = false;
			screen_ = UiScreen::Closed;
			stopRepeat();
			resources_.play("confirm");
			return;
		}
		selected = std::exchange(replacingWith_, {});
		member.replaceEquippedSkill(skillIndex_,selected);
	}
	else if (const auto active = std::find(slots.begin(),slots.end(),selected); active != slots.end())
	{
		slots.erase(active);
	}
	else if (static_cast<int>(slots.size()) < maxEquippedSkills())
	{
		slots.push_back(selected);
	}
	else
	{
		replacingWith_ = selected;
		focusSkill(0);
		resources_.play("open");
		return;
	}
	submitLoadout();
	const auto updated = statusEntries();
	focusSkill(static_cast<int>(std::find(updated.begin(),updated.end(),selected)-updated.begin()));
	resources_.play("confirm");
}

FieldMenu::StatusDetailLayout FieldMenu::statusDetailLayout(sf::FloatRect panel) const
{
	StatusDetailLayout layout;
	const float x = panel.position.x + resources_.padding;
	const float width = panel.size.x - resources_.padding * 2.f;
	const float top = panel.position.y + resources_.padding + resources_.titleHeight + resources_.titleGap;
	const float tabsY = top + resources_.status.detailPortrait + resources_.titleGap;
	layout.switchMember = {{x+width-140.f,top}, {140.f,resources_.status.detailPortrait}};
	const int tabCount = std::max(1, static_cast<int>(resources_.status.tabs.size()));
	const float tabW = (width - resources_.buttonGap * static_cast<float>(tabCount - 1)) / static_cast<float>(tabCount);
	for (int i = 0; i < static_cast<int>(resources_.status.tabs.size()); ++i)
	{
		layout.tabs.push_back({
			{ x + static_cast<float>(i) * (tabW + resources_.buttonGap), tabsY },
			{ tabW, resources_.buttonHeight }
		});
	}
	layout.contentTop = tabsY + resources_.buttonHeight + resources_.titleGap;
	layout.footer = {
		{ panel.position.x + panel.size.x - resources_.padding - resources_.status.footerButton.x,
			panel.position.y + panel.size.y - resources_.padding - resources_.status.footerButton.y },
		resources_.status.footerButton
	};
	const float contentBottom = layout.footer.position.y - resources_.sectionGap;
	if (orderEdit_)
	{
		layout.orderDone = {{x+width-128.f,layout.footer.position.y},{128.f,layout.footer.size.y}};
		layout.orderCancel = {{layout.orderDone.position.x-resources_.buttonGap-128.f,layout.footer.position.y},layout.orderDone.size};
	}
	const float listW = std::min(resources_.status.skillListWidth, width * 0.55f);
	layout.skills = { { x, layout.contentTop }, { listW, std::max(0.f, contentBottom - layout.contentTop) } };
	layout.info = {
		{ x + listW + resources_.sectionGap, layout.contentTop },
		{ std::max(0.f, width - listW - resources_.sectionGap), layout.skills.size.y }
	};
	const auto* member = statusMember();
	if (member && statusTabIs("stats"))
	{
		const auto& style = resources_.status;
		const auto unit = statusUnit(*member);
		layout.traits = orderEdit_ ? orderEdit_->traits : unit.traits;
		if (!orderEdit_)
			applyDisplayOrder(layout.traits,member->traitOrder,[](const auto& slot) -> const auto& {return slot.id;});
		const int count = static_cast<int>(layout.traits.size());
		layout.pageCount = std::max(1,(count+traitsPerPage-1)/traitsPerPage);
		layout.firstTrait = std::min(traitPage_,layout.pageCount-1)*traitsPerPage;
		const int visible = std::min(traitsPerPage,count-layout.firstTrait);
		const float gap = resources_.buttonGap;
		const float cardW = (width+gap)/traitColumns-gap;
		constexpr float rowGap = 6.f;
		const float cardH = (style.traitHeight-rowGap)*.5f;
		const float cardY = contentBottom-style.traitHeight;
		const float headingY = cardY-44.f;
		float right = x+width;
		if (layout.pageCount > 1)
		{
			layout.traitNext = {{right-40.f,headingY},{40.f,36.f}};
			layout.traitPages = {{right-132.f,headingY},{92.f,36.f}};
			layout.traitPrev = {{right-172.f,headingY},{40.f,36.f}};
			right = layout.traitPrev.position.x-gap;
		}
		if (count > 1)
		{
			layout.orderButton = {{right-148.f,headingY},{148.f,36.f}};
			right = layout.orderButton.position.x-gap;
		}
		layout.traitHeading = {{x,headingY},{right-x,36.f}};
		for (int i=0;i<visible;++i)
			layout.cards.push_back({{x+(i%traitColumns)*(cardW+gap),cardY+(i/traitColumns)*(cardH+rowGap)},{cardW,cardH}});
		const float rowY = layout.contentTop+40.f;
		const float space = layout.traitHeading.position.y-rowY-8.f;
		const float columnW = (width-resources_.sectionGap)/2.f;
		const auto buildRows = [&](std::vector<sf::FloatRect>& rows, float start, int n)
		{
			const float height = space/std::max(1,n);
			for (int i=0;i<n;++i) rows.push_back({{start,rowY+i*height},{columnW,height}});
		};
		buildRows(layout.basic,x,statCount());
		buildRows(layout.combat,x+columnW+resources_.sectionGap,static_cast<int>(style.combatStats.size()));
		if (orderEdit_) return layout;
		layout.help = !pinnedHelp_.empty() ? pinnedHelp_ : !keyHelp_.empty() ? keyHelp_
			: helpTime_ >= style.hoverDelay && dismissedHelp_ != hoverId_ ? hoverId_ : "";
		if (layout.help.starts_with("basic:") && space>0.f)
		{
			// Keep the hovered row and its value visible. Cover whole rows in the other column.
			const float step = layout.combat.front().size.y;
			const float height = std::min(space, 3.f*step);
			for (std::size_t i=0; i<layout.basic.size(); ++i)
			{
				if (layout.help != "basic:"+basicStatId(i)) continue;
				const float top = layout.basic[i].getCenter().y-rowY-height*.5f;
				const float offset = std::clamp(std::round(top/step)*step, 0.f, space-height);
				layout.tip = {{layout.combat.front().position.x,rowY+offset},{columnW,height}};
				break;
			}
		}
		else if (layout.help.starts_with("combat:"))
			layout.tip = {{x,layout.contentTop},{columnW,space+40.f}};
		for (std::size_t i=0;i<layout.cards.size();++i)
		{
			if (layout.help != "trait:"+layout.traits[layout.firstTrait+i].id) continue;
			const float center = layout.cards[i].position.x+cardW*.5f;
			// Start at a row boundary so text never peeks above the tooltip.
			const float height = space > 0.f ? std::min(space,
				std::ceil(216.f/layout.basic.front().size.y)*layout.basic.front().size.y) : 0.f;
			layout.tip = {{std::clamp(center-columnW*.5f,x,x+width-columnW),layout.traitHeading.position.y-height-9.f},
				{columnW,height}};
		}
		if (layout.tip.size.y > 0.f) layoutStatusHelp(layout, unit, member->profile);
		if (member->availablePoints()>0)
			for (const auto& row : layout.basic)
				layout.statButtons.push_back({{x+columnW-54.f,row.position.y+2.f},{52.f,row.size.y-4.f}});
	}
	const bool growth = statusTabIs("growth");
	if (growth) layout.growth = growthEntries();
	else layout.skillIds = statusEntries();
	if (statusSkillsTab() && member)
	{
		layout.equipped = member->equippedSkills;
		if (orderEdit_) applyDisplayOrder(layout.equipped,layout.skillIds,std::identity{});
	}
	const int count = static_cast<int>(growth ? layout.growth.size() : layout.skillIds.size());
	const int page = skillPageSize();
	if (statusSkillsTab() || growth)
	{
		layout.skillHeader = {{x + 16.f, layout.contentTop + 6.f}, {listW - 32.f, 50.f}};
		if (count > 1 && replacingWith_.empty() && !openingRequired_)
			layout.orderButton = {{x+listW-164.f,layout.skillHeader.getCenter().y-19.f},{148.f,38.f}};
		if (count)
		{
			const float left = layout.info.position.x + 20.f;
			const float span = layout.info.size.x - 40.f;
			const float y = contentBottom - 72.f;
			const bool usable = selectedHeal() != nullptr;
			const float width = usable ? (span - resources_.buttonGap)*.5f : span;
			if (usable) layout.fieldUse = {{left,y},{width,54.f}};
			layout.equip = {{left+span-width,y},{width,54.f}};
		}
	}
	const float rowH = resources_.status.skillRowHeight;
	for (int i = 0; i < page; ++i)
	{
		const int index = skillScroll_ + i;
		if (index >= count) break;
		const float y = layout.skills.position.y + (layout.skillHeader.size.y > 0.f ? 62.f : 12.f) + static_cast<float>(i) * (rowH + resources_.rowGap);
		if (y + rowH > layout.skills.position.y + layout.skills.size.y - 8.f) break;
		layout.skillRows.push_back({
			{ layout.skills.position.x + 12.f, y },
			{ std::max(0.f, layout.skills.size.x - 24.f), rowH }
		});
	}
	return layout;
}

const PartyMember* FieldMenu::statusMember() const
{
	if (listIndex_ < 0 || listIndex_ >= static_cast<int>(party_.size())) return nullptr;
	return &party_[static_cast<std::size_t>(listIndex_)];
}

bool FieldMenu::statusTabIs(std::string_view id) const
{
	if (statusTab_ < 0 || statusTab_ >= static_cast<int>(resources_.status.tabs.size())) return false;
	return resources_.status.tabs[static_cast<std::size_t>(statusTab_)].id == id;
}

bool FieldMenu::statusSkillsTab() const { return statusTabIs("skills"); }

int FieldMenu::statCount() const
{
	const auto* member = statusMember();
	return static_cast<int>(resources_.status.stats.size()) + (member && member->heartUnlocked ? 1 : 0);
}

std::string FieldMenu::basicStatId(std::size_t index) const
{
	const auto& stats = resources_.status.stats;
	return index < stats.size() ? stats[index].id : "heart";
}

void FieldMenu::requestPoint(int index)
{
	const auto* member = statusMember();
	if (!member || !statusDetail_ || !statusTabIs("stats") || member->availablePoints() <= 0
		|| allocation_ || index < 0 || index >= statCount()) return;
	statIndex_ = index;
	allocation_.emplace(member->id, basicStatId(index));
	resources_.play("confirm");
}

void FieldMenu::openStatusDetail(int index)
{
	if (screen_ != UiScreen::Status) return;
	if (index < 0 || index >= static_cast<int>(party_.size())) return;
	if (choosingHeal_) { finishHeal(index); return; }
	listIndex_ = index;
	refreshSelection();
	statusDetail_ = true;
	statusTab_ = 0;
	while (!statusTabIs("stats") && statusTab_+1 < static_cast<int>(resources_.status.tabs.size())) ++statusTab_;
	traitPage_ = 0;
	resetStatusHelp();
	statIndex_ = 0;
	skillIndex_ = 0;
	skillScroll_ = 0;
	lastMoveId_.clear();
	resources_.play("confirm");
}

std::string FieldMenu::classLabel(const PartyMember& member) const
{
	if (member.classId.empty()) return labelOf(resources_.labels, "unknown");
	const auto found = resources_.status.classes.find(member.classId);
	if (found != resources_.status.classes.end()) return found->second;
	return localizedText("class." + member.classId + ".name",member.classId);
}

std::string FieldMenu::poolText(bool profile, int current, int maximum) const
{
	if (!profile) return labelOf(resources_.labels, "unknown");
	return fill(labelOf(resources_.status.labels, "pool"), {
		{ "current", std::to_string(current) },
		{ "max", std::to_string(maximum) }
	});
}

float FieldMenu::gaugeRatio(bool profile, int current, int maximum) const
{
	if (!profile || maximum <= 0) return 0.f;
	return std::clamp(static_cast<float>(current) / static_cast<float>(maximum), 0.f, 1.f);
}

std::string FieldMenu::gaugeLabel(const std::string& id) const
{
	for (const auto& gauge : resources_.status.gauges)
		if (gauge.id == id) return gauge.label;
	return id;
}

std::string FieldMenu::skillCostText(const SkillDefinition& skill) const
{
	return fill(labelOf(resources_.status.labels, "skillCost"), {
		{ "resource", gaugeLabel("mp") },
		{ "cost", std::to_string(skill.cost) }
	});
}

std::string FieldMenu::skillEffectText(const SkillDefinition& skill) const
{
	const auto* member = statusMember();
	return resources_.skillEffectText(skill, battleTactics().rules.get(), member ? statusUnit(*member) : BattleUnit{});
}

std::string FieldMenu::primaryLabel(PrimaryStat stat) const
{
	const char* key = "none";
	switch (stat)
	{
	case PrimaryStat::Strength: key = "strength"; break;
	case PrimaryStat::Agility: key = "agility"; break;
	case PrimaryStat::Vitality: key = "vitality"; break;
	case PrimaryStat::Endurance: key = "endurance"; break;
	case PrimaryStat::Intelligence: key = "intelligence"; break;
	case PrimaryStat::Willpower: key = "willpower"; break;
	case PrimaryStat::None: break;
	}
	const auto found = resources_.status.primary.find(key);
	return found == resources_.status.primary.end() ? labelOf(resources_.labels, "unknown") : found->second;
}

void FieldMenu::runPreviewSelfTest()
{
	if (!available() || resources_.inventory.tabs.empty()) return;
	auto previous = std::move(preview_);
	const bool loaded = previewLoaded_;
	preview_ = {};
	previewLoaded_ = true;
	preview_.base = { { "hp", 26 }, { "maxHp", 50 }, { "defense", 2 } };
	UiItem healing;
	healing.tab = resources_.inventory.tabs.front().id;
	healing.effect["hp"] = 20;
	healing.usable = true;
	healing.count = 5;
	UiItem equipment;
	equipment.category = "equipment";
	equipment.count = 1;
	equipment.bonus["defense"] = 2;
	preview_.items = { healing, equipment };
	const auto previousScreen = screen_;
	const int previousTab = tabIndex_, previousIndex = listIndex_;
	tabIndex_ = listIndex_ = 0;
	screen_ = UiScreen::Inventory;
	useSelected();
	if (mapInt(preview_.base, "hp") != 46 || preview_.items.front().count != 4)
		fail("preview item did not heal exactly once");
	screen_ = UiScreen::Equipment;
	listIndex_ = 0;
	useSelected();
	if (!preview_.items.back().equipped) fail("preview equipment not applied");
	useSelected();
	if (preview_.items.back().equipped) fail("preview equipment not removed");
	screen_ = previousScreen;
	tabIndex_ = previousTab;
	listIndex_ = previousIndex;
	preview_ = std::move(previous);
	previewLoaded_ = loaded;
	Log::info("field menu preview self-test passed");
}

void FieldMenu::preparePanorama()
{
	const auto& world = field_.world();
	const int chapter = world.currentChapter();
	const auto config = resources_.panoramas.find(chapter);
	if (config == resources_.panoramas.end() || diagram_.places.empty())
	{
		panorama_ = {};
		return;
	}
	auto& cache = panorama_;
	// Recheck the active slot even if the two slots have identical local maps.
	cache.worldMarkers.clear();
	const auto& visits = field_.visitedWorldMaps();
	const auto& markers = resources_.worldMap.places;
	for (std::size_t i = 0; i < markers.size(); ++i)
	{
		const auto& place = markers[i];
		if (!place.chapter) continue;
		const bool visited = std::any_of(visits.begin(), visits.end(), [&](const auto& key) {
			if (key[0] != *place.chapter) return false;
			return place.maps.empty() ||
				std::find(place.maps.begin(), place.maps.end(), sf::Vector2i{key[1],key[2]}) != place.maps.end();
		});
		if (visited) cache.worldMarkers.push_back(i);
	}
	const auto& pages = config->second.sheets;
	std::vector<std::pair<int,int>> known;
	for (const auto& place : diagram_.places) known.emplace_back(place.position.x, place.position.y);
	std::sort(known.begin(), known.end());
	if (cache.chapter != chapter || cache.visited != known)
	{
		cache.chapter = chapter;
		cache.visited = std::move(known);
		cache.bounds = {};
		++cache.rebuilds;
		cache.sheets.clear();
		const auto visited = [&](sf::Vector2i p) {
			return std::binary_search(cache.visited.begin(), cache.visited.end(), std::pair{p.x,p.y});
		};
		std::set<std::filesystem::path> retained;
		for (std::size_t i = 0; i < pages.size(); ++i)
		{
			PanoramaCache::Sheet sheet{i};
			const auto& layers = pages[i].layers;
			for (std::size_t j = 0; j < layers.size(); ++j)
			{
				const auto& layer = layers[j];
				// Entering an outdoor district reveals all its buildings. Starting
				// inside a building never reveals its surroundings in reverse.
				if (!visited(layer.site.position) && !(layer.district && visited(*layer.district))) continue;
				sheet.visible.push_back(j);
				retained.insert(layer.image);
			}
			if (!sheet.visible.empty()) cache.sheets.push_back(std::move(sheet));
		}
		std::erase_if(cache.textures, [&](const auto& entry) { return !retained.contains(entry.first); });
	}
	const auto& current = diagram_.places.front();
	for (const auto& sheet : cache.sheets)
	{
		const auto& page = pages[sheet.index];
		for (const auto j : sheet.visible)
		{
			const auto& layer = page.layers[j];
			if (layer.site.position != current.position) continue;
			cache.focus = layer.pin;
			if (!current.indoor)
			{
				const auto tile = field_.landedTile();
				cache.focus += page.xAxis * float(tile.x) + page.yAxis * float(tile.y)
					+ page.rise * float(world.current().elevationAt(tile.x,tile.y));
			}
			cache.home = cache.center = cache.focus;
			selectMapScale(false);
			if (cache.sheets.empty() || current.indoor) return;
			// Frame the current region when it fits. On a longer axis keep the
			// current field in view. Neither operation changes the tile scale.
			const auto& layout = config->second;
			const auto available = mapChart(pageRect(UiScreen::Map)).size / layout.chapterScale;
			const auto middle = sheet.bounds.getCenter();
			const auto fieldSize = sf::Vector2f(cache.textures.at(layer.image).getSize());
			const auto fieldCenter = layer.offset + fieldSize * .5f;
			if (sheet.bounds.size.x <= available.x) cache.center.x = middle.x;
			else if (fieldSize.x <= available.x) cache.center.x = fieldCenter.x;
			if (sheet.bounds.size.y <= available.y) cache.center.y = middle.y;
			else if (fieldSize.y <= available.y) cache.center.y = fieldCenter.y;
			panMap({});
			cache.home = cache.center;
			return;
		}
	}
	cache = {}; // Missing current location in an older pack.
}

bool FieldMenu::indoorMap() const
{
	return !panorama_.sheets.empty() && !panorama_.world && diagram_.places.front().indoor;
}

bool FieldMenu::hasWorldMap() const
{
	return !panorama_.sheets.empty() && !panorama_.worldMarkers.empty();
}

sf::FloatRect FieldMenu::mapChart(sf::FloatRect panel) const
{
	const auto& ui = resources_;
	const float top = ui.padding + ui.titleHeight + ui.titleGap;
	const float footer = (indoorMap() || panorama_.world) ? 0.f : ui.footerHeight;
	return {panel.position + sf::Vector2f{ui.padding,top},
		panel.size - sf::Vector2f{2.f * ui.padding,top + ui.padding + footer}};
}

void FieldMenu::selectMapScale(bool world)
{
	auto& cache = panorama_;
	if (cache.sheets.empty()) return;
	cache.drag.reset();
	if (world)
	{
		if (!hasWorldMap()) return;
		auto& texture = cache.worldTexture;
		if (!texture.getSize().x)
		{
			const auto& file = resources_.worldMap.image;
			if (!texture.loadFromFile(file))
			{
				Log::warning("map texture unavailable: " + file.generic_string());
				resources_.worldMap = {};
				cache.worldMarkers.clear();
				return;
			}
			texture.setSmooth(true);
		}
		cache.world = true;
		return;
	}
	cache.world = false;
	const auto& layout = resources_.panoramas.at(cache.chapter);
	const bool single = indoorMap();
	if (cache.bounds.size.x <= 0.f)
	{
		const auto include = [](sf::FloatRect& box, sf::FloatRect rect) {
			if (box.size.x <= 0.f) { box = rect; return; }
			const auto end = box.position + box.size;
			const auto right = rect.position + rect.size;
			box.position = {std::min(box.position.x,rect.position.x),std::min(box.position.y,rect.position.y)};
			box.size = sf::Vector2f{std::max(end.x,right.x),std::max(end.y,right.y)} - box.position;
		};
		for (auto& sheet : cache.sheets)
		{
			const auto& page = layout.sheets[sheet.index];
			for (const auto j : sheet.visible)
			{
				const auto& layer = page.layers[j];
				if (single && layer.site.position != diagram_.places.front().position) continue;
				auto [entry, fresh] = cache.textures.try_emplace(layer.image);
				auto& image = entry->second;
				if (fresh)
				{
					if (!image.loadFromFile(layer.image))
					{
						Log::warning("map texture unavailable: " + layer.image.generic_string());
						cache = {};
						return;
					}
					image.setSmooth(true);
					++cache.uploads;
				}
				// A house only needs its own facade.
				if (single) return;
				include(sheet.bounds, {layer.offset, sf::Vector2f(image.getSize())});
				include(sheet.bounds, {layer.label, {1.f,1.f}});
			}
			include(cache.bounds, sheet.bounds);
		}
	}
	if (!single) panMap({});
}

void FieldMenu::panMap(sf::Vector2f delta)
{
	auto& cache = panorama_;
	if (cache.sheets.empty() || cache.world || indoorMap()) return;
	const auto& layout = resources_.panoramas.at(cache.chapter);
	const auto chart = mapChart(pageRect(UiScreen::Map));
	const auto half = (chart.size * .5f - sf::Vector2f{layout.margin,layout.margin}) / layout.chapterScale;
	const auto min = cache.bounds.position + half;
	const auto max = cache.bounds.position + cache.bounds.size - half;
	const auto middle = cache.bounds.getCenter();
	cache.center += delta / layout.chapterScale;
	cache.center.x = min.x < max.x ? std::clamp(cache.center.x, min.x, max.x) : middle.x;
	cache.center.y = min.y < max.y ? std::clamp(cache.center.y, min.y, max.y) : middle.y;
}

sf::FloatRect FieldMenu::mapScaleTab(sf::FloatRect panel, bool world) const
{
	const float width = resources_.panoramas.at(panorama_.chapter).tabWidth;
	const float offset = world ? resources_.iconGap * .5f : -width - resources_.iconGap * .5f;
	return {{panel.getCenter().x + offset, panel.position.y + resources_.padding}, {width, resources_.backSize.y}};
}

FieldMenu::MapDiagram FieldMenu::visitedMap() const
{
	MapDiagram result;
	const auto& world = field_.world();
	const int chapter = world.currentChapter();
	if (const auto it = resources_.atlases.find(chapter); it != resources_.atlases.end())
	{
		const auto& atlas = it->second;
		result.local = true;
		// Only revealed tiles and labels determine the frame, including on a one-tile save.
		bool fresh = true;
		const auto include = [&](sf::Vector2i p) {
			if (fresh) { result.first = result.last = p; fresh = false; }
			result.first = { std::min(p.x, result.first.x), std::min(p.y, result.first.y) };
			result.last = { std::max(p.x, result.last.x), std::max(p.y, result.last.y) };
		};
		const sf::Vector2i worldMap{world.currentMapX(), world.currentMapY()};
		const auto tile = field_.landedTile();
		const auto& visited = field_.visitedTiles();
		for (const auto& [x, y, u, v] : visited)
		{
			const auto sheet = atlas.sheets.find({x, y});
			if (sheet == atlas.sheets.end()) continue;
			auto p = sheet->second + sf::Vector2i{u, v};
			if (!sf::IntRect{{}, atlas.size}.contains(p)) continue;
			result.trail.push_back(p);
			include(p);
			if (x == worldMap.x && y == worldMap.y && u == tile.x && v == tile.y) result.cursor = p;
		}
		for (const auto& site : atlas.sites)
		{
			const auto has = [&](int x, int y) { return !site.area || site.area->contains({x, y}); };
			bool seen = false;
			for (auto t = visited.lower_bound({site.map.x, site.map.y, 0, 0});
				t != visited.end() && (*t)[0] == site.map.x && (*t)[1] == site.map.y; ++t)
				if (has((*t)[2], (*t)[3])) { seen = true; break; }
			if (!seen) continue;
			result.places.push_back(site.place);
			include(site.place.position);
			if (worldMap == site.map && has(tile.x, tile.y))
			{
				result.here = site.place.label;
				if (!result.cursor) result.cursor = site.place.position;
			}
		}
		return result;
	}
	// Start from the player's history, never from the chapter's exits or available events.
	const auto add = [&](Cell map) {
		const auto it = resources_.mapPlaces.find({ chapter, map.x, map.y });
		UiMapPlace place = it != resources_.mapPlaces.end() ? it->second : UiMapPlace{ { map.x, map.y } };
		if (place.label.empty()) place.label = mapNameKey(chapter, map.x, map.y);
		const auto p = place.position;
		for (std::size_t i = 0; i < result.places.size(); ++i)
			if (result.places[i].position == p) return i; // Floors can share a single marker.
		if (result.places.empty()) result.first = result.last = p;
		result.first = { std::min(result.first.x, p.x), std::min(result.first.y, p.y) };
		result.last = { std::max(result.last.x, p.x), std::max(result.last.y, p.y) };
		result.places.push_back(std::move(place));
		return result.places.size() - 1;
	};
	add({ world.currentMapX(), world.currentMapY() });
	for (const auto& [from, to] : field_.visitedPaths())
	{
		const auto a = add(from);
		const auto b = add(to);
		if (a != b) result.paths.emplace_back(a, b);
	}
	return result;
}

std::string FieldMenu::mapLabel(const MapManger& maps) const
{
	return localizedText(mapNameKey(maps.currentChapter(), maps.currentMapX(), maps.currentMapY()));
}

const FieldMenu::Live& FieldMenu::liveData(const MapManger& maps, CharacterManager& characters, const std::string& playerId, Live& scratch) const
{
	if (resources_.previewEnabled && previewLoaded_) return preview_;
	scratch = story_;
	scratch.chapter = maps.currentChapter();
	scratch.map = mapLabel(maps);
	if (characters.contains(playerId))
		scratch.name = localizedText("character." + playerId + ".name");
	return scratch;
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
	if (resources_.inventory.tabs.empty()) return rows;
	const auto& tab = resources_.inventory.tabs[static_cast<std::size_t>(std::clamp(tabIndex_, 0, static_cast<int>(resources_.inventory.tabs.size()) - 1))].id;
	for (const auto& item : menuData().items)
	{
		if (item.count<=0) continue;
		if (tab=="all" || tab==item.tab || (bagPage() && item.category=="equipment" && catalog_->get(item.id).slot==tab))
			rows.push_back(&item);
	}
	if (bagPage() && tab=="all")
		std::stable_partition(rows.begin(),rows.end(),[](const auto* item){return !item->key;});
	return rows;
}

std::vector<const UiItem*> FieldMenu::equipmentItems() const
{
	std::vector<const UiItem*> rows;
	for (const auto& item : menuData().items)
	{
		if (item.category != "equipment" || item.count <= 0) continue;
		if (bagPage() && bagMember_ < party_.size())
		{
			const auto action = catalog_->action(bag_,party_[bagMember_],catalog_->get(item.id));
			if (action != ItemAction::Remove && action != ItemAction::Equip) continue;
		}
		rows.push_back(&item);
	}
	if (bagPage())
		std::stable_partition(rows.begin(),rows.end(),[&](const UiItem* item){return !catalog_->get(item->id).owner.empty();});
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
	else if (screen_ == UiScreen::Journal) count = static_cast<int>(menuData().records.size());
	else if (screen_ == UiScreen::SaveLoad) count = static_cast<int>(saveSlots_.size());
	else if (screen_ == UiScreen::Status)
	{
		if (statusDetail_) return;
		count = static_cast<int>(party_.size());
	}
	if (count <= 0) { listIndex_ = 0; listScroll_ = 0; return; }
	listIndex_ = std::clamp(listIndex_, 0, count - 1);
	if (bagPage())
	{
		const int size = resources_.inventory.pageSize();
		listScroll_ = listIndex_/size*size;
		return;
	}
	const int page = screen_ == UiScreen::Inventory ? resources_.inventory.rowsPerPage
		: screen_ == UiScreen::Equipment ? resources_.equipment.rowsPerPage
		: screen_ == UiScreen::Journal ? resources_.journal.rowsPerPage
		: screen_ == UiScreen::Status ? statusVisibleRows() : saveVisibleRows();
	listScroll_ = std::min(listScroll_, std::max(0, count - page));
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
	const float nx = static_cast<float>(pixel.x) / static_cast<float>(window.x);
	const float ny = static_cast<float>(pixel.y) / static_cast<float>(window.y);
	if (rootMenu() && confirmation_ == Confirmation::None)
	{
		if (nx < 0.f || ny < 0.f || nx >= 1.f || ny >= 1.f) return std::nullopt;
		const auto view = menuView(window);
		const auto size = view.getSize();
		return view.getCenter() + sf::Vector2f{ (nx - 0.5f) * size.x, (ny - 0.5f) * size.y };
	}
	const auto viewport = FieldViewTransform::fitViewport(window, resources_.canvas);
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
	if (rootMenu() && confirmation_ == Confirmation::None)
	{
		const auto& geom = menuGeom();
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
	const Live& probe = menuData();
	std::string found;
	for (const auto& hit : hits(probe))
		if (hit.rect.contains(point)) found = hit.id;
	return found;
}

void FieldMenu::trackPointer(sf::Vector2i pixel, sf::Vector2u window)
{
	if (!isOpen() || !available()) return;
	if (rootMenu() && menuSlideProgress_ < 1.f) return;
	const auto point = designPoint(pixel, window);
	const auto id = point ? hitId(*point) : std::string{};
	if (screen_ == UiScreen::Status && !statusDetail_ && statusKeyFocus_ && id == hoverId_) return;
	if (id != hoverId_)
	{
		statusKeyFocus_ = false;
		helpTime_ = 0.f;
		dismissedHelp_.clear();
		keyHelp_.clear();
	}
	focusPointer(id);
	hoverId_ = id;
}

int FieldMenu::listCount() const
{
	if (screen_ == UiScreen::Inventory) return static_cast<int>(tabItems().size());
	if (screen_ == UiScreen::Equipment) return static_cast<int>(equipmentItems().size());
	if (screen_ == UiScreen::Journal) return static_cast<int>(menuData().records.size());
	if (screen_ == UiScreen::Status && !statusDetail_) return static_cast<int>(party_.size());
	if (screen_ == UiScreen::SaveLoad) return static_cast<int>(saveSlots_.size());
	return 0;
}

void FieldMenu::focusPointer(const std::string& id)
{
	if (confirmation_ != Confirmation::None)
	{
		if (id == "no" || id == "yes") playMove(id);
		return;
	}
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
		// Crossing other grid cells on the way to the action button must not change the selection.
		if (screen_ == UiScreen::SaveLoad || bagPage()) return;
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
	if (id.rfind("detail:", 0) == 0)
	{
		const int index = readIndex(id, 7);
		if (index < 0 || index >= static_cast<int>(party_.size())) return;
		if (index == listIndex_)
		{
			lastMoveId_ = id;
			return;
		}
		listIndex_ = index;
		refreshSelection();
		playMove(id);
		return;
	}
	if (id.rfind("skill:", 0) == 0)
	{
		// Crossing another row on the way to the equip button must not change the selection.
		if (statusSkillsTab() || statusTabIs("growth")) return;
		const int count = static_cast<int>(statusEntries().size());
		const int index = readIndex(id, 6);
		if (index < 0 || index >= count) return;
		if (index == skillIndex_)
		{
			lastMoveId_ = id;
			return;
		}
		focusSkill(index);
		playMove(id);
		return;
	}
	const bool pointed = id.rfind("tab:", 0) == 0 || id.rfind("stab:", 0) == 0 || id.rfind("shade:", 0) == 0
		|| id.starts_with("trait") || id == "growthEdit" || id == "skillEdit"
		|| id.starts_with("zoom:") || id.starts_with("followers:") || id.starts_with("shadows:") || id.starts_with("audio:")
		|| id.starts_with("language:") || id.starts_with("display:") || id.starts_with("key:") || id == "resetKeys"
		|| id == "back" || id == "pageBack" || id == "toList" || id == "action" || id == "save" || id == "load"
		|| id == "loadBackup" || id == "yes" || id == "no";
	if (pointed) playMove(id);
	else lastMoveId_.clear();
}

void FieldMenu::openMenu()
{
	screen_ = UiScreen::Menu;
	menuSlideProgress_ = 0.f;
	returnTo_ = UiScreen::Closed;
	confirmation_ = Confirmation::None;
	armed_.clear();
	stopRepeat();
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
	orderEdit_.reset();
	choosingHeal_.reset();
	statusDetail_ = false;
	statusTab_ = 0;
	skillIndex_ = 0;
	skillScroll_ = 0;
	gearClickTarget_.clear();
	showAppliedGear_ = false;
	resetStatusHelp();
	screen_ = next;
	if (screen_ == UiScreen::Map)
	{
		diagram_ = visitedMap();
		preparePanorama();
	}
	if (screen_ == UiScreen::SaveLoad)
	{
		loadOnly_ = false;
		saveRequest_ = SaveRequest{ SaveAction::Refresh };
		saveMessage_.clear();
		loadButtonSelected_ = false;
	}
	else if (screen_ == UiScreen::Settings)
	{
		settingsError_.clear();
		settingsGroup_ = 0;
		settingsButton_ = 0;
		settingsKeyboardFocus_ = false;
		moveSettingsFocus(0, 0);
	}
	else if (screen_ == UiScreen::KeySettings)
	{
		keySettingsRow_ = 0;
		keySettingsMessage_.clear();
		hoverId_.clear();
	}
	confirmation_ = Confirmation::None;
	armed_.clear();
	stopRepeat();
	lastMoveId_.clear();
	restorePage(id);
	resources_.play("open");
}

void FieldMenu::closeLayer()
{
	if (screen_ == UiScreen::Shop)
	{
		if (shop_.pending) return;
		if (shop_.confirming)
		{
			shop_.confirming = false;
			armed_.clear();
			resources_.play("back");
			return;
		}
		shop_ = {};
	}
	if (orderEdit_) { finishOrderEdit(false); return; }
	if (openingRequired_) return;
	if (choosingHeal_) { finishHeal(-1); return; }
	if (!replacingWith_.empty())
	{
		const auto previous = std::exchange(replacingWith_, {});
		const auto entries = statusEntries();
		focusSkill(static_cast<int>(std::find(entries.begin(), entries.end(), previous) - entries.begin()));
		resources_.play("back");
		return;
	}
	if (confirmation_ != Confirmation::None)
	{
		confirmation_ = Confirmation::None;
		armed_.clear();
		hoverId_.clear();
		lastMoveId_.clear();
		resources_.play("back");
		return;
	}
	if (screen_ == UiScreen::KeySettings && capturingKey_)
	{
		capturingKey_ = false;
		keySettingsMessage_.clear();
		armed_.clear();
		hoverId_.clear();
		stopRepeat();
		resources_.play("back");
		return;
	}
	if (screen_ == UiScreen::Status && statusDetail_)
	{
		if (!pinnedHelp_.empty() || !keyHelp_.empty())
		{
			dismissedHelp_ = hoverId_;
			pinnedHelp_.clear();
			keyHelp_.clear();
			return;
		}
		resetStatusHelp();
		statusDetail_ = false;
		confirmation_ = Confirmation::None;
		armed_.clear();
		lastMoveId_.clear();
		resources_.play("back");
		return;
	}
	rememberPage();
	loadOnly_ = false;
	stopRepeat();
	if (screen_ == UiScreen::Menu || returnTo_ == UiScreen::Closed) screen_ = UiScreen::Closed;
	else
	{
		screen_ = UiScreen::Menu;
		menuSlideProgress_ = 1.f;
	}
	confirmation_ = Confirmation::None;
	armed_.clear();
	lastMoveId_.clear();
	resources_.play("back");
}

void FieldMenu::confirmCurrent()
{
	if (confirmation_ != Confirmation::None)
	{
		activate(confirmButtonSelected_ ? "yes" : "no");
		return;
	}
	if (screen_ == UiScreen::Menu)
	{
		const auto items = visibleItems();
		const auto found = std::find_if(items.begin(), items.end(), [&](const UiMenuItem* item) { return item->id == selectedId_; });
		if (found != items.end()) activate("item:" + (*found)->id);
		if (screen_ == UiScreen::Status) statusKeyFocus_ = true;
		return;
	}
	if (screen_ == UiScreen::Status)
	{
		if (!statusDetail_) openStatusDetail(listIndex_);
		else if (statusSkillsTab()) editSkills();
		else if (statusTabIs("growth")) requestUpgrade();
		else if (!pinnedHelp_.empty()) closeLayer();
		else if (!keyHelp_.empty()) activate(keyHelp_);
		else if (statusTabIs("stats") && (hoverId_.starts_with("combat:") || hoverId_.starts_with("trait")))
			activate(hoverId_);
		else requestPoint(statIndex_);
		return;
	}
	if (screen_ == UiScreen::SaveLoad)
	{
		activate((loadOnly_ || loadButtonSelected_) ? loadAction() : "save");
		return;
	}
	if (screen_ == UiScreen::Settings)
	{
		settingsKeyboardFocus_ = true;
		const auto layout = settingsLayout();
		const auto& buttons = layout.groups[settingsGroup_].buttons;
		if (!buttons.empty()) activate(buttons[settingsButton_].id);
		return;
	}
	if (screen_ == UiScreen::KeySettings)
	{
		if (keySettingsRow_ == static_cast<int>(KeyAction::Count)) activate("resetKeys");
		else startKeyCapture(keySettingsRow_);
		return;
	}
	useSelected(true);
}

sf::FloatRect FieldMenu::journalButton(bool next) const
{
	const auto panel = pageRect(UiScreen::Journal);
	const auto size = resources_.backSize.y;
	const auto offset = resources_.backSize.x + resources_.iconGap;
	const auto x = panel.getCenter().x + (next ? offset : -offset - size);
	return {{x, panel.position.y + panel.size.y - resources_.padding - size}, {size, size}};
}

void FieldMenu::moveSelection(int delta)
{
	gearClickTarget_.clear();
	showAppliedGear_ = false;
	if (screen_ == UiScreen::KeySettings)
	{
		const int reset = static_cast<int>(KeyAction::Count);
		const int next = std::clamp(keySettingsRow_ + delta, 0, reset);
		if (next != keySettingsRow_)
			playMove(next == reset ? "resetKeys" : KeyManager::actionName(static_cast<KeyAction>(next)));
		keySettingsRow_ = next;
		return;
	}
	if (screen_ == UiScreen::Settings)
	{
		moveSettingsFocus(delta, 0);
		return;
	}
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
	if (screen_ == UiScreen::Status && statusDetail_)
	{
		const auto* member = statusMember();
		if (statusTabIs("stats") && keyHelp_.empty() && !pinnedHelp_.empty()) keyHelp_ = pinnedHelp_;
		if (statusTabIs("stats") && member && member->availablePoints() > 0 && statCount() > 0 && keyHelp_.empty())
		{
			statIndex_ = (statIndex_ + delta + statCount()) % statCount();
			playMove("spend:" + std::to_string(statIndex_));
			return;
		}
		if (statusTabIs("stats") && member)
		{
			const auto layout = statusDetailLayout(pageRect(screen_));
			std::vector<std::string> ids;
			for (const auto& id : resources_.status.combatStats) ids.push_back("combat:" + id);
			for (const auto& slot : layout.traits) ids.push_back("trait:" + slot.id);
			if (layout.traits.size() > 1) ids.push_back("traitEdit");
			const auto it = std::find(ids.begin(),ids.end(),keyHelp_);
			const int n = static_cast<int>(ids.size());
			if (n == 0) return;
			const int i = it == ids.end() ? (delta>0 ? 0 : n-1) : (static_cast<int>(it-ids.begin())+delta+n)%n;
			keyHelp_ = ids[i];
			if (keyHelp_.starts_with("trait:"))
				traitPage_ = (i-static_cast<int>(layout.combat.size())) / traitsPerPage;
			pinnedHelp_.clear();
			playMove(keyHelp_);
			return;
		}
		const int count = static_cast<int>(statusEntries().size());
		if (count <= 0) return;
		const int before = skillIndex_;
		focusSkill(skillIndex_ + delta);
		if (skillIndex_ != before) playMove("skill:" + std::to_string(skillIndex_));
		return;
	}
	if (screen_ == UiScreen::Status && !statusDetail_) statusKeyFocus_ = true;
	const int before = listIndex_;
	listIndex_ += delta;
	refreshSelection();
	if (listIndex_ != before)
	{
		if (screen_ == UiScreen::SaveLoad)
		{
			loadButtonSelected_ = false;
			saveMessage_.clear();
		}
		playMove("list:" + std::to_string(listIndex_));
	}
}

void FieldMenu::changeTab(int delta)
{
	if (!replacingWith_.empty()) return;
	if (screen_ == UiScreen::SaveLoad)
	{
		if (loadOnly_) return;
		const bool selectLoad = delta > 0 && !loadAction().empty();
		if (loadButtonSelected_ != selectLoad) playMove(selectLoad ? loadAction() : "save");
		loadButtonSelected_ = selectLoad;
		return;
	}
	if (screen_ == UiScreen::Settings)
	{
		moveSettingsFocus(0, delta);
		return;
	}
	if (screen_ == UiScreen::Status)
	{
		if (!statusDetail_ || resources_.status.tabs.empty()) return;
		const int count = static_cast<int>(resources_.status.tabs.size());
		const int next = std::clamp(statusTab_ + delta, 0, count - 1);
		if (next == statusTab_) return;
		statusTab_ = next;
		skillIndex_ = skillScroll_ = 0;
		resetStatusHelp();
		playMove(resources_.status.tabs[static_cast<std::size_t>(statusTab_)].id);
		return;
	}
	if (screen_ != UiScreen::Inventory || resources_.inventory.tabs.empty()) return;
	const int count = static_cast<int>(resources_.inventory.tabs.size());
	const int next = std::clamp(tabIndex_ + delta, 0, count - 1);
	if (next == tabIndex_) return;
	tabIndex_ = next;
	listIndex_ = 0;
	listScroll_ = 0;
	playMove(resources_.inventory.tabs[static_cast<std::size_t>(tabIndex_)].id);
}

// A single click selects. Only two completed clicks on the same gear control can toggle it.
void FieldMenu::clickGear(const std::string& target)
{
	const auto rows = screen_ == UiScreen::Inventory ? tabItems() : equipmentItems();
	if (bagMember_ >= party_.size() || listIndex_ < 0 || listIndex_ >= static_cast<int>(rows.size())) return;
	const auto& row = *rows[listIndex_];
	if (row.category != "equipment") return;
	if (target.starts_with("slot:") && bag_.equipped(party_[bagMember_].id,target.substr(5)) != row.id) return;
	if (gearClickTarget_ == target && gearClickClock_.getElapsedTime() <= sf::milliseconds(450))
	{
		useSelected();
		return;
	}
	gearClickTarget_ = target;
	gearClickClock_.restart();
}

void FieldMenu::useSelected(bool keyboard)
{
	gearClickTarget_.clear();
	if (bagPage())
	{
		const auto rows = screen_ == UiScreen::Inventory ? tabItems() : equipmentItems();
		if (bagMember_ >= party_.size() || listIndex_ < 0 || listIndex_ >= static_cast<int>(rows.size())) return;
		const auto& selected = *rows[listIndex_];
		if (selected.key) return;
		const auto& def = catalog_->get(selected.id);
		if (!def.equipment())
		{
			chooseHealTarget(keyboard,selected.id);
			return;
		}
		const auto action = catalog_->action(bag_, party_[bagMember_], def);
		if (action == ItemAction::Equip || action == ItemAction::Remove)
		{
			itemRequest_.emplace(bagMember_, selected.id);
			// Show actual stats after committing until the next selection.
			showAppliedGear_ = true;
		}
		return;
	}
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
	if (screen_ == UiScreen::Shop) { shopAction(id); return; }
	if (screen_ == UiScreen::Map && (id == "mapLocal" || id == "mapWorld"))
	{
		if (id == "mapLocal" && !panorama_.world) panorama_.center = panorama_.home;
		selectMapScale(id == "mapWorld");
		resources_.play("move");
		return;
	}
	if (screen_ == UiScreen::Journal && (id == "journalPrev" || id == "journalNext"))
	{
		moveSelection(id == "journalPrev" ? -1 : 1);
		return;
	}
	if (id == "traitPrev" || id == "traitNext") { turnTraitPage(id == "traitPrev" ? -1 : 1); return; }
	if (orderEdit_)
	{
		if (id == "traitDone") finishOrderEdit(true);
		else if (id == "traitCancel" || id == "back") finishOrderEdit(false);
		else if (orderEdit_->isList() && id.starts_with("skill:"))
		{
			orderEdit_->cursor = -1;
			chooseOrderSlot(readIndex(id,6));
		}
		else if (!orderEdit_->isList() && id.starts_with("trait:"))
		{
			auto& edit = *orderEdit_;
			edit.cursor = -1;
			const auto it = std::find_if(edit.traits.begin(),edit.traits.end(),
				[&](const auto& slot){ return slot.id == id.substr(6); });
			chooseOrderSlot(static_cast<int>(it-edit.traits.begin()));
		}
		return;
	}
	if (id == "traitEdit" || id == "growthEdit" || id == "skillEdit") { beginOrderEdit(); return; }
	if (id.starts_with("bagStat:") || id.starts_with("basic:")) return;
	if (bagPage())
	{
		showAppliedGear_ = false;
		if (id != gearClickTarget_) gearClickTarget_.clear();
	}
	if (id=="bagMember" || id=="bagForward" || id=="bagBack") { cycleBagMember(id=="bagBack" ? -1 : 1); return; }
	if (id.starts_with("slot:") && bagPage() && bagMember_<party_.size())
	{
		const auto slot = id.substr(5);
		const auto worn = bag_.equipped(party_[bagMember_].id,slot);
		if (screen_==UiScreen::Inventory)
		{
			const auto& tabs = resources_.inventory.tabs;
			const auto it = std::find_if(tabs.begin(),tabs.end(),[&](const auto& tab){return tab.id==slot;});
			tabIndex_ = it==tabs.end() ? 0 : static_cast<int>(it-tabs.begin());
		}
		const auto rows = screen_==UiScreen::Inventory ? tabItems() : equipmentItems();
		const auto match = std::find_if(rows.begin(),rows.end(),[&](const auto* item){
			return !item->key && (worn.empty() ? catalog_->get(item->id).slot==slot : item->id==worn);
		});
		listIndex_ = match==rows.end() ? 0 : static_cast<int>(match-rows.begin());
		refreshSelection();
		playMove(id);
		return;
	}
	if (id == "bagPrev" || id == "bagNext")
	{
		const int page = static_cast<int>(bagLayout().rows.size());
		const int offset = id == "bagPrev" ? -page : page;
		listScroll_ = std::max(0,listScroll_+offset);
		listIndex_ += offset;
		refreshSelection();
		playMove(id);
		return;
	}
	if (id == "upgrade") { requestUpgrade(); return; }
	if (id == "fieldUse") { chooseHealTarget(); return; }
	if (id == "equip") { editSkills(); return; }
	if (!replacingWith_.empty() && (id == "switchMember" || id.starts_with("stab:"))) return;
	if (id == "switchMember") { cycleMember(); return; }
	if (id == "dismissHelp") { resetStatusHelp(); return; }
	if (id == "helpBody") return;
	if (id.starts_with("combat:") || id.starts_with("trait:"))
	{
		helpScroll_ = 0;
		if (pinnedHelp_ == id)
		{
			pinnedHelp_.clear();
			keyHelp_.clear();
			dismissedHelp_ = id;
		}
		else pinnedHelp_ = id;
		return;
	}
	if (id == "toList") resetStatusHelp();
	if (id == "back" && screen_ == UiScreen::KeySettings) capturingKey_ = false;
	if (id == "back" || id == "pageBack" || id == "toList") { closeLayer(); return; }
	if (id == "no") { closeLayer(); return; }
	if (id == "yes")
	{
		if (confirmation_ == Confirmation::Quit)
			quitRequested_ = true;
		else if (confirmation_ == Confirmation::Save)
			saveRequest_ = SaveRequest{ SaveAction::Store, listIndex_ + 1, true, saveSlots_[listIndex_].status == SlotStatus::Damaged };
		else if (confirmation_ == Confirmation::Load || confirmation_ == Confirmation::LoadBackup)
			saveRequest_ = SaveRequest{ confirmation_ == Confirmation::Load ? SaveAction::Load : SaveAction::LoadBackup, listIndex_ + 1 };
		confirmation_ = Confirmation::None;
		resources_.play("confirm");
		return;
	}
	if (id.rfind("item:", 0) == 0)
	{
		selectedId_ = id.substr(5);
		resources_.play("confirm");
		if (selectedId_ == "quit")
		{
			confirmation_ = Confirmation::Quit;
			confirmButtonSelected_ = false;
			armed_.clear();
			hoverId_.clear();
			lastMoveId_.clear();
		}
		else openPage(selectedId_, false);
		return;
	}
	if (id.rfind("list:", 0) == 0)
	{
		const int index = std::stoi(id.substr(5));
		if (screen_ == UiScreen::SaveLoad && listIndex_ != index)
		{
			loadButtonSelected_ = false;
			saveMessage_.clear();
		}
		listIndex_ = index;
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
	if (id.rfind("spend:", 0) == 0)
	{
		requestPoint(std::stoi(id.substr(6)));
		return;
	}
	if (id.rfind("detail:", 0) == 0)
	{
		try { openStatusDetail(std::stoi(id.substr(7))); }
		catch (const std::exception&) {}
		return;
	}
	if (id.rfind("stab:", 0) == 0)
	{
		try
		{
			const int index = std::stoi(id.substr(5));
			if (index >= 0 && index < static_cast<int>(resources_.status.tabs.size()))
			{
				if (index != statusTab_) skillIndex_ = skillScroll_ = 0;
				statusTab_ = index;
				resetStatusHelp();
				playMove(id);
			}
		}
		catch (const std::exception&) {}
		return;
	}
	if (id.rfind("skill:", 0) == 0)
	{
		try
		{
			const int index = std::stoi(id.substr(6));
			const int count = static_cast<int>(statusEntries().size());
			if (index < 0 || index >= count) return;
			focusSkill(index);
			playMove(id);
		}
		catch (const std::exception&) {}
		return;
	}
	if (id == "action") { useSelected(); return; }
	if (id.rfind("shade:", 0) == 0)
	{
		shadeId_ = id.substr(6);
		preferencesChanged_ = true;
		return;
	}
	if (id == "followers:on" || id == "followers:off")
	{
		field_.setShowFollowers(id == "followers:on");
		preferencesChanged_ = true;
		return;
	}
	if (id.starts_with("audio:"))
	{
		changeAudio(id);
		return;
	}
	if (id == "shadows:on" || id == "shadows:off")
	{
		field_.shadowSettings().setEnabled(id == "shadows:on");
		preferencesChanged_ = true;
		return;
	}
	if (id.starts_with("zoom:"))
	{
		for (const float zoom : resources_.cameraZoomPresets)
		{
			if (id != std::format("zoom:{}", zoom)) continue;
			field_.setCameraZoom(zoom);
			zoomChanged_ = true;
			break;
		}
		return;
	}
	if (id == "display:windowed" || id == "display:fullscreen")
	{
		fullscreenRequest_ = id == "display:fullscreen";
		return;
	}
	if (id == "resetKeys")
	{
		keySettingsRow_ = static_cast<int>(KeyAction::Count);
		capturingKey_ = false;
		resetKeysRequested_ = true;
		return;
	}
	if (id.starts_with("key:"))
	{
		for (int row = 0; row < static_cast<int>(KeyAction::Count); ++row)
		{
			if (std::string_view(id).substr(4) != KeyManager::actionName(static_cast<KeyAction>(row))) continue;
			startKeyCapture(row);
			break;
		}
		return;
	}
	if (id.starts_with("language:"))
	{
		const auto code = std::string_view(id).substr(sizeof("language:") - 1);
		const auto& languages = availableLanguages();
		const auto found = std::find_if(languages.begin(), languages.end(),
			[&](const Language& language) { return language.code == code; });
		if (found != languages.end())
		{
			settingsError_.clear();
			if (found->code != activeLanguage().code) languageRequest_ = &*found;
			else resources_.play("confirm");
		}
		return;
	}
	if (screen_ != UiScreen::SaveLoad || saveSlots_.empty() || saveRequest_) return;
	if (loadOnly_)
	{
		if (id.empty() || id != loadAction()) return;
		saveRequest_ = SaveRequest{ id == "load" ? SaveAction::Load : SaveAction::LoadBackup, listIndex_ + 1 };
		resources_.play("confirm");
		return;
	}
	if (id == "save")
	{
		loadButtonSelected_ = false;
		if (saveSlots_[listIndex_].status == SlotStatus::Empty)
		{
			saveRequest_ = SaveRequest{ SaveAction::Store, listIndex_ + 1 };
			resources_.play("confirm");
			return;
		}
		confirmation_ = Confirmation::Save;
	}
	else if (id == "load" && loadAction() == id) confirmation_ = Confirmation::Load;
	else if (id == "loadBackup" && loadAction() == id) confirmation_ = Confirmation::LoadBackup;
	else return;
	loadButtonSelected_ = confirmation_ != Confirmation::Save;
	confirmButtonSelected_ = false;
	resources_.play("open");
}

std::optional<KeyAction> FieldMenu::menuKeyAction(std::string_view id)
{
	for (int i = static_cast<int>(KeyAction::Inventory); i < static_cast<int>(KeyAction::Count); ++i)
	{
		const auto action = static_cast<KeyAction>(i);
		if (id == KeyManager::actionName(action)) return action;
	}
	return std::nullopt;
}

KeyManager FieldMenu::configureKeyDefaults()
{
	KeyManager keys;
	if (available())
	{
		for (const auto& item : resources_.menuItems)
		{
			const auto action = menuKeyAction(item.id);
			if (action && item.key) keys.bind(*action, *item.key);
		}
	}
	keys.load(projectDirectory() / "config" / "default_keys.config", false);
	defaultKeys_ = keys;
	return keys;
}

std::optional<sf::Keyboard::Key> FieldMenu::shortcutKey(const UiMenuItem& item, const KeyManager& keys) const
{
	if (const auto action = menuKeyAction(item.id)) return keys.binding(*action);
	return item.key;
}

bool FieldMenu::shortcutBlocked(sf::Keyboard::Key key, const KeyManager& keys, std::optional<KeyAction> owner)
{
	for (std::size_t i = 0; i < static_cast<std::size_t>(KeyAction::Count); ++i)
	{
		const auto action = static_cast<KeyAction>(i);
		if (action == owner || action == KeyAction::BattleCommandNext || keys.binding(action) != key) continue;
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
	if (screen_ == UiScreen::Shop) return false;
	if (orderEdit_ || !replacingWith_.empty()) return false;
	if (!available() || confirmation_ != Confirmation::None || screen_ == UiScreen::KeySettings) return false;
	if (key == sf::Keyboard::Key::H && selectedHeal() && !shortcutBlocked(key,keys,std::nullopt)
		&& keys.binding(KeyAction::BattleCommandNext) != key)
	{
		chooseHealTarget(true);
		return true;
	}
	if (bagPage() && party_.size()>1 && key == KeyManager::keyFromName(resources_.status.switchKey)
		&& !shortcutBlocked(key,keys,std::nullopt))
	{
		cycleBagMember();
		return true;
	}
	if (screen_ == UiScreen::Status && statusDetail_ && party_.size()>1
		&& key == KeyManager::keyFromName(resources_.status.switchKey) && !shortcutBlocked(key,keys,std::nullopt))
	{
		cycleMember();
		return true;
	}
	const UiMenuItem* item = nullptr;
	for (const auto& row : resources_.menuItems)
	{
		if (!row.enabled || shortcutKey(row, keys) != key) continue;
		item = &row;
		if (menuKeyAction(row.id)) break;
	}
	if (!item || shortcutBlocked(key, keys, menuKeyAction(item->id))) return false;
	if (screen_ == UiScreen::Closed)
	{
		openPage(item->id, true);
		if (screen_ == UiScreen::Status) statusKeyFocus_ = true;
		return true;
	}
	if (choosingHeal_ && !choosingHeal_->caster && screenFor(item->id) == UiScreen::Inventory)
	{
		closeLayer();
		return true;
	}
	if (screen_ == screenFor(item->id))
	{
		if (screen_ == UiScreen::Status) statusDetail_ = false;
		closeLayer();
		return true;
	}
	const bool fromField = returnTo_ == UiScreen::Closed && screen_ != UiScreen::Menu;
	openPage(item->id, fromField && screen_ == UiScreen::Closed);
	if (screen_ == UiScreen::Status) statusKeyFocus_ = true;
	return true;
}

bool FieldMenu::stepped(const KeyManager& keys, KeyAction action, float seconds)
{
	constexpr float firstDelay = 0.35f;
	constexpr float interval = 0.08f;
	auto& wait = repeatWait_[static_cast<std::size_t>(action)];
	if (keys.pressed(action))
	{
		wait = firstDelay;
		return true;
	}
	if (!keys.held(action))
	{
		wait = -1.f;
		return false;
	}
	if (wait < 0.f) return false;
	wait -= seconds;
	if (wait > 0.f) return false;
	wait = std::max(wait + interval, 0.001f);
	return true;
}

void FieldMenu::stopRepeat()
{
	repeatWait_.fill(-1.f);
}

const Language* FieldMenu::takeLanguageRequest()
{
	return std::exchange(languageRequest_, nullptr);
}

void FieldMenu::updateOpen(KeyManager& keys, float seconds)
{
	if (screen_ == UiScreen::Map) mapSeconds_ = std::fmod(mapSeconds_ + seconds, resources_.mapStyle.bobPeriod);
	if (std::exchange(resetKeysRequested_, false))
	{
		if (keys.held(KeyAction::Interact)) capturedKey_ = keys.binding(KeyAction::Interact);
		if (saveKeyBindings(keys, defaultKeys_))
		{
			keySettingsMessage_ = localizedText("ui.settings.keys.resetDone");
			resources_.play("confirm");
		}
		stopRepeat();
		return;
	}
	if (!isOpen() || capturingKey_) return;
	if (choosingHeal_ && choosingHeal_->animating())
		choosingHeal_->elapsed = std::min(HealSelection::duration, choosingHeal_->elapsed + seconds);
	if ((screen_ == UiScreen::Status && statusDetail_) || bagPage()) helpTime_ += seconds;
	if (keys.pressed(KeyAction::Cancel))
	{
		closeLayer();
		if (screen_ == UiScreen::Status && !statusDetail_) statusKeyFocus_ = true;
		return;
	}
	if (screen_ == UiScreen::Shop) { updateShop(keys,seconds); return; }
	if (screen_ == UiScreen::Map && !panorama_.sheets.empty())
	{
		if (hasWorldMap() && (keys.pressed(KeyAction::BattleCommandNext) || keys.pressed(KeyAction::Interact)))
		{
			selectMapScale(!panorama_.world);
			resources_.play("move");
		}
		else if (!panorama_.world && !indoorMap())
		{
			const sf::Vector2f dir{
				float(keys.held(KeyAction::MoveRight)) - float(keys.held(KeyAction::MoveLeft)),
				float(keys.held(KeyAction::MoveDown)) - float(keys.held(KeyAction::MoveUp))};
			if (dir != sf::Vector2f{}) panMap(dir.normalized() * resources_.panoramas.at(panorama_.chapter).panSpeed * seconds);
		}
		return;
	}
	if (orderEdit_) { updateOrderEdit(keys,seconds); return; }
	if (screen_ == UiScreen::Status && statusDetail_ && (statusTabIs("growth") || statusSkillsTab())
		&& confirmation_ == Confirmation::None && keys.pressed(KeyAction::BattleCommandNext))
	{
		beginOrderEdit(true);
		return;
	}
	if (screen_ == UiScreen::Status && statusDetail_ && statusTabIs("stats")
		&& confirmation_ == Confirmation::None && keys.pressed(KeyAction::BattleCommandNext))
	{
		const auto* member = statusMember();
		// The game checks the pointer every frame. Retain its ID so a stationary
		// mouse cannot override keyboard focus on the next draw.
		const bool backToPoints = !keyHelp_.empty() && member && member->availablePoints() > 0;
		dismissedHelp_ = hoverId_;
		pinnedHelp_.clear();
		keyHelp_ = backToPoints ? "" : "combat:" + resources_.status.combatStats.front();
		return;
	}
	constexpr float slideDuration = 0.24f;
	if (rootMenu()) menuSlideProgress_ = std::min(1.f, menuSlideProgress_ + seconds / slideDuration);
	if (confirmation_ != Confirmation::None)
	{
		const bool previous = confirmButtonSelected_;
		if (keys.pressed(KeyAction::MoveLeft)) confirmButtonSelected_ = false;
		if (keys.pressed(KeyAction::MoveRight)) confirmButtonSelected_ = true;
		if (previous != confirmButtonSelected_) playMove(confirmButtonSelected_ ? "yes" : "no");
		if (keys.pressed(KeyAction::Interact)) confirmCurrent();
		return;
	}
	if (bagPage())
	{
		const int cols = resources_.inventory.columns;
		if (screen_==UiScreen::Inventory && keys.pressed(KeyAction::BattleCommandNext) && !resources_.inventory.tabs.empty())
			activate("tab:"+std::to_string((tabIndex_+1)%resources_.inventory.tabs.size()));
		if (stepped(keys,KeyAction::MoveLeft,seconds)) moveSelection(-1);
		if (stepped(keys,KeyAction::MoveRight,seconds)) moveSelection(1);
		if (stepped(keys,KeyAction::MoveUp,seconds) && listIndex_>=cols) moveSelection(-cols);
		if (stepped(keys,KeyAction::MoveDown,seconds) && (listIndex_/cols+1)*cols<listCount()) moveSelection(cols);
		if (keys.pressed(KeyAction::Interact)) confirmCurrent();
		return;
	}
	if (stepped(keys, KeyAction::MoveUp, seconds)) moveSelection(-1);
	if (stepped(keys, KeyAction::MoveDown, seconds)) moveSelection(1);
	if (stepped(keys, KeyAction::MoveLeft, seconds)) changeTab(-1);
	if (stepped(keys, KeyAction::MoveRight, seconds)) changeTab(1);
	const bool volumeButton = screen_ == UiScreen::Settings && settingsGroup_ >= firstAudioGroup && settingsButton_ >= 2;
	if (volumeButton ? stepped(keys, KeyAction::Interact, seconds) : keys.pressed(KeyAction::Interact)) confirmCurrent();
}

void FieldMenu::onFocusLost()
{
	gearClickTarget_.clear();
	capturedKey_.reset();
	stopRepeat();
	armed_.clear();
	hoverId_.clear();
	lastMoveId_.clear();
}

void FieldMenu::changeAudio(const std::string& id, int sliderValue)
{
	const auto key = id.substr(0, id.rfind(':'));
	for (const auto& option : audioOptions)
	{
		if (key != option.id) continue;
		auto audio = resources_.audioSettings();
		int& volume = audio.*option.volume;
		if (id.ends_with(":on") || id.ends_with(":off")) audio.*option.enabled = id.ends_with(":on");
		else if (id.ends_with(":slider")) volume = sliderValue;
		else if (id.ends_with(":down")) volume -= 5;
		else if (id.ends_with(":up")) volume += 5;
		volume = std::clamp(volume, 0, 100);
		if (audio == resources_.audioSettings()) return;
		resources_.setAudioSettings(audio);
		preferencesChanged_ = true;
		return;
	}
}

void FieldMenu::dragVolume(sf::Vector2f point)
{
	const auto layout = settingsLayout();
	for (int i = firstAudioGroup; i < static_cast<int>(layout.groups.size()); ++i)
	{
		const auto& group = layout.groups[i];
		if (group.sliderId != armed_) continue;
		const float fraction = (point.x - group.track.position.x) / group.track.size.x;
		changeAudio(armed_, static_cast<int>(std::round(100.f * fraction)));
		settingsGroup_ = i;
		settingsButton_ = fraction >= 1.f ? 2 : 3;
		settingsKeyboardFocus_ = false;
		return;
	}
}

FieldMenu::SettingsLayout FieldMenu::settingsLayout() const
{
	SettingsLayout layout;
	static_assert(std::tuple_size_v<decltype(layout.groups)> == firstAudioGroup + std::size(audioOptions));
	auto& shade = layout.groups[0];
	shade.title = resources_.shadeLabel;
	for (const auto& choice : resources_.shades)
		shade.buttons.push_back({ "shade:" + choice.id, choice.label, choice.id == shadeId_, {} });
	auto& language = layout.groups[1];
	language.title = localizedText("ui.settings.language");
	for (const auto& choice : availableLanguages())
		language.buttons.push_back({ "language:" + std::string(choice.code), std::string(choice.name), choice.code == activeLanguage().code, {} });

	auto& display = layout.groups[2];
	display.title = localizedText("ui.settings.display");
	display.buttons.push_back({ "display:windowed", localizedText("ui.settings.windowed"), !display_.fullscreen(), {} });
	display.buttons.push_back({ "display:fullscreen", localizedText("ui.settings.fullscreen"), display_.fullscreen(), {} });

	auto& zoom = layout.groups[3];
	zoom.title = localizedText("ui.settings.cameraZoom");
	const float current = field_.cameraZoom();
	for (const float preset : resources_.cameraZoomPresets)
		zoom.buttons.push_back({ std::format("zoom:{}", preset), std::format("{}×", preset),
			preset == current, {} });

	auto& followers = layout.groups[4];
	followers.title = localizedText("ui.settings.followers");
	followers.buttons.push_back({ "followers:on", localizedText("ui.settings.on"), field_.showFollowers(), {} });
	followers.buttons.push_back({ "followers:off", localizedText("ui.settings.off"), !field_.showFollowers(), {} });

	auto& shadows = layout.groups[shadowGroup];
	const bool enabled = field_.shadowSettings().allEnabled();
	shadows.title = localizedText("ui.settings.shadows", "Shadows");
	shadows.buttons.push_back({ "shadows:on", localizedText("ui.settings.on"), enabled, {} });
	shadows.buttons.push_back({ "shadows:off", localizedText("ui.settings.off"), !enabled, {} });

	const auto& audio = resources_.audioSettings();
	for (std::size_t i = 0; i < std::size(audioOptions); ++i)
	{
		const auto& option = audioOptions[i];
		auto& group = layout.groups[firstAudioGroup + i];
		const std::string id = option.id;
		const bool on = audio.*option.enabled;
		group.title = localizedText(option.label, option.fallback);
		group.buttons.push_back({ id + ":on", localizedText("ui.settings.on"), on, {} });
		group.buttons.push_back({ id + ":off", localizedText("ui.settings.off"), !on, {} });
		group.buttons.push_back({ id + ":down", "-", false, {} });
		group.buttons.push_back({ id + ":up", "+", false, {} });
		group.sliderId = id + ":slider";
		group.volume = audio.*option.volume;
	}

	// One labeled row per preference. The controls share the same bounds for input and drawing.
	auto size = resources_.settings.window;
	const float labelWidth = resources_.fontSmall * 15.f;
	const float gap = resources_.buttonGap;
	size.x = std::min(resources_.canvas.x - gap * 2.f,
		std::max(size.x, 2.f * resources_.padding + labelWidth + 5.f * (120.f + gap) - gap));
	const float width = size.x - 2.f * resources_.padding - labelWidth;
	const float rowGap = std::min(gap, 8.f);
	float y = resources_.padding + resources_.titleHeight + resources_.titleGap;
	const float available = resources_.canvas.y - 2.f * resources_.padding - y
		- resources_.fontHint - 2.f * resources_.sectionGap;
	const float rowStride = std::min(resources_.buttonHeight + rowGap,
		std::floor(available / layout.groups.size()));
	const float height = rowStride - rowGap;
	for (auto& group : layout.groups)
	{
		if (&group == &shadows || &group == &layout.groups[firstAudioGroup]) y += resources_.sectionGap;
		group.titlePosition = { resources_.padding, y + (height - resources_.fontSmall) * .5f };
		if (!group.sliderId.empty())
		{
			const float left = resources_.padding + labelWidth;
			const float toggle = (width + gap) / 5.f;
			const float end = left + width - height;
			group.buttons[0].rect = { { left, y }, { toggle - gap, height } };
			group.buttons[1].rect = { { left + toggle, y }, { toggle - gap, height } };
			group.buttons[2].rect = { { left + toggle * 2.f, y }, { height, height } };
			group.buttons[3].rect = { { end, y }, { height, height } };
			const float start = left + toggle * 2.f + height + gap * 1.5f;
			group.track = { { start, y }, { end - start - resources_.fontSmall * 4.f, height } };
			y += rowStride;
			continue;
		}
		const int count = static_cast<int>(group.buttons.size());
		const int columns = std::clamp(count, 1, std::max(1, int((width + gap) / (100.f + gap))));
		const float stride = (width + gap) / columns;
		for (int i = 0; i < count; ++i)
			group.buttons[i].rect = { { resources_.padding + labelWidth + (i % columns) * stride, y + (i / columns) * rowStride },
				{ stride - gap, height } };
		y += ((count + columns - 1) / columns) * rowStride;
	}
	layout.message = { resources_.padding, y };
	size.y = std::max(size.y, layout.message.y + static_cast<float>(resources_.fontHint) + resources_.padding);
	layout.panel = { (resources_.canvas - size) * 0.5f, size };
	layout.message += layout.panel.position;
	for (auto& group : layout.groups)
	{
		group.titlePosition += layout.panel.position;
		if (!group.sliderId.empty()) group.track.position += layout.panel.position;
		for (auto& button : group.buttons) button.rect.position += layout.panel.position;
	}
	return layout;
}

FieldMenu::KeySettingsLayout FieldMenu::keySettingsLayout() const
{
	KeySettingsLayout layout;
	const float padding = resources_.padding;
	const float header = padding + resources_.titleHeight + resources_.titleGap;
	const float rowHeight = 50.f;
	const float stride = rowHeight + resources_.rowGap;
	const float rowsHeight = static_cast<float>(layout.rows.size()) * stride - resources_.rowGap;
	const sf::Vector2f resetSize{ 164.f, 50.f };
	const sf::Vector2f size{ resources_.settings.window.x, header + rowsHeight + resources_.sectionGap + resetSize.y + padding };
	layout.panel = { (resources_.canvas - size) * 0.5f, size };
	const float x = layout.panel.position.x + padding;
	const float top = layout.panel.position.y + header;
	for (std::size_t i = 0; i < layout.rows.size(); ++i)
	{
		const auto action = static_cast<KeyAction>(i);
		layout.rows[i] = { std::string("key:") + KeyManager::actionName(action),
			{ { x, top + static_cast<float>(i) * stride }, { size.x - padding * 2.f, rowHeight } } };
	}
	const float footer = top + rowsHeight + resources_.sectionGap;
	const float resetX = layout.panel.position.x + size.x - padding - resetSize.x;
	layout.reset = { { resetX, footer }, resetSize };
	layout.message = { { x, footer }, { resetX - x - resources_.buttonGap, resetSize.y } };
	return layout;
}

void FieldMenu::startKeyCapture(int row)
{
	keySettingsRow_ = row;
	capturingKey_ = true;
	keySettingsMessage_.clear();
	stopRepeat();
	resources_.play("open");
}

bool FieldMenu::saveKeyBindings(KeyManager& keys, KeyManager updated)
{
	try
	{
		updated.reset();
		updated.save(KeyManager::defaultFile());
		keys = std::move(updated);
		return true;
	}
	catch (const std::exception& error)
	{
		Log::error(std::string("key settings save failed: ") + error.what());
		keySettingsMessage_ = localizedText("ui.settings.keys.saveError");
		return false;
	}
}

bool FieldMenu::handleKeyCapture(const sf::Event& event, KeyManager& keys)
{
	if (const auto* released = event.getIf<sf::Event::KeyReleased>(); released && capturedKey_ == released->code)
	{
		capturedKey_.reset();
		keys.handle(event);
		return true;
	}

	const auto* pressed = event.getIf<sf::Event::KeyPressed>();
	if (!pressed) return false;
	const auto key = pressed->code;
	if (capturedKey_ == key) return true;
	if (!capturingKey_) return false;
	if (key == keys.binding(KeyAction::Interact) && keys.held(KeyAction::Interact)) return true;
	if (key == sf::Keyboard::Key::Unknown) return true;

	capturedKey_ = key;
	if (key == keys.binding(KeyAction::Cancel))
	{
		closeLayer();
		return true;
	}

	const auto action = static_cast<KeyAction>(keySettingsRow_);
	for (int i = 0; i < static_cast<int>(KeyAction::Count); ++i)
	{
		const auto other = static_cast<KeyAction>(i);
		if (other == action || keys.binding(other) != key) continue;
		keySettingsMessage_ = localizedText("ui.settings.keys.conflict");
		return true;
	}
	if (action != KeyAction::BattleCommandNext
		&& std::any_of(resources_.menuItems.begin(), resources_.menuItems.end(),
			[key](const UiMenuItem& item) { return item.enabled && !menuKeyAction(item.id) && item.key == key; }))
	{
		keySettingsMessage_ = localizedText("ui.settings.keys.conflict");
		return true;
	}
	if (key != keys.binding(action))
	{
		auto updated = keys;
		updated.bind(action, key);
		if (!saveKeyBindings(keys, std::move(updated))) return true;
	}

	capturingKey_ = false;
	keySettingsMessage_ = localizedText("ui.settings.keys.saved");
	resources_.play("confirm");
	return true;
}

void FieldMenu::moveSettingsFocus(int groupDelta, int buttonDelta)
{
	const auto layout = settingsLayout();
	const int previousGroup = settingsGroup_;
	const int previousButton = settingsButton_;
	settingsGroup_ = std::clamp(settingsGroup_ + groupDelta, 0, static_cast<int>(layout.groups.size()) - 1);
	const auto& buttons = layout.groups[settingsGroup_].buttons;
	if (settingsGroup_ != previousGroup || (groupDelta == 0 && buttonDelta == 0))
	{
		const auto selected = std::find_if(buttons.begin(), buttons.end(), [](const SettingsButton& button) { return button.selected; });
		settingsButton_ = selected != buttons.end() ? static_cast<int>(selected - buttons.begin()) : 0;
	}
	else settingsButton_ = std::clamp(settingsButton_ + buttonDelta, 0, std::max(0, static_cast<int>(buttons.size()) - 1));
	if (groupDelta == 0 && buttonDelta == 0) return;
	settingsKeyboardFocus_ = true;
	if (!buttons.empty() && (settingsGroup_ != previousGroup || settingsButton_ != previousButton))
		playMove(buttons[settingsButton_].id);
}

void FieldMenu::noteKeys(const KeyManager& keys)
{
	if (!available()) return;
	const auto name = KeyManager::keyName(keys.binding(KeyAction::Cancel));
	const auto found = resources_.keyLabels.find(name);
	cancelLabel_ = found == resources_.keyLabels.end() ? name : found->second;
}

sf::FloatRect FieldMenu::hudMenuRect() const
{
	const auto& hud = resources_.fieldStyle.hud;
	return { { hud.margin, hud.margin }, { hud.menuWidth, hud.height } };
}

bool FieldMenu::overHudMenu(sf::Vector2i pixel, sf::Vector2u window) const
{
	const auto point = designPoint(pixel, window);
	return point && hudMenuRect().contains(*point);
}

void FieldMenu::dragStatusHelp(sf::Vector2f point, bool begin)
{
	if (pinnedHelp_.empty()) return;
	const auto layout = statusDetailLayout(pageRect(UiScreen::Status));
	const auto& content = layout.tipContent;
	const float travel = content.track.size.y - content.thumb.size.y;
	if (travel <= 0.f) return;
	if (begin)
		helpGrab_ = content.thumb.contains(point) ? point.y - content.thumb.position.y : content.thumb.size.y * .5f;
	const float ratio = std::clamp((point.y - content.track.position.y - helpGrab_) / travel, 0.f, 1.f);
	helpScroll_ = static_cast<int>(std::round(ratio * content.limit()));
}

bool FieldMenu::handleMouse(const sf::Event& event, sf::Vector2u window)
{
	if (!available()) return false;
	if (!isOpen())
	{
		if (const auto* move = event.getIf<sf::Event::MouseMoved>())
			return overHudMenu(move->position, window);
		if (const auto* press = event.getIf<sf::Event::MouseButtonPressed>())
		{
			if (press->button != sf::Mouse::Button::Left) return false;
			armed_ = overHudMenu(press->position, window) ? "hudMenu" : "";
			return !armed_.empty();
		}
		if (const auto* release = event.getIf<sf::Event::MouseButtonReleased>())
		{
			if (release->button != sf::Mouse::Button::Left || armed_ != "hudMenu") return false;
			armed_.clear();
			if (overHudMenu(release->position, window)) openMenu();
			return true;
		}
		return false;
	}
	if (const auto* wheel = event.getIf<sf::Event::MouseWheelScrolled>())
	{
		if (screen_ == UiScreen::Shop)
		{
			if (wheel->wheel == sf::Mouse::Wheel::Vertical && wheel->delta != 0.f)
				shopAction(wheel->delta > 0.f ? "shopUp" : "shopDown");
			return true;
		}
		if (orderEdit_)
		{
			if (wheel->wheel == sf::Mouse::Wheel::Vertical && wheel->delta != 0.f)
			{
				const int delta = wheel->delta > 0.f ? -1 : 1;
				if (orderEdit_->isList())
				{
					orderEdit_->cursor = -1;
					moveSelection(delta);
				}
				else turnTraitPage(delta);
			}
			return true;
		}
		if (confirmation_ == Confirmation::None && screen_ == UiScreen::Status && statusDetail_
			&& statusTabIs("stats") && !pinnedHelp_.empty())
		{
			if (wheel->wheel == sf::Mouse::Wheel::Vertical && wheel->delta != 0.f)
			{
				const auto layout = statusDetailLayout(pageRect(screen_));
				const auto& content = layout.tipContent;
				const int steps = static_cast<int>(std::ceil(std::abs(wheel->delta)));
				helpScroll_ = std::clamp(content.first + (wheel->delta > 0.f ? -steps : steps), 0, content.limit());
			}
			return true;
		}
		if (screen_ == UiScreen::Map && hasWorldMap() && wheel->wheel == sf::Mouse::Wheel::Vertical)
		{
			if (wheel->delta != 0.f && panorama_.world != (wheel->delta < 0.f))
			{
				selectMapScale(wheel->delta < 0.f);
				resources_.play("move");
			}
			return true;
		}
		if (screen_ == UiScreen::Settings && wheel->delta != 0.f)
		{
			const auto point = designPoint(wheel->position, window);
			const auto id = point ? hitId(*point) : "";
			if (id.starts_with("audio:"))
				changeAudio(id.substr(0, id.rfind(':')) + (wheel->delta > 0.f ? ":up" : ":down"));
		}
		if (confirmation_ == Confirmation::None && (screen_ == UiScreen::Inventory || screen_ == UiScreen::Equipment
			|| screen_ == UiScreen::Journal || screen_ == UiScreen::Status || screen_ == UiScreen::SaveLoad))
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
		if (screen_ == UiScreen::Map && !panorama_.sheets.empty() && !indoorMap() && !panorama_.world
			&& point && mapChart(pageRect(screen_)).contains(*point))
			panorama_.drag = point;
		if (point && armed_ == "helpScroll") dragStatusHelp(*point, true);
		if (point && armed_.ends_with(":slider")) dragVolume(*point);
		return true;
	}
	if (const auto* release = event.getIf<sf::Event::MouseButtonReleased>())
	{
		if (release->button != sf::Mouse::Button::Left) return true;
		const auto point = designPoint(release->position, window);
		if (screen_ == UiScreen::Map && panorama_.drag)
		{
			if (point) panMap(*panorama_.drag - *point);
			panorama_.drag.reset();
			armed_.clear();
			return true;
		}
		if (armed_ == "helpScroll")
		{
			if (point) dragStatusHelp(*point, false);
			armed_.clear();
			return true;
		}
		if (armed_.ends_with(":slider"))
		{
			if (point) dragVolume(*point);
			armed_.clear();
			return true;
		}
		const auto id = point ? hitId(*point) : "";
		if (!armed_.empty() && id == armed_)
		{
			if (screen_ == UiScreen::Settings)
			{
				const auto layout = settingsLayout();
				for (int i = 0; i < static_cast<int>(layout.groups.size()); ++i)
				{
					const auto& buttons = layout.groups[i].buttons;
					const auto found = std::find_if(buttons.begin(), buttons.end(), [&](const SettingsButton& button) { return button.id == id; });
					if (found == buttons.end()) continue;
					settingsGroup_ = i;
					settingsButton_ = static_cast<int>(found - buttons.begin());
					settingsKeyboardFocus_ = false;
					break;
				}
			}
			const bool gearControl = bagPage() && (id.starts_with("list:") || id.starts_with("slot:"));
			activate(id);
			if (gearControl) clickGear(id);
		}
		else gearClickTarget_.clear();
		armed_.clear();
		return true;
	}
	if (const auto* moved = event.getIf<sf::Event::MouseMoved>())
	{
		if (screen_ == UiScreen::Map && panorama_.drag)
		{
			if (const auto point = designPoint(moved->position, window))
			{
				panMap(*panorama_.drag - *point);
				panorama_.drag = point;
			}
			return true;
		}
		if (armed_ == "helpScroll")
		{
			if (const auto point = designPoint(moved->position, window)) dragStatusHelp(*point, false);
			return true;
		}
		if (armed_.ends_with(":slider"))
		{
			if (const auto point = designPoint(moved->position, window)) dragVolume(*point);
			return true;
		}
		// Changing the card under a stationary pointer must not steal keyboard focus.
		if (orderEdit_) orderEdit_->cursor = -1;
		trackPointer(moved->position, window);
	}
	return true;
}

FieldMenu::ConfirmationLayout FieldMenu::confirmationLayout() const
{
	const sf::Vector2f size{ 720.f, 320.f };
	const sf::FloatRect panel{ (resources_.canvas - size) * 0.5f, size };
	const sf::Vector2f button{ 180.f, resources_.buttonHeight };
	const float left = panel.position.x + resources_.padding;
	const float right = panel.position.x + size.x - resources_.padding;
	const float y = panel.position.y + size.y - resources_.padding - button.y;
	return { panel, { { left, y }, button }, { { right - button.x, y }, button } };
}

std::vector<UiHit> FieldMenu::saveLoadHits() const
{
	std::vector<UiHit> hits;
	if (saveSlots_.empty()) return hits;
	const auto panel = pageRect(UiScreen::SaveLoad);
	const float x = panel.position.x + resources_.padding;
	const float top = panel.position.y + resources_.padding + resources_.titleHeight + resources_.titleGap;
	const float width = panel.size.x - resources_.padding * 2.f;
	const int visible = saveVisibleRows();
	for (int row = 0; row < visible && listScroll_ + row < static_cast<int>(saveSlots_.size()); ++row)
	{
		hits.push_back({ "list:" + std::to_string(listScroll_ + row),
			{ { x, top + row * (resources_.rowHeight + resources_.rowGap) }, { width, resources_.rowHeight } } });
	}
	const float footer = panel.position.y + panel.size.y - resources_.padding - resources_.buttonHeight;
	const float buttonWidth = (width - resources_.buttonGap) * 0.5f;
	if (!loadOnly_) hits.push_back({ "save", { { x, footer }, { buttonWidth, resources_.buttonHeight } } });
	if (const auto action = loadAction(); !action.empty())
	{
		const float offset = loadOnly_ ? (width - buttonWidth) * 0.5f : buttonWidth + resources_.buttonGap;
		hits.push_back({ action, { { x + offset, footer }, { buttonWidth, resources_.buttonHeight } } });
	}
	return hits;
}

std::vector<UiHit> FieldMenu::hits(const Live& live) const
{
	std::vector<UiHit> list;
	auto add = [&](const std::string& id, sf::FloatRect rect) { list.push_back({ id, rect }); };
	if (confirmation_ != Confirmation::None)
	{
		const auto layout = confirmationLayout();
		add("no", layout.cancel);
		add("yes", layout.accept);
		return list;
	}
	if (screen_ == UiScreen::Menu)
	{
		for (const auto& row : menuGeom().rows) add("item:" + row.id, row.rect);
		return list;
	}
	const auto panel = pageRect(screen_);
	add("back", headingBackRect(panel, headingBackLabel()));
	if (screen_ == UiScreen::Shop)
	{
		const auto s = shopLayout();
		if (shop_.confirming)
		{
			add("shopCancel", s.cancel);
			add("shopAccept", s.accept);
			return list;
		}
		add("shopBuy",s.buy);
		add("shopSell",s.sell);
		if (shop_.offers.empty()) return list;
		for (int i=0; i<static_cast<int>(s.rows.size()); ++i)
			add("shopRow:"+std::to_string(s.first+i),s.rows[i]);
		if (s.previous.size.x > 0.f) { add("shopPrev",s.previous); add("shopNext",s.next); }
		add("shopLess",s.minus);
		add("shopMore",s.plus);
		add("shopMax",s.maximum);
		add("shopAction",s.action);
		return list;
	}
	if (screen_ == UiScreen::Map && !panorama_.sheets.empty())
	{
		add("mapLocal", mapScaleTab(panel,false));
		if (hasWorldMap()) add("mapWorld", mapScaleTab(panel,true));
	}
	const float body = panel.position.y + resources_.padding + resources_.titleHeight + resources_.titleGap;
	if (bagPage())
	{
		const auto layout = bagLayout();
		const auto rows = screen_ == UiScreen::Inventory ? tabItems() : equipmentItems();
		for (std::size_t i=0; i<layout.tabs.size(); ++i) add("tab:" + std::to_string(i), layout.tabs[i]);
		if (party_.size()>1)
		{
			add("bagMember",layout.member);
			add("bagBack",layout.memberPrev);
			add("bagForward",layout.memberNext);
		}
		for (const auto& [slot,box] : layout.slots) add("slot:"+slot,box);
		if (bagMember_ < party_.size())
			for (const auto& [id,rect] : layout.statRows) add("bagStat:"+id,rect);
		const int count = static_cast<int>(rows.size());
		for (int i=0; i<static_cast<int>(layout.rows.size()) && listScroll_+i<count; ++i)
			add("list:" + std::to_string(listScroll_+i), layout.rows[i]);
		if (listScroll_ > 0) add("bagPrev",layout.previous);
		if (listScroll_ + static_cast<int>(layout.rows.size()) < count) add("bagNext",layout.next);
		if (listIndex_ >= 0 && listIndex_ < count && !rows[listIndex_]->key && bagMember_ < party_.size())
			add("action",layout.action);
	}
	else if (screen_ == UiScreen::Inventory)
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
	else if (screen_ == UiScreen::Journal)
	{
		if (listIndex_ > 0) add("journalPrev", journalButton(false));
		if (listIndex_ + 1 < static_cast<int>(live.records.size())) add("journalNext", journalButton(true));
	}
	else if (screen_ == UiScreen::Equipment)
	{
		const int page = std::max(1, resources_.equipment.rowsPerPage);
		const float width = panel.size.x - resources_.padding * 2.f;
		const int rowCount = static_cast<int>(std::count_if(live.items.begin(), live.items.end(),
			[](const UiItem& item) { return item.category == "equipment" && item.count > 0; }));
		for (int i = 0; i < page; ++i)
		{
			const int index = listScroll_ + i;
			if (index >= rowCount) break;
			add("list:" + std::to_string(index), { { panel.position.x + resources_.padding, body + i * (resources_.rowHeight + resources_.rowGap) }, { width, resources_.rowHeight } });
		}
		if (rowCount > 0)
			add("action", { { panel.position.x + panel.size.x - resources_.padding - 220.f, panel.position.y + panel.size.y - resources_.padding - resources_.buttonHeight }, { 220.f, resources_.buttonHeight } });
	}
	else if (screen_ == UiScreen::SaveLoad)
	{
		const auto controls = saveLoadHits();
		list.insert(list.end(), controls.begin(), controls.end());
	}
	else if (screen_ == UiScreen::KeySettings)
	{
		const auto layout = keySettingsLayout();
		list.insert(list.end(), layout.rows.begin(), layout.rows.end());
		add("resetKeys", layout.reset);
	}
	else if (screen_ == UiScreen::Settings)
	{
		const auto layout = settingsLayout();
		for (const auto& group : layout.groups)
		{
			for (const auto& button : group.buttons) add(button.id, button.rect);
			if (!group.sliderId.empty())
				add(group.sliderId, { group.track.position - sf::Vector2f{ 8.f, 0.f }, group.track.size + sf::Vector2f{ 16.f, 0.f } });
		}
	}
	else if (screen_ == UiScreen::Status)
	{
		if (!statusDetail_)
		{
			const auto layout = statusListLayout(panel);
			for (const auto& row : layout.rows) add("detail:" + std::to_string(row.index), row.bounds());
			add("pageBack", layout.footer);
		}
		else
		{
			const auto layout = statusDetailLayout(panel);
			if (!orderEdit_)
			{
				for (int i = 0; i < static_cast<int>(layout.tabs.size()); ++i)
					add("stab:" + std::to_string(i), layout.tabs[static_cast<std::size_t>(i)]);
				for (std::size_t i=0; i<layout.basic.size(); ++i)
					add("basic:"+basicStatId(i), layout.basic[i]);
				// Hit testing prefers the last match, so + remains a separate action.
				for (std::size_t i=0; i<layout.statButtons.size(); ++i)
					add("spend:" + std::to_string(i), layout.statButtons[i]);
				if (party_.size()>1) add("switchMember",layout.switchMember);
				for (std::size_t i=0;i<layout.combat.size();++i)
					add("combat:"+resources_.status.combatStats[i],layout.combat[i]);
				if (layout.orderButton.size.x>0)
					add(statusSkillsTab() ? "skillEdit" : statusTabIs("growth") ? "growthEdit" : "traitEdit",layout.orderButton);
				add("toList", layout.footer);
			}
			else
			{
				add("traitCancel",layout.orderCancel);
				add("traitDone",layout.orderDone);
			}
			if (statusTabIs("stats"))
			{
				for (std::size_t i=0;i<layout.cards.size();++i)
					add("trait:"+layout.traits[layout.firstTrait+i].id,layout.cards[i]);
				if (layout.firstTrait>0) add("traitPrev",layout.traitPrev);
				if (layout.firstTrait+traitsPerPage < static_cast<int>(layout.traits.size())) add("traitNext",layout.traitNext);
				if (!pinnedHelp_.empty() && layout.tip.size.x>0)
				{
					add("helpBody",layout.tip);
					add("dismissHelp",layout.tipContent.close);
					if (layout.tipContent.track.size.y>0) add("helpScroll",layout.tipContent.track);
				}
			}
			else
			{
				for (int i = 0; i < static_cast<int>(layout.skillRows.size()); ++i)
					add("skill:" + std::to_string(skillScroll_ + i), layout.skillRows[static_cast<std::size_t>(i)]);
				if (layout.fieldUse.size.x > 0) add("fieldUse",layout.fieldUse);
				if (!orderEdit_ && layout.equip.size.x > 0) add(statusTabIs("growth") ? "upgrade" : "equip",layout.equip);
			}
		}
	}
	return list;
}

void FieldMenu::runSettingsSelfTest(sf::RenderWindow& window, const std::filesystem::path& resources)
{
	if (!available()) return;
	const auto originalSize = window.getSize();
	const auto originalPosition = window.getPosition();
	const auto originalRoot = settingsRoot_;
	const auto originalShade = shadeId_;
	const auto originalItem = selectedId_;
	const auto originalZoom = field_.cameraZoom();
	const bool originalFollowers = field_.showFollowers();
	const auto originalShadows = field_.shadowSettings();
	const auto originalAudio = resources_.audioSettings();
	std::filesystem::create_directories(resources / "config");
	const auto config = resources / "config" / "game_config.json";
	std::ofstream(config) << R"({"cameraZoom":1,"speed":3})";
	const auto preferences = resources / "config" / "user_settings.json";
	for (const char* key : { "castShadows", "blobShadows", "contactShadows", "ambientOcclusion" })
	{
		std::ofstream(preferences) << nlohmann::json{ { "version", 1 }, { key, false } };
		if (UserSettings(resources).shadowsEnabled) fail("legacy shadow preference was ignored");
	}
	std::ofstream(preferences) << R"({"version":1,"castShadows":false,"shadowsEnabled":true})";
	if (!UserSettings(resources).shadowsEnabled) fail("legacy shadow preference overrode unified setting");
	std::ofstream(preferences) << R"({"version":1,"effectsEnabled":false,"effectsVolume":35})";
	if (UserSettings(resources).audio != AudioSettings{ true, 100, false, 35, false, 35 })
		fail("legacy settings changed ambience level or mute state");
	std::ofstream(preferences) << R"({"version":1,"masterEnabled":"invalid","masterVolume":-5,"musicVolume":-1,"effectsVolume":101,"effectsEnabled":"invalid","ambienceVolume":-2})";
	if (UserSettings(resources).audio != AudioSettings{ true, 0, true, 100, true, 0, true, 0 }) fail("invalid sound settings were not bounded");
	std::ofstream(preferences) << R"({"version":1,"fullscreen":false})";
	initializeDisplay(window, resources);
	if (!field_.showFollowers()) fail("missing follower preference should default to visible");
	if (field_.shadowSettings() != ShadowSettings{}) fail("missing shadow preferences should default to enabled");
	if (resources_.audioSettings() != AudioSettings{}) fail("missing sound settings should preserve the original mix");
	const auto click = [&](const std::string& id) {
		sf::View view(resources_.canvas * .5f, resources_.canvas);
		view.setViewport(FieldViewTransform::fitViewport(window.getSize(), resources_.canvas));
		const auto layout = settingsLayout();
		for (const auto& group : layout.groups)
			for (const auto& button : group.buttons)
			{
				if (button.id != id) continue;
				const auto point = window.mapCoordsToPixel(button.rect.getCenter(), view);
				handleMouse(sf::Event::MouseButtonPressed{ sf::Mouse::Button::Left, point }, window.getSize());
				handleMouse(sf::Event::MouseButtonReleased{ sf::Mouse::Button::Left, point }, window.getSize());
				applyDisplayRequest(window);
				return;
			}
		fail("missing field setting " + id);
	};
	openMenu();
	activate("item:settings");
	const auto layout = settingsLayout();
	if (layout.panel.position.y < 0 || layout.panel.position.y + layout.panel.size.y > resources_.canvas.y)
		fail("settings panel extends outside the screen");
	const auto checkAudio = [&](const AudioSettings& expected) {
		const float base = resources_.audio && expected.masterEnabled ? resources_.volume * expected.masterVolume / 100.f : 0.f;
		if (resources_.audioSettings() != expected || UserSettings(resources).audio != expected
			|| std::abs(resources_.musicVolume() - (expected.musicEnabled ? base * expected.musicVolume / 100.f : 0.f)) > .001f
			|| std::abs(resources_.effectsVolume() - (expected.effectsEnabled ? base * expected.effectsVolume / 100.f : 0.f)) > .001f
			|| std::abs(resources_.ambienceVolume() - (expected.ambienceEnabled ? base * expected.ambienceVolume / 100.f : 0.f)) > .001f)
			fail("sound controls did not apply or save independently");
	};
	click("audio:music:down");
	click("audio:effects:off");
	click("audio:effects:down");
	checkAudio({ true, 95, false, 95 });
	const auto& track = layout.groups[firstAudioGroup + 1].track;
	sf::View view(resources_.canvas * .5f, resources_.canvas);
	view.setViewport(FieldViewTransform::fitViewport(window.getSize(), resources_.canvas));
	const auto mid = window.mapCoordsToPixel(track.getCenter(), view);
	const auto left = window.mapCoordsToPixel({ track.position.x - 1.f, track.getCenter().y }, view);
	handleMouse(sf::Event::MouseButtonPressed{ sf::Mouse::Button::Left, left }, window.getSize());
	if (resources_.musicVolume() != 0.f) fail("music slider did not mute at zero");
	handleMouse(sf::Event::MouseMoved{ mid }, window.getSize());
	applyDisplayRequest(window);
	if (resources_.audioSettings().musicVolume != 50 || UserSettings(resources).audio.musicVolume != 95)
		fail("music slider did not preview before release");
	handleMouse(sf::Event::MouseButtonReleased{ sf::Mouse::Button::Left, mid }, window.getSize());
	applyDisplayRequest(window);
	checkAudio({ true, 50, false, 95 });
	handleMouse(sf::Event::MouseWheelScrolled{ sf::Mouse::Wheel::Vertical, -1.f, mid }, window.getSize());
	applyDisplayRequest(window);
	checkAudio({ true, 45, false, 95 });
	const auto ambienceMid = window.mapCoordsToPixel(layout.groups.back().track.getCenter(), view);
	handleMouse(sf::Event::MouseButtonPressed{ sf::Mouse::Button::Left, ambienceMid }, window.getSize());
	handleMouse(sf::Event::MouseButtonReleased{ sf::Mouse::Button::Left, ambienceMid }, window.getSize());
	applyDisplayRequest(window);
	checkAudio({ true, 45, false, 95, true, 50 });
	handleMouse(sf::Event::MouseWheelScrolled{ sf::Mouse::Wheel::Vertical, 1.f, ambienceMid }, window.getSize());
	applyDisplayRequest(window);
	checkAudio({ true, 45, false, 95, true, 55 });
	click("audio:effects:on");

	// Preview master changes without touching the three channel levels.
	const auto& master = layout.groups[firstAudioGroup].track;
	const auto zero = window.mapCoordsToPixel({ master.position.x - 1.f, master.getCenter().y }, view);
	const auto half = window.mapCoordsToPixel(master.getCenter(), view);
	handleMouse(sf::Event::MouseButtonPressed{ sf::Mouse::Button::Left, zero }, window.getSize());
	if (resources_.audioSettings().masterVolume != 0 || resources_.musicVolume() != 0.f
		|| resources_.effectsVolume() != 0.f || resources_.ambienceVolume() != 0.f)
		fail("zero master volume did not mute all channels");
	handleMouse(sf::Event::MouseMoved{ half }, window.getSize());
	applyDisplayRequest(window);
	if (resources_.audioSettings().masterVolume != 50 || UserSettings(resources).audio.masterVolume != 100)
		fail("master slider did not preview before release");
	handleMouse(sf::Event::MouseButtonReleased{ sf::Mouse::Button::Left, half }, window.getSize());
	applyDisplayRequest(window);
	checkAudio({ true, 45, true, 95, true, 55, true, 50 });
	handleMouse(sf::Event::MouseWheelScrolled{ sf::Mouse::Wheel::Vertical, 1.f, half }, window.getSize());
	applyDisplayRequest(window);
	checkAudio({ true, 45, true, 95, true, 55, true, 55 });
	click("audio:music:off");
	checkAudio({ false, 45, true, 95, true, 55, true, 55 });
	click("audio:master:off");
	checkAudio({ false, 45, true, 95, true, 55, false, 55 });
	click("audio:ambience:off");
	click("audio:ambience:down");
	checkAudio({ false, 45, true, 95, false, 50, false, 55 });
	const auto shade = resources_.shades.empty() ? originalShade : resources_.shades.front().id;
	if (!resources_.shades.empty()) click("shade:" + shade);
	for (const float zoom : resources_.cameraZoomPresets)
	{
		click(std::format("zoom:{}", zoom));
		const auto saved = nlohmann::json::parse(std::ifstream(config));
		if (field_.cameraZoom() != zoom || saved.at("cameraZoom").get<float>() != zoom || saved.at("speed") != 3)
			fail("camera zoom selection did not apply or preserve other settings");
	}
	field_.setCameraZoom(.2f);
	if (field_.cameraZoom() != resources_.cameraZoomPresets.front()) fail("old zoom below minimum");
	field_.setCameraZoom(1.2f);
	if (field_.cameraZoom() != 1.f) fail("old intermediate zoom did not snap to a preset");
	for (const auto preset : resources_.cameraZoomPresets)
	{
		field_.setCameraZoom(preset - .1f);
		if (field_.cameraZoom() != preset) fail("legacy zoom did not select the nearest preset");
	}
	field_.setCameraZoom(originalZoom);
	click("followers:off");
	if (field_.showFollowers()) fail("followers remained visible after hiding them");
	const ShadowSettings disabled{ false, false, false, false };
	const auto selectShadows = [&](bool enabled) {
		click(enabled ? "shadows:on" : "shadows:off");
		const auto current = settingsLayout();
		const auto& buttons = current.groups[shadowGroup].buttons;
		if (buttons.size() != 2 || buttons[0].selected != enabled || buttons[1].selected == enabled
			|| field_.shadowSettings() != (enabled ? ShadowSettings{} : disabled)
			|| UserSettings(resources).shadowsEnabled != enabled)
			fail("shadow toggle did not update all effects and save the selection");
		const auto saved = nlohmann::json::parse(std::ifstream(preferences));
		if (saved.at("shadowsEnabled") != enabled || saved.contains("castShadows") || saved.contains("blobShadows")
			|| saved.contains("contactShadows") || saved.contains("ambientOcclusion"))
			fail("expected only one saved shadow setting");
	};
	selectShadows(false);
	click("display:fullscreen");
	const UserSettings saved(resources);
	if (!display_.fullscreen() || !saved.fullscreen || saved.showFollowers || saved.shade != shade || saved.language != activeLanguage().code)
		fail("field settings were not saved");
	closeLayer();
	if (!rootMenu()) fail("settings did not return to the field menu");
	closeLayer();

	// Reapply startup preferences from the isolated file, then switch back by mouse.
	if (!display_.setFullscreen(window, false)) fail("cannot reset test window");
	shadeId_ = originalShade;
	field_.setShowFollowers(true);
	field_.shadowSettings() = {};
	resources_.setAudioSettings({});
	initializeDisplay(window, resources);
	checkAudio({ false, 45, true, 95, false, 50, false, 55 });
	if (field_.shadowSettings() != disabled) fail("saved shadow preferences were not restored");
	if (!display_.fullscreen() || shadeId_ != shade || field_.showFollowers()) fail("saved display settings were not restored");
	openMenu();
	activate("item:settings");
	click("followers:on");
	if (!field_.showFollowers() || !UserSettings(resources).showFollowers) fail("could not show followers again");
	selectShadows(true);
	click("audio:master:on");
	checkAudio({ false, 45, true, 95, false, 50, true, 55 });
	click("audio:music:on");
	click("audio:effects:up");
	click("audio:effects:up");
	checkAudio({ true, 45, true, 100, false, 50, true, 55 });
	click("audio:ambience:on");
	checkAudio({ true, 45, true, 100, true, 50, true, 55 });
	resources_.setAudioSettings(originalAudio);
	field_.shadowSettings() = originalShadows;
	field_.setShowFollowers(originalFollowers);
	click("display:windowed");
	if (display_.fullscreen() || UserSettings(resources).fullscreen
		|| window.getSize() != originalSize || window.getPosition() != originalPosition)
		fail("field windowed selection failed");
	closeLayer();
	closeLayer();
	shadeId_ = originalShade;
	selectedId_ = originalItem;
	settingsRoot_ = originalRoot;
	Log::info("field settings self-test passed");
}

void FieldMenu::runLanguageSelfTest()
{
	if (!available()) return;
	const auto original = activeLanguage().code;
	const auto check = [&](const std::string& code) {
		if (!switchLanguage(code, false)) fail("language self-test could not switch to " + code);
		resources_.refreshText();
		if (resources_.menuTitle != localizedText("ui.menu.title")
			|| resources_.saveLoad.labels.at("summary") != localizedText("ui.saveLoad.labels.summary"))
			fail("stale menu translation: " + code);
		for (const auto& member : party_)
			for (const auto& id : member.skills)
			{
				const auto* skill = findSkillDefinition(id);
				if (!skill || skillDisplayName(id) != localizedText("skill." + id + ".name")
					|| skillEffectText(*skill).find('{') != std::string::npos)
					fail("unresolved skill description: " + id);
			}
	};
	for (const auto& language : availableLanguages()) check(language.code);
	check(original);
	Log::info("language switch self-tests passed");
}

void FieldMenu::runStatusSelfTest()
{
	if (!available()) return;
	const auto savedParty = party_;
	const auto savedScreen = screen_;
	const auto savedReturn = returnTo_;
	const int savedIndex = listIndex_;
	const int savedScroll = listScroll_;
	const bool savedDetail = statusDetail_;
	const int savedTab = statusTab_;
	const int savedSkill = skillIndex_;
	const int savedSkillScroll = skillScroll_;
	const auto savedPages = pageIndex_;
	const auto savedPageScroll = pageScroll_;
	auto restore = [&] {
		party_ = savedParty;
		screen_ = savedScreen;
		returnTo_ = savedReturn;
		listIndex_ = savedIndex;
		listScroll_ = savedScroll;
		statusDetail_ = savedDetail;
		statusTab_ = savedTab;
		skillIndex_ = savedSkill;
		skillScroll_ = savedSkillScroll;
		pageIndex_ = savedPages;
		pageScroll_ = savedPageScroll;
	};
	bool ok = true;
	auto expect = [&](bool condition, const char* message) {
		if (condition) return;
		ok = false;
		Log::error(std::string("party status self-test: ") + message);
	};
	try
	{
		{
			for (const auto& [id, label] : resources_.status.classes)
			{
				PartyMember member;
				member.classId = id;
				member.profile = true;
				expect(classLabel(member) == label, "class label");
			}
			const auto* strike = findSkillDefinition("test_strike");
			const auto* cover = findSkillDefinition("test_cover");
			expect(strike && strike->cost == 4 && !skillCostText(*strike).empty(), "power strike cost");
			expect(cover && cover->cost == 3 && !skillCostText(*cover).empty(), "cover cost");
			for (auto effect : { SkillEffect::Strike, SkillEffect::Spell, SkillEffect::Cover, SkillEffect::Heal,
				SkillEffect::Empower, SkillEffect::Expose, SkillEffect::Slow, SkillEffect::Haste, SkillEffect::Buff, SkillEffect::Debuff,
				SkillEffect::Cleanse, SkillEffect::Dispel })
			{
				SkillDefinition sample;
				sample.effect = effect;
				sample.power = 7;
				const auto description = skillEffectText(sample);
				expect(!description.empty() && description.find('{') == std::string::npos, "effect description fallback");
				if (effect == SkillEffect::Heal)
					expect(description != resources_.status.effectKinds.at("strike"), "healing described as a strike");
			}
			expect(strike && primaryLabel(strike->primary) == resources_.status.primary.at("strength"), "strike primary");
			expect(cover && primaryLabel(cover->primary) == resources_.status.primary.at("none"), "cover primary");
		}

		auto profile = [](const std::string& id, const std::string& classId, int hp, int maxHp, int mp, int maxMp) {
			PartyMember member;
			member.id = id;
			member.classId = classId;
			member.profile = true;
			member.hp = hp;
			member.maxHp = maxHp;
			member.mp = mp;
			member.maxMp = maxMp;
			member.strength = 1;
			return member;
		};
		PartyMember wounded = profile("wounded", "archer", 18, 30, 1, 4);
		wounded.skills = { "test_spell" };
		PartyMember emptyPool = profile("empty", "wizard", 10, 10, 0, 0);
		PartyMember legacy;
		legacy.id = "legacy";
		party_ = { profile("first", "warrior", 40, 40, 6, 6), wounded, emptyPool, legacy };
		expect(party_[0].id == "first" && party_[1].id == "wounded" && party_[2].id == "empty" && party_[3].id == "legacy", "member order");
		const auto expectedPool = [&](int current, int maximum) {
			return fill(labelOf(resources_.status.labels, "pool"),
				{ { "current", std::to_string(current) }, { "max", std::to_string(maximum) } });
		};
		expect(poolText(true, wounded.hp, wounded.maxHp) == expectedPool(18, 30), "partial current");
		expect(wounded.hp == 18 && wounded.maxHp == 30, "current stays below max");
		expect(poolText(true, emptyPool.mp, emptyPool.maxMp) == expectedPool(0, 0), "zero mp");
		expect(gaugeRatio(true, 0, 0) == 0.f && gaugeRatio(true, emptyPool.mp, emptyPool.maxMp) == 0.f, "empty gauge");
		expect(poolText(false, legacy.hp, legacy.maxHp) == labelOf(resources_.labels, "unknown"), "legacy numbers");
		expect(classLabel(legacy) == labelOf(resources_.labels, "unknown"), "legacy class");
		expect(gaugeRatio(true, 18, 30) > 0.5f && gaugeRatio(true, 18, 30) < 0.7f, "partial gauge");

		screen_ = UiScreen::Status;
		returnTo_ = UiScreen::Closed;
		listScroll_ = 0;
		listIndex_ = 0;
		statusDetail_ = false;
		auto rules = [&] {
			int count = 0;
			for (const auto& row : statusListLayout(pageRect(UiScreen::Status)).rows)
				if (row.rule) ++count;
			return count;
		};
		party_ = { party_.front() };
		expect(statusListLayout(pageRect(UiScreen::Status)).rows.size() == 1 && rules() == 0, "single member has no divider");
		party_ = { profile("a", "warrior", 1, 1, 0, 0), profile("b", "archer", 1, 2, 0, 0), profile("c", "wizard", 1, 3, 0, 0) };
		const auto three = statusListLayout(pageRect(UiScreen::Status));
		expect(three.rows.size() == 3 && rules() == 2 && !three.rows.front().rule && three.rows.back().rule, "dividers sit only between rows");
		for (const auto& row : three.rows)
		{
			const auto box = row.bounds();
			const auto id = "detail:" + std::to_string(row.index);
			expect(hitId(box.position + sf::Vector2f{3.f,box.size.y*.5f}) == id &&
				hitId(box.position + sf::Vector2f{box.size.x-3.f,box.size.y*.5f}) == id,
				"whole party row opens details");
		}

		std::vector<PartyMember> many;
		for (int i = 0; i < 6; ++i)
		{
			auto member = profile("m" + std::to_string(i), "warrior", 20, 40, 1, 6);
			if (i == 5)
			{
				member.skills = { "test_strike", "test_cover", "test_spell", "test_area", "test_bow", "test_extra" };
				member.equippedSkills = { "test_strike", "test_cover" };
			}
			many.push_back(std::move(member));
		}
		party_ = many;
		const int hpBefore = party_[5].hp;
		listIndex_ = 5;
		listScroll_ = 2;
		statusDetail_ = false;
		screen_ = UiScreen::Status;
		returnTo_ = UiScreen::Menu;
		openStatusDetail(5);
		expect(statusDetail_ && statusTab_ == 0 && listIndex_ == 5 && listScroll_ == 2, "detail opens on the stats tab");
		expect(statusMember() && statusMember()->id == "m5", "opened member");
		const auto overview = [&] { return statusDetailLayout(pageRect(UiScreen::Status)); };
		const auto row = overview().combat.front();
		const auto help = hitId(row.position + row.size * .5f);
		expect(help == "combat:" + resources_.status.combatStats.front(), "combat value has a tooltip");
		const sf::Vector2u window(resources_.canvas);
		const sf::Vector2i pointer(row.position + row.size * .5f);
		trackPointer(pointer, window);
		helpTime_ = resources_.status.hoverDelay;
		expect(overview().help == help && overview().tip.size.x > 0, "combat tooltip on hover");
		handleMouse(sf::Event::MouseButtonPressed{sf::Mouse::Button::Left, pointer}, window);
		handleMouse(sf::Event::MouseButtonReleased{sf::Mouse::Button::Left, pointer}, window);
		trackPointer({0,0}, window);
		expect(overview().help == help, "a pinned breakdown stays after pointer exit");
		const auto wheel = [&](float delta) {
			handleMouse(sf::Event::MouseWheelScrolled{sf::Mouse::Wheel::Vertical, delta, pointer}, window);
		};
		const auto full = overview().tipContent;
		wheel(-1.f);
		expect(full.limit() == 0 && full.track.size.y == 0.f && helpScroll_ == 0 && pinnedHelp_ == help,
			"a short description has no scroll bar and the wheel cannot change selection");
		// Reduce the viewport to one line without changing the active language or any game files.
		const float height = resources_.status.window.y;
		resources_.status.window.y -= full.body.size.y - (resources_.fontSmall + 6.f);
		const auto compact = overview().tipContent;
		expect(compact.visible == 1 && compact.limit() > 0 && compact.first == 0, "overflow starts at the top");
		wheel(-100.f);
		expect(overview().tipContent.first == compact.limit() && pinnedHelp_ == help, "wheel stops at the final line");
		const sf::Vector2i thumb(overview().tipContent.thumb.getCenter());
		const sf::Vector2i top(compact.track.position);
		handleMouse(sf::Event::MouseButtonPressed{sf::Mouse::Button::Left, thumb}, window);
		handleMouse(sf::Event::MouseMoved{top}, window);
		handleMouse(sf::Event::MouseButtonReleased{sf::Mouse::Button::Left, top}, window);
		expect(overview().tipContent.first == 0 && pinnedHelp_ == help, "drag scrolls back without dismissing");
		wheel(-1.f);
		resources_.status.window.y = height;
		closeLayer();
		expect(statusDetail_ && overview().help.empty(), "cancel dismisses the pin before the page");
		activate(help);
		expect(helpScroll_ == 0, "reopening a pinned description starts at the top");
		closeLayer();
		activate("switchMember");
		expect(listIndex_ == 0 && statusMember()->id == "m0", "portrait cycles to the first member");
		openStatusDetail(5);
		listScroll_ = 2;
		const int baseStats = static_cast<int>(resources_.status.stats.size());
		expect(statCount() == baseStats, "heart hidden before unlock");
		party_[5].storyPoints = 1;
		KeyManager helpKeys;
		const auto toggleHelp = [&] {
			helpKeys.reset();
			helpKeys.handle(sf::Event::KeyPressed{helpKeys.binding(KeyAction::BattleCommandNext)});
			updateOpen(helpKeys, .05f);
			trackPointer(pointer, window);
		};
		trackPointer(pointer, window);
		toggleHelp();
		expect(keyHelp_ == help, "a stationary pointer does not cancel keyboard inspection");
		toggleHelp();
		expect(keyHelp_.empty() && overview().help.empty(), "return to points without reopening the tooltip");
		activate(help);
		confirmCurrent();
		expect(!takeAllocation() && pinnedHelp_.empty(), "confirm on a pinned tooltip cannot spend a point");
		party_[5].heartUnlocked = true;
		const auto buttons = statusDetailLayout(pageRect(UiScreen::Status)).statButtons;
		expect(buttons.size() == baseStats + 1, "one button for every available stat");
		if (!buttons.empty())
		{
			const auto& button = buttons.back();
			activate(hitId(button.position + button.size * .5f));
			expect(takeAllocation() == Allocation{ "m5", "heart" }, "heart button hit");
		}
		party_[5].storyPoints = 0;
		expect(statusDetailLayout(pageRect(UiScreen::Status)).statButtons.empty(), "no spending without points");
		changeTab(1);
		expect(statusSkillsTab() && listIndex_ == 5 && statusMember()->id == "m5", "skills tab keeps the member");
		expect(skillIndex_ == 0, "first skill is selected");
		moveSelection(1);
		expect(skillIndex_ == 1 && statusMember()->skills[1] == "test_cover", "skill selection follows the member list");
		{
			const auto skillLayout = statusDetailLayout(pageRect(UiScreen::Status));
			const auto initial = statusEntries();
			activate(hitId(skillLayout.orderButton.getCenter()));
			activate(hitId(skillLayout.skillRows[1].getCenter()));
			activate(hitId(skillLayout.skillRows[0].getCenter()));
			activate("equip");
			activate("fieldUse");
			activate("switchMember");
			expect(orderEdit_ && listIndex_==5 && !choosingHeal_ && !takeLoadout() &&
				statusEntries().front()=="test_cover" && statusMember()->equippedSkills.front()=="test_strike",
				"skill moves are isolated until confirmed");
			closeLayer();
			expect(!orderEdit_ && skillIndex_==1 && statusEntries()==initial && !takeLoadout(), "cancel pending skill order");
			activate("skillEdit");
			activate("skill:1");
			activate("skill:0");
			activate("traitDone");
			expect(skillIndex_ == 0 && statusMember()->equippedSkills.front() == "test_cover" &&
				statusMember()->skills.front()=="test_strike", "reorder by button preserves learning order");
			confirmCurrent();
			expect(statusMember()->skills.size() == 6 && statusMember()->equippedSkills.size() == 1, "unequip preserves learned skills");
			focusSkill(1);
			confirmCurrent();
			expect(statusMember()->equippedSkills.empty() && BattleSession::profileFrom(*statusMember()).skills.empty(), "allow no skills");
			for (int i = 0; i < 5; ++i) { focusSkill(i); confirmCurrent(); }
			const auto full = statusMember()->equippedSkills;
			moveSelection(1);
			expect(skillScroll_ > 0 && skillIndex_ == 5, "reach a reserve skill");
			activate("skillEdit");
			activate("skill:5");
			focusSkill(0);
			activate("skill:0");
			activate("traitDone");
			expect(statusEntries().front()=="test_extra" && statusMember()->equippedSkills==full,
				"moving a reserve does not equip it");
			confirmCurrent();
			expect(!replacingWith_.empty() && statusEntries()==full &&
				statusDetailLayout(pageRect(screen_)).orderButton.size.x==0, "replacement uses battle slots only");
			closeLayer();
			expect(skillIndex_ == 0 && statusMember()->equippedSkills == full, "cancel replacement");
			confirmCurrent();
			moveSelection(2);
			confirmCurrent();
			auto expected = full;
			expected[2] = "test_extra";
			const auto change = takeLoadout();
			expect(change && change->member == 5 && change->equipped == expected && change->order[0]==full[2]
				&& statusEntries().at(skillIndex_)=="test_extra"
				&& BattleSession::profileFrom(*statusMember()).skills == expected, "battle uses only five equipped skills in order");
			expect(party_.front().equippedSkills.empty(), "other member unaffected");
		}
		changeTab(1);
		expect(!statusSkillsTab() && statusMember()->id == "m5", "gear tab keeps the member");
		closeLayer();
		expect(!statusDetail_ && screen_ == UiScreen::Status && listIndex_ == 5 && listScroll_ == 2, "detail returns to the same row and scroll");
		expect(party_[5].hp == hpBefore, "status view does not rewrite current");
		statusDetail_ = true;
		statusDetail_ = false;
		closeLayer();
		expect(screen_ == UiScreen::Menu, "status opened from the menu returns to the menu");
		screen_ = UiScreen::Status;
		returnTo_ = UiScreen::Closed;
		statusDetail_ = false;
		closeLayer();
		expect(screen_ == UiScreen::Closed, "status opened from the field returns to the field");
		screen_ = UiScreen::Status;
		returnTo_ = UiScreen::Menu;
		statusDetail_ = true;
		statusDetail_ = false;
		closeLayer();
		expect(screen_ == UiScreen::Menu, "status shortcut closes the page instead of stopping on the list");
		const auto fullMember = party_.at(5);
		requestOpeningSlot(fullMember, "test_spell");
		moveSelection(3);
		closeLayer();
		expect(isOpen() && statusSkillsTab() && !takeOpeningSlot(), "mandatory opening waits for a slot");
		confirmCurrent();
		expect(!isOpen() && takeOpeningSlot() == 3 && !takeLoadout(), "opening choice is separate from field edits");

		restore();
		if (!ok) fail("party status self-test failed");
		Log::info("party status self-test passed");
	}
	catch (const std::exception& error)
	{
		restore();
		fail(std::string("party status self-test failed: ") + error.what());
	}
}
}
