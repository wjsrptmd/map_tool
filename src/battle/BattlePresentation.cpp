#include "BattlePresentation.hpp"
#include "BattleCharacterAssets.hpp"
#include "BattleSession.hpp"
#include "../render/FacingResolve.hpp"
#include "../util/Log.hpp"
#include <cmath>

namespace maptool
{
namespace
{
constexpr const char* kLogicalDirections[] = { "up", "down", "left", "right" };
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

	assets_.ensureBattleIdle(unit.actorDefinitionId);
	for (const char* direction : kLogicalDirections)
		assets_.resolveAnimation(unit.actorDefinitionId, "battle_idle", direction);

	assets_.resolveAnimation(unit.actorDefinitionId, "battle_idle", unit.direction);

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
	syncFromSession(session);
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
		visual.elevation = static_cast<float>(session.board().at(unit->cell).elevation);
		visual.direction = unit->direction;
		visual.pose = "battle_idle";
		visual.alpha = 255.f;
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

void BattlePresentation::showMovement(const BattleSession& session, BattleUnitId id, const std::vector<Cell>& path, float progress)
{
	auto* visual = mutableVisual(id);
	const auto* unit = session.unit(id);
	if (!visual || !unit || path.size() < 2 || progress < 0.f) return;
	const auto segment = static_cast<std::size_t>(progress);
	if (segment >= path.size() - 1) return;
	const Cell from = path[segment];
	const Cell to = path[segment + 1];
	const float fraction = progress - static_cast<float>(segment);
	visual->visualX = std::lerp(static_cast<float>(from.x), static_cast<float>(to.x), fraction);
	visual->visualY = std::lerp(static_cast<float>(from.y), static_cast<float>(to.y), fraction);
	visual->elevation = std::lerp(static_cast<float>(session.board().at(from).elevation),
		static_cast<float>(session.board().at(to).elevation), fraction);
	visual->direction = battleDirection(to - from);
	const auto facing = resolveLogicalFacing(visual->direction);
	if (assets_.findAnimation(unit->actorDefinitionId, "walk", facing.key))
		visual->pose = "walk";
}

void BattlePresentation::showAction(const BattleSession& session, const CommandResult& action, float elapsed)
{
	// Show the result only once movement is over, including for units with idle sprites only.
	bool firstHit = true;
	for (const auto& event : action.events)
	{
		if (event.type != BattleEventType::Damaged || !event.target) continue;
		if (firstHit)
		{
			firstHit = false;
			auto* source = mutableVisual(event.source);
			const auto* unit = session.unit(event.source);
			if (source && unit)
			{
				if (event.cell != unit->cell) source->direction = battleDirection(event.cell - unit->cell);
				const auto facing = resolveLogicalFacing(source->direction);
				if (assets_.findAnimation(unit->actorDefinitionId, "battle_attack", facing.key))
				{
					source->pose = "battle_attack";
					source->elapsed = elapsed;
				}
			}
		}
		if (elapsed >= 0.18f) continue;
		if (auto* target = mutableVisual(*event.target))
		{
			target->visible = true;
			target->alpha = 170.f;
		}
	}
}

BattleUnitVisualState* BattlePresentation::mutableVisual(BattleUnitId unitId) noexcept
{
	for (auto& visual : visuals_)
		if (visual.unitId == unitId) return &visual;
	return nullptr;
}

const BattleUnitVisualState* BattlePresentation::visual(BattleUnitId unitId) const noexcept
{
	for (const auto& visual : visuals_)
		if (visual.unitId == unitId) return &visual;
	return nullptr;
}
}
