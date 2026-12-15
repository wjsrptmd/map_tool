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

MoveReach BattlePathfinder::reachable(const BattleBoard& board, Cell origin, int movePoints, std::optional<BattleUnitId> mover,
	std::optional<int> maxStepCost)
{
	MoveReach result;
	if (!board.inBounds(origin) || movePoints < 0) return result;

	const int width = board.width();
	std::priority_queue<Node, std::vector<Node>, std::greater<Node>> open;
	open.push({ origin, 0 });
	result.costSoFar[key(origin, width)] = 0;
	result.reachable.push_back(origin);

	while (!open.empty())
	{
		const Node current = open.top();
		open.pop();
		const int currentKey = key(current.cell, width);
		const auto known = result.costSoFar.find(currentKey);
		if (known == result.costSoFar.end() || current.cost > known->second) continue;

		for (const Cell step : kDirs)
		{
			const Cell next = current.cell + step;
			if (!board.inBounds(next)) continue;
			const BattleCell& tile = board.at(next);
			if (!tile.enterable) continue;
			if (tile.occupant && tile.occupant != mover) continue;
			if (!board.canTraverse(current.cell, next)) continue;

			const int stepCost = board.traversalCost(current.cell, next);
			if (stepCost < 1 || stepCost > movePoints - current.cost || (maxStepCost && stepCost > *maxStepCost)) continue;
			const int nextCost = current.cost + stepCost;
			const int nextKey = key(next, width);
			const auto existing = result.costSoFar.find(nextKey);
			if (existing != result.costSoFar.end() && nextCost >= existing->second) continue;

			const bool discovered = existing == result.costSoFar.end();
			result.costSoFar[nextKey] = nextCost;
			result.cameFrom[nextKey] = current.cell;
			open.push({ next, nextCost });
			if (discovered)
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
	if (!reach.costSoFar.count(key(destination, width))) return path;

	Cell current = destination;
	path.push_back(current);
	while (current != origin)
	{
		const auto found = reach.cameFrom.find(key(current, width));
		if (found == reach.cameFrom.end()) return {};
		current = found->second;
		path.push_back(current);
	}
	std::reverse(path.begin(), path.end());
	return path;
}
}
