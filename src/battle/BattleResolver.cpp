#include "BattleResolver.hpp"
#include <algorithm>
#include <limits>

namespace maptool
{
int BattleResolver::physicalDamage(const BattleUnit& attacker, const BattleUnit& defender, std::int64_t skillPower)
{
	return static_cast<int>(std::clamp<std::int64_t>(attacker.base.attack + skillPower - defender.base.defense,
		1, (std::numeric_limits<int>::max)()));
}
}
