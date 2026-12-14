#pragma once
#include "BattleTypes.hpp"

namespace maptool
{
class BattleResolver
{
public:
	static int physicalDamage(const BattleUnit& attacker, const BattleUnit& defender, std::int64_t skillPower = 0);
};
}
