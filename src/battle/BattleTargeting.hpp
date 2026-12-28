#pragma once
#include "BattleTypes.hpp"
#include <optional>
#include <vector>

namespace maptool
{
class BattleBoard;
struct SkillDefinition;

class BattleTargeting
{
public:
	static int range(const BattleUnit& caster, const SkillDefinition& skill) noexcept;
	static bool inAttackRange(Cell origin, Cell target, const SkillDefinition& skill, const BattleUnit& caster) noexcept;
	static bool canCounter(Cell origin, const BattleUnit& recipient, int remainingHp) noexcept;
	// Geometry only, also used to plan an attack on a future turn.
	static std::vector<BattleUnitId> targetsInRange(const BattleBoard& board,
		const std::vector<BattleUnit>& units, const BattleUnit& caster, const SkillDefinition& skill, Cell origin);
};
}
