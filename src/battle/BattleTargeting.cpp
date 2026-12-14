#include "BattleTargeting.hpp"
#include "BattleBoard.hpp"

namespace maptool
{
namespace
{
const BattleUnit* findUnit(const std::vector<BattleUnit>& units, BattleUnitId id)
{
	for (const auto& unit : units)
		if (unit.id == id) return &unit;
	return nullptr;
}
}

std::array<Cell, 4> BattleTargeting::meleeRange(Cell origin) noexcept
{
	return { origin + Cell{ 0, -1 }, origin + Cell{ 0, 1 }, origin + Cell{ -1, 0 }, origin + Cell{ 1, 0 } };
}

std::vector<BattleUnitId> BattleTargeting::meleeTargets(
	const BattleBoard& board,
	const std::vector<BattleUnit>& units,
	BattleUnitId attackerId,
	std::optional<Cell> from)
{
	const BattleUnit* attacker = findUnit(units, attackerId);
	if (!attacker || attacker->turnState == UnitTurnState::Defeated) return {};
	const Cell origin = from.value_or(attacker->cell);
	if (!board.inBounds(origin)) return {};

	std::vector<BattleUnitId> targets;
	for (const Cell next : meleeRange(origin))
	{
		const auto occ = board.occupant(next);
		if (!occ) continue;
		const BattleUnit* other = findUnit(units, *occ);
		if (!other || other->turnState == UnitTurnState::Defeated) continue;
		if (other->team == attacker->team) continue;
		targets.push_back(other->id);
	}
	return targets;
}
}
