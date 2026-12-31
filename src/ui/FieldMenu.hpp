#pragma once
#include <functional>
#include "UiResources.hpp"
#include "WindowPlacement.hpp"
#include "../battle/BattleSkills.hpp"
#include "../battle/BattleRules.hpp"
#include "../model/PartyMember.hpp"
#include "../model/Localization.hpp"
#include "../manager/KeyManager.hpp"
#include "../service/SaveService.hpp"
#include <SFML/Graphics.hpp>
#include <array>
#include <filesystem>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

namespace maptool
{
class CharacterManager;
class FieldController;
class MapManger;

enum class UiScreen
{
	Closed,
	Menu,
	Inventory,
	Shop,
	Status,
	Equipment,
	Journal,
	Map,
	SaveLoad,
	Settings,
	KeySettings
};

struct UiItem
{
	std::string id;
	std::string name;
	std::string description;
	std::string icon;
	std::string tab;
	std::string category;
	int count = 0;
	bool usable = false;
	bool key = false;
	bool equipped = false;
	std::string useLabel;
	std::unordered_map<std::string, int> effect;
	std::unordered_map<std::string, int> bonus;
};

struct UiRecord
{
	std::string id;
	std::string title;
	std::string body;
	std::string itemId;
	int chapter = 0;
	std::string map;
};

struct UiHit
{
	std::string id;
	sf::FloatRect rect;
};

enum class SaveAction { Refresh, Store, Load, LoadBackup };

struct SaveRequest
{
	SaveAction action;
	int slot = 0;
	bool overwrite = false;
	bool preserveBackup = false;
};

// The exploration HUD only captures pointer events on its menu button.
class FieldMenu
{
public:
	explicit FieldMenu(FieldController& field) : field_(field) { stopRepeat(); }
	bool load(const sf::Font& fallback, bool useLanguageFont);
	void setParty(std::vector<PartyMember> party);
	void showRecovery(const std::vector<PartyMember>& party, std::size_t target, const std::string& id,
		std::optional<std::size_t> caster = std::nullopt);
	void setStory(const StoryState& state, const std::string& journal);
	void setInventory(const ItemCatalog& catalog, const Inventory& bag);
	void openShop(const StoryEvent& event);
	auto takeTrade() { return std::exchange(shop_.pending, std::nullopt); }
	void finishTrade(const Trade& trade, bool done);
	auto takeFieldHeal() { return std::exchange(healRequest_,std::nullopt); }
	auto takeItemRequest() { return std::exchange(itemRequest_, std::nullopt); }
	using Allocation = std::pair<std::string, std::string>;
	std::optional<Allocation> takeAllocation() { return std::exchange(allocation_, std::nullopt); }
	auto takeUpgrade() { return std::exchange(upgrade_, std::nullopt); }
	struct LoadoutChange
	{
		std::size_t member;
		std::vector<std::string> equipped, order;
	};
	std::optional<LoadoutChange> takeLoadout() { return std::exchange(loadoutChange_, std::nullopt); }
	auto takeTraitOrder() { return std::exchange(traitOrderChange_, std::nullopt); }
	auto takeGrowthOrder() { return std::exchange(growthOrderChange_, std::nullopt); }
	void requestOpeningSlot(const PartyMember& member, const std::string& skill);
	std::optional<int> takeOpeningSlot() { return std::exchange(openingSlot_, std::nullopt); }
	std::optional<SaveRequest> takeSaveRequest();
	void openLoadOnly();
	void openSettings() { openPage("settings", true); }
	void initializeDisplay(sf::WindowBase& window, const std::filesystem::path& resources);
	void applyDisplayRequest(sf::WindowBase& window);
	bool fullscreen() const { return display_.fullscreen(); }
	void setSaveSlots(std::vector<SaveSlotInfo> slots);
	void finishSaveRequest(const SaveRequest& request, bool succeeded);
	void showPickup(const Pickup& reward, bool collected, float delay = 0.f);
	void tickHudNotice(float seconds) noexcept;
	bool available() const noexcept { return resources_.available(); }
	void playSound(const std::string& cue) { resources_.play(cue); }
	const UiResources& uiResources() const noexcept { return resources_; }
	bool isOpen() const noexcept { return screen_ != UiScreen::Closed; }

