#pragma once
#include <SFML/Graphics.hpp>
#include <filesystem>
#include <map>
#include <string>

namespace maptool
{
class BattleCharacterAssets;
class BattleController;

class BattleRenderer
{
public:
	explicit BattleRenderer(BattleCharacterAssets& assets);

	void draw(sf::RenderTarget& out, const BattleController& battle, const sf::Font* font,
		float tileSize, sf::Vector2f origin);

private:
	const sf::Texture& tileTexture(const std::filesystem::path& image);

	BattleCharacterAssets& assets_;
	std::map<std::string, sf::Texture> tileTextures_;
};
}
