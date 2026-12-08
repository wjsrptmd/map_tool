#pragma once
#include "BattleTypes.hpp"

namespace maptool
{
class BattleResolver
{
public:
	static int physicalDamage(const BattleUnit& attacker, const BattleUnit& defender, int skillPower = 0);
};
}
