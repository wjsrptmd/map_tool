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
	const SkillDefinition& skill, int baseDamage, int damagePercent, AttackForecast& hit)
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
				const auto& def = rules.traits.definitionFor(slot);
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
	// Preserve hundredths until all six percentages have been applied. Split
	// before multiplying the last three factors (at most 500 cubed).
	constexpr std::int64_t denominator = 10000000000LL;
	const auto base = std::int64_t(baseDamage) * (100 + hit.bonusPercent) * hit.matchPercent * hit.typePercent;
	const auto factors = std::int64_t(hit.dealtPercent) * hit.receivedPercent * damagePercent;
	const auto hundredths = (base / denominator) * factors + (base % denominator) * factors / denominator;
	const auto damage = (hundredths + 50) / 100;
	return static_cast<int>(std::clamp<std::int64_t>(damage, rules.minimum, INT32_MAX));
}

int primaryValue(const BattleUnit& unit, PrimaryStat stat)
{
	switch (stat)
	{
	case PrimaryStat::Strength: return unit.attributes.strength;
	case PrimaryStat::Agility: return unit.stat(BattleStat::Agility);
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
	const BattleUnit& attacker, const BattleUnit& recipient, const SkillDefinition& skill, bool counterStrike,
	int distanceFromCenter)
{
	AttackForecast hit;
	const auto* ring = skill.ring(distanceFromCenter);
	const int damagePercent = ring ? ring->damagePercent : skill.damagePercent;
	const bool basic = skill.id == attacker.base.basicAttack;
	int bonus = 0;
	bool counterAllowed = true;
	if (!counterStrike && skill.effect == SkillEffect::Strike)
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
			hit.hitBp = 0;
			return hit;
		}
		auto traits = balance->traits.evaluate(TraitTrigger::Attack, attacker, recipient, skill,
			hit.rear, hit.flank, hit.highGround, hit.dash);
		hit.attackTraits = std::move(traits.ids);
		hit.traitDamagePercent = static_cast<int>(std::min<std::int64_t>(traits.damagePercent, INT32_MAX));
		const auto chance = [&](const BattleRules::Chance& c, std::int64_t delta) {
			const int facing = hit.rear ? c.rear : hit.flank ? c.side : 0;
			return static_cast<int>(std::clamp<std::int64_t>(c.base + delta + facing, c.minimum, c.maximum));
		};
		const auto agility = std::int64_t(attacker.stat(BattleStat::Agility));
		const auto difference = agility - recipient.stat(BattleStat::Agility);
		if (!counterStrike && balance->rolls && !action.alwaysHit)
		{
			const auto delta = traits.accuracy + from.accuracy + action.accuracy - to.evasion
				+ attacker.stat(BattleStat::Accuracy) - recipient.stat(BattleStat::Evasion);
			hit.hitBp = balance->revised ? 10000 - balance->evasionRate.basisPoints(-difference,-delta)
				: 100 * chance(balance->hit, difference * balance->agility + delta);
		}
		if (!counterStrike && balance->rolls && action.canCrit)
		{
			const auto delta = traits.critical + from.critical + action.critical - to.criticalResistance
				+ attacker.stat(BattleStat::Critical) - recipient.stat(BattleStat::CriticalResistance);
			hit.criticalRateBp = balance->revised ? balance->criticalRate.basisPoints(agility,delta)
				: 100 * chance(balance->critical, delta);
		}
		floor = balance->minimum;
		guard = balance->guardPercent;
		critScale = balance->revised
			? std::min(balance->criticalDamageCap, balance->criticalPercent + attacker.criticalDamageBonus)
			: balance->criticalPercent;
		const auto attack = attacker.stat(magic ? BattleStat::Magic : BattleStat::Attack);
		const auto defense = recipient.stat(magic ? BattleStat::Resistance : BattleStat::Defense);
		// The derived stat already includes STR or INT. Do not add legacy primary a second time.
		const auto raw = std::int64_t(attack) + action.power + traits.power + attacker.attackBonus + recipient.exposed
			+ std::int64_t(attacker.attributes.heart) * action.heartScale - defense;
		hit.beforeBonuses = static_cast<int>(std::clamp<std::int64_t>(raw, floor, INT32_MAX));
	}
	else hit.beforeBonuses = skillDamage(attacker, recipient, skill);
	if (!counterStrike && attacker.team == Team::Player && rules.training && *rules.training != TrainingRoll::Natural)
	{
		hit.hitBp = *rules.training == TrainingRoll::Miss ? 0 : 10000;
		hit.criticalRateBp = *rules.training == TrainingRoll::Critical ? 10000 : 0;
	}

	const auto guarded = [guard](int amount, bool defend) {
		return defend ? static_cast<int>((std::int64_t(amount) * guard + 99) / 100) : amount;
	};
	const auto scale = [](int amount, int percent) {
		return static_cast<int>(std::min<std::int64_t>((std::int64_t(amount) * percent + 50) / 100, INT32_MAX));
	};
	hit.bonusPercent = bonus;
	// Combine the active traits before rounding the extra damage up. A small
	// percentage still has an effect on low-level spells, even without elements.
	const auto extra = (std::int64_t(hit.beforeBonuses) * hit.traitDamagePercent + 99) / 100;
	const int boosted = static_cast<int>(std::min<std::int64_t>(INT32_MAX, hit.beforeBonuses + extra));
	const auto normal = balance && rules.useElements && (skill.effect == SkillEffect::Spell || skill.effect == SkillEffect::Strike)
		? elementalDamage(*balance, attacker, recipient, skill, boosted, damagePercent, hit)
		: static_cast<int>(std::clamp<std::int64_t>(
			(std::int64_t(boosted) * (100 + bonus) * damagePercent + 5000) / 10000, floor, INT32_MAX));
	hit.damage = guarded(normal, recipient.defending);
	hit.criticalDamage = guarded(scale(normal, critScale), recipient.defending);
	hit.absorbed = std::min(hit.damage,recipient.shield);
	hit.criticalAbsorbed = std::min(hit.criticalDamage,recipient.shield);
	hit.damage -= hit.absorbed;
	hit.criticalDamage -= hit.criticalAbsorbed;
	const bool revised = balance && balance->revised;
	int counter = 0;
	if (!counterStrike && revised && attacker.team != recipient.team && !recipient.skipsTurn()
		&& (hit.hitBp < 10000 || recipient.defending))
	{
		const auto* reply = actorSkill(recipient.actorDefinitionId,recipient.base.basicAttack,recipient.growth);
		if (reply && BattleTargeting::inAttackRange(recipient.cell,attacker.cell,*reply,recipient))
		{
			const auto response = forecast(board,rules,recipient,attacker,*reply,true);
			if (!response.immune)
			{
				hit.canReply = true;
				hit.evadeCounter = response.damage;
				hit.evadeCounterSurvival = response.survival;
				hit.counterBp = 10000 - hit.hitBp;
				if (recipient.defending)
				{
					counter = response.damage;
					hit.counterSurvival = hit.criticalCounterSurvival = response.survival;
				}
			}
		}
	}
	else if (!counterStrike && !revised && basic && counterAllowed && recipient.countersUsed < rules.countersPerRound
		&& BattleTargeting::canCounter(attacker.cell,recipient,recipient.hp)
		&& !(balance && balance->profile(attacker.actorDefinitionId).physicalImmune))
		counter = guarded(std::max(floor,physicalDamage(recipient,attacker)),attacker.defending);
	if ((counter || hit.canReply || !hit.counterSurvival.empty()) && !skill.statusTag.empty())
	{
		const auto effect = status(rules, attacker, recipient, skill, distanceFromCenter);
		if (effect.effect.skip) hit.counterChanceBp -= effect.chanceBp;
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
			returnSave.clear();
			return 0;
		}
		if (!hit.counterChanceBp) returnSave.clear();
		int returned = hit.counterChanceBp ? counter : 0;
		// A fully absorbed reply still consumes shield and counts as a reaction.
		if (returned || !returnSave.empty() || (hit.canReply && recipient.defending))
		{
			hit.counterBp += weight;
			if (!revised) preventDeath(attacker, recipient, returned, returnSave);
		}
		return returned;
	};
	hit.counter = outcome(hit.damage, hit.normalBp(), hit.survival, hit.counterSurvival);
	hit.criticalCounter = outcome(hit.criticalDamage, hit.criticalBp(), hit.criticalSurvival, hit.criticalCounterSurvival);
	hit.counterBp = (hit.counterBp * hit.counterChanceBp + 5000) / 10000;
	return hit;
}

