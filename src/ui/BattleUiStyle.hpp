#pragma once
#include "UiFrame.hpp"
#include <string>
#include <vector>

namespace maptool
{
// Loaded once from the game's UI resources. These defaults keep older resource packs usable.
struct BattleUiStyle
{
	struct Backdrop
	{
		bool visible = false;
		sf::Color center{ 40, 61, 81 };
		sf::Color edge{ 9, 14, 29 };
		sf::Color star{ 169, 207, 255, 125 };
		int stars = 140;
	} backdrop;

	struct Tile
	{
		sf::Color fill;
		sf::Color outline;
		float thickness;
	};
	struct Tiles
	{
		bool showPathDots = true;
		Tile grid{ { 0, 0, 0, 0 }, { 255, 246, 213, 38 }, -0.9f };
		Tile move{ { 40, 149, 238, 104 }, { 103, 209, 255, 200 }, -1.4f };
		Tile attackRange{ { 230, 64, 64, 82 }, { 230, 64, 64, 165 }, 2.f };
		Tile attackTarget{ { 230, 64, 64, 46 }, { 255, 141, 141 }, 4.f };
		Tile skillAlly{ { 65, 162, 118, 100 }, { 140, 235, 190 }, 2.f };
		Tile skillEnemy{ { 200, 60, 60, 100 }, { 255, 120, 120 }, 2.f };
		Tile selectionGlow{ { 72, 200, 96, 62 }, { 64, 220, 96, 95 }, 6.f };
		Tile selection{ { 0, 0, 0, 0 }, { 64, 220, 96 }, 3.f };
		Tile cursor{ { 255, 220, 64, 48 }, { 255, 210, 48, 220 }, -3.f };
		Tile cursorBlocked{ { 128, 128, 128, 72 }, { 168, 168, 168 }, -3.f };
		Tile cursorAlly{ { 72, 200, 96, 72 }, { 64, 220, 96 }, 4.f };
		Tile cursorEnemy{ { 220, 64, 64, 72 }, { 230, 72, 72 }, 4.f };
		Tile cursorAttack{ { 230, 64, 64, 46 }, { 255, 170, 170 }, 4.f };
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
		float maxPanelWidthRatio = 0.31f;
		float minRowPadding = 7.f;
		float minHeaderPadding = 13.f;
		float returnWidth = 240.f;
		sf::Vector2f phaseOffset{ 0.f, 0.f };
		sf::Vector2f actorOffset{ 0.f, 0.f };
		sf::Vector2f targetOffset{ 0.f, 0.f };
		sf::Vector2f commandOffset{ 0.f, 0.f };
	} layout;

	struct UnitHp
	{
		bool visible = true;
		float widthRatio = 0.56f;
		float height = 8.f;
		sf::Vector2f offset{ 0.f, -8.f };
		float border = 2.f;
		float highlightHeight = 2.f;
		sf::Color track{ 29, 20, 15, 232 };
		sf::Color ally{ 111, 218, 54 };
		sf::Color enemy{ 232, 66, 53 };
		sf::Color highlight{ 255, 255, 223, 115 };
		sf::Color shield{ 255, 217, 109 };
	} unitHp;

	struct Arrow
	{
		bool visible = true;
		sf::Vector2f offset{ 0.f, 0.f };
		float scale = 2.f;
		float wingHeight = 3.f;
		float notchRatio = 0.65f;
		float tipExtension = 2.f;
		std::vector<ArrowLayer> layers;
	} arrow;

	struct Frame : UiFrameStyle
	{
		float panelCut = 19.f;
		float phaseCutRatio = 0.46f;
	} frame;

	struct Gem : UiGemStyle
	{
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

	struct UnitPanel
	{
		bool showStats = true;
		bool showTraits = true;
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
	} unitPanel;

	struct Portrait
	{
		bool useDialoguePortraits = true;
		sf::FloatRect dialogueCrop{ { .12f, .06f }, { .76f, .76f } };
		float widthRatio = 0.30f;
		std::string direction = "right";
		std::string animation = "battle_idle";
		int frameIndex = 0;
		sf::FloatRect crop{ { 0.1875f, 0.f }, { 0.625f, 0.75f } };
		bool titleAbovePortrait = false;
		sf::Vector2f titleOffset{ 0.f, 0.f };
		float headerPadding = 8.f;
		float barBottomGap = 2.f;
	};
	Portrait actor;

	struct Roster
	{
		bool visible = true;
		float size = 68.f;
		float gap = 12.f;
		float inset = 9.f;
		sf::Color ally{ 131, 208, 255 };
		sf::Color enemy{ 255, 139, 124 };
		sf::Color inactive{ 133, 139, 163 };
	} roster;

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
		float bottomPadding = 7.f;
		float maxHeight = 7.f;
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
		sf::Color mp{ 86, 169, 243 };
	} gauge;

	struct Command
	{
		int fontSize = 21;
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
		float iconWidthRatio = 0.52f;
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

	using Icon = UiIconStyle;
	struct Icons
	{
		Icon move, attack, skill, item, defend, rollback, wait, cover;
	} icons;
};
}
