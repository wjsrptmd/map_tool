#include "BattleResolver.hpp"
#include "BattleSkills.hpp"
#include <algorithm>
#include <limits>

namespace maptool
{
namespace
{
int primaryValue(const BattleUnit& unit, PrimaryStat stat)
{
	switch (stat)
	{
	case PrimaryStat::Strength: return unit.attributes.strength;
	case PrimaryStat::Agility: return unit.attributes.agility;
	case PrimaryStat::Vitality: return unit.attributes.vitality;
	case PrimaryStat::Endurance: return unit.attributes.endurance;
	case PrimaryStat::Intelligence: return unit.attributes.intelligence;
	case PrimaryStat::Willpower: return unit.attributes.willpower;
	case PrimaryStat::None: break;
	}
	return 0;
}
}

int BattleResolver::skillDamage(const BattleUnit& caster, const BattleUnit& recipient, const SkillDefinition& skill)
{
	const auto power = static_cast<std::int64_t>(primaryValue(caster, skill.primary)) + skill.power
		+ caster.attackBonus + recipient.exposed + (skill.usesHeart ? caster.attributes.heart : 0);
	if (skill.effect == SkillEffect::Spell)
		return static_cast<int>(std::clamp<std::int64_t>(caster.base.magic + power - recipient.base.resistance,
			1, (std::numeric_limits<int>::max)()));
	return physicalDamage(caster, recipient, power);
}

int BattleResolver::physicalDamage(const BattleUnit& attacker, const BattleUnit& defender, std::int64_t skillPower)
{
	return static_cast<int>(std::clamp<std::int64_t>(attacker.base.attack + skillPower - defender.base.defense,
		1, (std::numeric_limits<int>::max)()));
}
}