int BattleResolver::shield(const BattleTactics& tactics, const BattleUnit& caster, const SkillDefinition& skill)
{
	if (!tactics.rules) return skill.power;
	return tactics.rules->skill(skill).shieldPower(caster);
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
		amount = action.healingPower(caster) + effects.healing;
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
	const BattleUnit& target, const SkillDefinition& skill, int distanceFromCenter)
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
	if (const auto* ring = skill.ring(distanceFromCenter); ring && ring->statusChance >= 0)
		result.base = ring->statusChance;
	if (const auto old = target.statuses.find(tag); old != target.statuses.end())
		result.effect.stacks = std::min(result.effect.maxStacks, old->second.stacks + 1);
	if (result.effect.beneficial)
	{
		result.chanceBp = 10000;
		return result;
	}
	result.block = blockedBy(tactics, caster, target, skill);
	if (!result.block.empty()) return result;
	const auto modifier = [&](const BattleUnit& unit, bool attack, std::vector<std::string>& traits) {
		const auto& values = attack ? unit.statusModifiers.accuracy : unit.statusModifiers.resistance;
		std::int64_t value = unit.stat(attack ? BattleStat::StatusAccuracy : BattleStat::StatusResistance);
		if (values.contains("*")) value += values.at("*");
		if (values.contains(tag)) value += values.at(tag);
		if (tactics.rules)
			for (const auto& slot : unit.traits)
			{
				const auto& def = tactics.rules->traits.definitionFor(slot);
				if (def.trigger != TraitTrigger::StatusModifier || (!def.status.empty() && def.status != tag)) continue;
				const int delta = attack ? def.statusAccuracy : def.statusResistance;
				if (!delta) continue;
				traits.push_back(slot.id);
				value += delta;
			}
		return static_cast<int>(std::clamp<std::int64_t>(value,INT32_MIN,INT32_MAX));
	};
	result.accuracy = modifier(caster, true, result.casterTraits);
	const auto resistance = modifier(target, false, result.targetTraits);
	if (tactics.rules && tactics.rules->revised)
	{
		const bool physical = tactics.rules->skill(skill).physicalStatus;
		const auto& rate = tactics.rules->statusRate;
		const auto stat = physical ? target.attributes.endurance : target.attributes.ward;
		// Negative modifiers are vulnerabilities, not extra accuracy or immunity.
		result.resistanceBp = static_cast<int>(std::clamp<std::int64_t>(
			rate.basisPoints(stat,0) + std::int64_t(resistance) * 100, -10000, rate.finalMax * 100));
	}
	else result.resistanceBp = std::clamp(resistance,-1000000,1000000) * 100;
	result.chanceBp = static_cast<int>(std::clamp<std::int64_t>((std::int64_t(result.base) + result.accuracy) * 100 - result.resistanceBp, 0, 10000));
	if (caster.team == Team::Player && tactics.training && *tactics.training != TrainingRoll::Natural && result.chanceBp)
		result.chanceBp = *tactics.training == TrainingRoll::Miss ? 0 : 10000;
	return result;
}

