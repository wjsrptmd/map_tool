#include "BattleBoard.hpp"
#include "../util/Log.hpp"
#include <cmath>
#include <queue>
#include <unordered_set>

namespace maptool
{
namespace
{
Cell directionOffset(const std::string& direction)
{
	if (direction == "up") return { 0, -1 };
	if (direction == "down") return { 0, 1 };
	if (direction == "left") return { -1, 0 };
	if (direction == "right") return { 1, 0 };
	return {};
}

bool isLogicalDirection(const std::string& direction)
{
	return direction == "up" || direction == "down" || direction == "left" || direction == "right";
}
}

BattleBoard::BattleBoard(int width, int height, int defaultMoveCost)
	: width_(width), height_(height), cells_(static_cast<std::size_t>(width * height))
{
	if (width <= 0 || height <= 0) maptool::failArgument("battle board size must be positive");
	if (defaultMoveCost < 1) maptool::failArgument("battle move cost must be at least 1");
	for (auto& cell : cells_)
	{
		cell.enterable = true;
		cell.moveCost = defaultMoveCost;
	}
}

bool BattleBoard::inBounds(Cell cell) const noexcept
{
	return cell.x >= 0 && cell.y >= 0 && cell.x < width_ && cell.y < height_;
}

int BattleBoard::index(Cell cell) const
{
	if (!inBounds(cell)) maptool::failRange("battle cell out of bounds");
	return cell.y * width_ + cell.x;
}

BattleCell& BattleBoard::at(Cell cell)
{
	return cells_[static_cast<std::size_t>(index(cell))];
}

const BattleCell& BattleBoard::at(Cell cell) const
{
	return cells_[static_cast<std::size_t>(index(cell))];
}

void BattleBoard::setEnterable(Cell cell, bool enterable, int moveCost)
{
	auto& slot = at(cell);
	slot.enterable = enterable;
	slot.moveCost = moveCost < 1 ? 1 : moveCost;
}

void BattleBoard::setElevation(Cell cell, int elevation, int limit)
{
	if (elevation < 0 || elevation > limit)
		maptool::failArgument("battle elevation must be between 0 and " + std::to_string(limit));
	at(cell).elevation = elevation;
}

void BattleBoard::setMovementEdges(Cell cell, std::uint8_t edges)
{
	at(cell).movementEdges = edges;
}

void BattleBoard::setSlope(Cell cell, const std::string& direction)
{
	if (!isLogicalDirection(direction))
		maptool::failArgument("battle slope direction must be up/down/left/right");
	at(cell).slopeDirection = direction;
}

void BattleBoard::clearOccupants()
{
	for (auto& cell : cells_) cell.occupant.reset();
}

void BattleBoard::place(BattleUnitId id, Cell cell)
{
	auto& slot = at(cell);
	if (!slot.enterable) maptool::fail("cannot place unit on blocked cell");
	if (slot.occupant) maptool::fail("battle cell already occupied");
	slot.occupant = id;
}

void BattleBoard::clear(Cell cell)
{
	at(cell).occupant.reset();
}

void BattleBoard::moveOccupant(Cell from, Cell to)
{
	if (from == to) return;
	auto& source = at(from);
	auto& dest = at(to);
	if (!source.occupant) maptool::fail("moveOccupant: source is empty");
	if (!dest.enterable) maptool::fail("moveOccupant: destination blocked");
	if (dest.occupant) maptool::fail("moveOccupant: destination occupied");
	dest.occupant = source.occupant;
	source.occupant.reset();
}

std::optional<BattleUnitId> BattleBoard::occupant(Cell cell) const
{
	if (!inBounds(cell)) return std::nullopt;
	return at(cell).occupant;
}

bool BattleBoard::slopeConnects(Cell from, Cell to) const
{
	const auto& a = at(from);
	const auto& b = at(to);
	if (!a.slopeDirection.empty())
	{
		const Cell next = from + directionOffset(a.slopeDirection);
		if (next.x == to.x && next.y == to.y) return true;
	}
	if (!b.slopeDirection.empty())
	{
		const Cell next = to + directionOffset(b.slopeDirection);
		if (next.x == from.x && next.y == from.y) return true;
	}
	return false;
}

bool BattleBoard::canTraverse(Cell from, Cell to) const
{
	if (!inBounds(from) || !inBounds(to)) return false;
	if (manhattan(from, to) != 1) return false;
	const BattleCell& dest = at(to);
	if (!dest.enterable) return false;
	const int fromElev = at(from).elevation;
	const int toElev = dest.elevation;
	const int delta = toElev - fromElev;
	if (fieldMovement_)
	{
		if (std::abs(delta) > 1) return false;
		CellEdge direction = CellEdge::None;
		if (to.x == from.x + 1) direction = CellEdge::East;
		else if (to.x == from.x - 1) direction = CellEdge::West;
		else if (to.y == from.y + 1) direction = CellEdge::South;
		else if (to.y == from.y - 1) direction = CellEdge::North;
		else return false;
		const auto open = [](std::uint8_t edges, CellEdge edge) {
			return (edges & static_cast<std::uint8_t>(edge)) != 0;
		};
		CellEdge incoming = CellEdge::None;
		if (direction == CellEdge::East) incoming = CellEdge::West;
		else if (direction == CellEdge::West) incoming = CellEdge::East;
		else if (direction == CellEdge::South) incoming = CellEdge::North;
		else if (direction == CellEdge::North) incoming = CellEdge::South;
		return open(at(from).movementEdges, direction) && open(dest.movementEdges, incoming);
	}
	if (delta == 0) return true;
	if (std::abs(delta) != 1) return false;
	return slopeConnects(from, to);
}

int BattleBoard::traversalCost(Cell from, Cell to) const
{
	if (!canTraverse(from, to)) return -1;
	int cost = at(to).moveCost;
	if (at(from).elevation != at(to).elevation)
		cost += kSlopeExtraCost;
	return cost;
}

bool BattleBoard::cellsConnected(Cell from, Cell to) const
{
	if (!inBounds(from) || !inBounds(to)) return false;
	if (!at(from).enterable || !at(to).enterable) return false;
	if (from == to) return true;

	std::vector<char> seen(static_cast<std::size_t>(width_ * height_), 0);
	std::queue<Cell> queue;
	queue.push(from);
	seen[static_cast<std::size_t>(index(from))] = 1;
	const Cell steps[] = { { 0, -1 }, { 0, 1 }, { -1, 0 }, { 1, 0 } };
	while (!queue.empty())
	{
		const Cell here = queue.front();
		queue.pop();
		if (here.x == to.x && here.y == to.y) return true;
		for (const Cell step : steps)
		{
			const Cell next{ here.x + step.x, here.y + step.y };
			if (!inBounds(next) || !at(next).enterable) continue;
			if (!canTraverse(here, next)) continue;
			const int key = index(next);
			if (seen[static_cast<std::size_t>(key)]) continue;
			seen[static_cast<std::size_t>(key)] = 1;
			queue.push(next);
		}
	}
	return false;
}
}
