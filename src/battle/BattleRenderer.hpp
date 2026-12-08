#pragma once
#include "BattleController.hpp"
#include <SFML/Graphics.hpp>

namespace maptool
{
class BattleRenderer
{
public:
	void draw(sf::RenderTarget& out, const BattleController& battle, const sf::Font* font,
		float tileSize, sf::Vector2f origin) const;
};
}
