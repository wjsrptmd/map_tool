#include "BattleBoard.hpp"
#include "../util/Log.hpp"

namespace maptool
{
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
}
