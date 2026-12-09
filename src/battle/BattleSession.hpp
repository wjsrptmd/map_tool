#pragma once
#include "BattleBoard.hpp"
#include "BattleMapDefinition.hpp"
#include "BattlePathfinder.hpp"
#include "BattleTypes.hpp"
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

namespace maptool
{
class BattleSession
{
public:
	static BattleSession makeTestBattle();
	// Allies N and enemies M on a board built from a verified battle map definition.
	static BattleSession makeEncounter(
		const std::vector<BattleParticipant>& allies,
		const std::vector<BattleParticipant>& enemies,
		const BattleMapDefinition& map,
		std::uint64_t battleRandomSeed);

	BattlePhase phase() const noexcept { return phase_; }
	int round() const noexcept { return round_; }
	const BattleBoard& board() const noexcept { return board_; }
	const std::vector<BattleUnit>& units() const noexcept { return units_; }
	const std::string& mapId() const noexcept { return mapId_; }
	std::uint64_t battleRandomSeed() const noexcept { return battleRandomSeed_; }
	BattleUnit* unit(BattleUnitId id);
	const BattleUnit* unit(BattleUnitId id) const;

	void beginPlayerPhase();
	bool teamActed(Team team) const;
	bool living(Team team) const;

	MoveReach moveReach(BattleUnitId id) const;
	std::vector<BattleUnitId> attackTargets(BattleUnitId id) const;

	CommandResult execute(const BattleCommand& command);

	// Restores a unit to `pending.origin` after a confirmed move that has not yet acted.
	bool revertMove(const PendingTurn& pending);

	// Throws on failure. Used by debugMode self-check.
	static void runSelfTests();

private:
	CommandResult executeMove(const MoveCommand& command);
	CommandResult executeAttack(const AttackCommand& command);
	CommandResult executeWait(const WaitCommand& command);
	void afterCommand(CommandResult& result);
	void checkEnd(CommandResult& result);
	void maybeAdvancePhase(CommandResult& result);
	void setPhase(BattlePhase phase, CommandResult& result);
	void rebuildOccupancy();
	BattleUnit& requireLiving(BattleUnitId id, Team expected);

	BattleBoard board_;
	std::vector<BattleUnit> units_;
	BattlePhase phase_ = BattlePhase::Starting;
	int round_ = 1;
	BattleUnitId nextId_ = 1;
	std::string mapId_;
	std::uint64_t battleRandomSeed_ = 0;
};
}
