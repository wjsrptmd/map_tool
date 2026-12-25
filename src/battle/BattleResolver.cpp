#include "BattleResolver.hpp"
#include "BattleSkills.hpp"
#include "BattleRules.hpp"
#include "BattleBoard.hpp"
#include "BattleTargeting.hpp"
#include <algorithm>
#include <limits>

namespace maptool
{
namespace
{
int elementalDamage(const BattleRules& rules, const BattleUnit& attacker, const BattleUnit& target,
	const SkillDefinition& skill, AttackForecast& hit)
{
	const auto& table = rules.elements;
	hit.attackElement = table.skillElement(skill.id);
	if (!hit.attackElement.empty())
	{
		hit.typePercent = table.effectiveness(hit.attackElement, target.element);
		if (hit.attackElement == attacker.element) hit.matchPercent = table.sameElement;
		const auto factor = [&](const BattleUnit& unit, bool attacking, std::vector<std::string>& active) {
			std::int64_t total = 100;
			for (const auto& slot : unit.traits)
			{
				const auto& def = rules.traits.definitions.at(slot.id);
				if (def.trigger != TraitTrigger::Element || def.element != hit.attackElement) continue;
				const int delta = attacking ? def.dealtPercent : def.receivedPercent;
				if (!delta) continue;
				total += delta;
				active.push_back(slot.id);
			}
			return static_cast<int>(std::clamp<std::int64_t>(total, table.traitMin, table.traitMax));
		};
		hit.dealtPercent = factor(attacker, true, hit.attackTraits);
		hit.receivedPercent = factor(target, false, hit.defenseTraits);
	}
	// Five integer percentages, rounded once. Split before the final two factors
	// to avoid overflowing even at INT32_MAX damage and the largest allowed bonuses.
	constexpr std::int64_t denominator = 10000000000LL;
	const auto base = std::int64_t(hit.beforeBonuses) * (100 + hit.bonusPercent) * hit.matchPercent * hit.typePercent;
	const auto traits = hit.dealtPercent * hit.receivedPercent;
	const auto damage = (base / denominator) * traits + ((base % denominator) * traits + denominator / 2) / denominator;
	return static_cast<int>(std::clamp<std::int64_t>(damage, rules.minimum, INT32_MAX));
}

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
		hit.rear = dot < 0 && (rules.rules || rules.rearBonus || !rules.counterFromRear);
		hit.flank = dot == 0 && (rules.rules || rules.sideBonus);
		counterAllowed = dot >= 0 || rules.counterFromRear;
		hit.highGround = rules.highGroundBonus && board.at(attacker.cell).elevation > board.at(recipient.cell).elevation;
		const Cell run = attacker.dashVector;
		hit.dash = basic && rules.dashSteps > 0 && rules.dashBonus > 0 && manhattan({}, incoming) == 1
			&& -incoming.x * run.x - incoming.y * run.y >= rules.dashSteps;
		bonus = (hit.rear ? rules.rearBonus : hit.flank ? rules.sideBonus : 0)
			+ (hit.highGround ? rules.highGroundBonus : 0) + (hit.dash ? rules.dashBonus : 0);
	}
	const auto* balance = rules.rules.get();
	int critScale = rules.trainingCriticalPercent;
	int guard = 50;
	int floor = 1;
	if (balance)
	{
		const auto& from = balance->profile(attacker.actorDefinitionId);
		const auto& to = balance->profile(recipient.actorDefinitionId);
		const auto action = balance->skill(skill);
		const bool magic = skill.effect == SkillEffect::Spell;
		hit.immune = magic ? to.magicImmune : to.physicalImmune;
		if (hit.immune)
		{
			hit.hitPercent = 0;
			return hit;
		}
		auto traits = balance->traits.evaluate(TraitTrigger::Attack, attacker, recipient, skill,
			hit.rear, hit.flank, hit.highGround, hit.dash);
		hit.attackTraits = std::move(traits.ids);
		const auto chance = [&](const BattleRules::Chance& c, std::int64_t delta) {
			const int facing = hit.rear ? c.rear : hit.flank ? c.side : 0;
			return static_cast<int>(std::clamp<std::int64_t>(c.base + delta + facing, c.minimum, c.maximum));
		};
		const auto agility = std::int64_t(attacker.attributes.agility) - recipient.attributes.agility;
		if (balance->rolls && !action.alwaysHit)
			hit.hitPercent = chance(balance->hit, agility * balance->agility + from.accuracy + action.accuracy - to.evasion + traits.accuracy);
		if (balance->rolls && action.canCrit)
			hit.criticalPercent = chance(balance->critical, from.critical + action.critical - to.criticalResistance + traits.critical);
		floor = balance->minimum;
		guard = balance->guardPercent;
		critScale = balance->criticalPercent;
		const auto attack = magic ? attacker.base.magic : attacker.base.attack;
		const auto defense = magic ? recipient.base.resistance : recipient.base.defense;
		// The derived stat already includes STR or INT. Do not add legacy primary a second time.
		const auto raw = std::int64_t(attack) + action.power + traits.power + attacker.attackBonus + recipient.exposed
			+ std::int64_t(attacker.attributes.heart) * action.heartScale - defense;
		hit.beforeBonuses = static_cast<int>(std::clamp<std::int64_t>(raw, floor, INT32_MAX));
	}
	else hit.beforeBonuses = skillDamage(attacker, recipient, skill);
	if (attacker.team == Team::Player && rules.training && *rules.training != TrainingRoll::Natural)
	{
		hit.hitPercent = *rules.training == TrainingRoll::Miss ? 0 : 100;
		hit.criticalPercent = *rules.training == TrainingRoll::Critical ? 100 : 0;
	}

