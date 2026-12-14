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
	UnitCommand,
	ChoosingSkill,
	ChoosingTarget,
	Animating,
	EnemyThinking,
	BattleEnded
};

enum class BattleMenuAction
{
	Attack,
	Skill,
	Defend
};

enum class BattleEventType
{
	Moved,
	Damaged,
	Defeated,
	Waited,
	Defended,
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
	int maxSt = 0;
};

// Kept on the unit for later growth. Resource maxima still come from party.json, not from these values.
enum class PrimaryStat
{
	None,
	Strength,
	Agility,
	Vitality,
	Endurance,
	Intelligence,
	Willpower
};

struct CombatAttributes
{
	int strength = 0;
	int agility = 0;
	int vitality = 0;
	int endurance = 0;
	int intelligence = 0;
	int willpower = 0;
};

// Present when party.json listed this ally as a character object. Absent for a plain character ID.
struct BattleCombatProfile
{
	std::string classId;
	CombatAttributes attributes;
	int hp = 1;
	int maxHp = 1;
	int st = 0;
	int maxSt = 0;
	int stRegen = 0;
	int mp = 0;
	int maxMp = 0;
	std::vector<std::string> skills;
};

// One ally or enemy entering a battle. Field enemies keep instanceId for return handling.
struct BattleParticipant
{
	std::string actorDefinitionId;
	std::string instanceId;
	std::optional<BattleCombatProfile> profile;
};

struct BattleUnit
{
	BattleUnitId id = 0;
	std::string instanceId;
	std::string actorDefinitionId;
	std::string combatDefinitionId;
	std::string classId;
	Team team = Team::Player;
	Cell cell;
	std::string direction = "down";
	BattleStats base;
	CombatAttributes attributes;
	int hp = 1;
	int st = 0;
	int stRegen = 0;
	int mp = 0;
	std::vector<std::string> skills;
	// Ally protected until this unit's next phase. One incoming attack, no extra ST.
	std::optional<BattleUnitId> coverAlly;
	bool defending = false;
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

struct DefendCommand
{
	BattleUnitId unit = 0;
};

// Confirmed skill. Cost and effect come from the shared definition. The caster must own skillId.
struct SkillCommand
{
	BattleUnitId caster = 0;
	BattleUnitId target = 0;
	std::string skillId;
};

using BattleCommand = std::variant<MoveCommand, AttackCommand, WaitCommand, SkillCommand, DefendCommand>;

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

inline bool coversAlly(const BattleUnit& guard, const BattleUnit& ally) noexcept
{
	return guard.coverAlly == ally.id && guard.turnState != UnitTurnState::Defeated
		&& ally.turnState != UnitTurnState::Defeated && manhattan(guard.cell, ally.cell) == 1;
}

inline const char* battleDirection(Cell step) noexcept
{
	if (step.x > 0) return "right";
	if (step.x < 0) return "left";
	return step.y < 0 ? "up" : "down";
}

inline const char* teamName(Team team) noexcept
{
	return team == Team::Player ? "player" : "enemy";
}
}
