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
	int base = 100, accuracy = 0;
	int resistanceBp = 0, chanceBp = 0;
	std::string block;
	std::vector<std::string> casterTraits, targetTraits;
};

struct AttackForecast
{
	int damage = 0;
	int counter = 0;
	int criticalDamage = 0;
	int absorbed = 0, criticalAbsorbed = 0;
	int criticalCounter = 0;
	int hitBp = 10000;
	int criticalRateBp = 0; // Conditional on a hit.
	bool immune = false;
	// Empty for neutral actions and for battles with elemental rules disabled.
	std::string attackElement;
	int matchPercent = 100, typePercent = 100, dealtPercent = 100, receivedPercent = 100;
	std::vector<std::string> defenseTraits;
	std::vector<std::string> attackTraits;
	// These IDs describe alternate branches. Only the resolved branch spends a use.
	std::string survival, criticalSurvival, counterSurvival, criticalCounterSurvival;
	// Store rates in basis points. Round a joint probability only once.
	int killBp = 0, counterBp = 0;
	bool canReply = false;
	int evadeCounter = 0;
	std::string evadeCounterSurvival;
	int normalBp() const { return hitBp - criticalBp(); }
	int criticalBp() const { return (hitBp * criticalRateBp + 5000) / 10000; }
	int shownDamage() const { return !hitBp ? 0 : criticalRateBp == 10000 ? criticalDamage : damage; }
	int shownCounter() const
	{
		if (!counterBp) return 0;
		if (hitBp != 10000 && evadeCounter) return evadeCounter;
		return criticalRateBp == 10000 ? criticalCounter : counter;
	}
	int beforeBonuses = 0;
	int traitDamagePercent = 0;
	int bonusPercent = 0;
	int counterChanceBp = 10000; // A newly applied sleep can prevent the response.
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
		const BattleUnit& attacker, const BattleUnit& recipient, const SkillDefinition& skill, bool counterStrike = false,
		int distanceFromCenter = 0);
	static int shield(const BattleTactics& tactics, const BattleUnit& caster, const SkillDefinition& skill);
	static int healing(const BattleTactics& tactics, const BattleUnit& caster, const BattleUnit& target,
		const SkillDefinition& skill, std::vector<std::string>* traits = nullptr);
	static std::string blockedBy(const BattleTactics& tactics, const BattleUnit& caster,
		const BattleUnit& target, const SkillDefinition& skill);
	static StatusForecast status(const BattleTactics& tactics, const BattleUnit& caster,
		const BattleUnit& target, const SkillDefinition& skill, int distanceFromCenter = 0);
	static std::vector<EffectRemoval> removals(const BattleUnit& target, const SkillDefinition& skill);
	static int skillDamage(const BattleUnit& caster, const BattleUnit& recipient, const SkillDefinition& skill);
	static int physicalDamage(const BattleUnit& attacker, const BattleUnit& defender, std::int64_t skillPower = 0);
};
}
