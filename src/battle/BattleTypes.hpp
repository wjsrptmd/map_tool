#pragma once
#include "../manager/MapManger.hpp"
#include <cstdint>
#include <optional>
#include <string>
#include <variant>
#include <vector>

namespace maptool
{
using BattleUnitId = std::uint32_t;

enum class Team
{
	Player,
	Enemy
};

enum class UnitTurnState
{
	Ready,
	Moved,
	Acted,
	Defeated
};

enum class BattlePhase
{
	Starting,
	PlayerPhase,
	EnemyPhase,
	Victory,
	Defeat,
	Finished
};

enum class BattleInputState
{
	FreeCursor,
	UnitSelected,
	ChoosingMove,
	UnitCommand,
	ChoosingTarget,
	ConfirmingAction,
	Animating,
	EnemyThinking,
	BattleEnded
};

enum class BattleEventType
{
	Moved,
	Damaged,
	Defeated,
	Waited,
	PhaseChanged,
	BattleWon,
	BattleLost
};

struct BattleStats
{
	int maxHp = 1;
	int maxMp = 0;
	int attack = 1;
	int defense = 0;
	int magic = 0;
	int resistance = 0;
	int speed = 1;
	int move = 3;
	int jump = 0;
};

// One ally or enemy entering a battle. Field enemies keep instanceId for return handling.
struct BattleParticipant
{
	std::string actorDefinitionId;
	std::string instanceId;
};

struct BattleUnit
{
	BattleUnitId id = 0;
	std::string instanceId;
	std::string actorDefinitionId;
	std::string combatDefinitionId;
	Team team = Team::Player;
	Cell cell;
	std::string direction = "down";
	BattleStats base;
	int hp = 1;
	int mp = 0;
	UnitTurnState turnState = UnitTurnState::Ready;
};

struct BattleCell
{
	bool enterable = true;
	int moveCost = 1;
	int elevation = 0;
	int avoidBonus = 0;
	std::uint8_t movementEdges = allMovementEdges;
	// Empty when the cell is not a slope. Otherwise logical direction toward the connected neighbor.
	std::string slopeDirection;
	std::optional<BattleUnitId> occupant;
};

struct BattleEvent
{
	BattleEventType type = BattleEventType::Waited;
	BattleUnitId source = 0;
	std::optional<BattleUnitId> target;
	int value = 0;
	Cell cell;
};

struct PendingTurn
{
	BattleUnitId unit = 0;
	Cell origin;
	std::string originalDirection = "down";
	std::vector<Cell> selectedPath;
};

struct MoveCommand
{
	BattleUnitId unit = 0;
	Cell destination;
};

struct AttackCommand
{
	BattleUnitId attacker = 0;
	BattleUnitId target = 0;
};

struct WaitCommand
{
	BattleUnitId unit = 0;
};

using BattleCommand = std::variant<MoveCommand, AttackCommand, WaitCommand>;

struct CommandResult
{
	bool ok = false;
	std::string error;
	std::vector<BattleEvent> events;
};

inline int manhattan(Cell a, Cell b) noexcept
{
	const int dx = a.x < b.x ? b.x - a.x : a.x - b.x;
	const int dy = a.y < b.y ? b.y - a.y : a.y - b.y;
	return dx + dy;
}

inline const char* teamName(Team team) noexcept
{
	return team == Team::Player ? "player" : "enemy";
}
}
