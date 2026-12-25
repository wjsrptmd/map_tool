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
class MapManger;
class BattleController;
class ObjectShadows;
struct ShadowSettings;
struct BattleUnit;
struct AttackPlayback;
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
	BattleRenderer(BattleCharacterAssets& assets, const MapManger& maps);

	void setHintTop(float top) { hintTop_ = top; }
	void draw(sf::RenderTarget& out, const BattleController& battle,
		const BattleProjection& projection, sf::Vector2f origin, const UiResources& ui,
		const ObjectShadows* shadows, const ShadowSettings& settings);
	void drawHud(sf::RenderTarget& out, const BattleController& battle, const UiResources& ui, const sf::Font& fallback,
		const std::string& selectKey, const std::string& cancelKey, const std::string& commandKey, std::optional<sf::Vector2f> pointer);
	std::optional<BattleHudHit> hudHit(const BattleController& battle, const UiResources& ui, sf::Vector2f point) const;

	std::optional<Cell> unitAt(const BattleController& battle, sf::Vector2f local) const;
	BattleViewRect viewBounds(const BattleMapDefinition& map, const BattleViewMetrics& metrics) const;

private:
	float hintTop_ = 0.f;
	struct HudLayout
	{
		sf::FloatRect phase, actor, target, context, returnButton, skills;
		sf::FloatRect commandHint, selectHint, cancelHint;
		std::array<sf::FloatRect, 3> commands;
		std::vector<sf::FloatRect> skillRows;
		std::size_t firstSkill = 0;
	};
	void drawAttackEffect(sf::RenderTarget& out, sf::Vector2f hand, sf::Vector2f aim, const AttackPlayback& effect);
	static const BattleUnit* previewTarget(const BattleController& battle);
	HudLayout hudLayout(const BattleController& battle, const UiResources& ui) const;
	const sf::Texture& tileTexture(const std::filesystem::path& image);

	// The last rendered, interactive frames in draw order, relative to the board.
	struct UnitSprite { BattleUnitId id; sf::Sprite sprite; };
	std::vector<UnitSprite> unitSprites_;
	mutable std::map<const sf::Texture*, sf::Image> hitImages_;
	BattleCharacterAssets& assets_;
	const MapManger& maps_;
	std::map<std::string, sf::Texture> tileTextures_;
};
}
