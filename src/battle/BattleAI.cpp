#include "BattleAI.hpp"
#include "BattlePathfinder.hpp"
#include "BattleResolver.hpp"
#include "BattleSession.hpp"
#include "BattleTargeting.hpp"
#include <limits>

namespace maptool
{
namespace
{
std::int64_t scoreAttack(const BattleUnit& attacker, const BattleUnit& target)
{
	const int damage = BattleResolver::physicalDamage(attacker, target);
	std::int64_t score = static_cast<std::int64_t>(damage) * 10;
	if (damage >= target.hp) score += 1000;
	const int counter = BattleResolver::physicalDamage(target, attacker);
	score -= static_cast<std::int64_t>(counter) * 6;
	return score;
}

const BattleUnit* nearestEnemy(const BattleSession& session, const BattleUnit& self)
{
	const BattleUnit* best = nullptr;
	int bestDist = std::numeric_limits<int>::max();
	for (const auto& other : session.units())
	{
		if (other.team == self.team || other.turnState == UnitTurnState::Defeated) continue;
		const int dist = manhattan(self.cell, other.cell);
		if (!best || dist < bestDist
			|| (dist == bestDist && (other.id < best->id
				|| (other.id == best->id && (other.cell.y < best->cell.y
					|| (other.cell.y == best->cell.y && other.cell.x < best->cell.x))))))
		{
			best = &other;
			bestDist = dist;
		}
	}
	return best;
}
}

std::optional<BattleCommand> BattleAI::nextCommand(BattleSession& session)
{
	if (session.phase() != BattlePhase::EnemyPhase) return std::nullopt;

	const BattleUnit* actor = nullptr;
	for (const auto& unit : session.units())
	{
		if (unit.team != Team::Enemy || unit.turnState == UnitTurnState::Defeated) continue;
		if (unit.turnState == UnitTurnState::Ready || unit.turnState == UnitTurnState::Moved)
		{
			if (!actor || unit.id < actor->id) actor = &unit;
		}
	}
	if (!actor) return std::nullopt;

	if (actor->turnState == UnitTurnState::Moved)
	{
		const auto targets = session.attackTargets(actor->id);
		if (!targets.empty())
		{
			BattleUnitId bestTarget = targets.front();
			auto bestScore = std::numeric_limits<std::int64_t>::min();
			for (BattleUnitId id : targets)
			{
				const BattleUnit* target = session.unit(id);
				if (!target) continue;
				const auto score = scoreAttack(*actor, *target);
				if (score > bestScore || (score == bestScore && id < bestTarget))
				{
					bestScore = score;
					bestTarget = id;
				}
			}
			return AttackCommand{ actor->id, bestTarget };
		}
		return WaitCommand{ actor->id };
	}

	// Ready: evaluate move+attack candidates.
	const MoveReach reach = session.moveReach(actor->id);
	struct Candidate
	{
		Cell destination;
		std::optional<BattleUnitId> target;
		std::int64_t score = std::numeric_limits<std::int64_t>::min();
	};
	Candidate best;
	bool found = false;

	for (const Cell dest : reach.reachable)
	{
		BattleUnit ghost = *actor;
		ghost.cell = dest;
		// Temporary occupancy: treat destination as free of other units (reach already ensures that).
		std::vector<BattleUnit> snapshot = session.units();
		for (auto& u : snapshot)
			if (u.id == actor->id) u.cell = dest;

		BattleBoard temp = session.board();
		temp.clearOccupants();
		for (const auto& u : snapshot)
			if (u.turnState != UnitTurnState::Defeated) temp.place(u.id, u.cell);

		const auto targets = BattleTargeting::meleeTargets(temp, snapshot, actor->id);
		if (targets.empty())
		{
			const BattleUnit* prey = nearestEnemy(session, ghost);
			int score = -10000;
			if (prey) score = -manhattan(dest, prey->cell) * 3;
			if (!found || score > best.score
				|| (score == best.score && (dest.y < best.destination.y
					|| (dest.y == best.destination.y && dest.x < best.destination.x))))
			{
				best = { dest, std::nullopt, score };
				found = true;
			}
			continue;
		}

		for (BattleUnitId id : targets)
		{
			const BattleUnit* target = session.unit(id);
			if (!target) continue;
			auto score = scoreAttack(ghost, *target);
			score -= manhattan(dest, target->cell); // tiny preference already in attack
			if (!found || score > best.score
				|| (score == best.score && (dest.y < best.destination.y
					|| (dest.y == best.destination.y && dest.x < best.destination.x)
					|| (dest == best.destination && id < best.target.value_or(id)))))
			{
				best = { dest, id, score };
				found = true;
			}
		}
	}

	if (!found) return WaitCommand{ actor->id };
	if (best.destination != actor->cell)
		return MoveCommand{ actor->id, best.destination };
	if (best.target) return AttackCommand{ actor->id, *best.target };
	return WaitCommand{ actor->id };
}
}
