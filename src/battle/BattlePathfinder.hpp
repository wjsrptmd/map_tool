#pragma once
#include "BattleBoard.hpp"
#include <functional>
#include <unordered_map>
#include <vector>

namespace maptool
{
struct MoveReach
{
	struct Step
	{
		Cell previous;
		int cost;
		bool canStop;
	};
	std::vector<Cell> reachable; // Origin and legal destinations only.
	std::unordered_map<int, Step> steps; // Includes allies passed along the way.
};

class BattlePathfinder
{
public:
	static int key(Cell cell, int width) noexcept { return cell.y * width + cell.x; }

	// Occupied cells require explicit permission to pass and are never destinations.
	static MoveReach reachable(const BattleBoard& board, Cell origin, int movePoints,
		const std::function<bool(BattleUnitId)>& canPass = {}, std::optional<int> maxStepCost = std::nullopt,
		int terrainDiscount = 0);
	static std::vector<Cell> reconstructPath(const MoveReach& reach, Cell origin, Cell destination, int width);
};
}
