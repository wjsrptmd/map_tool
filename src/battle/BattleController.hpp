#pragma once
#include "BattleAI.hpp"
#include "BattleSession.hpp"
#include "BattleTypes.hpp"
#include "../manager/KeyManager.hpp"
#include <optional>
#include <string>
#include <vector>

namespace maptool
{
// Phase-1 input state machine. Lives in Game until Field/Battle controllers are split out.
class BattleController
{
public:
	enum class Outcome
	{
		None,
		Victory,
		Defeat
	};

	void startEncounter(const std::string& playerActorId, const std::string& enemyActorId, const std::string& enemyInstanceId);
	bool active() const noexcept { return active_; }
	Outcome outcome() const noexcept { return outcome_; }
	const std::string& contactEnemyInstanceId() const noexcept { return contactEnemyInstanceId_; }
	void leave();

	void update(float deltaSeconds, KeyManager& keys);
	BattleInputState inputState() const noexcept { return inputState_; }
	BattleSession& session() noexcept { return session_; }
	const BattleSession& session() const noexcept { return session_; }

	Cell cursor() const noexcept { return cursor_; }
	std::optional<BattleUnitId> selected() const noexcept { return selected_; }
	const MoveReach& moveTiles() const noexcept { return moveTiles_; }
	const std::vector<BattleUnitId>& attackTargetIds() const noexcept { return attackTargetIds_; }
	int commandIndex() const noexcept { return commandIndex_; }
	const std::string& statusLine() const noexcept { return statusLine_; }
	const PendingTurn* pending() const noexcept { return pending_ ? &*pending_ : nullptr; }

private:
	void refreshStatus();
	void moveCursor(Cell step);
	void onInteract();
	void onCancel();
	void clearSelection();
	void beginAnimating(CommandResult result);
	void finishAnimating();
	void tickEnemy();
	bool isPlayerTurn() const noexcept;
	void beginSession(BattleSession session);

	bool active_ = false;
	Outcome outcome_ = Outcome::None;
	std::string contactEnemyInstanceId_;
	BattleSession session_;
	BattleInputState inputState_ = BattleInputState::FreeCursor;
	Cell cursor_;
	std::optional<BattleUnitId> selected_;
	std::optional<PendingTurn> pending_;
	MoveReach moveTiles_;
	std::vector<BattleUnitId> attackTargetIds_;
	int commandIndex_ = 0; // 0 attack, 1 wait
	CommandResult animating_;
	float animTimer_ = 0.f;
	std::string statusLine_;
};
}
