#pragma once
#include <SFML/Graphics.hpp>
#include <string>
#include <vector>

namespace maptool
{
// Loaded once from the game's UI resources. These defaults keep older resource packs usable.
struct BattleUiStyle
{
	struct Tile
	{
		sf::Color fill;
		sf::Color outline;
		float thickness;
	};
	struct Tiles
	{
		Tile grid{ { 0, 0, 0, 0 }, { 255, 246, 213, 38 }, -0.45f };
		Tile move{ { 40, 149, 238, 104 }, { 103, 209, 255, 200 }, -0.7f };
		Tile attackRange{ { 230, 64, 64, 82 }, { 230, 64, 64, 165 }, 1.f };
		Tile attackTarget{ { 230, 64, 64, 46 }, { 255, 141, 141 }, 2.f };
		Tile skillAlly{ { 65, 162, 118, 100 }, { 140, 235, 190 }, 1.f };
		Tile skillEnemy{ { 200, 60, 60, 100 }, { 255, 120, 120 }, 1.f };
		Tile selectionGlow{ { 255, 188, 43, 62 }, { 255, 163, 25, 95 }, 3.f };
		Tile selection{ { 0, 0, 0, 0 }, { 255, 223, 89 }, 1.5f };
		Tile cursor{ { 163, 226, 255, 55 }, { 227, 249, 255 }, -1.5f };
		Tile cursorBlocked{ { 128, 128, 128, 72 }, { 168, 168, 168 }, -1.5f };
		Tile cursorAlly{ { 72, 200, 96, 72 }, { 64, 220, 96 }, 2.f };
		Tile cursorEnemy{ { 220, 64, 64, 72 }, { 230, 72, 72 }, 2.f };
		Tile cursorAttack{ { 230, 64, 64, 46 }, { 255, 170, 170 }, 2.f };
	} tiles;

	struct ArrowLayer
	{
		float halfWidth;
		float y;
		sf::Color color;
	};

	struct Layout
	{
		float maxMarginRatio = 0.08f;
		float maxCardWidthRatio = 0.31f;
		float minRowPadding = 25.f;
		float minHeaderPadding = 58.f;
		float returnWidth = 240.f;
		float commandBottomGaps = 2.f;
		float contextGaps = 1.5f;
		sf::Vector2f phaseOffset{ 0.f, 0.f };
		sf::Vector2f actorOffset{ 0.f, 0.f };
		sf::Vector2f targetOffset{ 0.f, 0.f };
		sf::Vector2f commandOffset{ 0.f, 0.f };
		sf::Vector2f contextOffset{ 0.f, 0.f };
	} layout;

	struct UnitHp
	{
		bool visible = true;
		float widthRatio = 0.56f;
		float height = 4.f;
		sf::Vector2f offset{ 0.f, -4.f };
		float border = 1.f;
		float highlightHeight = 1.f;
		sf::Color track{ 29, 20, 15, 232 };
		sf::Color ally{ 111, 218, 54 };
		sf::Color enemy{ 232, 66, 53 };
		sf::Color highlight{ 255, 255, 223, 115 };
	} unitHp;

	struct Arrow
	{
		bool visible = true;
		sf::Vector2f offset{ 0.f, 0.f };
		float scale = 1.f;
		float wingHeight = 3.f;
		float notchRatio = 0.65f;
		float tipExtension = 2.f;
		std::vector<ArrowLayer> layers;
	} arrow;

	struct Frame
	{
		sf::Color top{ 51, 41, 34, 250 };
		sf::Color bottom{ 24, 20, 19, 250 };
		sf::Color shadow{ 15, 10, 8, 170 };
		sf::Color shadowOutline{ 25, 16, 10, 172 };
		sf::Vector2f shadowOffset{ 0.f, 3.f };
		float shadowStroke = 2.f;
		float stroke = 2.f;
		float cardCut = 19.f;
		float phaseCutRatio = 0.46f;
		sf::Color trim{ 211, 174, 102 };
	} frame;

	struct Gem
	{
		bool visible = true;
		sf::Color border{ 234, 195, 123 };
		float stroke = 1.5f;
		sf::Color highlight{ 255, 251, 209, 204 };
		float highlightScale = 0.46f;
		float highlightLift = 0.16f;
		sf::Color accent{ 32, 157, 155 };
		sf::Color enemy{ 224, 77, 58 };
		sf::Color inner{ 51, 36, 14 };
	} gem;

	struct Phase
	{
		float endInset = 5.f;
		float endRadius = 9.f;
		float centerRadius = 12.f;
		float textGap = 28.f;
		float padding = 36.f;
	} phase;

