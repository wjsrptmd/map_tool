#pragma once
#include "../model/Growth.hpp"
#include "../model/Inventory.hpp"
#include "../manager/MapManger.hpp"
#include <array>
#include <cstdint>
#include <cstdlib>
#include <memory>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <variant>
#include <vector>

namespace maptool
{
using BattleUnitId = std::uint32_t;

enum class AttackMode { Melee, Projectile, Instant };
struct AttackVisual;

// Delivery and timing are independent of the skill's damage or support rule.
struct AttackMotion
{
	AttackMode mode = AttackMode::Melee;
	float cast = -1.f; // Negative internally selects the melee animation's contact frame.
	float travel = 0.f;
	float arcHeight = 0.f;
	float acceleration = 0.f;
	std::shared_ptr<const AttackVisual> visual;
	std::optional<Cell> launchDelta; // Full tile delta to the selected target before cover. Empty uses the hand.
	float impactScale = 1.f;
	bool impactPerTarget = false;
};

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

struct BattleRules;
enum class TrainingRoll { Natural, Hit, Miss, Critical };

struct BattleTactics
{
	bool teamTurns = false;
	int sideBonus = 0;
	int rearBonus = 0;
	int highGroundBonus = 0;
	int dashSteps = 0;
	int dashBonus = 0;
	bool counterFromRear = true;
	int countersPerRound = 1;
	std::shared_ptr<const BattleRules> rules;
	std::optional<TrainingRoll> training;
	int trainingCriticalPercent = 150;
	bool useElements = false;
};

enum class UnitTurnState
{
	Ready,
	Moved,
	Sleeping, // A teammate can still restore this action before the side ends.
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
	ChoosingMove,
	ChoosingSkill,
	ChoosingItem,
	ChoosingTarget,
	ChoosingFacing,
	Animating,
	EnemyThinking,
	BattleEnded
};

enum class BattleMenuAction
{
	Move,
	Attack,
	Skill,
	Item,
	Defend
};

enum class BattleEventType
{
	Moved,
	Damaged,
	Missed,
	Healed,
	ItemHp,
	ItemMp,
	Applied,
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
	std::string basicAttack;
	int evasion = 0, critical = 0, statusResistance = 0; // Equipment, in percentage points.
};

// Legacy skills use a primary stat. Derived combat stats already include it.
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
	int ward = 0;
	int investedAgility = 0;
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
	CharacterGrowth growth;
	EquipmentBonuses gear;
};

// One ally or enemy entering a battle. Field enemies keep instanceId for return handling.
struct BattleParticipant
{
	std::string actorDefinitionId;
	std::string instanceId;
	std::optional<BattleCombatProfile> profile;
	std::set<std::string> traitFlags;
	std::optional<BattleStats> enemyStats;
};

struct EquippedTrait
{
	std::string id;
	std::string source;
	int used = 0;
	std::string origin;
	int level = 1;
};

// Chance modifiers are percentage points. The preceding stats also accept percentages.
enum class BattleStat
{
	Attack, Defense, Magic, Resistance, Agility, Move,
	Accuracy, Evasion, Critical, CriticalResistance, StatusAccuracy, StatusResistance, Count
};

inline constexpr std::array<const char*, static_cast<std::size_t>(BattleStat::Count)> battleStatKeys{
	"attack", "defense", "magic", "resistance", "agility", "move",
	"accuracy", "evasion", "critical", "criticalResistance", "statusAccuracy", "statusResistance"
};

struct StatModifier
{
	int flat = 0;
	int percent = 0;
};

struct StatusEffect
{
	int turns = 1;
	int damagePerTurn = 0;
	int movePenalty = 0;
	bool skip = false;
	bool silence = false;
	std::map<BattleStat, StatModifier> modifiers;
	int stacks = 1, maxStacks = 1;
	bool beneficial = false;
	bool removable = true;
	int removalPriority = 0;
	bool immobilize = false;
};

struct EffectRemoval
{
	enum class Source { Status, Empower, Expose, Haste, Slow };
	std::string tag;
	int stacks = 1, remaining = 0;
	Source source = Source::Status;
};

struct StatusModifiers
{
	std::map<std::string, int> accuracy, resistance;
};

struct BattleUnit
{
	BattleUnitId id = 0;
	// Only populated when the unit has a corresponding field actor.
	std::string instanceId;
	std::string actorDefinitionId;
	std::string combatDefinitionId;
	std::string element;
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
	std::vector<EquippedTrait> traits;
	std::string entryAnimation = "battle_enter";
	// Ally protected until this unit's next phase. One incoming attack, no extra MP.
	std::optional<BattleUnitId> coverAlly;
	bool defending = false;
	int shield = 0; // Battle-local absorption; only the stronger shield is kept.
	int shieldTurns = 0;
	void absorb(int amount)
	{
		shield -= amount;
		if (!shield) shieldTurns = 0;
	}
	int countersUsed = 0; // Legacy packs only.
	int traitMove = 0, rangeBonus = 0, magicBonus = 0, evasionBonus = 0, criticalDamageBonus = 0;
	StatusModifiers statusModifiers;
	std::map<std::string, StatusEffect> statuses;
	bool skipsTurn() const noexcept
	{
		for (const auto& [id, effect] : statuses) if (effect.skip) return true;
		return false;
	}
	bool silenced() const noexcept
	{
		for (const auto& [id, effect] : statuses) if (effect.silence) return true;
		return false;
	}
	bool passive = false;
	bool infiniteHp = false;
	int attackBonus = 0; // Next offensive action.
	int exposed = 0;     // Next incoming hit.
	int moveBonus = 0;   // Until the unit finishes its next action.
	CharacterGrowth growth;
	int stat(BattleStat key) const noexcept;
	int movement() const noexcept { return stat(BattleStat::Move); }
	// Straight displacement of the completed move, zero for a bent path.
	Cell dashVector{};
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
	bool critical = false;
	bool survived = false;
	enum class StatusResult { None, Applied, Resisted, Blocked, Tick, Cleansed, Dispelled } statusResult = StatusResult::None;
	std::string statusTag;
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

struct ItemCommand
{
	BattleUnitId unit = 0;
	std::string itemId;
	BattleUnitId target = 0;
};

struct WaitCommand
{
	BattleUnitId unit = 0;
};

struct DefendCommand
{
	BattleUnitId unit = 0;
	Cell facing{};
};

// Confirmed skill. Cost and effect come from the shared definition. The caster must own skillId.
struct SkillCommand
{
	BattleUnitId caster = 0;
	BattleUnitId target = 0;
	std::string skillId;
};

using BattleCommand = std::variant<MoveCommand, AttackCommand, WaitCommand, SkillCommand, ItemCommand, DefendCommand>;

struct CommandResult
{
	bool ok = false;
	std::string error;
	std::vector<BattleEvent> events;
	AttackMotion motion;
	bool dash = false;
	std::string skillId; // Resolved skill, including basic attacks and story replacements.
	std::string itemId; // Set only after a successful item use.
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
	if (std::abs(step.y) > std::abs(step.x)) return step.y < 0 ? "up" : "down";
	if (step.x > 0) return "right";
	if (step.x < 0) return "left";
	return step.y < 0 ? "up" : "down";
}

inline Cell facingStep(const std::string& direction) noexcept
{
	if (direction == "up") return { 0, -1 };
	if (direction == "down") return { 0, 1 };
	if (direction == "left") return { -1, 0 };
	return { 1, 0 };
}

inline const char* teamName(Team team) noexcept
{
	return team == Team::Player ? "player" : "enemy";
}
}
