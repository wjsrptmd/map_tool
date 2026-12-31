#pragma once
#include "BattleUiStyle.hpp"
#include "FieldUiStyle.hpp"
#include "../model/UserSettings.hpp"
#include <SFML/Audio.hpp>
#include <SFML/Graphics.hpp>
#include <array>
#include <cstdint>
#include <filesystem>
#include <map>
#include <optional>
#include <tuple>
#include <string>
#include <unordered_map>
#include <vector>

namespace maptool
{
struct SkillDefinition;
struct BattleRules;
struct BattleUnit;

struct UiColor
{
	static UiColor parse(const std::string& text);
	std::uint8_t r = 255;
	std::uint8_t g = 255;
	std::uint8_t b = 255;
	std::uint8_t a = 255;
	sf::Color sf() const { return { r, g, b, a }; }
};

struct UiPanel
{
	std::string file;
	int slice = 8;
	std::string top;
	std::string bottom;
	bool pattern = false;
};

struct UiMenuItem
{
	std::string id;
	std::string label;
	bool enabled = true;
	std::string group;
	std::optional<std::string> shortcut;
	std::string icon;
	std::string file;
	std::optional<sf::Keyboard::Key> key;
};

struct UiInventory
{
	struct ShopLayout
	{
		sf::Vector2f window{ 1392.f, 860.f };
		float listWidth = 664.f;
		int rows = 5;
	} shop;
	sf::Vector2f window{ 1344.f, 748.f };
	struct Tab { std::string id; std::string label; float minWidth = 0.f; };
	std::vector<Tab> tabs;
	std::array<float, 3> columnWidths{ 574.f, 536.f, 402.f };
	int columns = 5, gridRows = 5;
	int pageSize() const { return columns * gridRows; }
	float listWidth = 628.f;
	int rowsPerPage = 4;
	float detailIconSize = 76.f;
	std::unordered_map<std::string, sf::Texture> portraits;
	std::unordered_map<std::string, std::string> labels;
};

struct UiStatus
{
	sf::Vector2f window{ 1280.f, 820.f };
	std::string title = "파티 상태";
	float portraitSize = 84.f;
	float detailPortrait = 96.f;
	std::string animation = "idle";
	std::string direction = "front";
	int frame = 0;
	sf::IntRect crop{ { 0, 0 }, { 0, 0 } };
	float rowHeight = 118.f;
	int rowsPerPage = 4;
	float nameWidth = 210.f;
	float gaugeHeight = 12.f;
	sf::Vector2f footerButton{ 188.f, 58.f };
	float skillListWidth = 520.f;
	float skillRowHeight = 64.f;
	int skillsPerPage = 5;
	int columns = 2;
	float hoverDelay = .14f, traitHeight = 80.f, tooltipPadding = 22.f;
	std::string switchKey = "Q";
	std::vector<std::string> combatStats{"attack","defense","magic","resistance","hpRegen","mpRegen"};
	struct Symbol { UiIconStyle icon; sf::Color tint; };
	std::unordered_map<std::string, Symbol> symbols;
	std::unordered_map<std::string, std::vector<std::string>> equipment;
	struct Gauge { std::string id; std::string label; std::string max; std::string color; };
	std::vector<Gauge> gauges;
	struct Stat { std::string id; std::string label; };
	std::vector<Stat> stats;
	std::vector<Stat> aliases;
	struct Tab { std::string id; std::string label; };
	std::vector<Tab> tabs;
	std::unordered_map<std::string, std::string> classes;
	std::unordered_map<std::string, std::string> primary;
	std::unordered_map<std::string, std::string> effectKinds;
	std::unordered_map<std::string, std::string> labels;
};

struct UiSimplePage
{
	sf::Vector2f window{ 808.f, 568.f };
	int rowsPerPage = 3;
	std::unordered_map<std::string, std::string> labels;
};

struct UiMapPlace
{
	sf::Vector2i position;
	std::string label;
	bool indoor = false;
};

// Atlas coordinates are local to a chapter. An outdoor sheet maps landed tiles
// to paper, while an interior can be represented by a single named entrance.
struct UiAtlas
{
	struct Site
	{
		sf::Vector2i map;
		std::optional<sf::IntRect> area;
		UiMapPlace place;
	};
	sf::Vector2i size;
	std::map<std::pair<int, int>, sf::Vector2i> sheets;
	std::vector<Site> sites;
};

struct UiWorldMap
{
	struct Marker
	{
		std::optional<int> chapter; // Unassigned places cannot be discovered yet.
		std::vector<sf::Vector2i> maps; // Empty means any arrival in the assigned chapter.
		std::optional<sf::Color> color;
		sf::Vector2f at; // Normalized from the top left of the image.
		std::string label;
	};
	std::filesystem::path image;
	std::vector<Marker> places;
};

// All sheets of a chapter share a projection, including indoor facades.
struct UiPanorama
{
	struct Layer
	{
		UiMapPlace site;
		std::optional<sf::Vector2i> district;
		std::filesystem::path image;
		sf::Vector2f offset, label, pin;
	};
	struct Sheet
	{
		sf::Vector2f xAxis, yAxis, rise;
		std::vector<Layer> layers;
	};
	std::vector<Sheet> sheets;
	sf::Color plate, trim, pinColor, arrowColor, backgroundTop, backgroundBottom;
	sf::Color indoorTop, indoorBottom;
	float worldPinRadius;
	sf::Vector2f singleWindow;
	UiIconStyle indoorIcon, chapterIcon, worldIcon;
	float chapterScale, houseScale, panSpeed;
	float margin, tabWidth, pinRadius, iconSize, houseLabelSize;
};

struct UiMapStyle
{
	struct Line
	{
		sf::Color color;
		float width, dash, gap;
	};
	struct Layer
	{
		enum class Shape { Icon, Gem, Star, Circle, Arrow } shape;
		UiIconStyle icon;
		sf::Vector2f offset;
		sf::Color color, currentColor, outline;
		float size, outlineWidth;
		std::size_t segments;
	};
	struct Marker
	{
		sf::Color label;
		std::vector<Layer> layers;
	};
	sf::Vector2f baseWindow, windowStep, maxSpacing, margin, centerOffset, labelClearance;
	float minWidth, labelTop, labelHeight, labelPadding, pathInset;
	Line road, door;
	float bobHeight = 5.f, bobPeriod = 1.3f;
	Marker outdoor, indoor, current;
};

struct UiShadeChoice
{
	std::string id;
	std::string label;
	float menu = 0.24f;
	float detail = 0.38f;
};

struct UiBattleHud
{
	float margin = 24.f;
	float gap = 14.f;
	sf::Vector2f phase{ 468.f, 58.f };
	sf::Vector2f actor{ 288.f, 104.f };
	sf::Vector2f command{ 112.f, 44.f };
	BattleUiStyle style;
};

struct UiResources
{
	bool load(const sf::Font& fallback);
	void refreshText();
	std::string skillEffectText(const SkillDefinition& skill, const BattleRules* rules, const BattleUnit& caster) const;
	bool available() const noexcept { return ok_; }

