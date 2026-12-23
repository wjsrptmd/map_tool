#pragma once
#include "BattleTypes.hpp"

namespace maptool
{
struct SkillDefinition;
class BattleBoard;

struct AttackForecast
{
	int damage = 0;
	int counter = 0;
	bool flank = false;
	bool rear = false;
	bool highGround = false;
	bool dash = false;
};
class BattleResolver
{
public:
	static Cell straightMove(const std::vector<Cell>& path);
	static AttackForecast forecast(const BattleBoard& board, const BattleTactics& rules,
		const BattleUnit& attacker, const BattleUnit& recipient, const SkillDefinition& skill);
	static int skillDamage(const BattleUnit& caster, const BattleUnit& recipient, const SkillDefinition& skill);
	static int physicalDamage(const BattleUnit& attacker, const BattleUnit& defender, std::int64_t skillPower = 0);
};
}