	void onFocusLost();
	void noteKeys(const KeyManager& keys);
	KeyManager configureKeyDefaults();
	bool tryOpenFromKeys(const KeyManager& keys);
	bool onShortcut(sf::Keyboard::Key key, const KeyManager& keys);
	void updateOpen(KeyManager& keys, float seconds);
	bool handleMouse(const sf::Event& event, sf::Vector2u window);
	bool handleKeyCapture(const sf::Event& event, KeyManager& keys);
	void trackPointer(sf::Vector2i pixel, sf::Vector2u window);
	void flushPointerSound();
	bool rootMenu() const noexcept { return screen_ == UiScreen::Menu; }
	bool quitRequested() const noexcept { return quitRequested_; }
	void drawHud(sf::RenderTarget& target, const MapManger& maps, sf::Vector2i pointer) const;
	void draw(sf::RenderTarget& target, const MapManger& maps, CharacterManager& characters, const std::string& playerId, const KeyManager& keys, bool paintMenuFocus = true) const;
	void drawMenuFocus(sf::RenderTarget& target, const KeyManager& keys) const;
	void drawLanguageLoading(sf::RenderTarget& target) const;
	const Language* takeLanguageRequest();
	void finishLanguageChange(bool applied, const sf::Font* languageFont);
	void runPreviewSelfTest();
	void runStatusSelfTest();
	void runSettingsSelfTest(sf::RenderWindow& window, const std::filesystem::path& resources);
	void runLanguageSelfTest();
	sf::Vector2i testHitPoint(sf::RenderWindow& window, const std::string& id) const;
	void testBagClick(sf::RenderWindow& window, const std::string& id);
	void testShopRows() const;
	void testStatHover(sf::RenderWindow& window, KeyManager& keys, const std::function<void()>& draw);
	void testTraitOrder(sf::RenderWindow& window, const std::function<void(const std::string&)>& capture);
	void testBagHover(sf::RenderWindow& window, KeyManager& keys, const std::function<void()>& draw);
	std::vector<std::string> testMapLabels() const;
	std::vector<std::string> testWorldMapLabels() const;
	std::array<std::size_t,5> testMapCache() const;
	void testVisitedMap(sf::RenderWindow& window, KeyManager keys, bool controls, const std::function<void(const std::string&)>& draw);
	void testJournal(const std::string& expected, const std::function<void()>& draw);

private:
	struct Live
	{
		std::string name;
		std::string map;
		int chapter = 1;
		std::unordered_map<std::string, int> base;
		std::vector<UiItem> items;
		std::vector<UiRecord> records;
		bool knownStats = false;
		bool preview = false;
	};

