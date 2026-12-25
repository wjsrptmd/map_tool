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
	effect_.reset();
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
		visual.squash = 0.f;
		visual.alpha = 255.f;
		visual.hp = unit->hp;
		visual.infiniteHp = unit->infiniteHp;
		visual.dashing = false;
		visual.popup = 0;
		visual.hitLabel = HitLabel::None;
		visual.statusTag.clear();
		visual.statusResult = BattleEvent::StatusResult::None;
		visual.popupRise = 0.f;
		visual.visible = unit->turnState != UnitTurnState::Defeated;
	}
}

void BattlePresentation::update(float deltaSeconds, const BattleSession& session)
{
	effect_.reset();
	idleElapsed_ += std::max(0.f, deltaSeconds);
	syncFromSession(session);
}

// Entry clips play concurrently. Units without a clip, or already finished, stand ready.
float BattlePresentation::showEntry(const BattleSession& session, float elapsed)
{
	syncFromSession(session);
	float remaining = 0.f;
	for (auto& visual : visuals_)
	{
		if (!visual.visible) continue;
		const auto& unit = *session.unit(visual.unitId);
		const auto* clip = assets_.findAnimation(unit.actorDefinitionId, "battle_enter", visual.direction);
		if (!clip || clip->fps <= 0.f) continue;
		const float left = static_cast<float>(clip->frames) / clip->fps - elapsed;
		if (left <= 0.f) continue;
		visual.pose = "battle_enter";
		visual.elapsed = elapsed;
		remaining = std::max(remaining, left);
	}
	return remaining;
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
	for (const char* pose : { "battle_walk", "walk" })
	{
		if (!assets_.findAnimation(unit->actorDefinitionId, pose, facing.key)) continue;
		visual->pose = pose;
		visual->elapsed = elapsed;
		break;
	}
}

float BattlePresentation::prepareAction(const BattleSession& session, const CommandResult& action)
{
	hits_.clear();
	float duration = 0.f;
	for (std::size_t i = 0; i < action.events.size(); ++i)
	{
		const auto& event = action.events[i];
		const bool healing = event.type == BattleEventType::Healed || event.type == BattleEventType::Applied;
		const bool miss = event.type == BattleEventType::Missed;
		if ((!healing && !miss && event.type != BattleEventType::Damaged) || !event.target) continue;
		using Outcome = BattleEvent::StatusResult;
		auto label = miss ? (event.value ? HitLabel::Immune : HitLabel::Miss) :
			event.survived ? HitLabel::Survived : event.critical ? HitLabel::Critical : HitLabel::None;
		if (event.type == BattleEventType::Applied && event.statusResult != Outcome::None)
			label = event.statusResult == Outcome::Blocked ? HitLabel::Immune :
				event.statusResult == Outcome::Resisted ? HitLabel::Resisted : HitLabel::Status;
		const auto* source = session.unit(event.source);
		const auto* target = session.unit(*event.target);
		if (!source || !target) continue;

		const bool defeated = i + 1 < action.events.size() && action.events[i + 1].type == BattleEventType::Defeated
			&& action.events[i + 1].target == event.target;
		if (event.statusResult == Outcome::Tick)
		{
			// Turn damage follows the resolved action without an attack or a facing change.
			hits_.push_back({source->id, target->id, event.value, {}, false, false, defeated,
				duration, duration, duration, duration + .46f, {}, true, false, false, label, event.statusTag, event.statusResult});
			duration += .46f + (defeated ? kDefeatFadeSeconds : 0.f);
			continue;
		}
		const Cell direction = target->cell - source->cell;
		const auto facing = resolveLogicalFacing(battleDirection(direction));
		const auto reactionFacing = resolveLogicalFacing(battleDirection(source->cell - target->cell));
		const auto* attack = assets_.findAnimation(source->actorDefinitionId, "battle_attack", facing.key);
		const auto* hurt = assets_.findAnimation(target->actorDefinitionId, "battle_hurt", reactionFacing.key);
		const float attackSeconds = clipSeconds(attack, kFallbackAttackSeconds);
		// One cast can affect several units at once. A counter starts only after the whole group.
		const bool primary = hits_.empty() || hits_.front().source == event.source;
		const bool secondary = primary && !hits_.empty();
		const auto motion = primary ? action.motion : AttackMotion{};
		const float start = primary ? 0.f : duration;
		const float cast = motion.cast >= 0.f ? motion.cast : (attack && attack->frames > 1 && attack->fps > 0.f
			? static_cast<float>(attack->frames / 2) / attack->fps : attackSeconds * 0.5f);
		const float impact = secondary ? hits_.front().impact : start + cast + motion.travel;
		const float attackEnd = start + std::max(attackSeconds, cast);
		const float recovery = motion.visual ? motion.visual->duration : .38f;
		const float hurtEnd = impact + std::max(recovery, clipSeconds(hurt, kFallbackHurtSeconds));
		const float end = std::max(attackEnd, hurtEnd + (defeated ? kDefeatFadeSeconds : 0.f));

		hits_.push_back({ source->id, target->id, event.value, direction, attack != nullptr, hurt != nullptr,
			defeated, start, impact, attackEnd, hurtEnd, motion, secondary, healing, i == 0 && action.dash, label,
			event.statusTag, event.statusResult });
		duration = std::max(duration, end);
	}
	return hits_.empty() ? kOtherActionSeconds : duration;
}

