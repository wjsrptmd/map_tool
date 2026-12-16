#include "BattlePresentation.hpp"
#include "BattleCharacterAssets.hpp"
#include "BattleSession.hpp"
#include "../render/FacingResolve.hpp"
#include "../util/Log.hpp"
#include <algorithm>
#include <cmath>

namespace maptool
{
namespace
{
constexpr const char* kLogicalDirections[] = { "up", "down", "left", "right" };
constexpr float kFallbackAttackSeconds = 0.36f;
constexpr float kFallbackHurtSeconds = 0.28f;
constexpr float kDefeatFadeSeconds = 0.18f;
constexpr float kOtherActionSeconds = 0.22f;

float clipSeconds(const Animation* animation, float fallback)
{
	return animation && animation->frames > 1 && animation->fps > 0.f
		? static_cast<float>(animation->frames) / animation->fps : fallback;
}

float recoil(float progress)
{
	return 1.f - std::clamp(progress, 0.f, 1.f);
}
}

BattlePresentation::BattlePresentation(BattleCharacterAssets& assets)
	: assets_(assets)
{
}

void BattlePresentation::clear()
{
	projectile_.reset();
	visuals_.clear();
	hits_.clear();
	idleElapsed_ = 0.f;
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
		visual.elapsed = idleElapsed_;
		visual.offsetX = 0.f;
		visual.offsetY = 0.f;
		visual.alpha = 255.f;
		visual.hp = unit->hp;
		visual.visible = unit->turnState != UnitTurnState::Defeated;
	}
}

void BattlePresentation::update(float deltaSeconds, const BattleSession& session)
{
	projectile_.reset();
	idleElapsed_ += std::max(0.f, deltaSeconds);
	syncFromSession(session);
}

void BattlePresentation::showMovement(const BattleSession& session, BattleUnitId id, const std::vector<Cell>& path, float progress, float elapsed)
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
	{
		visual->pose = "walk";
		visual->elapsed = elapsed;
	}
}

float BattlePresentation::prepareAction(const BattleSession& session, const CommandResult& action)
{
	hits_.clear();
	float start = 0.f;
	for (std::size_t i = 0; i < action.events.size(); ++i)
	{
		const auto& event = action.events[i];
		if (event.type != BattleEventType::Damaged || !event.target) continue;
		const auto* source = session.unit(event.source);
		const auto* target = session.unit(*event.target);
		if (!source || !target) continue;

		const Cell direction = target->cell - source->cell;
		const auto facing = resolveLogicalFacing(battleDirection(direction));
		const auto reactionFacing = resolveLogicalFacing(battleDirection(source->cell - target->cell));
		const auto* attack = assets_.findAnimation(source->actorDefinitionId, "battle_attack", facing.key);
		const auto* hurt = assets_.findAnimation(target->actorDefinitionId, "battle_hurt", reactionFacing.key);
		const float attackSeconds = clipSeconds(attack, kFallbackAttackSeconds);
		const auto shot = i == 0 ? action.projectile : Projectile::None;
		const float impact = shot != Projectile::None ? start + 0.67f : start + (attack && attack->frames > 1 && attack->fps > 0.f
			? static_cast<float>(attack->frames / 2) / attack->fps : attackSeconds * 0.5f);
		const float attackEnd = start + attackSeconds;
		const float hurtEnd = impact + clipSeconds(hurt, kFallbackHurtSeconds);
		const bool defeated = i + 1 < action.events.size() && action.events[i + 1].type == BattleEventType::Defeated
			&& action.events[i + 1].target == event.target;
		const float end = std::max(attackEnd, hurtEnd + (defeated ? kDefeatFadeSeconds : 0.f));

		hits_.push_back({ source->id, target->id, event.value, direction, attack != nullptr, hurt != nullptr,
			defeated, start, impact, attackEnd, hurtEnd, shot });
		start = end;
	}
	return hits_.empty() ? kOtherActionSeconds : start;
}

void BattlePresentation::showAction(float elapsed)
{
	for (const auto& hit : hits_)
	{
		if (elapsed < hit.start) break;
		auto* source = mutableVisual(hit.source);
		auto* target = mutableVisual(hit.target);
		if (!source || !target) continue;

		source->direction = battleDirection(hit.direction);
		const float distance = static_cast<float>(std::max(1, manhattan({}, hit.direction)));
		const float dx = static_cast<float>(hit.direction.x) / distance;
		const float dy = static_cast<float>(hit.direction.y) / distance;
		if (hit.projectile != Projectile::None)
		{
			const float launch = hit.start + 0.14f;
			const float t = (elapsed - launch) / (hit.impact - launch);
			if (t >= 0.f && elapsed < hit.hurtEnd)
				projectile_ = ProjectileVisual{ hit.projectile, hit.source, hit.target,
					std::min(t, 1.f), std::clamp((hit.hurtEnd - elapsed) / (hit.hurtEnd - hit.impact), 0.f, 1.f) };
		}
		if (elapsed < hit.attackEnd)
		{
			if (hit.attackSprite)
			{
				source->pose = "battle_attack";
				source->elapsed = elapsed - hit.start;
			}
			else if (hit.projectile == Projectile::None)
			{
				const float lunge = 0.27f * (elapsed < hit.impact ? (elapsed - hit.start) / (hit.impact - hit.start)
					: recoil((elapsed - hit.impact) / (hit.attackEnd - hit.impact)));
				source->offsetX = dx * lunge;
				source->offsetY = dy * lunge;
			}
		}

		if (elapsed < hit.impact) continue;
		target->hp = std::max(0, target->hp - hit.damage);
		target->direction = battleDirection({ -hit.direction.x, -hit.direction.y });
		const float hurtElapsed = elapsed - hit.impact;
		if (hit.hurtSprite && (elapsed < hit.hurtEnd || hit.defeated))
		{
			target->pose = "battle_hurt";
			target->elapsed = std::min(hurtElapsed, hit.hurtEnd - hit.impact);
		}
		else if (!hit.hurtSprite && elapsed < hit.hurtEnd)
		{
			const float strength = recoil(hurtElapsed / (hit.hurtEnd - hit.impact));
			const float push = 0.18f * strength;
			target->offsetX = dx * push;
			target->offsetY = dy * push;
			target->alpha = 255.f - 100.f * strength;
		}

		if (hit.defeated && elapsed >= hit.hurtEnd)
		{
			target->alpha = 255.f * recoil((elapsed - hit.hurtEnd) / kDefeatFadeSeconds);
			target->visible = target->alpha > 0.f;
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
