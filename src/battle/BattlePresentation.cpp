#include "BattlePresentation.hpp"
#include "BattleCharacterAssets.hpp"
#include "BattleSession.hpp"
#include "../util/Log.hpp"

namespace maptool
{
namespace
{
constexpr const char* kDirections[] = { "up", "down", "left", "right" };
}

BattlePresentation::BattlePresentation(BattleCharacterAssets& assets)
	: assets_(assets)
{
}

void BattlePresentation::clear()
{
	visuals_.clear();
}

void BattlePresentation::validateAndInitUnit(const BattleUnit& unit)
{
	if (unit.actorDefinitionId.empty())
		maptool::fail("battle unit " + std::to_string(unit.id) + " has empty actorDefinitionId");
	if (!assets_.contains(unit.actorDefinitionId))
		maptool::fail("battle unit " + std::to_string(unit.id)
			+ " missing character definition " + unit.actorDefinitionId);

	for (const char* direction : kDirections)
	{
		if (!assets_.findAnimation(unit.actorDefinitionId, "battle_idle", direction))
			maptool::fail("battle unit " + std::to_string(unit.id)
				+ " character " + unit.actorDefinitionId
				+ " missing battle_idle/" + direction);
	}
	assets_.ensureBattleIdle(unit.actorDefinitionId);

	if (!assets_.findAnimation(unit.actorDefinitionId, "battle_idle", unit.direction))
		maptool::fail("battle unit " + std::to_string(unit.id)
			+ " character " + unit.actorDefinitionId
			+ " cannot init battle_idle/" + unit.direction);

	BattleUnitVisualState visual;
	visual.unitId = unit.id;
	visual.pose = "battle_idle";
	visual.direction = unit.direction;
	visual.elapsed = 0.f;
	visual.visualX = static_cast<float>(unit.cell.x);
	visual.visualY = static_cast<float>(unit.cell.y);
	visual.alpha = 255.f;
	visual.visible = unit.turnState != UnitTurnState::Defeated;
	visuals_.push_back(std::move(visual));
}

void BattlePresentation::begin(const BattleSession& session)
{
	clear();
	visuals_.reserve(session.units().size());
	for (const auto& unit : session.units())
		validateAndInitUnit(unit);
	Log::info("battle presentation ready for " + std::to_string(visuals_.size()) + " units");
}

void BattlePresentation::syncFromSession(const BattleSession& session)
{
	for (auto& visual : visuals_)
	{
		const BattleUnit* unit = session.unit(visual.unitId);
		if (!unit)
		{
			visual.visible = false;
			continue;
		}
		visual.visualX = static_cast<float>(unit->cell.x);
		visual.visualY = static_cast<float>(unit->cell.y);
		visual.direction = unit->direction;
		visual.pose = "battle_idle";
		visual.visible = unit->turnState != UnitTurnState::Defeated;
	}
}

void BattlePresentation::update(float deltaSeconds, const BattleSession& session)
{
	if (deltaSeconds > 0.f)
	{
		for (auto& visual : visuals_)
		{
			if (!visual.visible) continue;
			visual.elapsed += deltaSeconds;
		}
	}
	syncFromSession(session);
}

const BattleUnitVisualState* BattlePresentation::visual(BattleUnitId unitId) const noexcept
{
	for (const auto& visual : visuals_)
		if (visual.unitId == unitId) return &visual;
	return nullptr;
}
}