std::vector<EffectRemoval> BattleResolver::removals(const BattleUnit& target, const SkillDefinition& skill)
{
	std::vector<EffectRemoval> plan;
	if (!skill.removesEffects()) return plan;
	const bool dispel = skill.effect == SkillEffect::Dispel;
	const auto& rule = skill.removal;
	for (const auto& [tag, effect] : target.statuses)
	{
		if (!effect.removable || dispel != effect.beneficial) continue;
		if (!dispel && !(effect.modifiers.empty() ? rule.ailments : rule.debuffs)) continue;
		if (!rule.tags.empty() && !rule.tags.contains(tag)) continue;
		const int count = rule.stacks ? std::min(rule.stacks, effect.stacks) : effect.stacks;
		plan.push_back({tag,count,effect.stacks-count});
	}
	// Equal priorities keep the map's stable tag order, including on replay.
	std::stable_sort(plan.begin(),plan.end(),[&](const auto& a, const auto& b) {
		return target.statuses.at(a.tag).removalPriority > target.statuses.at(b.tag).removalPriority;
	});
	// Old one-shot effects have no status ID. They are eligible only for unfiltered removal.
	if (rule.tags.empty())
	{
		using Source = EffectRemoval::Source;
		if (dispel && target.attackBonus > 0) plan.push_back({"empower",1,0,Source::Empower});
		if (dispel && target.moveBonus > 0) plan.push_back({"haste",1,0,Source::Haste});
		if (!dispel && rule.debuffs && target.exposed > 0) plan.push_back({"expose",1,0,Source::Expose});
		if (!dispel && rule.debuffs && target.moveBonus < 0) plan.push_back({"slow",1,0,Source::Slow});
	}
	if (rule.limit && plan.size() > static_cast<std::size_t>(rule.limit)) plan.resize(rule.limit);
	return plan;
}

int BattleResolver::skillDamage(const BattleUnit& caster, const BattleUnit& recipient, const SkillDefinition& skill)
{
	const auto power = static_cast<std::int64_t>(primaryValue(caster, skill.primary)) + skill.power
		+ caster.attackBonus + recipient.exposed + (skill.usesHeart ? caster.attributes.heart : 0);
	if (skill.effect == SkillEffect::Spell)
		return static_cast<int>(std::clamp<std::int64_t>(caster.stat(BattleStat::Magic) + power - recipient.stat(BattleStat::Resistance),
			1, (std::numeric_limits<int>::max)()));
	return physicalDamage(caster, recipient, power);
}

int BattleResolver::physicalDamage(const BattleUnit& attacker, const BattleUnit& defender, std::int64_t skillPower)
{
	return static_cast<int>(std::clamp<std::int64_t>(attacker.stat(BattleStat::Attack) + skillPower - defender.stat(BattleStat::Defense),
		1, (std::numeric_limits<int>::max)()));
}
}
