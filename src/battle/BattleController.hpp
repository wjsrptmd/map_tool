#pragma once
#include "BattleAI.hpp"
#include "BattleMapPool.hpp"
#include "BattlePresentation.hpp"
#include "FieldBattle.hpp"
#include "BattleSession.hpp"
#include "BattleTypes.hpp"
#include "../manager/KeyManager.hpp"
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <random>
#include <string>
#include <vector>

namespace maptool
{
class BattleCharacterAssets;

class BattleController
{
public:
	enum class Outcome
	{
		None,
		Victory,
		Defeat
	};

	// Read-only preview. Game/Story commit the reward once, after returning from the battle.
	struct Reward
	{
		struct Bar { int level, from, to, threshold; };
		struct Progress { int level, exp, threshold; std::int64_t earned; float flash; };
		BattleUnitId unit;
		std::vector<Bar> bars;
		std::int64_t total = 0;
		float duration = 0.f;
		Progress at(float seconds) const;
	};
	const std::vector<Reward>& rewards() const { return rewards_; }
	float rewardTime() const { return rewardTime_; }
	bool countingRewards() const { return rewardTime_ < rewardEnd_; }
	const VictoryLoot& victoryLoot() const { return loot_; }
	void usePartyResources(const ItemCatalog& catalog, const Inventory& bag, const std::string& keyItem);
	void commitVictoryLoot(Inventory& bag) const;

	explicit BattleController(BattleCharacterAssets& assets);

	void startTraining(std::shared_ptr<const BattleMapDefinition> map, BattleSession session);
	bool replayTrainingAction();
	void setTrainingRoll(TrainingRoll roll)
	{
		session_.setTrainingRoll(roll);
		if (pendingSession_) pendingSession_->setTrainingRoll(roll);
	}
	void startEncounter(
		const std::vector<BattleParticipant>& allies,
		const std::vector<BattleParticipant>& enemies);
	void startEncounterWithSeed(
		const std::vector<BattleParticipant>& allies,
		const std::vector<BattleParticipant>& enemies,
		std::uint64_t encounterSeed, const std::string& arena = {},
		std::shared_ptr<const BattleMapDefinition> fieldMap = {});
	void startFieldEncounter(
		const std::vector<BattleParticipant>& allies,
		const std::vector<BattleParticipant>& enemies,
		BattleMapDefinition definition,
		Cell fieldOrigin,
		Cell allyCell,
		Cell enemyCell);
	const std::optional<Cell>& fieldOrigin() const noexcept { return fieldOrigin_; }
	bool active() const noexcept { return active_; }
	Outcome outcome() const noexcept { return outcome_; }
	const std::vector<std::string>& encounterEnemyInstanceIds() const noexcept { return encounterEnemyInstanceIds_; }
	void leave();
	void runAnimationSelfTests(const std::string& lead, const std::string& opponent);
	void setOpening(const BattleOpening& opening);
	const BattleOpening& opening() const noexcept { return opening_; }
	OpeningCue takeOpeningCue() noexcept;

	void update(float deltaSeconds, KeyManager& keys);
	void setSoundPlayer(std::function<void(const BattleSound&)> play) { playSound_ = std::move(play); }
	void hoverCell(std::optional<Cell> cell);
	void clickCell(std::optional<Cell> cell, bool primary);
	void finishResults();
	bool focusCommand(BattleMenuAction action);
	void selectCommand(BattleMenuAction action);
	void selectSkill(std::size_t index);
	bool choosingList() const noexcept
	{
		return inputState_ == BattleInputState::ChoosingSkill || inputState_ == BattleInputState::ChoosingItem;
	}
	std::size_t choiceCount() const;
	void selectChoice(std::size_t index);
	void moveChoice(int delta);
	float entryRemaining() const noexcept { return entryRemaining_; }
	BattleInputState inputState() const noexcept { return inputState_; }
	BattleSession& session() noexcept { return session_; }
	const BattleSession& session() const noexcept { return session_; }
	const BattleMapDefinition& mapDefinition() const;
	const BattlePresentation& presentation() const noexcept { return presentation_; }

