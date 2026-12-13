#include "BattleSkills.hpp"

namespace maptool
{
const SkillDefinition* findSkillDefinition(const std::string& id)
{
	static const SkillDefinition skills[] = {
		{ "power_strike", "강타", PrimaryStat::Strength, true, 4, 1, SkillTarget::Enemy, SkillEffect::Strike },
		{ "cover", "엄호", PrimaryStat::None, true, 3, 1, SkillTarget::Ally, SkillEffect::Cover },
		{ "fireball", "화염구", PrimaryStat::Intelligence, false, 3, 3, SkillTarget::Enemy, SkillEffect::Spell },
	};
	for (const SkillDefinition& skill : skills)
		if (id == skill.id) return &skill;
	return nullptr;
}
}
