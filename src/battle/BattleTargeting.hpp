#pragma once
#include "BattleTypes.hpp"
#include <vector>

namespace maptool
{
class BattleBoard;

class BattleTargeting
{
public:
	// Phase-1 melee: manhattan distance == 1, enemy only, no friendly fire.
	static std::vector<BattleUnitId> meleeTargets(
		const BattleBoard& board,
		const std::vector<BattleUnit>& units,
		BattleUnitId attackerId);
};
}
