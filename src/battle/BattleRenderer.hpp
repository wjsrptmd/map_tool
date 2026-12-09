#pragma once
#include "BattleController.hpp"
#include <SFML/Graphics.hpp>
#include <filesystem>
#include <map>
#include <string>

namespace maptool
{
class BattleRenderer
{
public:
	void draw(sf::RenderTarget& out, const BattleController& battle, const sf::Font* font,
		float tileSize, sf::Vector2f origin);

private:
	const sf::Texture& tileTexture(const std::filesystem::path& image);

	std::map<std::string, sf::Texture> tileTextures_;
};
}
