#include "BattleScene.hpp"
#include "../util/Log.hpp"

namespace maptool
{
BattleScene::BattleScene(CharacterManager& characters)
	: assets_(characters)
	, controller_(assets_)
	, renderer_(assets_)
{
}

void BattleScene::setSpeed(float speed)
{
	if (!(speed > 0.f)) maptool::fail("battle speed must be positive");
	speed_ = speed;
}

void BattleScene::startEncounter(
	const std::vector<BattleParticipant>& allies,
	const std::vector<BattleParticipant>& enemies)
{
	controller_.startEncounter(allies, enemies);
}

void BattleScene::startEncounterWithSeed(
	const std::vector<BattleParticipant>& allies,
	const std::vector<BattleParticipant>& enemies,
	std::uint64_t encounterSeed)
{
	controller_.startEncounterWithSeed(allies, enemies, encounterSeed);
}

void BattleScene::update(float deltaSeconds, KeyManager& keys)
{
	// Global speed scales idle frames, action holds, enemy think, and future move/attack tweens.
	controller_.update(deltaSeconds * speed_, keys);
}

void BattleScene::draw(sf::RenderTarget& target, const sf::Font* font, sf::Vector2f origin,
	const BattleViewMetrics& metrics)
{
	BattleProjection projection(metrics);
	renderer_.draw(target, controller_, font, projection, origin);
}

void BattleScene::leave()
{
	controller_.leave();
}

bool BattleScene::active() const noexcept
{
	return controller_.active();
}

BattleController::Outcome BattleScene::outcome() const noexcept
{
	return controller_.outcome();
}

const std::vector<std::string>& BattleScene::encounterEnemyInstanceIds() const noexcept
{
	return controller_.encounterEnemyInstanceIds();
}

const BattleSession& BattleScene::session() const noexcept
{
	return controller_.session();
}

const BattleMapDefinition& BattleScene::mapDefinition() const
{
	return controller_.mapDefinition();
}

BattleViewRect BattleScene::viewBounds(const BattleViewMetrics& metrics) const
{
	return renderer_.viewBounds(mapDefinition(), metrics);
}
}
