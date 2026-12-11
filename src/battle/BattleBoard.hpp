#pragma once
#include "BattleTypes.hpp"
#include <vector>

namespace maptool
{
class BattleBoard
{
public:
	static constexpr int kMaxElevation = 8;
	static constexpr int kSlopeExtraCost = 0;

	BattleBoard() = default;
	BattleBoard(int width, int height, int defaultMoveCost = 1);

	int width() const noexcept { return width_; }
	int height() const noexcept { return height_; }
	bool inBounds(Cell cell) const noexcept;
	BattleCell& at(Cell cell);
	const BattleCell& at(Cell cell) const;

	void setEnterable(Cell cell, bool enterable, int moveCost = 1);
	void setElevation(Cell cell, int elevation, int limit = kMaxElevation);
	void setMovementEdges(Cell cell, std::uint8_t edges);
	void useFieldMovement(bool enabled) noexcept { fieldMovement_ = enabled; }
	bool fieldMovement() const noexcept { return fieldMovement_; }
	void setSlope(Cell cell, const std::string& direction);
	void clearOccupants();
	void place(BattleUnitId id, Cell cell);
	void clear(Cell cell);
	void moveOccupant(Cell from, Cell to);

	std::optional<BattleUnitId> occupant(Cell cell) const;

	// Height-aware adjacency rules. Orthogonal neighbors only.
	bool canTraverse(Cell from, Cell to) const;
	int traversalCost(Cell from, Cell to) const;
	bool cellsConnected(Cell from, Cell to) const;

private:
	int index(Cell cell) const;
	bool slopeConnects(Cell from, Cell to) const;

	int width_ = 0;
	int height_ = 0;
	bool fieldMovement_ = false;
	std::vector<BattleCell> cells_;
};
}
