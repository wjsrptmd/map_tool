#pragma once
#include "UiFrame.hpp"
#include <unordered_map>

namespace maptool
{
// Game-owned presentation. Menu content, key bindings and per-player preferences live separately.
struct FieldUiStyle
{
	struct Panel : UiFrameStyle
	{
		float cut = 18.f;
		Panel() = default;
		Panel(sf::Color high, sf::Color low, sf::Color edge, float bevel) : cut(bevel)
		{
			top = high;
			bottom = low;
			trim = edge;
			shadow = shadowOutline = sf::Color::Transparent;
			shadowStroke = 0.f;
			stroke = 1.f;
		}
	};
	Panel window;
	Panel button{ { 51, 47, 44 }, { 32, 29, 29 }, { 146, 125, 90 }, 9.f };
	Panel selected{ { 87, 65, 36 }, { 50, 39, 30 }, { 241, 193, 103 }, 10.f };
	Panel key{ { 35, 32, 31 }, { 19, 18, 20 }, { 149, 130, 97 }, 6.f };
	Panel inset{ { 18, 18, 23, 165 }, { 26, 24, 27, 160 }, { 152, 126, 84, 120 }, 9.f };
	UiGemStyle gem;
	float cornerRadius = 8.f;
	float starRadius = 12.f;
	sf::Color selectedText{ 255, 225, 155 };
	sf::Color icon{ 220, 196, 151 };
	std::unordered_map<std::string, UiIconStyle> icons;
	sf::Color rule{ 208, 174, 112, 158 };
	sf::Color gaugeBottom{ 184, 180, 180 };
	sf::Color gaugeHighlight{ 255, 255, 236, 125 };
	bool usePanelTextures = false;

	struct Hud
	{
		bool showLocation = true;
		float margin = 26.f;
		float height = 60.f;
		float menuWidth = 192.f;
		float maxLocationWidth = 460.f;
		float pickupCenterY = 0.26f;
		float pickupIconSize = 48.f;
		float padding = 18.f;
		float cut = 12.f;
	} hud;

	struct Hover
	{
		sf::Color enemy{ 220, 64, 64, 80 };
		sf::Color interactable{ 72, 200, 96, 80 };
		sf::Color walkable{ 255, 220, 64, 80 };
		sf::Color blocked{ 128, 128, 128, 80 };
	} hover;

	struct Dialogue
	{
		std::unordered_map<std::string, sf::Texture> portraits;
		float portraitHeightTiles = 5.75f;
		float portraitMaxWidthRatio = .25f;
		float portraitAlignment = 0.f;
		bool showSpeaker = true;
		float heightTiles = 3.f;
		float gapTiles = 0.5f;
		float paddingTiles = 0.45f;
		float textTiles = 0.5f;
		float nameScale = 0.82f;
		float markerScale = 0.56f;
		float bob = 3.f;
		sf::Color text{ 255, 247, 233 };
		sf::Color name{ 244, 215, 144 };
	} dialogue;
};
}
