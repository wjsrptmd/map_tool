#pragma once
#include "BattleBoard.hpp"
#include "BattleMapDefinition.hpp"
#include "BattlePathfinder.hpp"
#include "BattleTypes.hpp"
#include <cstdint>
#include <functional>
#include <random>
#include <string>
#include <vector>

namespace maptool
{
struct PartyMember;
struct SkillDefinition;

class BattleSession
{
public:
	static BattleSession makeTestBattle();
	static BattleCombatProfile profileFrom(const PartyMember& member);
	void updatePartyResources(std::vector<PartyMember>& party) const;

	// Session copies are used for animation, replay and rollback. Never mutate the field bag here.
	struct Supply
	{
		ItemDefinition item;
		int count = 0;
		int range = 3;
		bool inRange(Cell origin, Cell destination) const;
		int recovery(const BattleUnit& actor, const BattleUnit& target) const;
	};
	std::vector<BattleUnitId> itemTargets(const BattleUnit& actor, const Supply& row) const;
	void setSupplies(const ItemCatalog& catalog, const Inventory& bag);
	const std::vector<Supply>& supplies() const { return supplies_; }
	void updateInventory(Inventory& bag) const;
	// Allies N and enemies M on a board built from a verified battle map definition.
	static BattleSession makeEncounter(
		const std::vector<BattleParticipant>& allies,
		const std::vector<BattleParticipant>& enemies,
		const BattleMapDefinition& map,
		std::uint64_t battleRandomSeed, bool training = false);

	BattlePhase phase() const noexcept { return phase_; }
	int round() const noexcept { return round_; }
	const BattleBoard& board() const noexcept { return board_; }
	const std::vector<BattleUnit>& units() const noexcept { return units_; }
	const std::string& mapId() const noexcept { return mapId_; }
	std::uint64_t battleRandomSeed() const noexcept { return battleRandomSeed_; }
	BattleUnit* unit(BattleUnitId id);
	const BattleUnit* unit(BattleUnitId id) const;

	void beginBattle();
	const BattleTactics& tactics() const noexcept { return tactics_; }
	void setTrainingRules(std::shared_ptr<const BattleRules> rules, int criticalPercent, bool useElements);
	void setTrainingRoll(TrainingRoll roll) { tactics_.training = roll; }
	bool selectAlly(BattleUnitId id);
	bool undoMove();
	BattleUnitId activeId() const noexcept { return activeId_; }
	bool living(Team team) const;
	std::vector<std::string> defeatedEnemies() const;

	// AI may plan farther ahead. Commands always use the current movement allowance.
	MoveReach moveReach(BattleUnitId id, std::optional<int> searchBudget = std::nullopt) const;
	const SkillDefinition* usableSkill(BattleUnitId id, const std::string& skillId,
		std::optional<Cell> from = std::nullopt) const;
	std::vector<BattleUnitId> attackTargets(BattleUnitId id, std::optional<Cell> from = std::nullopt) const;
	std::vector<BattleUnitId> skillTargets(BattleUnitId id, const std::string& skillId, std::optional<Cell> from = std::nullopt) const;

	// The direct target goes first if affected. Removal skips units with no eligible effects.
	std::vector<BattleUnitId> recipients(const BattleUnit& caster, const BattleUnit& target, const SkillDefinition& skill) const;
	CommandResult execute(const BattleCommand& command);

	// Throws on failure. Used by debugMode self-check.
	static void runSelfTests();

private:
	std::vector<Supply> supplies_;
	CommandResult executeItem(const ItemCommand& command);
	CommandResult executeMove(const MoveCommand& command);
	CommandResult endUnitTurn(BattleUnitId id, bool defend, Cell facing = {});
	CommandResult executeSkill(const SkillCommand& command);
	void startNextTurn(CommandResult& result);
	void afterCommand(CommandResult& result);
	void checkEnd(CommandResult& result);
	void setPhase(BattlePhase phase, CommandResult& result);
	void rebuildOccupancy();
	BattleUnit& requireLiving(BattleUnitId id, Team expected);

	struct MoveOrigin
	{
		Cell cell;
		std::string direction;
	};
	std::optional<MoveOrigin> moveOrigin_;
	BattleTactics tactics_;
	BattleBoard board_;
	std::vector<BattleUnit> units_;
	BattlePhase phase_ = BattlePhase::Starting;
	BattleUnitId activeId_ = 0;
	int round_ = 1;
	BattleUnitId nextId_ = 1;
	std::string mapId_;
	std::uint64_t battleRandomSeed_ = 0;
	std::mt19937_64 random_;
	bool roll(int basisPoints);
};
}