	enum class Confirmation { None, Save, Load, LoadBackup, Quit };
	struct ConfirmationLayout { sf::FloatRect panel; sf::FloatRect cancel; sf::FloatRect accept; };
	ConfirmationLayout confirmationLayout() const;
	struct MenuRow { sf::FloatRect rect; std::string id; bool rule = false; };
	struct MenuGeom { sf::FloatRect panel; std::vector<MenuRow> rows; sf::FloatRect footer; bool hasFooter = false; };
	struct StatusRowGeom
	{
		sf::FloatRect row;
		bool rule = false;
		int index = 0;
		sf::FloatRect bounds() const
		{
			return {{row.position.x-15.f,row.position.y},{row.size.x+30.f,row.size.y}};
		}
	};
	struct StatusListLayout { std::vector<StatusRowGeom> rows; sf::FloatRect footer; };
	struct StatusHelpLayout
	{
		struct Line { std::string text, value; bool total = false; };
		std::vector<Line> lines;
		sf::FloatRect body, track, thumb, close;
		unsigned fontSize = 0;
		float step = 0.f;
		int first = 0, visible = 0;
		int limit() const { return static_cast<int>(lines.size()) - visible; }
	};
	struct StatusDetailLayout
	{
		std::vector<sf::FloatRect> tabs;
		sf::FloatRect skills;
		sf::FloatRect info;
		std::vector<sf::FloatRect> skillRows;
		std::vector<GrowthOption> growth;
		std::vector<std::string> skillIds, equipped;
		sf::FloatRect equip, fieldUse, skillHeader;
		std::vector<sf::FloatRect> statButtons;
		std::vector<sf::FloatRect> basic, combat, cards;
		std::vector<EquippedTrait> traits;
		sf::FloatRect switchMember, traitHeading, orderButton, traitPrev, traitPages, traitNext;
		sf::FloatRect orderCancel, orderDone;
		sf::FloatRect tip;
		StatusHelpLayout tipContent;
		std::string help;
		int firstTrait = 0;
		int pageCount = 1;
		sf::FloatRect footer;
		float contentTop = 0.f;
	};
	struct SettingsButton
	{
		std::string id;
		std::string label;
		bool selected = false;
		sf::FloatRect rect;
	};
	struct SettingsGroup
	{
		std::string title;
		sf::Vector2f titlePosition;
		std::vector<SettingsButton> buttons;
		std::string sliderId;
		sf::FloatRect track;
		int volume = 0;
	};
	struct SettingsLayout
	{
		sf::FloatRect panel;
		std::array<SettingsGroup, 10> groups;
		sf::Vector2f message;
	};
	struct KeySettingsLayout
	{
		sf::FloatRect panel;
		std::array<UiHit, static_cast<std::size_t>(KeyAction::Count)> rows;
		sf::FloatRect message;
		sf::FloatRect reset;
	};
	SettingsLayout settingsLayout() const;
	void changeAudio(const std::string& id, int sliderValue = 0);
	void dragVolume(sf::Vector2f point);
	KeySettingsLayout keySettingsLayout() const;
	void startKeyCapture(int row);
	bool saveKeyBindings(KeyManager& keys, KeyManager updated);
	void moveSettingsFocus(int groupDelta, int buttonDelta);
	const MenuGeom& menuGeom() const { return menuGeom_; }
	MenuGeom buildMenuGeom() const;
	sf::View menuView(sf::Vector2u window) const;
	int statusVisibleRows() const;
	int saveVisibleRows() const;
	std::vector<UiHit> saveLoadHits() const;
	std::string loadAction() const;
	StatusListLayout statusListLayout(sf::FloatRect panel) const;
	StatusDetailLayout statusDetailLayout(sf::FloatRect panel) const;
	void layoutStatusHelp(StatusDetailLayout& layout, const BattleUnit& unit, bool known) const;
	void dragStatusHelp(sf::Vector2f point, bool begin);
	BattleUnit statusUnit(const PartyMember& member) const;
	bool statusTabIs(std::string_view id) const;
	std::vector<std::string> statusEntries() const;
	std::vector<GrowthOption> growthEntries() const;
	void editSkills();
	void submitLoadout();
	const SkillDefinition* selectedHeal() const;
	void chooseHealTarget(bool keyboard = false, const std::string& item = {});
	bool canRecover(std::size_t target) const;
	void finishHeal(int target);
	void focusSkill(int index);
	int skillPageSize() const;
	void resetStatusHelp();
	void beginOrderEdit(bool keyboard = false);
	void chooseOrderSlot(int index);
	void finishOrderEdit(bool commit);
	void turnTraitPage(int delta);
	void updateOrderEdit(const KeyManager& keys, float seconds);
	void cycleMember();
	void drawOrderButton(sf::RenderTarget& target, sf::FloatRect rect) const;
	void drawOverview(sf::RenderTarget& target, const PartyMember& member, const StatusDetailLayout& layout) const;
	void drawStatusHelp(sf::RenderTarget& target, const StatusDetailLayout& layout, const std::string& statTitle,
		sf::Color accent, sf::Vector2f anchor, const EquippedTrait* focused = nullptr) const;
	const PartyMember* statusMember() const;
	bool statusSkillsTab() const;
	void requestUpgrade();
	int statCount() const;
	std::string basicStatId(std::size_t index) const;
	void requestPoint(int index);
	void openStatusDetail(int index);
	std::string classLabel(const PartyMember& member) const;
	std::string poolText(bool profile, int current, int maximum) const;
	float gaugeRatio(bool profile, int current, int maximum) const;
	std::string gaugeLabel(const std::string& id) const;
	std::string skillCostText(const SkillDefinition& skill) const;
	std::string skillEffectText(const SkillDefinition& skill) const;
	std::string primaryLabel(PrimaryStat stat) const;
	void drawStatus(sf::RenderTarget& target, CharacterManager& characters, sf::FloatRect panel, const KeyManager& keys) const;
	void drawHeading(sf::RenderTarget& target, sf::FloatRect panel, const std::string& title, bool preview = false) const;
	std::string headingBackLabel() const;
	sf::FloatRect headingBackRect(sf::FloatRect panel, const std::string& label) const;
	struct MapDiagram
	{
		std::vector<UiMapPlace> places; // Current location first.
		std::vector<std::pair<std::size_t, std::size_t>> paths;
		sf::Vector2i first{}, last{};
		bool local = false;
		std::vector<sf::Vector2i> trail;
		std::optional<sf::Vector2i> cursor;
		std::string here;
	};
	// Only actual visits form the key. A visible facade does not add a visit.
	struct PanoramaCache
	{
		struct Sheet
		{
			std::size_t index;
			std::vector<std::size_t> visible;
			sf::FloatRect bounds{};
		};
		int chapter{};
		std::vector<std::pair<int,int>> visited;
		std::vector<Sheet> sheets;
		sf::FloatRect bounds{};
		sf::Vector2f focus{}, home{}, center{};
		bool world{};
		std::optional<sf::Vector2f> drag;
		std::map<std::filesystem::path, sf::Texture> textures;
		sf::Texture worldTexture;
		std::vector<std::size_t> worldMarkers;
		std::size_t uploads{}, rebuilds{};
	};
	PanoramaCache panorama_;
	void preparePanorama();
	float mapSeconds_ = 0.f;
	void drawLocationArrow(sf::RenderTarget& target, sf::Vector2f point, float radius, sf::Color color) const;
	sf::FloatRect journalButton(bool next) const;
	void selectMapScale(bool world);
	void panMap(sf::Vector2f delta);
	bool indoorMap() const;
	bool hasWorldMap() const;
	void drawWorldMap(sf::RenderTarget& out, sf::FloatRect chart) const;
	sf::FloatRect mapChart(sf::FloatRect panel) const;
	sf::FloatRect mapScaleTab(sf::FloatRect panel, bool world) const;
	void drawPanorama(sf::RenderTarget& out, sf::FloatRect panel, sf::FloatRect chart) const;
	void drawDiagram(sf::RenderTarget& out, sf::FloatRect chart) const;
	MapDiagram visitedMap() const;
	MapDiagram diagram_;
	void drawMap(sf::RenderTarget& target, sf::FloatRect panel, const MapManger& maps) const;
	std::string mapLabel(const MapManger& maps) const;
	sf::FloatRect hudMenuRect() const;
	bool overHudMenu(sf::Vector2i pixel, sf::Vector2u window) const;
	sf::FloatRect pageRect(UiScreen screen) const;
	std::vector<const UiMenuItem*> visibleItems() const;
	std::vector<UiHit> hits(const Live& live) const;
	// Returns the preview copy when it is shown, otherwise fills scratch from the running game.
	const Live& liveData(const MapManger& maps, CharacterManager& characters, const std::string& playerId, Live& scratch) const;
	bool stepped(const KeyManager& keys, KeyAction action, float seconds);
	void stopRepeat();
	void openMenu();
	void openPage(const std::string& id, bool fromField);
	void closeLayer();
	void confirmCurrent();
	void moveSelection(int delta);
	void changeTab(int delta);
	void useSelected(bool keyboard = false);
	void refreshSelection();
	std::vector<const UiItem*> tabItems() const;
	std::vector<const UiItem*> equipmentItems() const;
	int statValue(const std::string& id) const;
	std::string fill(std::string text, const std::unordered_map<std::string, std::string>& tokens) const;
	std::string labelOf(const std::unordered_map<std::string, std::string>& labels, const std::string& key) const;
	void playMove(const std::string& id);
	void focusPointer(const std::string& id);
	void paintMenuRow(sf::RenderTarget& target, sf::FloatRect rect, const UiMenuItem& item, bool selected, const KeyManager& keys) const;
	static std::optional<KeyAction> menuKeyAction(std::string_view id);
	std::optional<sf::Keyboard::Key> shortcutKey(const UiMenuItem& item, const KeyManager& keys) const;
	std::optional<sf::Vector2f> designPoint(sf::Vector2i pixel, sf::Vector2u window) const;
	std::string hitId(sf::Vector2f point) const;
	int listCount() const;
	void activate(const std::string& id);
	void rememberPage();
	void restorePage(const std::string& page);
	bool shortcutBlocked(sf::Keyboard::Key key, const KeyManager& keys, std::optional<KeyAction> action);
	void loadPreview(Live& live, const std::filesystem::path& file) const;
	std::string pageId(UiScreen screen) const;

