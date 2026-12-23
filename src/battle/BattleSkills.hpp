#pragma once
#include "BattleTypes.hpp"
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
	Haste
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
	Projectile projectile = Projectile::None;
	bool usesHeart = false;
};

void withTestCombat(BattleStats allies, BattleStats enemies, const std::vector<SkillDefinition>& skills,
	const std::function<void()>& tests);
std::string skillEffectKey(SkillEffect effect);
void loadCombatConfig(const std::filesystem::path& file);
BattleTactics battleTactics();
BattleStats battleStatsFor(Team team, const std::string& actorId);
std::vector<std::string> combatSkillsFor(const std::string& actorId);
const SkillDefinition* findSkillDefinition(const std::string& id);
}