	const auto guarded = [guard](int amount, bool defend) {
		return defend ? static_cast<int>((std::int64_t(amount) * guard + 99) / 100) : amount;
	};
	const auto scale = [](int amount, int percent) {
		return static_cast<int>(std::min<std::int64_t>((std::int64_t(amount) * percent + 50) / 100, INT32_MAX));
	};
	hit.bonusPercent = bonus;
	const auto normal = balance && rules.useElements && (skill.effect == SkillEffect::Spell || skill.effect == SkillEffect::Strike)
		? elementalDamage(*balance, attacker, recipient, skill, hit) : scale(hit.beforeBonuses, 100 + bonus);
	hit.damage = guarded(normal, recipient.defending);
	hit.criticalDamage = guarded(scale(normal, critScale), recipient.defending);
	const bool canCounter = basic && counterAllowed && BattleTargeting::canCounter(attacker.cell, recipient, recipient.hp)
		&& !(balance && balance->profile(attacker.actorDefinitionId).physicalImmune);
	const int counter = canCounter ? guarded(std::max(floor, physicalDamage(recipient, attacker)), attacker.defending) : 0;
	if (counter && !skill.statusTag.empty())
	{
		const auto effect = status(rules, attacker, recipient, skill);
		if (effect.effect.skip) hit.counterChance -= effect.percent;
	}
	const auto preventDeath = [&](const BattleUnit& victim, const BattleUnit& source, int& amount, std::string& save) {
		if (!balance || victim.infiniteHp || amount < victim.hp || victim.hp <= 0) return;
		const auto effects = balance->traits.evaluate(TraitTrigger::Lethal, victim, source, skill);
		if (effects.ids.empty()) return;
		save = effects.ids.front();
		amount = victim.hp - 1;
	};
	const auto outcome = [&](int& damage, int weight, std::string& save, std::string& returnSave) {
		preventDeath(recipient, attacker, damage, save);
		if (!recipient.infiniteHp && damage >= recipient.hp)
		{
			hit.killBp += weight;
			return 0;
		}
		int returned = hit.counterChance ? counter : 0;
		if (returned)
		{
			hit.counterBp += weight;
			preventDeath(attacker, recipient, returned, returnSave);
		}
		return returned;
	};
	hit.counter = outcome(hit.damage, hit.normalBp(), hit.survival, hit.counterSurvival);
	hit.criticalCounter = outcome(hit.criticalDamage, hit.criticalBp(), hit.criticalSurvival, hit.criticalCounterSurvival);
	hit.counterBp = (hit.counterBp * hit.counterChance + 50) / 100;
	return hit;
}

