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

enum class BattleHudControl { Surface, Command, Entry, Portrait, Rollback, Return };

struct BattleHudHit
{
	BattleHudControl control = BattleHudControl::Surface;
	std::size_t choiceIndex = 0;
	BattleUnitId unitId = 0;
	// A gap can focus a command while remaining a non-clickable surface.
	std::optional<BattleMenuAction> commandFocus;
	bool operator==(const BattleHudHit&) const = default;
};

class BattleRenderer
{
public:
	BattleRenderer(BattleCharacterAssets& assets, const MapManger& maps);

	void setHintTop(float top) { hintTop_ = top; }
	void draw(sf::RenderTarget& out, const BattleController& battle,
		const BattleProjection& projection, sf::Vector2f origin, const UiResources& ui, const sf::View& hudView,
		const ObjectShadows* shadows, const ShadowSettings& settings);
	void drawHud(sf::RenderTarget& out, const BattleController& battle, const UiResources& ui, const sf::Font& fallback,
		const std::string& selectKey, const std::string& cancelKey, const std::string& commandKey, std::optional<sf::Vector2f> pointer);
	std::optional<BattleHudHit> hudHit(const BattleController& battle, const UiResources& ui, sf::Vector2f point) const;

	std::optional<Cell> unitAt(const BattleController& battle, sf::Vector2f local) const;
	BattleViewRect viewBounds(const BattleMapDefinition& map, const BattleViewMetrics& metrics) const;

private:
	friend class BattleScene;
	friend class BattleTraining;
	float hintTop_ = 0.f;
	struct HudUnit
	{
		const BattleUnit* unit = nullptr;
		sf::FloatRect panel, portrait, details;
		std::size_t detailCount = 0;
		std::optional<int> hpChange, mpChange;
		bool itemTarget = false;
	};
	struct HudLayout
	{
		std::vector<HudUnit> allies;
		HudUnit target;
		sf::FloatRect phase, phaseDetail, returnButton, skills, itemHeading, result;
		float rewardRowHeight = 0.f;
		sf::FloatRect rewardHeading;
		std::vector<sf::FloatRect> rewardCells;
		sf::FloatRect commandHint, selectHint, cancelHint, rollback;
		std::array<sf::FloatRect, static_cast<std::size_t>(BattleMenuAction::Defend) + 1> commands{};
		std::vector<sf::FloatRect> skillRows;
		std::size_t firstSkill = 0;
		std::optional<BattleHudHit> hit(sf::Vector2f point, BattleInputState state) const;
	};
	void drawAttackEffect(sf::RenderTarget& out, sf::Vector2f hand, sf::Vector2f aim, const AttackPlayback& effect);
	const sf::Image& spritePixels(const sf::Texture& texture) const;
	void drawDefeatEffect(sf::RenderTarget& out, const sf::Sprite& sprite, float height, float progress);
	void placeMenu(HudLayout& layout, const BattleController& battle, const UiResources& ui, sf::FloatRect body) const;
	HudLayout hudLayout(const BattleController& battle, const UiResources& ui) const;
	const sf::Texture& tileTexture(const std::filesystem::path& image);

	// The last rendered, interactive frames in draw order, relative to the board.
	struct UnitSprite { BattleUnitId id; sf::Sprite sprite; sf::FloatRect hudBounds; };
	std::vector<UnitSprite> unitSprites_;
	mutable std::map<const sf::Texture*, sf::Image> spriteImages_;
	BattleCharacterAssets& assets_;
	const MapManger& maps_;
	std::map<std::string, sf::Texture> tileTextures_;
};
}