	Cell cursor() const noexcept { return cursor_; }
	Cell cameraCell() const noexcept { return focus_; }
	std::optional<BattleUnitId> selected() const noexcept { return selected_; }
	const MoveReach& moveTiles() const noexcept { return moveTiles_; }
	const std::vector<BattleUnitId>& attackTargetIds() const noexcept { return attackTargetIds_; }
	BattleMenuAction menuAction() const noexcept { return menuAction_; }
	std::size_t choiceIndex() const noexcept { return choiceIndex_; }
	const BattleUnit* selectedUnit() const;
	bool canCancelCommand() const { return opening_.skill.empty(); }
	const SkillDefinition* targetingSkill() const;
	const BattleSession::Supply* targetingItem() const;
	Cell facing() const noexcept { return facing_; }
	const BattleUnit* targetUnit() const;
	bool actionAvailable(BattleMenuAction action) const;
	bool skillAvailable(const std::string& skillId) const;
	std::string contextText() const;
	std::string oddsText() const;
	std::vector<BattleUnitId> elementTargets() const;
	std::vector<BattleUnitId> statusTargets() const;
	std::set<std::pair<BattleUnitId, std::string>> previewTraits() const;

private:
	BattleOpening opening_;
	OpeningCue openingCue_ = OpeningCue::None;
	bool castingOpening_ = false;
	void moveCursor(Cell step);
	void onInteract();
	bool chooseAlly(BattleUnitId id);
	void cycleAlly();
	void onCancel();
	void clearSelection();
	void prepareRewards();
	// Keep a battle-local snapshot for the result screen. Training and replays have none.
	struct Campaign
	{
		ItemCatalog catalog;
		Inventory bag;
		std::string keyItem;
	};
	std::optional<Campaign> campaign_;
	VictoryLoot loot_;
	// Story battles use fixed combat seeds. Loot varies without consuming combat or map rolls.
	std::mt19937_64 lootRng_{ std::random_device{}() };
	std::vector<Reward> rewards_;
	float rewardTime_ = 0.f, rewardEnd_ = 0.f;
	void actOnTarget(Cell cell);
	void moveTo(Cell cell);
	void chooseTarget(std::string skillId);
	void executeAction(const BattleCommand& command);
	bool beginMovement(const MoveCommand& command, const MoveReach& reach);
	void beginAnimating(BattleSession next, const CommandResult& result);
	void finishAnimating();
	void tickEnemy();
	bool isPlayerTurn() const noexcept;
	void beginSession(BattleSession session);
	void updateEntry(float deltaSeconds);
	std::uint64_t nextEncounterSeed();

	BattleCharacterAssets& assets_;
	BattlePresentation presentation_;
	std::function<void(const BattleSound&)> playSound_;
	std::optional<BattleMapPool> mapPool_;
	std::shared_ptr<const BattleMapDefinition> selectedMap_;
	std::optional<Cell> fieldOrigin_;
	std::uint64_t encounterSeed_ = 0;
	std::uint64_t mapSelectionSeed_ = 0;
	std::uint64_t battleRandomSeed_ = 0;
	std::uint64_t encounterCounter_ = 0;
	std::mt19937_64 seedRng_{ std::random_device{}() };

	bool active_ = false;
	Outcome outcome_ = Outcome::None;
	std::vector<std::string> encounterEnemyInstanceIds_;
	BattleSession session_;
	struct RecordedAction { BattleSession before; BattleCommand command; };
	std::optional<RecordedAction> lastAction_;
	BattleInputState inputState_ = BattleInputState::FreeCursor;
	Cell cursor_;
	Cell facing_;
	Cell focus_;
	std::optional<BattleUnitId> selected_;
	std::vector<Cell> movementPath_;
	std::optional<BattleSession> pendingSession_;
	std::optional<BattleUnitId> movingUnit_;
	float entryRemaining_ = 0.f;
	float animationElapsed_ = 0.f;
	float animationDuration_ = 0.f;
	MoveReach moveTiles_;
	std::vector<BattleUnitId> attackTargetIds_;
	BattleMenuAction menuAction_ = BattleMenuAction::Attack;
	std::size_t choiceIndex_ = 0;
	std::string commandSkill_;
	bool showingDefend_ = false;
	float enemyThinkTimer_ = 0.f;
};
}
