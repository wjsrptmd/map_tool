#include "BattleSkills.hpp"

namespace maptool
{
namespace
{
const SkillDefinition skills[] = {
	{ "power_strike", PrimaryStat::Strength, true, 4, 1, SkillTarget::Enemy, SkillEffect::Strike },
	{ "cover", PrimaryStat::None, true, 3, 1, SkillTarget::Ally, SkillEffect::Cover },
	{ "fireball", PrimaryStat::Intelligence, false, 3, 3, SkillTarget::Enemy, SkillEffect::Spell },
};
}

const SkillDefinition* findSkillDefinition(const std::string& id)
{
	for (const SkillDefinition& skill : skills)
		if (id == skill.id) return &skill;
	return nullptr;
}

std::span<const SkillDefinition> allSkillDefinitions()
{
	return skills;
}
}
