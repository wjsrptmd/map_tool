#pragma once
#include "BattleTypes.hpp"

namespace maptool
{
struct SkillDefinition;
class BattleResolver
{
public:
	static int skillDamage(const BattleUnit& caster, const BattleUnit& recipient, const SkillDefinition& skill);
	static int physicalDamage(const BattleUnit& attacker, const BattleUnit& defender, std::int64_t skillPower = 0);
};
}
