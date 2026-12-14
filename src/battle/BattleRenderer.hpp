#pragma once
#include "BattleProjection.hpp"
#include <SFML/Graphics.hpp>
#include <array>
#include <filesystem>
#include <map>
#include <optional>
#include <string>
#include <vector>

namespace maptool
{
class BattleCharacterAssets;
class BattleController;
struct BattleUnit;
struct UiResources;

enum class BattleHudControl { Surface, Attack, SkillMenu, Defend, Skill, Return };

struct BattleHudHit
{
	BattleHudControl control = BattleHudControl::Surface;
	std::size_t skillIndex = 0;
	bool operator==(const BattleHudHit&) const = default;
};

class BattleRenderer
{
public:
	explicit BattleRenderer(BattleCharacterAssets& assets);

	void draw(sf::RenderTarget& out, const BattleController& battle,
		const BattleProjection& projection, sf::Vector2f origin, const UiResources& ui);
	void drawHud(sf::RenderTarget& out, const BattleController& battle, const UiResources& ui, const sf::Font& fallback,
		const std::string& selectKey, const std::string& cancelKey, const std::string& commandKey, std::optional<sf::Vector2f> pointer);
	std::optional<BattleHudHit> hudHit(const BattleController& battle, const UiResources& ui, sf::Vector2f point) const;

	BattleViewRect viewBounds(const BattleMapDefinition& map, const BattleViewMetrics& metrics) const;

private:
	struct HudLayout
	{
		sf::FloatRect phase, actor, target, context, returnButton, skills;
		sf::FloatRect commandHint, selectHint, cancelHint;
		std::array<sf::FloatRect, 3> commands;
		std::vector<sf::FloatRect> skillRows;
		std::size_t firstSkill = 0;
	};
	static const BattleUnit* previewTarget(const BattleController& battle);
	HudLayout hudLayout(const BattleController& battle, const UiResources& ui) const;
	const sf::Texture& tileTexture(const std::filesystem::path& image);
	const sf::Texture& auxTexture(const std::string& name);
	std::filesystem::path isoTilePath(const std::string& fileName) const;
	const std::filesystem::path& topImageForTile(const std::string& tileId);

	BattleCharacterAssets& assets_;
	std::map<std::string, sf::Texture> tileTextures_;
	std::map<std::string, std::filesystem::path> topImageCache_;
};
}