void BattlePresentation::showAction(float elapsed)
{
	for (const auto& hit : hits_)
	{
		if (elapsed < hit.start) break;
		auto* source = mutableVisual(hit.source);
		auto* target = mutableVisual(hit.target);
		if (!source || !target) continue;

		if (!hit.secondary) source->direction = battleDirection(hit.direction);
		const float distance = static_cast<float>(std::max(1, manhattan({}, hit.direction)));
		const float dx = static_cast<float>(hit.direction.x) / distance;
		const float dy = static_cast<float>(hit.direction.y) / distance;
		const float age = elapsed - hit.start;
		const auto& motion = hit.motion;
		const auto& visual = motion.visual;
		if (!hit.secondary && visual && elapsed < hit.impact + visual->duration)
		{
			const float cast = hit.impact - hit.start - motion.travel;
			EffectPhase phase = EffectPhase::Impact;
			float progress = (elapsed - hit.impact) / visual->duration;
			if (age < cast)
			{
				phase = EffectPhase::Cast;
				progress = age / cast;
			}
			else if (elapsed < hit.impact && motion.travel > 0.f)
			{
				phase = EffectPhase::Flight;
				progress = (age - cast) / motion.travel;
			}
			effect_ = AttackPlayback{ motion, hit.source, hit.target, phase, std::clamp(progress, 0.f, 1.f) };
		}
		if (!hit.secondary && elapsed < hit.attackEnd && (!hit.healing || hit.statusResult != BattleEvent::StatusResult::None))
		{
			source->dashing = hit.dash;
			if (hit.attackSprite)
			{
				source->pose = "battle_attack";
				source->elapsed = age;
			}
			else if (visual && visual->lean > 0.f)
			{
				// A short wind-up and release for casters without an attack clip.
				const auto pulse = [age](float peak) { return std::max(0.f, 1.f - std::abs(age - peak) / .09f); };
				const float release = hit.impact - hit.start - motion.travel;
				const float lean = visual->lean * (pulse(release + .04f) - .6f * pulse(release * .54f));
				source->offsetX = dx * lean;
				source->offsetY = dy * lean;
			}
			else if (motion.mode == AttackMode::Melee)
			{
				const float lunge = (hit.dash ? 0.56f : 0.27f) * (elapsed < hit.impact ? age / (hit.impact - hit.start)
					: recoil((elapsed - hit.impact) / (hit.attackEnd - hit.impact)));
				source->offsetX = dx * lunge;
				source->offsetY = dy * lunge;
			}
		}

		if (elapsed < hit.impact) continue;
		const float hurtElapsed = elapsed - hit.impact;
		const int change = hit.healing ? hit.damage : -hit.damage;
		const bool missed = hit.label == HitLabel::Miss || hit.label == HitLabel::Immune;
		if (!missed && (hit.healing || !target->infiniteHp)) target->hp = std::max(0, target->hp + change);
		if (elapsed < hit.hurtEnd)
		{
			target->hitLabel = hit.label;
			target->statusTag = hit.statusTag;
			target->statusResult = hit.statusResult;
			target->popup = missed ? 0 : change;
			target->popupRise = 32.f * hurtElapsed / (hit.hurtEnd - hit.impact);
		}
		if (hit.healing || missed) continue;
		if (hit.statusResult != BattleEvent::StatusResult::Tick)
			target->direction = battleDirection({ -hit.direction.x, -hit.direction.y });
		if (hit.hurtSprite && (elapsed < hit.hurtEnd || hit.defeated))
		{
			target->pose = "battle_hurt";
			target->elapsed = std::min(hurtElapsed, hit.hurtEnd - hit.impact);
		}
		else if (!hit.hurtSprite && visual && visual->bounce > 0.f && hurtElapsed < .25f)
		{
			const float bounce = std::sin(hurtElapsed / .25f * 3.14159265f);
			target->offsetX = dx * visual->bounce * bounce;
			target->offsetY = dy * visual->bounce * bounce;
			target->squash = bounce;
		}
		else if (!hit.hurtSprite && (!visual || visual->bounce == 0.f) && elapsed < hit.hurtEnd)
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