	sf::Vector2f canvas{ 1768.f, 1000.f };
	std::unordered_map<std::string, UiColor> colors;
	std::unordered_map<std::string, UiPanel> panels;
	std::unordered_map<std::string, sf::IntRect> icons, itemIcons;
	std::optional<sf::Texture> itemSheet;
	std::vector<std::string> tintable;
	int fontTitle = 38;
	int fontHeading = 34;
	int fontBody = 30;
	int fontSmall = 24;
	int fontHint = 22;
	float lineHeight = 1.45f;
	float padding = 34.f;
	float titleHeight = 60.f;
	float titleGap = 20.f;
	float iconSize = 36.f;
	float iconGap = 18.f;
	float rowInset = 20.f;
	float rowHeight = 88.f;
	float rowGap = 4.f;
	sf::Vector2f keySize{ 46.f, 40.f };
	sf::Vector2f backSize{ 74.f, 52.f };
	float buttonHeight = 70.f;
	float buttonPadding = 24.f;
	float buttonGap = 12.f;
	float sectionGap = 24.f;
	float footerHeight = 76.f;
	sf::Vector2f shadowOffset{ 0.f, 6.f };
	float ruleWidth = 2.f;
	float patternOpacity = 0.022f;
	std::string menuTitle = "메뉴";
	std::string anchor = "leftCenter";
	float menuWidth = 440.f;
	float menuRowHeight = 88.f;
	float groupGap = 24.f;
	bool showLocation = true;
	bool showShortcuts = true;
	std::string marker = "diamond";
	std::vector<UiMenuItem> menuItems;
	UiInventory inventory;
	UiStatus status;
	UiSimplePage equipment;
	UiSimplePage journal;
	UiSimplePage mapPage;
	UiMapStyle mapStyle{};
	UiWorldMap worldMap;
	std::map<int, UiAtlas> atlases;
	std::map<int, UiPanorama> panoramas;
	std::map<std::tuple<int, int, int>, UiMapPlace> mapPlaces; // chapter, world x, world y
	UiSimplePage saveLoad;
	UiSimplePage settings;
	std::vector<float> cameraZoomPresets{ .5f, 1.f, 2.f, 3.f, 4.f };
	UiBattleHud battleHud;
	FieldUiStyle fieldStyle;
	std::string shadeLabel = "배경 밝기";
	std::string shadeDefault = "medium";
	std::vector<UiShadeChoice> shades;
	std::unordered_map<std::string, std::string> labels;
	std::unordered_map<std::string, std::string> keyLabels;
	std::string toggleAction = "cancel";
	std::string confirmAction = "interact";
	bool rightClickBack = true;
	bool audio = false;
	float volume = 32.f;
	float selfTestVolume = 10.f;
	bool previewEnabled = false;
	std::string previewFile;

	const sf::Font& font() const { return languageFont_ ? *languageFont_ : *font_; }
	void setLanguageFont(const sf::Font* font) { languageFont_ = font; }
	UiColor color(const std::string& name) const;
	const sf::Texture* panelTexture(const std::string& id) const;
	const sf::Texture* inventoryPortrait(const std::string& characterId) const;
	const sf::Texture* iconTexture() const { return iconSheet_ ? &*iconSheet_ : nullptr; }
	const sf::Texture* grain() const { return grain_ ? &*grain_ : nullptr; }
	void setAudioSettings(const AudioSettings& settings);
	const AudioSettings& audioSettings() const { return audioSettings_; }
	float musicVolume() const;
	float effectsVolume() const;
	float ambienceVolume() const;
	void play(const std::string& cue);

private:
	float channelVolume(bool enabled, int percent) const;
	void loadBattleStyle(const std::filesystem::path& file);
	std::unordered_map<std::string, std::string> textKeys_;
	bool ok_ = false;
	const sf::Font* font_ = nullptr;
	const sf::Font* languageFont_ = nullptr;
	sf::Font ownedFont_;
	std::unordered_map<std::string, sf::Texture> frames_;
	std::optional<sf::Texture> iconSheet_;
	std::optional<sf::Texture> grain_;
	AudioSettings audioSettings_;
	std::unordered_map<std::string, sf::SoundBuffer> buffers_;
	std::unordered_map<std::string, sf::Sound> voices_;
};
}
