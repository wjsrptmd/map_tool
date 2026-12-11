#pragma once
#include "BattleProjection.hpp"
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

	void draw(sf::RenderTarget& out, const BattleController& battle,
		const BattleProjection& projection, sf::Vector2f origin);
	void drawHud(sf::RenderTarget& out, const BattleController& battle, const sf::Font* font,
		sf::Vector2f position) const;

	BattleViewRect viewBounds(const BattleMapDefinition& map, const BattleViewMetrics& metrics) const;

private:
	const sf::Texture& tileTexture(const std::filesystem::path& image);
	const sf::Texture& auxTexture(const std::string& name);
	std::filesystem::path isoTilePath(const std::string& fileName) const;
	const std::filesystem::path& topImageForTile(const std::string& tileId);

	BattleCharacterAssets& assets_;
	std::map<std::string, sf::Texture> tileTextures_;
	std::map<std::string, std::filesystem::path> topImageCache_;
};
}