	struct Card
	{
		float padding = 20.f;
		float maxPaddingRatio = 0.05f;
		sf::Vector2f portraitInset{ 7.f, 5.f };
		float cornerInset = 11.f;
		float cornerRadius = 8.f;
		float titleHeightRatio = 0.52f;
		float titleGemOffset = 11.f;
		float titleGemRadius = 10.f;
		float nameInset = 32.f;
		int nameFontSize = 28;
		float ruleHeight = 2.f;
		sf::Color ruleEnd{ 141, 100, 57, 108 };
	} card;

	struct Portrait
	{
		float widthRatio = 0.36f;
		std::string direction = "right";
		std::string animation = "battle_idle";
		int frameIndex = 0;
		sf::FloatRect crop{ { 0.1875f, 0.f }, { 0.625f, 0.75f } };
		bool titleAbovePortrait = true;
		sf::Vector2f titleOffset{ 0.f, 0.f };
		float headerPadding = 36.f;
		float barBottomGap = 5.f;
	};
	Portrait actor;
	Portrait target{ 0.31f, "down", "battle_idle", 0, { { 0.0625f, 0.f }, { 0.875f, 1.f } }, false, {}, 42.f, 14.f };

	struct Status
	{
		float size = 22.f;
		float gap = 7.f;
		sf::Color background{ 24, 24, 23, 230 };
		sf::Color hover{ 52, 45, 32 };
		float stroke = 1.f;
		float hoverStroke = 2.f;
		sf::Color wait{ 244, 215, 144 };
		sf::Color cover{ 143, 207, 231 };
	} status;

	struct Gauge
	{
		float bottomPadding = 12.f;
		float maxHeight = 14.f;
		float heightRatio = 0.24f;
		float numberGap = 12.f;
		std::string groupSeparator = ",";
		std::string valueSeparator = " / ";
		sf::Color track{ 11, 11, 11 };
		sf::Color border{ 142, 129, 108 };
		float stroke = 1.f;
		sf::Color bottomTint{ 204, 202, 199 };
		sf::Color highlight{ 255, 255, 242, 125 };
		float highlightHeight = 3.f;
		sf::Color allyHp{ 119, 206, 64 };
		sf::Color enemyHp{ 239, 73, 68 };
		sf::Color st{ 244, 184, 57 };
		sf::Color mp{ 86, 169, 243 };
	} gauge;

	struct Context
	{
		sf::Color top{ 25, 21, 17, 150 };
		sf::Color bottom{ 16, 13, 11, 207 };
		float textPadding = 42.f;
		float gemGap = 25.f;
		float gemRadius = 7.f;
	} context;

	struct Command
	{
		int fontSize = 28;
		float cut = 6.f;
		float stroke = 1.5f;
		float selectedStroke = 2.5f;
		sf::Color edge{ 178, 159, 133 };
		sf::Color disabledEdge{ 101, 94, 83 };
		sf::Color selected{ 244, 215, 144 };
		sf::Color hoverEdge{ 255, 247, 233 };
		sf::Color hover{ 246, 206, 121, 27 };
		float hoverInset = 4.f;
		float iconSize = 32.f;
		float iconHeightRatio = 0.56f;
		float iconWidthRatio = 0.24f;
		float iconGapRatio = 0.52f;
		float padding = 12.f;
	} command;

	struct Hint
	{
		bool visible = true;
		sf::Vector2f offset{ 0.f, 0.f };
		float width = 292.f;
		float heightPadding = 20.f;
		float rowGap = 6.f;
		float capWidth = 84.f;
		float inset = 4.f;
		float capPadding = 5.f;
		float textGap = 14.f;
		float rightPadding = 8.f;
		sf::Color top{ 20, 16, 13, 148 };
		sf::Color bottom{ 17, 14, 12, 180 };
		sf::Color capTop{ 255, 244, 221 };
		sf::Color capBottom{ 208, 184, 151 };
		sf::Color keyColor{ 51, 36, 14 };
	} hint;

	struct Skills
	{
		int maxRows = 5;
		float rowHeight = 48.f;
		float width = 520.f;
		float padding = 8.f;
		float focusInset = 5.f;
		float focusStroke = 1.f;
		float labelPadding = 13.f;
	} skills;

	struct Tooltip
	{
		float margin = 12.f;
		float padding = 20.f;
		float gap = 14.f;
		float minTextWidth = 250.f;
		float maxTextWidth = 500.f;
		float lineSpacing = 8.f;
		float detailSpacing = 6.f;
		float sectionGap = 4.f;
		float topOffset = -8.f;
		float tipInset = 18.f;
		float tipWidth = 9.f;
		float tipHalfHeight = 6.f;
	} tooltip;

	struct Icon
	{
		std::string sprite;
		float viewBox = 1.f;
		float stroke = 0.f;
		std::vector<std::vector<sf::Vector2f>> paths;
		bool empty() const { return sprite.empty() && paths.empty(); }
	};
	struct Icons
	{
		Icon attack, skill, defend, wait, cover;
	} icons;
};
}
