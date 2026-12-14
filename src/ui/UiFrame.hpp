#pragma once
#include <SFML/Graphics.hpp>
#include <string>
#include <vector>

namespace maptool
{
struct UiFrameStyle
{
	sf::Color top{ 51, 41, 34, 250 };
	sf::Color bottom{ 24, 20, 19, 250 };
	sf::Color shadow{ 15, 10, 8, 170 };
	sf::Color shadowOutline{ 25, 16, 10, 172 };
	sf::Vector2f shadowOffset{ 0.f, 3.f };
	float shadowStroke = 2.f;
	float stroke = 2.f;
	sf::Color trim{ 211, 174, 102 };
};

struct UiGemStyle
{
	bool visible = true;
	bool showCorners = false;
	bool showAccent = false;
	sf::Color border{ 234, 195, 123 };
	float stroke = 1.5f;
	sf::Color highlight{ 255, 251, 209, 204 };
	float highlightScale = 0.46f;
	float highlightLift = 0.16f;
	sf::Color accent{ 32, 157, 155 };
};

struct UiIconStyle
{
	std::string sprite;
	float viewBox = 1.f;
	float stroke = 0.f;
	std::vector<std::vector<sf::Vector2f>> paths;
	bool empty() const { return sprite.empty() && paths.empty(); }
};

void drawUiFrame(sf::RenderTarget& out, const UiFrameStyle& frame, sf::FloatRect rect, float cut, sf::Color border, float stroke);
void drawUiGem(sf::RenderTarget& out, const UiGemStyle& gem, sf::Vector2f center, float radius, sf::Color tint);
void drawUiStar(sf::RenderTarget& out, sf::Vector2f center, float radius, sf::Color tint);
}
