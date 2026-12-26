#pragma once
#include "BattleTypes.hpp"

namespace maptool
{
struct SkillDefinition;
class BattleBoard;

struct StatusForecast
{
	bool enabled = false;
	StatusEffect effect;
	int base = 100, accuracy = 0, resistance = 0, percent = 0;
	std::string block;
	std::vector<std::string> casterTraits, targetTraits;
};

struct AttackForecast
{
	int damage = 0;
	int counter = 0;
	int criticalDamage = 0;
	int criticalCounter = 0;
	int hitPercent = 100;
	int criticalPercent = 0; // Conditional on a hit.
	bool immune = false;
	// Empty for neutral actions and for battles with elemental rules disabled.
	std::string attackElement;
	int matchPercent = 100, typePercent = 100, dealtPercent = 100, receivedPercent = 100;
	std::vector<std::string> defenseTraits;
	std::vector<std::string> attackTraits;
	// These IDs describe alternate branches. Only the resolved branch spends a use.
	std::string survival, criticalSurvival, counterSurvival, criticalCounterSurvival;
	// Exact probabilities in basis points. A miss contributes zero damage and no counter.
	int killBp = 0;
	int counterBp = 0;
	int normalBp() const { return hitPercent * (100 - criticalPercent); }
	int criticalBp() const { return hitPercent * criticalPercent; }
	int shownDamage() const { return !hitPercent ? 0 : criticalPercent == 100 ? criticalDamage : damage; }
	int shownCounter() const { return !hitPercent ? 0 : criticalPercent == 100 ? criticalCounter : counter; }
	int beforeBonuses = 0;
	int bonusPercent = 0;
	int counterChance = 100; // Conditional on a surviving hit before the status roll.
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
	static int healing(const BattleTactics& tactics, const BattleUnit& caster, const BattleUnit& target,
		const SkillDefinition& skill, std::vector<std::string>* traits = nullptr);
	static std::string blockedBy(const BattleTactics& tactics, const BattleUnit& caster,
		const BattleUnit& target, const SkillDefinition& skill);
	static StatusForecast status(const BattleTactics& tactics, const BattleUnit& caster,
		const BattleUnit& target, const SkillDefinition& skill);
	static std::vector<EffectRemoval> removals(const BattleUnit& target, const SkillDefinition& skill);
	static int skillDamage(const BattleUnit& caster, const BattleUnit& recipient, const SkillDefinition& skill);
	static int physicalDamage(const BattleUnit& attacker, const BattleUnit& defender, std::int64_t skillPower = 0);
};
}
