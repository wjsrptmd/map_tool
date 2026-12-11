#include "BattleScene.hpp"
#include "../util/Log.hpp"
#include <algorithm>
#include <cmath>
#include <limits>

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

void BattleScene::startFieldEncounter(
	const std::vector<BattleParticipant>& allies,
	const std::vector<BattleParticipant>& enemies,
	BattleMapDefinition definition,
	Cell fieldOrigin,
	Cell allyCell,
	Cell enemyCell)
{
	controller_.startFieldEncounter(allies, enemies, std::move(definition), fieldOrigin, allyCell, enemyCell);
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

void BattleScene::hoverCell(std::optional<Cell> cell)
{
	controller_.hoverCell(cell);
}

void BattleScene::clickCell(std::optional<Cell> cell, bool primary)
{
	controller_.clickCell(cell, primary);
}

std::optional<Cell> BattleScene::cellAt(sf::Vector2f design, sf::Vector2f origin,
	const BattleViewMetrics& metrics) const
{
	if (!controller_.active()) return std::nullopt;
	const BattleBoard& board = controller_.session().board();
	if (board.width() <= 0 || board.height() <= 0 || !(metrics.elevationStep > 0.f)) return std::nullopt;

	BattleProjection projection(metrics);
	const float localX = design.x - origin.x;
	const float localY = design.y - origin.y;
	const auto approx = projection.unproject(localX, localY, 0.f);
	int maxElevation = 0;
	for (int y = 0; y < board.height(); ++y)
		for (int x = 0; x < board.width(); ++x)
			maxElevation = std::max(maxElevation, board.at(Cell{ x, y }).elevation);
	const auto high = projection.unproject(localX, localY, static_cast<float>(maxElevation));
	const int firstX = std::max(0, static_cast<int>(std::ceil(approx.first - 0.5f)));
	const int firstY = std::max(0, static_cast<int>(std::ceil(approx.second - 0.5f)));
	const int lastX = std::min(board.width() - 1, static_cast<int>(std::floor(high.first + 0.5f)));
	const int lastY = std::min(board.height() - 1, static_cast<int>(std::floor(high.second + 0.5f)));

	std::optional<Cell> best;
	float bestDepth = -std::numeric_limits<float>::infinity();
	for (int y = firstY; y <= lastY; ++y)
	{
		for (int x = firstX; x <= lastX; ++x)
		{
			const float depth = projection.project(static_cast<float>(x), static_cast<float>(y)).y;
			const float level = std::clamp(
				(depth - localY) / metrics.elevationStep,
				0.f,
				static_cast<float>(board.at(Cell{ x, y }).elevation));
			if (!projection.hitTestCell(localX, localY, static_cast<float>(x), static_cast<float>(y), level))
				continue;
			if (!best || depth >= bestDepth)
			{
				best = Cell{ x, y };
				bestDepth = depth;
			}
		}
	}
	return best;
}

sf::Vector2f BattleScene::frameOrigin(sf::Vector2f viewCenter, const BattleViewMetrics& metrics) const
{
	BattleProjection projection(metrics);
	const Cell cursor = controller_.cameraCell();
	float elevation = 0.f;
	const BattleBoard& board = controller_.session().board();
	if (board.inBounds(cursor))
		elevation = static_cast<float>(board.at(cursor).elevation);
	const auto foot = projection.project(static_cast<float>(cursor.x), static_cast<float>(cursor.y), elevation);
	return { viewCenter.x - foot.x, viewCenter.y - foot.y };
}

void BattleScene::draw(sf::RenderTarget& target, sf::Vector2f origin, const BattleViewMetrics& metrics)
{
	BattleProjection projection(metrics);
	renderer_.draw(target, controller_, projection, origin);
}

void BattleScene::drawHud(sf::RenderTarget& target, const sf::Font* font, sf::Vector2f position) const
{
	renderer_.drawHud(target, controller_, font, position);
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

const std::optional<Cell>& BattleScene::fieldOrigin() const noexcept
{
	return controller_.fieldOrigin();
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
