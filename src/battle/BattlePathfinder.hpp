#pragma once
#include "BattleBoard.hpp"
#include <unordered_map>
#include <vector>

namespace maptool
{
struct MoveReach
{
	std::vector<Cell> reachable;
	// cameFrom[cellKey] = previous cell on the shortest path from origin.
	std::unordered_map<int, Cell> cameFrom;
	std::unordered_map<int, int> costSoFar;
};

class BattlePathfinder
{
public:
	static int key(Cell cell, int width) noexcept { return cell.y * width + cell.x; }

	// Dijkstra over 4-direction grid. Occupied cells (except the moving unit's cell) are blocked.
	static MoveReach reachable(const BattleBoard& board, Cell origin, int movePoints, std::optional<BattleUnitId> mover,
		std::optional<int> maxStepCost = std::nullopt);
	static std::vector<Cell> reconstructPath(const MoveReach& reach, Cell origin, Cell destination, int width);
};
}
