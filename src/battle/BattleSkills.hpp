#pragma once
#include "BattleTypes.hpp"
#include <span>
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
	Cover
};

// Shared cost, range, and effect. Party members store only skill IDs.
// Display names are not part of this definition.
struct SkillDefinition
{
	const char* id = "";
	PrimaryStat primary = PrimaryStat::None;
	bool stamina = true;
	int cost = 0;
	int range = 1;
	SkillTarget target = SkillTarget::Enemy;
	SkillEffect effect = SkillEffect::Strike;
};

const SkillDefinition* findSkillDefinition(const std::string& id);
std::span<const SkillDefinition> allSkillDefinitions();
}
