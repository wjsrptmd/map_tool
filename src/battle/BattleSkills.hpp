#pragma once
#include "BattleTypes.hpp"
#include <nlohmann/json.hpp>
#include <array>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <string>

namespace maptool
{
enum class SkillTarget
{
	Enemy,
	Ally,      // Another ally.
	Friendly,  // Self or another ally.
	Self
};

enum class SkillEffect
{
	Strike,
	Spell,
	Cover,
	Heal,
	Shield,
	Empower,
	Expose,
	Slow,
	Skip,
	Status,
	Buff,
	Debuff,
	Cleanse,
	Dispel,
	Haste
};

enum class EffectPhase { Cast, Flight, Impact };
enum class EffectAnchor { Source, Moving, Target };

struct EffectLayer
{
	EffectPhase phase;
	EffectAnchor at;
	std::filesystem::path image;
	int frames = 1, columns = 1;
	int anchorX = 0, anchorY = 0;
	bool additive = false;
	bool orient = false;
	bool stretch = false;
};

struct AttackVisual
{
	std::vector<EffectLayer> layers;
	float duration = .38f;
	float lean = 0.f, bounce = 0.f;
	float lunge = .27f; // Tile distance added to a basic melee swing.
	float hitStop = 0.f;
	float sourceHeight = 44.f, targetHeight = 36.f;
	bool aboveBars = false;
};

struct BattleSound
{
	std::filesystem::path file;
	float volume = 100.f, at = 0.f; // Percent of effects mix, fraction of the chosen phase.
};

struct SkillSounds
{
	std::optional<BattleSound> cast, flight, impact;
};

struct BasicMeleeSounds
{
	std::optional<BattleSound> swing, hit;
	float hitLeadSeconds = 0.f; // Offset of the contact transient within the hit recording.
	bool useHitOnCritical = false;
};

struct BattleSounds
{
	std::map<std::string, BattleSound> entries;
	std::map<std::string, BattleSound> items;
	std::map<std::string, BasicMeleeSounds> basicMelee;
	std::map<std::string, SkillSounds> skills;
	std::optional<BattleSound> hit, critical, miss, immune, resisted, tick, castLead;
};

const BattleSounds& battleSounds();

struct DefeatVisual
{
	using Color = std::array<std::uint8_t, 3>;
	struct Glint { float x, y, start, radius; };
	std::optional<BattleSound> sound;
	float duration;
	Color color, highlight;
	int particleCount;
	float rise, spread, ringRadius, glow;
	std::vector<Glint> glints;
};

const DefeatVisual* enemyDefeatEffect();

struct RemovalRule
{
	bool ailments = true, debuffs = true;
	std::set<std::string> tags;
	int limit = 0, stacks = 0; // Per recipient and per effect respectively. Zero means all.
};

// Shared cost, range, and effect. Party members store only skill IDs.
// Display names are not part of this definition.
struct SkillDefinition
{
	std::string id;
	PrimaryStat primary = PrimaryStat::None;
	int cost = 0;
	int range = 1;
	SkillTarget target = SkillTarget::Enemy;
	SkillEffect effect = SkillEffect::Strike;
	int power = 0;
	bool canAttackAfterMove = true;
	AttackMotion motion;
	bool usesHeart = false;
	int radius = 0;
	std::string statusTag;
	RemovalRule removal;
	int powerBonus = 0;
	bool launchFromNextCell = false;
	int damagePercent = 100; // After defense, before the final elemental rounding.
	struct Ring { int damagePercent, statusChance; };
	std::vector<Ring> outerRings; // Index zero is one tile from the selected enemy.
	std::string descriptionKey;
	const Ring* ring(int distance) const noexcept
	{
		return distance > 0 && distance <= static_cast<int>(outerRings.size()) ? &outerRings[distance-1] : nullptr;
	}
	int minimumRange() const noexcept { return launchFromNextCell ? 2 : 1; }
	bool removesEffects() const { return effect == SkillEffect::Cleanse || effect == SkillEffect::Dispel; }
};

// Level metadata belongs to the actor and skill ID, independent of its equipped slot.
struct SkillLevel
{
	int current = 1;
	int maximum = 5;
};

SkillLevel skillLevelFor(const std::string& actorId, const std::string& skillId, const CharacterGrowth& growth = {});
const SkillDefinition* skillAtLevel(const std::string& id, int level);
const SkillDefinition* actorSkill(const std::string& actor, const std::string& id, const CharacterGrowth& growth);
int skillGrowthLimit(const std::string& id);
struct SkillLoadout
{
	std::vector<std::string> learned;
	std::vector<std::string> equipped;
};
int maxEquippedSkills();
SkillLoadout readSkillLoadout(const nlohmann::json& row, const std::string& field);
std::vector<std::string> restoreEquippedSkills(const std::string& actor, const std::vector<std::string>& learned,
	std::vector<std::string> equipped);
void validateEquippedSkills(const std::vector<std::string>& learned, const std::vector<std::string>& equipped,
	const std::string& field);
void withTestCombat(BattleStats allies, BattleStats enemies, const std::vector<SkillDefinition>& skills,
	const nlohmann::json& characters, const std::function<void()>& tests);
std::string skillEffectKey(SkillEffect effect);
void loadCombatConfig(const std::filesystem::path& file);
BattleTactics battleTactics();
std::shared_ptr<const AttackVisual> basicMeleeVisualFor(const std::string& actorId);
void overrideBattleStats(BattleStats& stats, const nlohmann::json& overrides, const std::string& field);
BattleStats battleStatsFor(Team team, const std::string& actorId);
std::vector<std::string> combatSkillsFor(const std::string& actorId);
const SkillDefinition* findSkillDefinition(const std::string& id);
void validateStatusSkills(const BattleRules& rules);
}
