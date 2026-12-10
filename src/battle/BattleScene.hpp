#pragma once
#include "BattleCharacterAssets.hpp"
#include "BattleController.hpp"
#include "BattleProjection.hpp"
#include "BattleRenderer.hpp"
#include "BattleTypes.hpp"
#include "../manager/CharacterManager.hpp"
#include "../manager/KeyManager.hpp"
#include <SFML/Graphics.hpp>
#include <cstdint>
#include <string>
#include <vector>

namespace maptool
{
// Composition root for battle. Game owns only this object for combat.
class BattleScene
{
public:
	explicit BattleScene(CharacterManager& characters);

	void setSpeed(float speed);
	float speed() const noexcept { return speed_; }

	void startEncounter(
		const std::vector<BattleParticipant>& allies,
		const std::vector<BattleParticipant>& enemies);
	void startEncounterWithSeed(
		const std::vector<BattleParticipant>& allies,
		const std::vector<BattleParticipant>& enemies,
		std::uint64_t encounterSeed);
	void update(float deltaSeconds, KeyManager& keys);
	void draw(sf::RenderTarget& target, const sf::Font* font, sf::Vector2f origin,
		const BattleViewMetrics& metrics = {});
	void leave();

	bool active() const noexcept;
	BattleController::Outcome outcome() const noexcept;
	const std::vector<std::string>& encounterEnemyInstanceIds() const noexcept;
	const BattleSession& session() const noexcept;
	const BattleMapDefinition& mapDefinition() const;
	BattleViewRect viewBounds(const BattleViewMetrics& metrics = {}) const;

private:
	BattleCharacterAssets assets_;
	BattleController controller_;
	BattleRenderer renderer_;
	float speed_ = 1.f;
};
}
