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

// A non-looping ally clip replaces the hit recovery and holds on its last frame.
float collapseSeconds(BattleCharacterAssets& assets, const BattleUnit& unit, const std::string& direction)
{
	if (unit.team != Team::Player) return 0.f;
	const auto* clip = assets.findAnimation(unit.actorDefinitionId, "collapse", resolveLogicalFacing(direction).key);
	return clip && !clip->loop ? clipSeconds(clip, 0.f) : 0.f;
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
	sounds_.clear();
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
		const bool defeated = unit->turnState == UnitTurnState::Defeated;
		// Preserve the direction of the lethal blow when the pending action commits.
		if (!defeated || visual.pose != "collapse") visual.direction = unit->direction;
		const float fallen = defeated ? collapseSeconds(assets_, *unit, visual.direction) : 0.f;
		visual.pose = fallen > 0.f ? "collapse" : "battle_idle";
		visual.elapsed = fallen > 0.f ? fallen : idleElapsed_;
		visual.offsetX = 0.f;
		visual.offsetY = 0.f;
		visual.squash = 0.f;
		visual.defeatProgress = -1.f;
		visual.alpha = 255.f;
		visual.hp = unit->hp;
		visual.mp = unit->mp;
		visual.infiniteHp = unit->infiniteHp;
		visual.dashing = false;
		visual.popup = 0;
		visual.hitLabel = HitLabel::None;
		visual.statusTag.clear();
		visual.statusResult = BattleEvent::StatusResult::None;
		visual.popupRise = 0.f;
		visual.visible = !defeated || fallen > 0.f;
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
	// A guided opening may set the initial facing again before the first update.
	if (elapsed == 0.f) sounds_.clear();
	float remaining = 0.f;
	for (auto& visual : visuals_)
	{
		if (!visual.visible || visual.hp <= 0) continue;
		const auto& unit = *session.unit(visual.unitId);
		const auto* clip = assets_.findAnimation(unit.actorDefinitionId, unit.entryAnimation, visual.direction);
		if (!clip || clip->fps <= 0.f) continue;
		const float duration = static_cast<float>(clip->frames) / clip->fps;
		const float left = duration - elapsed;
		if (left <= 0.f) continue;
		if (elapsed == 0.f)
		{
			const auto& entries = battleSounds().entries;
			if (const auto it = entries.find(unit.actorDefinitionId); it != entries.end())
				sounds_.add(it->second, 0.f, duration);
		}
		visual.pose = unit.entryAnimation;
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

float BattlePresentation::prepareAction(const BattleSession& session, const CommandResult& action, const BattleSounds& sounds)
{
	hits_.clear();
	const auto* skill = findSkillDefinition(action.skillId);
	secondaryImpacts_.clear();
	const bool spell = skill && skill->effect != SkillEffect::Strike && skill->effect != SkillEffect::Cover;
	float duration = 0.f;
	for (std::size_t i = 0; i < action.events.size(); ++i)
	{
		const auto& event = action.events[i];
		if (event.type == BattleEventType::ItemHp || event.type == BattleEventType::ItemMp)
		{
			// A short floating recovery amount. No attack, spell or hit reaction.
			const auto label = event.type == BattleEventType::ItemHp ? HitLabel::ItemHp : HitLabel::ItemMp;
			hits_.push_back({event.source,event.target.value(),event.value,{},nullptr,false,0.f,false,false,
				duration,duration,duration,duration+ActionSounds::itemSeconds,{},true,true,false,label,{},BattleEvent::StatusResult::None});
			duration += ActionSounds::itemSeconds;
			continue;
		}
		const bool healing = event.type == BattleEventType::Healed || event.type == BattleEventType::Applied;
		const bool miss = event.type == BattleEventType::Missed;
		if ((!healing && !miss && event.type != BattleEventType::Damaged) || !event.target) continue;
		using Outcome = BattleEvent::StatusResult;
		auto label = miss ? (event.value ? HitLabel::Immune : HitLabel::Miss) :
			event.survived ? HitLabel::Survived : event.critical ? HitLabel::Critical : HitLabel::None;
		// A heal at full HP still has a number to show, unlike a zero-value status event.
		if (event.type == BattleEventType::Healed) label = HitLabel::Heal;
		if (event.type == BattleEventType::Applied && event.statusResult != Outcome::None)
			label = event.statusResult == Outcome::Blocked ? HitLabel::Immune :
				event.statusResult == Outcome::Resisted ? HitLabel::Resisted : HitLabel::Status;
		const auto* source = session.unit(event.source);
		const auto* target = session.unit(*event.target);
		if (!source || !target) continue;

		const bool defeated = i + 1 < action.events.size() && action.events[i + 1].type == BattleEventType::Defeated
			&& action.events[i + 1].target == event.target;
		const auto* defeat = defeated && target->team == Team::Enemy ? enemyDefeatEffect() : nullptr;
		const bool tick = event.statusResult == Outcome::Tick;
		const auto reaction = tick ? target->direction : battleDirection(source->cell - target->cell);
		const float fall = defeated ? collapseSeconds(assets_, *target, reaction) : 0.f;
		const float defeatDuration = defeat ? defeat->duration : defeated && fall == 0.f ? kDefeatFadeSeconds : 0.f;
		if (tick)
		{
			// Turn damage follows the resolved action without an attack or a facing change.
			hits_.push_back({source->id, target->id, event.value, {}, nullptr, false, defeatDuration, defeat != nullptr, fall > 0.f,
				duration, duration, duration, duration + .46f, {}, true, false, false, label, event.statusTag, event.statusResult});
			duration += std::max(.46f + defeatDuration, fall);
			continue;
		}
		const Cell direction = target->cell - source->cell;
		const auto reactionFacing = resolveLogicalFacing(reaction);
		// One cast can affect several units at once. A counter starts only after the whole group.
		const bool primary = hits_.empty() || hits_.front().source == event.source;
		const bool secondary = primary && !hits_.empty();
		if (secondary && action.motion.impactPerTarget) secondaryImpacts_.push_back(target->id);
		const auto* basic = !primary ? actorSkill(source->actorDefinitionId,source->base.basicAttack,source->growth) : nullptr;
		auto motion = primary ? action.motion : basic ? basic->motion : AttackMotion{};
		if (basic && basic->launchFromNextCell) motion.launchDelta = direction;
		const auto facing = resolveLogicalFacing(source == target ? source->direction :
			battleDirection(motion.launchDelta.value_or(direction)));
		// Only the initiating spell can use the staff clip. A counter is always a basic strike.
		const bool basicAttack = !primary || action.skillId == source->base.basicAttack;
		const bool basicMelee = basicAttack && motion.mode == AttackMode::Melee;
		if (basicMelee)
			if (auto visual = basicMeleeVisualFor(source->actorDefinitionId)) motion.visual = std::move(visual);
		const bool tryCast = primary && spell && !basicMelee;
		const char* pose = tryCast ? "battle_cast" : "battle_basic_melee";
		const auto* attack = (tryCast || basicMelee) ? assets_.findAnimation(source->actorDefinitionId, pose, facing.key) : nullptr;
		const bool casting = tryCast && attack;
		if (!attack)
		{
			pose = "battle_attack";
			attack = assets_.findAnimation(source->actorDefinitionId, pose, facing.key);
		}
		const auto* hurt = assets_.findAnimation(target->actorDefinitionId, "battle_hurt", reactionFacing.key);
		const float attackSeconds = clipSeconds(attack, kFallbackAttackSeconds);
		const float start = primary ? 0.f : duration;
		const bool authored = casting && attack->releaseFrame >= 0;
		const int contactFrame = authored ? attack->releaseFrame : (attack ? attack->frames / 2 : 0);
		const float contact = attack && attack->frames > 1 && attack->fps > 0.f
			? static_cast<float>(contactFrame) / attack->fps : attackSeconds * 0.5f;
		const float cast = motion.cast >= 0.f ? motion.cast : contact;
		// Keep the cast effect and its sound at the end of the preparation.
		const float lead = authored ? std::max(0.f, contact - cast) : 0.f;
		const float impact = secondary ? hits_.front().impact : start + lead + cast + motion.travel;
		// Keep the local time exact even when a counter starts late in the action.
		motion.cast = cast;
		const float hitStop = basicMelee && motion.visual && !miss ? motion.visual->hitStop : 0.f;
		// Fit only the wind-up to the spell. Recovery plays at the authored rate.
		const float attackEnd = start + hitStop + (casting
			? lead + cast + (attackSeconds - contact) : std::max(attackSeconds, cast));
		const float recovery = motion.visual ? motion.visual->duration : .38f;
		const float hurtEnd = impact + std::max(recovery, clipSeconds(hurt, kFallbackHurtSeconds));
		const float end = std::max({attackEnd, hurtEnd + defeatDuration, impact + fall});

		hits_.push_back({ source->id, target->id, event.value, direction, attack ? pose : nullptr, hurt != nullptr,
			defeatDuration, defeat != nullptr, fall > 0.f, start, impact, attackEnd, hurtEnd, motion, secondary, healing, i == 0 && action.dash, label,
			event.statusTag, event.statusResult, hitStop, basicAttack, casting ? contact : -1.f, lead });
		duration = std::max(duration, end);
	}
	scheduleSounds(session, action, sounds);
	return hits_.empty() ? kOtherActionSeconds : duration;
}

void ActionSounds::add(const std::optional<BattleSound>& sound, float start, float duration)
{
	if (!sound || sound->volume <= 0.f) return;
	const float time = start + duration * sound->at;
	for (const auto& cue : cues_)
		if (cue.sound.file == sound->file && std::abs(cue.time - time) < .001f) return;
	const auto pos = std::upper_bound(cues_.begin(), cues_.end(), time,
		[](float t, const TimedSound& cue) { return t < cue.time; });
	cues_.insert(pos, TimedSound{time, *sound});
}

void ActionSounds::item(const BattleSounds& bank, const std::string& id, float start)
{
	if (const auto cue = bank.items.find(id); cue != bank.items.end())
		add(cue->second,start,itemSeconds);
}

void ActionSounds::skill(const BattleSounds& bank, const std::string& id, const AttackMotion& motion,
	float start, float impact, float recovery, bool landed)
{
	const auto it = bank.skills.find(id);
	if (it == bank.skills.end()) return;
	add(it->second.cast,start,std::max(0.f,motion.cast));
	if (motion.travel > 0.f) add(it->second.flight,impact - motion.travel,motion.travel);
	if (landed) add(it->second.impact,impact,recovery);
}

void ActionSounds::play(float previous, float elapsed, const std::function<void(const BattleSound&)>& play) const
{
	if (!play || elapsed <= previous) return;
	// An update may cross several phases, including the final frame before victory.
	for (const auto& cue : cues_)
		if ((cue.time > previous || previous == 0.f) && cue.time <= elapsed) play(cue.sound);
}

void BattlePresentation::scheduleSounds(const BattleSession& session, const CommandResult& action, const BattleSounds& bank)
{
	using Outcome = BattleEvent::StatusResult;
	sounds_.clear();
	// Support actions such as cover can resolve without a hit or a visual clip.
	if (hits_.empty() || hits_.front().statusResult == Outcome::Tick)
	{
		if (const auto it = bank.skills.find(action.skillId); it != bank.skills.end())
		{
			const float cast = std::clamp(action.motion.cast, 0.f, kOtherActionSeconds);
			sounds_.add(it->second.cast, 0.f, cast);
			sounds_.add(it->second.impact, cast, kOtherActionSeconds - cast);
		}
	}
	for (std::size_t i = 0; i < hits_.size();)
	{
		const auto& hit = hits_[i];
		if (hit.label == HitLabel::ItemHp || hit.label == HitLabel::ItemMp)
		{
			sounds_.item(bank,action.itemId,hit.impact);
			++i;
			continue;
		}
		const float recovery = hit.hurtEnd - hit.impact;
		const bool tick = hit.statusResult == Outcome::Tick;
		// Group a cast's recipients. Counters and damage ticks have their own timing.
		std::size_t end = i + 1;
		while (!tick && end < hits_.size() && hits_[end].secondary && hits_[end].statusResult != Outcome::Tick)
			++end;
		bool landed = false, damaged = false, critical = false, immune = false, resisted = false;
		for (auto j = i; j < end; ++j)
		{
			const auto& target = hits_[j];
			if (target.dissolve)
				sounds_.add(enemyDefeatEffect()->sound, target.hurtEnd, target.defeatDuration);
			if (target.label == HitLabel::Miss) continue;
			if (target.label == HitLabel::Immune) { immune = true; continue; }
			if (target.label == HitLabel::Resisted) { resisted = true; continue; }
			landed = true;
			if (target.healing || target.damage <= 0) continue;
			damaged = true;
			critical |= target.label == HitLabel::Critical;
		}
		// Use the same attack classification as the animation, including a counter's own attacker.
		const auto* normalHit = &bank.hit;
		float hitTime = hit.impact;
		bool useCritical = critical && bank.critical.has_value();
		if (!tick)
		{
			if (hit.castLead > 0.f) sounds_.add(bank.castLead, hit.start, hit.castLead);
			const auto& attacker = *session.unit(hit.source);
			const auto& id = i == 0 ? action.skillId : attacker.base.basicAttack;
			const auto melee = hit.basicMelee() ? bank.basicMelee.find(attacker.actorDefinitionId) : bank.basicMelee.end();
			if (melee != bank.basicMelee.end())
			{
				sounds_.add(melee->second.swing, hit.start, hit.impact - hit.start);
				normalHit = &melee->second.hit;
				if (melee->second.useHitOnCritical) useCritical = false;
				// A single cue can contain both the growl and the bite. Never start it before this attack.
				hitTime = std::max(hit.start, hit.impact - melee->second.hitLeadSeconds);
			}
			else sounds_.skill(bank,id,hit.motion,hit.start + hit.castLead,hit.impact,recovery,landed);
		}
		if (damaged)
		{
			if (tick && bank.tick) sounds_.add(bank.tick, hit.impact, recovery);
			else if (useCritical) sounds_.add(bank.critical, hit.impact, recovery);
			else sounds_.add(*normalHit, hitTime, recovery);
		}
		else if (!landed)
			sounds_.add(immune ? bank.immune : resisted ? bank.resisted : bank.miss, hit.impact, recovery);
		i = end;
	}
}

void BattlePresentation::showAction(float elapsed)
{
	for (const auto& hit : hits_)
	{
		if (elapsed < hit.start) break;
		auto* source = mutableVisual(hit.source);
		auto* target = mutableVisual(hit.target);
		if (!source || !target) continue;

		if (!hit.secondary && source != target)
			source->direction = battleDirection(hit.motion.launchDelta.value_or(hit.direction));
		const float distance = static_cast<float>(std::max(1, manhattan({}, hit.direction)));
		const float dx = static_cast<float>(hit.direction.x) / distance;
		const float dy = static_cast<float>(hit.direction.y) / distance;
		const float age = elapsed - hit.start;
		const auto& motion = hit.motion;
		const auto& visual = motion.visual;
		const bool missed = hit.label == HitLabel::Miss || hit.label == HitLabel::Immune;
		// Hold only the weapon at contact. Sparks, sound and damage all start on the actual hit frame.
		const float held = std::clamp(elapsed - hit.impact, 0.f, hit.hitStop);
		const bool whiff = hit.basicAttack && missed && elapsed >= hit.impact;
		const bool casting = hit.castRelease >= 0.f;
		if (!hit.secondary && visual && !whiff && age >= hit.castLead && elapsed < hit.impact + visual->duration)
		{
			const float cast = hit.castLead + motion.cast;
			EffectPhase phase = EffectPhase::Impact;
			float progress = (elapsed - hit.impact) / visual->duration;
			if (age < cast)
			{
				phase = EffectPhase::Cast;
				progress = (age - hit.castLead) / motion.cast;
			}
			else if (elapsed < hit.impact && motion.travel > 0.f)
			{
				phase = EffectPhase::Flight;
				progress = (age - cast) / motion.travel;
			}
			effect_ = AttackPlayback{ motion, hit.source, hit.target, phase, std::clamp(progress, 0.f, 1.f) };
		}
		if (!hit.secondary && elapsed < hit.attackEnd && (casting || !hit.healing || hit.statusResult != BattleEvent::StatusResult::None))
		{
			source->dashing = hit.dash;
			if (hit.attackPose)
			{
				source->pose = hit.attackPose;
				if (casting)
				{
					const float release = hit.castLead + motion.cast;
					source->elapsed = age < release ? hit.castRelease * (age / release)
						: hit.castRelease + (age - release);
				}
				else source->elapsed = hit.hitStop > 0.f && elapsed >= hit.impact
					? motion.cast + motion.travel + std::max(0.f, elapsed - hit.impact - hit.hitStop) : age;
			}
			if (!hit.attackPose && visual && visual->lean > 0.f)
			{
				// A short wind-up and release for casters without an attack clip.
				const auto pulse = [age](float peak) { return std::max(0.f, 1.f - std::abs(age - peak) / .09f); };
				const float release = hit.impact - hit.start - motion.travel;
				const float lean = visual->lean * (pulse(release + .04f) - .6f * pulse(release * .54f));
				source->offsetX = dx * lean;
				source->offsetY = dy * lean;
			}
			else if (motion.mode == AttackMode::Melee && (!hit.attackPose || source->pose == "battle_basic_melee"))
			{
				const bool preparing = elapsed < hit.impact;
				const float reach = preparing ? age / (hit.impact - hit.start)
					: recoil((elapsed - hit.impact - held) / std::max(.001f, hit.attackEnd - hit.impact - hit.hitStop));
				float stride = hit.attackPose ? reach * reach * (3.f - 2.f * reach) * reach : reach;
				float pull = 0.f;
				if (preparing && hit.attackPose && visual && visual->lean > 0.f)
				{
					// Coil, then drive into the last part of the swing.
					const float t = std::max(0.f, (reach - .54f) / .46f);
					stride = t * t * (3.f - 2.f * t);
					pull = visual->lean * std::sin(reach * 3.14159265f);
				}
				const float advance = hit.basicMelee() && visual ? visual->lunge : 0.27f;
				const float lunge = (hit.dash ? 0.56f : advance) * stride - pull;
				source->offsetX = dx * lunge;
				source->offsetY = dy * lunge;
			}
		}

		if (elapsed < hit.impact) continue;
		const float hurtElapsed = elapsed - hit.impact;
		const int change = hit.healing ? hit.damage : -hit.damage;
		if (hit.label == HitLabel::ItemMp) target->mp += change;
		else if (!missed && (hit.healing || !target->infiniteHp)) target->hp = std::max(0, target->hp + change);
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
		if (hit.collapse)
		{
			target->pose = "collapse";
			target->elapsed = hurtElapsed;
			continue;
		}
		if (hit.hurtSprite && (elapsed < hit.hurtEnd || hit.defeatDuration > 0.f))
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

		if (hit.defeatDuration > 0.f && elapsed >= hit.hurtEnd)
		{
			const float progress = (elapsed - hit.hurtEnd) / hit.defeatDuration;
			target->visible = progress < 1.f;
			target->alpha = 255.f * recoil(progress);
			if (hit.dissolve)
			{
				// Pin the silhouette to the same pose while its pixels drift away.
				if (!hit.hurtSprite) target->elapsed = 0.f;
				target->defeatProgress = progress;
				target->alpha = 255.f * recoil(progress / .41f); // Contact shadow only.
			}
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
