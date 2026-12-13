#pragma once
#include "UiResources.hpp"
#include <SFML/Graphics.hpp>
#include <filesystem>
#include <optional>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace maptool
{
class CharacterManager;
class KeyManager;
class MapManger;

enum class UiScreen
{
	Closed,
	Menu,
	Inventory,
	Status,
	Equipment,
	Journal,
	SaveLoad,
	Settings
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

// Field command window. Closed draws nothing and takes no input.
class FieldMenu
{
public:
	bool load(const sf::Font& fallback);
	bool available() const noexcept { return resources_.available(); }
	bool isOpen() const noexcept { return screen_ != UiScreen::Closed; }

	void onFocusLost();
	void noteKeys(const KeyManager& keys);
	bool tryOpenFromKeys(const KeyManager& keys);
	bool onShortcut(sf::Keyboard::Key key, const KeyManager& keys);
	void updateOpen(const KeyManager& keys);
	bool handleMouse(const sf::Event& event, sf::Vector2u window);
	void trackPointer(sf::Vector2i pixel, sf::Vector2u window);
	void flushPointerSound();
	bool rootMenu() const noexcept { return screen_ == UiScreen::Menu; }
	void draw(sf::RenderTarget& target, const MapManger& maps, CharacterManager& characters, const std::string& playerId, bool paintMenuFocus = true) const;
	void drawMenuFocus(sf::RenderTarget& target) const;
	void runPreviewSelfTest();

private:
	struct SaveSlot
	{
		bool used = false;
		std::unordered_map<std::string, int> stats;
		std::vector<UiItem> items;
	};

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
		SaveSlot slot;
	};

	struct MenuRow { sf::FloatRect rect; std::string id; bool rule = false; };
	struct MenuGeom { sf::FloatRect panel; std::vector<MenuRow> rows; sf::FloatRect footer; bool hasFooter = false; };
	MenuGeom menuGeom() const;
	sf::FloatRect pageRect(UiScreen screen) const;
	std::vector<const UiMenuItem*> visibleItems() const;
	std::vector<UiHit> hits(const Live& live) const;
	Live liveData(const MapManger& maps, CharacterManager& characters, const std::string& playerId) const;
	void openMenu();
	void openPage(const std::string& id, bool fromField);
	void closeLayer();
	void confirmCurrent();
	void moveSelection(int delta);
	void changeTab(int delta);
	void useSelected();
	void refreshSelection();
	std::vector<const UiItem*> tabItems() const;
	std::vector<const UiItem*> equipmentItems() const;
	int statValue(const std::string& id) const;
	std::string fill(std::string text, const std::unordered_map<std::string, std::string>& tokens) const;
	std::string labelOf(const std::unordered_map<std::string, std::string>& labels, const std::string& key) const;
	void playMove(const std::string& id);
	void focusPointer(const std::string& id);
	void paintMenuRow(sf::RenderTarget& target, sf::FloatRect rect, const UiMenuItem& item, bool selected) const;
	std::optional<sf::Vector2f> designPoint(sf::Vector2i pixel, sf::Vector2u window) const;
	std::string hitId(sf::Vector2f point) const;
	int listCount() const;
	void activate(const std::string& id);
	void rememberPage();
	void restorePage(const std::string& page);
	bool shortcutBlocked(sf::Keyboard::Key key, const KeyManager& keys);
	void loadPreview(Live& live, const std::filesystem::path& file) const;
	std::string pageId(UiScreen screen) const;

	UiResources resources_;
	UiScreen screen_ = UiScreen::Closed;
	UiScreen returnTo_ = UiScreen::Closed;
	std::string selectedId_;
	int listIndex_ = 0;
	int listScroll_ = 0;
	int tabIndex_ = 0;
	std::string shadeId_;
	bool keyHints_ = true;
	bool confirm_ = false;
	bool confirmLoad_ = false;
	std::string cancelLabel_ = "Esc";
	std::string armed_;
	std::string hoverId_;
	std::string lastMoveId_;
	bool pendingMove_ = false;
	std::unordered_map<std::string, int> pageIndex_;
	std::unordered_map<std::string, int> pageScroll_;
	Live preview_;
	bool previewLoaded_ = false;
	mutable std::unordered_map<std::string, sf::Texture> portraits_;
	std::unordered_set<int> blockedLogged_;
};
}