	FieldController& field_;
	UiResources resources_;
	MenuGeom menuGeom_;
	// Seconds until the next repeat for each move action. Negative means the press was not seen while open.
	std::array<float, static_cast<std::size_t>(KeyAction::Count)> repeatWait_;
	UiScreen screen_ = UiScreen::Closed;
	UiScreen returnTo_ = UiScreen::Closed;
	float menuSlideProgress_ = 1.f;
	bool quitRequested_ = false;
	std::string selectedId_;
	int listIndex_ = 0;
	int listScroll_ = 0;
	int tabIndex_ = 0;
	std::string shadeId_;
	const Language* languageRequest_ = nullptr;
	WindowMode display_;
	std::filesystem::path settingsRoot_;
	std::optional<bool> fullscreenRequest_;
	bool preferencesChanged_ = false;
	bool zoomChanged_ = false;
	std::string settingsError_;
	int settingsGroup_ = 0;
	int settingsButton_ = 0;
	bool settingsKeyboardFocus_ = false;
	int keySettingsRow_ = 0;
	bool capturingKey_ = false;
	bool resetKeysRequested_ = false;
	std::optional<sf::Keyboard::Key> capturedKey_;
	std::string keySettingsMessage_;
	KeyManager defaultKeys_;
	Confirmation confirmation_ = Confirmation::None;
	bool confirmButtonSelected_ = false;
	std::vector<SaveSlotInfo> saveSlots_;
	std::optional<SaveRequest> saveRequest_;
	std::string saveMessage_;
	bool loadButtonSelected_ = false;
	bool loadOnly_ = false;
	struct PickupNotice
	{
		std::string text;
		std::string icon;
	};
	PickupNotice pickupNotice_;
	static constexpr float noticeDuration = 3.f;
	float noticeSeconds_ = 0.f;
	std::string cancelLabel_ = "Esc";
	std::string armed_;
	std::string hoverId_;
	std::string lastMoveId_;
	bool pendingMove_ = false;
	std::unordered_map<std::string, int> pageIndex_;
	std::unordered_map<std::string, int> pageScroll_;
	Live preview_;
	Live story_;
	const ItemCatalog* catalog_ = nullptr;
	Inventory bag_;
	struct ShopState
	{
		const StoryEvent* event = nullptr;
		int index = 0, quantity = 1;
		bool selling = false, confirming = false;
		std::optional<Trade> pending;
		std::string receipt;
		std::vector<const ShopOffer*> offers;
		const ShopOffer& offer() const { return *offers.at(index); }
	} shop_;
	struct ShopLayout
	{
		sf::FloatRect welcome, buy, sell, previous, next, detail, minus, quantity, plus, maximum, action, cancel, accept;
		int first = 0;
		std::vector<sf::FloatRect> rows;
	};
	void refreshShopOffers();
	ShopLayout shopLayout() const;
	void shopAction(const std::string& id);
	void updateShop(const KeyManager& keys, float seconds);
	void drawShop(sf::RenderTarget& target, CharacterManager& characters, const KeyManager& keys) const;
	std::size_t bagMember_ = 0;
	std::string gearClickTarget_;
	sf::Clock gearClickClock_;
	bool showAppliedGear_ = false;
	void clickGear(const std::string& target);
	std::optional<std::pair<std::size_t, std::string>> itemRequest_;
	bool bagPage() const;
	void cycleBagMember(int direction = 1);
	struct BagLayout
	{
		sf::FloatRect stage, stats, grid, member, memberPrev, memberNext, details, action, previous, next;
		std::vector<sf::FloatRect> tabs, rows;
		std::vector<std::pair<std::string,sf::FloatRect>> slots, statRows;
	};
	BagLayout bagLayout() const;
	void drawBag(sf::RenderTarget& target, CharacterManager& characters) const;
	bool drawMemberPortrait(sf::RenderTarget& target, CharacterManager& characters,
		const std::string& id, sf::FloatRect rect, bool disabled = false) const;
	const Live& menuData() const { return previewLoaded_ ? preview_ : story_; }
	bool previewLoaded_ = false;
	std::vector<PartyMember> party_;
	std::set<std::string> statusFlags_;
	std::string pinnedHelp_, dismissedHelp_, keyHelp_;
	int helpScroll_ = 0;
	float helpGrab_ = 0.f;
	float helpTime_ = 0.f;
	int traitPage_ = 0;
	static constexpr int traitColumns = 5, traitsPerPage = traitColumns * 2;
	struct OrderEdit
	{
		// Only the active tab has a draft. Each tab keeps its own saved order.
		std::vector<EquippedTrait> traits;
		std::vector<GrowthOption> growth;
		std::vector<std::string> skills;
		bool isList() const { return traits.empty(); }
		int count() const { return static_cast<int>(traits.size()+growth.size()+skills.size()); }
		int originalOffset = 0;
		int originalIndex = 0;
		int picked = -1;
		int moved = -1;
		int cursor = -1; // The index after the final card focuses Done.
	};
	std::optional<OrderEdit> orderEdit_;
	using OrderChange = std::pair<std::size_t, std::vector<std::string>>;
	std::optional<OrderChange> traitOrderChange_;
	std::optional<OrderChange> growthOrderChange_;
	bool statusDetail_ = false;
	bool statusKeyFocus_ = false;
	int statusTab_ = 0;
	int statIndex_ = 0;
	std::optional<Allocation> allocation_;
	std::optional<std::pair<std::size_t, GrowthOption>> upgrade_;
	std::optional<LoadoutChange> loadoutChange_;
	struct HealSelection
	{
		std::string id;
		std::optional<std::size_t> caster; // Consumables have no caster.
		std::size_t target = 0;
		static constexpr float fillTime = 0.74f;
		static constexpr float duration = fillTime + 0.62f;
		float elapsed = duration;
		int hpGain = 0, mpGain = 0, spent = 0;
		bool animating() const { return elapsed < duration; }
	};
	std::optional<HealSelection> choosingHeal_;
	std::optional<FieldHeal> healRequest_;
	std::string replacingWith_;
	bool openingRequired_ = false;
	std::optional<int> openingSlot_;
	int skillIndex_ = 0;
	int skillScroll_ = 0;
	mutable std::unordered_map<std::string, sf::Texture> portraits_;
	std::unordered_set<int> blockedLogged_;
};
}
