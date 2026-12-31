#include "BattleAI.hpp"
#include "BattlePathfinder.hpp"
#include "BattleResolver.hpp"
#include "BattleRules.hpp"
#include "BattleSession.hpp"
#include "BattleTargeting.hpp"
#include "BattleSkills.hpp"
#include <algorithm>
#include <limits>

namespace maptool
{
namespace
{
std::int64_t scoreAttack(const BattleSession& session, const BattleUnit& attacker, const BattleUnit& selected,
	const SkillDefinition& skill)
{
	std::int64_t score = 0;
	for (const auto id : session.recipients(attacker, selected, skill))
	{
		const auto& target = *session.unit(id);
		if (skill.effect == SkillEffect::Shield)
		{
			score += 100000LL * std::max(0, BattleResolver::shield(session.tactics(),attacker,skill) - target.shield);
			continue;
		}
		if (skill.removesEffects())
		{
			for (const auto& entry : BattleResolver::removals(target,skill))
			{
				const auto* status = entry.source == EffectRemoval::Source::Status ? &target.statuses.at(entry.tag) : nullptr;
				const int urgency = status && status->skip ? 15 : status && status->silence ? 8 : 4;
				score += 100000LL * (urgency * entry.stacks + (status ? status->damagePerTurn : 0));
			}
			continue;
		}
		const int distance = manhattan(selected.cell, target.cell);
		const auto status = BattleResolver::status(session.tactics(), attacker, target, skill, distance);
		const auto& effect = status.effect;
		const auto remaining = target.statuses.find(skill.statusTag);
		const int additional = effect.turns - (remaining == target.statuses.end() ? 0 : remaining->second.turns);
		const auto value = (effect.skip ? std::max(1,target.stat(BattleStat::Attack)) : 0LL)
			+ effect.damagePerTurn + (effect.immobilize ? target.movement() : effect.movePenalty) + (effect.silence && !target.skills.empty() ? 4 : 0);
		auto benefit = value * std::max(0,additional) * status.chanceBp;
		// Only value the incremental change. Do not lock an AI into refreshing the same support spell.
		if (!effect.modifiers.empty() && status.chanceBp &&
			(remaining == target.statuses.end() || remaining->second.stacks < effect.maxStacks))
		{
			auto changed = target;
			changed.statuses[skill.statusTag] = effect;
			for (const auto& [key, modifier] : effect.modifiers)
			{
				auto delta = std::abs(std::int64_t(changed.stat(key)) - target.stat(key));
				if (key >= BattleStat::Accuracy) delta = (delta + 4) / 5;
				benefit += delta * effect.turns * status.chanceBp;
			}
		}
		if (skill.effect != SkillEffect::Strike && skill.effect != SkillEffect::Spell)
		{
			score += benefit * 10;
			if (skill.effect == SkillEffect::Slow || skill.effect == SkillEffect::Expose)
				score += std::int64_t(skill.power) * (status.enabled ? status.chanceBp : 10000) * 10;
			continue;
		}
		const auto hit = BattleResolver::forecast(session.board(), session.tactics(), attacker, target, skill, false, distance);
		const auto eligible = session.tactics().rules && session.tactics().rules->revised ? 10000 : hit.hitBp;
		score += benefit * (eligible - hit.killBp) / 1000;
		score += (std::int64_t(hit.damage) * hit.normalBp() + std::int64_t(hit.criticalDamage) * hit.criticalBp()) * 10;
		if (hit.canReply || id == selected.id || !skill.radius)
			score -= (std::int64_t(hit.evadeCounter) * (10000 - hit.hitBp)
				+ std::int64_t(hit.counter) * hit.normalBp() + std::int64_t(hit.criticalCounter) * hit.criticalBp())
				* 6 * hit.counterChanceBp / 10000;
		score += std::int64_t(hit.killBp) * 1000;
	}
	return score;
}

// Seek an actual firing position even if the first step leads away from the target.
BattleCommand approach(const BattleSession& session, const BattleUnit& actor,
	const std::vector<const SkillDefinition*>& attacks)
{
	if (attacks.empty() || actor.movement() <= 0) return WaitCommand{ actor.id };
	const auto& board = session.board();
	const MoveReach route = session.moveReach(actor.id, std::numeric_limits<int>::max());
	int bestCost = std::numeric_limits<int>::max();
	Cell goal = actor.cell;
	for (const Cell cell : route.reachable)
	{
		const int cost = route.steps.at(BattlePathfinder::key(cell, board.width())).cost;
		if (cost >= bestCost) continue;
		if (std::none_of(attacks.begin(), attacks.end(), [&](const auto* skill) {
			return !BattleTargeting::targetsInRange(board, session.units(), actor, *skill, cell).empty();
		})) continue;
		bestCost = cost;
		goal = cell;
	}
	const auto path = BattlePathfinder::reconstructPath(route, actor.cell, goal, board.width());
	Cell destination = actor.cell;
	for (const Cell cell : path)
	{
		const auto& step = route.steps.at(BattlePathfinder::key(cell, board.width()));
		if (step.cost > actor.movement()) break;
		if (step.canStop) destination = cell;
	}
	if (destination == actor.cell) return WaitCommand{ actor.id };
	return MoveCommand{ actor.id, destination };
}
}

std::optional<BattleCommand> BattleAI::nextCommand(BattleSession& session)
{
	if (session.phase() != BattlePhase::EnemyPhase) return std::nullopt;
	const BattleUnit* actor = session.unit(session.activeId());
	if (!actor || actor->team != Team::Enemy) return std::nullopt;

	if (actor->passive) return WaitCommand{ actor->id };

	// Treat a wounded ally within reach before advancing.
	for (const auto& id : actor->skills)
	{
		const auto* skill = session.usableSkill(actor->id, id);
		if (!skill || skill->effect != SkillEffect::Heal) continue;
		const BattleUnit* patient = nullptr;
		std::int64_t missing = 0;
		for (const auto target : session.skillTargets(actor->id, id))
		{
			const auto* unit = session.unit(target);
			std::int64_t total = 0;
			for (const auto affected : session.recipients(*actor, *unit, *skill))
			{
				const auto* ally = session.unit(affected);
				total += session.tactics().rules ? BattleResolver::healing(session.tactics(), *actor, *ally, *skill) : ally->base.maxHp - ally->hp;
			}
			if (total <= missing) continue;
			missing = total;
			patient = unit;
		}
		if (patient) return SkillCommand{ actor->id, patient->id, id };
	}

	std::vector<const SkillDefinition*> attacks;
	std::vector<const SkillDefinition*> buffs;
	const auto consider = [&](const std::string& id) {
		const auto* skill = session.usableSkill(actor->id, id);
		if (skill && skill->target == SkillTarget::Enemy) attacks.push_back(skill);
		if (skill && (skill->effect == SkillEffect::Buff || skill->effect == SkillEffect::Shield || skill->effect == SkillEffect::Cleanse)) buffs.push_back(skill);
	};
	consider(actor->base.basicAttack);
	for (const auto& id : actor->skills)
		if (id != actor->base.basicAttack) consider(id);

	const bool moved = actor->turnState == UnitTurnState::Moved;
	MoveReach reach;
	if (moved) reach.reachable.push_back(actor->cell);
	else reach = session.moveReach(actor->id);

	std::optional<BattleUnitId> bestTarget;
	const SkillDefinition* bestSkill = nullptr;
	Cell bestCell = actor->cell;
	auto bestScore = std::numeric_limits<std::int64_t>::min();
	for (const auto* skill : buffs)
		for (auto id : session.skillTargets(actor->id,skill->id))
		{
			const auto score = scoreAttack(session, *actor, *session.unit(id), *skill);
			if (score <= 0 || score <= bestScore) continue;
			bestScore = score;
			bestTarget = id;
			bestSkill = skill;
		}
	BattleUnit candidate = *actor;
	for (const Cell dest : reach.reachable)
	{
		candidate.cell = dest;
		candidate.turnState = moved || dest != actor->cell ? UnitTurnState::Moved : UnitTurnState::Ready;
		if (!moved && session.tactics().dashSteps > 0)
			candidate.dashVector = BattleResolver::straightMove(
				BattlePathfinder::reconstructPath(reach, actor->cell, dest, session.board().width()));
		for (const auto* skill : attacks)
		{
			for (const auto id : session.skillTargets(actor->id, skill->id, dest))
			{
				const auto score = scoreAttack(session, candidate, *session.unit(id), *skill);
				if (score == 0 && !skill->statusTag.empty()) continue;
				// Current cell and basic attack come first on equal scores.
				if (!bestTarget || score > bestScore || (score == bestScore && dest == bestCell && skill == bestSkill && id < *bestTarget))
				{
					bestTarget = id;
					bestSkill = skill;
					bestCell = dest;
					bestScore = score;
				}
			}
		}
	}
	if (bestCell != actor->cell) return MoveCommand{ actor->id, bestCell };
	if (bestTarget)
	{
		if (bestSkill->id == actor->base.basicAttack) return AttackCommand{ actor->id, *bestTarget };
		return SkillCommand{ actor->id, *bestTarget, bestSkill->id };
	}
	if (moved) return WaitCommand{ actor->id };
	// An enemy without buffs is not a destination for a dispel.
	std::erase_if(attacks, [](const auto* skill) { return skill->removesEffects(); });
	return approach(session, *actor, attacks);
}
}
