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

std::vector<BattleUnitId> BattleTargeting::meleeTargets(
	const BattleBoard& board,
	const std::vector<BattleUnit>& units,
	BattleUnitId attackerId)
{
	const BattleUnit* attacker = findUnit(units, attackerId);
	if (!attacker || attacker->turnState == UnitTurnState::Defeated) return {};

	std::vector<BattleUnitId> targets;
	constexpr Cell kDirs[4] = { {0, -1}, {0, 1}, {-1, 0}, {1, 0} };
	for (const Cell step : kDirs)
	{
		const Cell next = attacker->cell + step;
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
