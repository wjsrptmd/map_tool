#pragma once
#include "BattleTypes.hpp"
#include <array>
#include <vector>

namespace maptool
{
class BattleBoard;

class BattleTargeting
{
public:
	static std::array<Cell, 4> meleeRange(Cell origin) noexcept;
	// Phase-1 melee: manhattan distance == 1, enemy only, no friendly fire.
	static std::vector<BattleUnitId> meleeTargets(
		const BattleBoard& board,
		const std::vector<BattleUnit>& units,
		BattleUnitId attackerId,
		std::optional<Cell> from = std::nullopt);
};
}
