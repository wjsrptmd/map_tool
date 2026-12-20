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

enum class Projectile { None, Fire, Star };

// An optional first-turn instruction from the encounter definition.
struct BattleOpening
{
	std::string actor;
	std::string skill;
	std::string replacement;
	std::string hint;
};

enum class OpeningCue { None, Cast, AfterCast };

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
	int agility = 1;
	int move = 3;
	int jump = 0;
	std::string basicAttack = "basic_melee";
};

// Kept on the unit for later growth. Resource maxima come from the party profile.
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
	int heart = 0;
};

// Optional overrides to the encounter defaults for an ally.
struct BattleCombatProfile
{
	std::string classId;
	CombatAttributes attributes;
	int hp = 1;
	int maxHp = 1;
	int mp = 0;
	int mpRegen = 0;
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
	// Only populated when the unit has a corresponding field actor.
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
	int mp = 0;
	int mpRegen = 0;
	std::vector<std::string> skills;
	// Ally protected until this unit's next phase. One incoming attack, no extra MP.
	std::optional<BattleUnitId> coverAlly;
	bool defending = false;
	int attackBonus = 0; // Next offensive action.
	int exposed = 0;     // Next incoming hit.
	int moveBonus = 0;   // Until the unit finishes its next action.
	int movement() const noexcept
	{
		const std::int64_t value = static_cast<std::int64_t>(base.move) + moveBonus;
		return value < 0 ? 0 : value > INT32_MAX ? INT32_MAX : static_cast<int>(value);
	}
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
	Projectile projectile = Projectile::None;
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
