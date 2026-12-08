#include "BattleResolver.hpp"
#include <algorithm>

namespace maptool
{
int BattleResolver::physicalDamage(const BattleUnit& attacker, const BattleUnit& defender, int skillPower)
{
	return std::max(1, attacker.base.attack + skillPower - defender.base.defense);
}
}
