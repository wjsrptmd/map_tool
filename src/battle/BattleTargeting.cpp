#include "BattleTargeting.hpp"
#include "BattleBoard.hpp"
#include "BattleSkills.hpp"

namespace maptool
{
bool BattleTargeting::inAttackRange(Cell origin, Cell target, int range) noexcept
{
	const int distance = manhattan(origin, target);
	return distance > 0 && distance <= range;
}

bool BattleTargeting::canCounter(Cell origin, const BattleUnit& recipient, int remainingHp) noexcept
{
	return remainingHp > 0 && !recipient.skipsTurn() && manhattan(origin, recipient.cell) == 1;
}

std::vector<BattleUnitId> BattleTargeting::targetsInRange(const BattleBoard& board,
	const std::vector<BattleUnit>& units, const BattleUnit& caster, const SkillDefinition& skill, Cell origin)
{
	if (!board.inBounds(origin)) return {};

	std::vector<BattleUnitId> targets;
	for (const auto& other : units)
	{
		if (other.turnState == UnitTurnState::Defeated) continue;
		if (other.id == caster.id)
		{
			if (skill.target == SkillTarget::Friendly || skill.target == SkillTarget::Self) targets.push_back(other.id);
			continue;
		}
		if (skill.target == SkillTarget::Self || (other.team == caster.team) != (skill.target != SkillTarget::Enemy)) continue;
		if (inAttackRange(origin, other.cell, skill.range) && board.occupant(other.cell) == other.id)
			targets.push_back(other.id);
	}
	return targets;
}
}
