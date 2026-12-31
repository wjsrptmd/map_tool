#pragma once
#include "BattleTypes.hpp"
#include "BattleTraits.hpp"
#include "BattleElements.hpp"
#include <filesystem>
#include <set>
#include <array>
#include <unordered_map>

namespace maptool
{
struct PartyMember;
struct SkillDefinition;

// Stored with the session. Reloading a training pack cannot alter an existing battle or replay.
struct BattleRules
{
	struct Chance
	{
		int base, side, rear, minimum, maximum;
	};
	struct Profile
	{
		std::optional<BattleStats> base;
		std::optional<CombatAttributes> attributes;
		int accuracy = 0, evasion = 0, critical = 0, criticalResistance = 0;
		bool physicalImmune = false, magicImmune = false;
	};
	struct Skill
	{
		bool alwaysHit = false, canCrit = true;
		int accuracy = 0, critical = 0;
		int power = 0, heartScale = 0, healPerWil = 0, healPerMagic = 0;
		bool physicalStatus = false;
		int shieldMagicPercent = 0;
		int shieldTurns = 0; // Zero preserves untimed barriers.
		int shieldPower(const BattleUnit& caster) const;
		std::int64_t healingPower(const BattleUnit& caster) const;
	};

	// Version 2 uses starting totals and a separate cap before and after bonuses.
	explicit BattleRules(bool versionTwo = false) : revised(versionTwo)
	{
		if (revised)
		{
			hpPerVit = mpPerWil = 10;
			endPerDefense = 1;
			traits.percentRecovery = true;
		}
	}
	bool revised;
	struct Rate
	{
		int base, perPointBp, statMax, finalMax;
		int basisPoints(std::int64_t points, std::int64_t bonuses) const;
	};
	Rate evasionRate{5, 50, 40, 60}, criticalRate{5, 50, 50, 70}, statusRate{0, 50, 50, 70};
	int agilityPerMove = 10, moveCap = 5, criticalDamageCap = 200, heartPerPoint = 2;
	int movementBonus(int invested) const;
	CombatAttributes contributions(const std::string& actor, CombatAttributes values) const;
	int attackPerStr = 1, hpPerVit = 3, endPerDefense = 3;
	int magicPerInt = 1, mpPerWil = 1, wilPerResistance = 3;
	Chance hit{95, 5, 10, 50, 100}, critical{5, 5, 10, 0, 40};
	int agility = 1, criticalPercent = 150, minimum = 1, guardPercent = 50;
	BattleTraits traits;
	BattleElements elements;
	struct Status
	{
		int chance = 100;
		StatusEffect effect;
	};
	std::map<std::string, Status> statuses;
	std::map<std::string, StatusModifiers> statusProfiles;
	void readStatusModifiers(StatusModifiers& out, const nlohmann::json& row, const std::string& path) const;
	void loadStatuses(const std::filesystem::path& file, bool training);
	bool rolls = true;
	std::unordered_map<std::string, Profile> characters;
	std::unordered_map<std::string, Skill> skills;

	const Profile& profile(const std::string& actor) const;
	Skill skill(const SkillDefinition& definition) const;
	struct Component
	{
		const char* id;
		const char* attribute;
		int base, input, scale, divisor;
		int total() const;
	};
	std::array<Component, 4> components(const BattleStats& base, const CombatAttributes& attributes) const;
	BattleStats derive(const BattleStats& base, const CombatAttributes& attributes) const;
	void apply(BattleUnit& unit) const;
};

std::shared_ptr<const BattleRules> loadBattleRules(const std::filesystem::path& directory, bool training);
void refreshPartyLimits(PartyMember& member);
BattleUnit partyBattleUnit(const PartyMember& member, const std::set<std::string>& flags);

struct FieldHeal
{
	std::size_t caster;
	std::string skill;
	std::size_t target;
	int amount(const std::vector<PartyMember>& party, const std::set<std::string>& flags) const;
	bool apply(std::vector<PartyMember>& party, const std::set<std::string>& flags) const;
};
}
