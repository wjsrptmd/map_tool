#pragma once
#include "BattleTypes.hpp"
#include <vector>

namespace maptool
{
class BattleBoard
{
public:
	BattleBoard() = default;
	BattleBoard(int width, int height, int defaultMoveCost = 1);

	int width() const noexcept { return width_; }
	int height() const noexcept { return height_; }
	bool inBounds(Cell cell) const noexcept;
	BattleCell& at(Cell cell);
	const BattleCell& at(Cell cell) const;

	void setEnterable(Cell cell, bool enterable, int moveCost = 1);
	void clearOccupants();
	void place(BattleUnitId id, Cell cell);
	void clear(Cell cell);
	void moveOccupant(Cell from, Cell to);

	std::optional<BattleUnitId> occupant(Cell cell) const;

private:
	int index(Cell cell) const;

	int width_ = 0;
	int height_ = 0;
	std::vector<BattleCell> cells_;
};
}
