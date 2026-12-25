#pragma once
#include "BattleTypes.hpp"
#include <nlohmann/json.hpp>
#include <filesystem>
#include <functional>
#include <string>

namespace maptool
{
enum class SkillTarget
{
	Enemy,
	Ally
};

enum class SkillEffect
{
	Strike,
	Spell,
	Cover,
	Heal,
	Empower,
	Expose,
	Slow,
	Skip,
	Status,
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
	float sourceHeight = 44.f, targetHeight = 36.f;
	bool aboveBars = false;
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
};

// Level metadata belongs to the actor and skill ID, independent of its equipped slot.
struct SkillLevel
{
	int current = 1;
	int maximum = 5;
};

SkillLevel skillLevelFor(const std::string& actorId, const std::string& skillId);
struct SkillLoadout
{
	std::vector<std::string> learned;
	std::vector<std::string> equipped;
};
int maxEquippedSkills();
SkillLoadout readSkillLoadout(const nlohmann::json& row, const std::string& field);
void validateEquippedSkills(const std::vector<std::string>& learned, const std::vector<std::string>& equipped,
	const std::string& field);
void withTestCombat(BattleStats allies, BattleStats enemies, const std::vector<SkillDefinition>& skills,
	const nlohmann::json& characters, const std::function<void()>& tests);
std::string skillEffectKey(SkillEffect effect);
void loadCombatConfig(const std::filesystem::path& file);
BattleTactics battleTactics();
void overrideBattleStats(BattleStats& stats, const nlohmann::json& overrides, const std::string& field);
BattleStats battleStatsFor(Team team, const std::string& actorId);
std::vector<std::string> combatSkillsFor(const std::string& actorId);
const SkillDefinition* findSkillDefinition(const std::string& id);
void validateStatusSkills(const BattleRules& rules);
}