int BattleResolver::healing(const BattleTactics& tactics, const BattleUnit& caster, const BattleUnit& target,
	const SkillDefinition& skill, std::vector<std::string>* traits)
{
	if (traits) traits->clear();
	std::int64_t amount = skill.power;
	if (tactics.rules)
	{
		const auto action = tactics.rules->skill(skill);
		auto effects = tactics.rules->traits.evaluate(TraitTrigger::Heal, caster, target, skill);
		amount = action.power + std::int64_t(caster.attributes.willpower) * action.healPerWil + effects.healing;
		if (traits) *traits = std::move(effects.ids);
	}
	return static_cast<int>(std::clamp<std::int64_t>(amount, 0, std::max(0, target.base.maxHp - target.hp)));
}

std::string BattleResolver::blockedBy(const BattleTactics& tactics, const BattleUnit& caster,
	const BattleUnit& target, const SkillDefinition& skill)
{
	if (!tactics.rules || skill.statusTag.empty()) return {};
	const auto match = tactics.rules->traits.evaluate(TraitTrigger::Status, target, caster, skill);
	return match.ids.empty() ? std::string{} : match.ids.front();
}

StatusForecast BattleResolver::status(const BattleTactics& tactics, const BattleUnit& caster,
	const BattleUnit& target, const SkillDefinition& skill)
{
	StatusForecast result;
	const auto& tag = skill.statusTag;
	if (tag.empty()) return result;
	// Legacy standalone effects still work in packs without a status table.
	result.enabled = skill.effect == SkillEffect::Skip || skill.effect == SkillEffect::Slow || skill.effect == SkillEffect::Expose;
	result.effect.skip = skill.effect == SkillEffect::Skip;
	if (tactics.rules)
	{
		const auto& definitions = tactics.rules->statuses;
		if (const auto it = definitions.find(tag); it != definitions.end())
		{
			result.enabled = true;
			result.base = it->second.chance;
			result.effect = it->second.effect;
		}
	}
	if (!result.enabled) return result;
	result.block = blockedBy(tactics, caster, target, skill);
	if (!result.block.empty()) return result;
	const auto modifier = [&](const BattleUnit& unit, bool attack, std::vector<std::string>& traits) {
		const auto& values = attack ? unit.statusModifiers.accuracy : unit.statusModifiers.resistance;
		int value = values.contains("*") ? values.at("*") : 0;
		if (values.contains(tag)) value += values.at(tag);
		if (tactics.rules)
			for (const auto& slot : unit.traits)
			{
				const auto& def = tactics.rules->traits.definitions.at(slot.id);
				if (def.trigger != TraitTrigger::StatusModifier || (!def.status.empty() && def.status != tag)) continue;
				const int delta = attack ? def.statusAccuracy : def.statusResistance;
				if (!delta) continue;
				traits.push_back(slot.id);
				value += delta;
			}
		return value;
	};
	result.accuracy = modifier(caster, true, result.casterTraits);
	result.resistance = modifier(target, false, result.targetTraits);
	result.percent = std::clamp(result.base + result.accuracy - result.resistance, 0, 100);
	if (caster.team == Team::Player && tactics.training && *tactics.training != TrainingRoll::Natural && result.percent)
		result.percent = *tactics.training == TrainingRoll::Miss ? 0 : 100;
	return result;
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
