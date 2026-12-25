#include "BattlePathfinder.hpp"
#include <algorithm>
#include <queue>

namespace maptool
{
namespace
{
constexpr Cell kDirs[4] = { {0, -1}, {0, 1}, {-1, 0}, {1, 0} };

struct Node
{
	Cell cell;
	int cost = 0;

	bool operator>(const Node& other) const noexcept { return cost > other.cost; }
};
}

MoveReach BattlePathfinder::reachable(const BattleBoard& board, Cell origin, int movePoints,
	const std::function<bool(BattleUnitId)>& canPass, std::optional<int> maxStepCost, int terrainDiscount)
{
	MoveReach result;
	if (!board.inBounds(origin) || movePoints < 0) return result;

	const int width = board.width();
	std::priority_queue<Node, std::vector<Node>, std::greater<Node>> open;
	open.push({ origin, 0 });
	result.steps[key(origin, width)] = { origin, 0, true };
	result.reachable.push_back(origin);

	while (!open.empty())
	{
		const Node current = open.top();
		open.pop();
		const int currentKey = key(current.cell, width);
		if (current.cost > result.steps.at(currentKey).cost) continue;

		for (const Cell step : kDirs)
		{
			const Cell next = current.cell + step;
			if (!board.inBounds(next)) continue;
			const BattleCell& tile = board.at(next);
			if (!tile.enterable) continue;
			if (tile.occupant && (!canPass || !canPass(*tile.occupant))) continue;

			int stepCost = board.traversalCost(current.cell, next);
			if (stepCost > 1 && terrainDiscount > 0)
				stepCost -= std::min(terrainDiscount, board.at(next).moveCost - 1);
			if (stepCost < 1 || stepCost > movePoints - current.cost || (maxStepCost && stepCost > *maxStepCost)) continue;
			const int nextCost = current.cost + stepCost;
			const int nextKey = key(next, width);
			const auto existing = result.steps.find(nextKey);
			if (existing != result.steps.end() && nextCost >= existing->second.cost) continue;

			const bool discovered = existing == result.steps.end();
			const bool canStop = !tile.occupant;
			result.steps[nextKey] = { current.cell, nextCost, canStop };
			open.push({ next, nextCost });
			if (discovered && canStop)
				result.reachable.push_back(next);
		}
	}
	return result;
}

std::vector<Cell> BattlePathfinder::reconstructPath(const MoveReach& reach, Cell origin, Cell destination, int width)
{
	std::vector<Cell> path;
	if (origin == destination)
	{
		path.push_back(origin);
		return path;
	}
	const auto end = reach.steps.find(key(destination, width));
	if (end == reach.steps.end() || !end->second.canStop) return path;

	Cell current = destination;
	path.push_back(current);
	while (current != origin)
	{
		const auto found = reach.steps.find(key(current, width));
		if (found == reach.steps.end() || found->second.previous == current) return {};
		current = found->second.previous;
		path.push_back(current);
	}
	std::reverse(path.begin(), path.end());
	return path;
}
}
