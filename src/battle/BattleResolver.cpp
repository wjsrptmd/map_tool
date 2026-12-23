#include "BattleResolver.hpp"
#include "BattleSkills.hpp"
#include "BattleBoard.hpp"
#include "BattleTargeting.hpp"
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

Cell BattleResolver::straightMove(const std::vector<Cell>& path)
{
	if (path.size() < 2) return {};
	const Cell delta = path.back() - path.front();
	if ((delta.x && delta.y) || static_cast<std::size_t>(manhattan({}, delta)) != path.size() - 1) return {};
	return delta;
}

AttackForecast BattleResolver::forecast(const BattleBoard& board, const BattleTactics& rules,
	const BattleUnit& attacker, const BattleUnit& recipient, const SkillDefinition& skill)
{
	AttackForecast hit;
	const bool basic = skill.id == attacker.base.basicAttack;
	int bonus = 0;
	bool counterAllowed = true;
	if (skill.effect == SkillEffect::Strike)
	{
		const Cell facing = facingStep(recipient.direction);
		const Cell incoming = attacker.cell - recipient.cell;
		const int dot = incoming.x * facing.x + incoming.y * facing.y;
		hit.rear = dot < 0 && (rules.rearBonus || !rules.counterFromRear);
		hit.flank = dot == 0 && rules.sideBonus;
		counterAllowed = dot >= 0 || rules.counterFromRear;
		hit.highGround = rules.highGroundBonus && board.at(attacker.cell).elevation > board.at(recipient.cell).elevation;
		const Cell run = attacker.dashVector;
		hit.dash = basic && rules.dashSteps > 0 && rules.dashBonus > 0 && manhattan({}, incoming) == 1
			&& -incoming.x * run.x - incoming.y * run.y >= rules.dashSteps;
		bonus = (hit.rear ? rules.rearBonus : hit.flank ? rules.sideBonus : 0)
			+ (hit.highGround ? rules.highGroundBonus : 0) + (hit.dash ? rules.dashBonus : 0);
	}
	const auto guarded = [](int amount, bool defend) {
		return defend ? amount / 2 + amount % 2 : amount;
	};
	const std::int64_t raw = skillDamage(attacker, recipient, skill);
	const auto scaled = std::min<std::int64_t>((raw * (100 + bonus) + 50) / 100, INT32_MAX);
	hit.damage = guarded(static_cast<int>(scaled), recipient.defending);
	if (basic && counterAllowed && BattleTargeting::canCounter(attacker.cell, recipient, recipient.hp - hit.damage))
		hit.counter = guarded(physicalDamage(recipient, attacker), attacker.defending);
	return hit;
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
