#pragma once
#include <array>
#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <vector>

namespace maptool
{
struct GrowthRules
{
	struct MonsterReward
	{
		int level = 1;
		int exp = 0;
		bool ignoreLevelGap = false;
	};
	struct GapReward
	{
		int percent = 100;
		std::optional<int> fixedExp;
	};
	int levelCap = 50;
	std::map<std::string, MonsterReward> monsterExp;
	std::map<int, GapReward> levelGap;
	int experienceForMonster(const std::string& id, int characterLevel) const;
	std::int64_t victoryExperience(const std::vector<std::string>& foes, int level) const;
	std::vector<int> expToNextLevel; // Indexed by current level. The cap needs no further EXP.
	int requiredExperience(int level) const;
	int statPointsPerLevel = 0;
	int pointsPerLevel = 1;
	std::array<int, 4> upgradeCosts{1, 1, 1, 1};
	int upgradeCost(int currentLevel) const { return upgradeCosts.at(currentLevel - 1); }
	int maxTraitLevel = 5;
};

const GrowthRules& growthRules();

struct CharacterGrowth
{
	int level = 1;
	int sp = 0;
	int exp = 0; // Progress within this level, not cumulative EXP.
	int earnedStatPoints = 0; // Lifetime level rewards. Allocations are replayed separately.
	// Purchased steps are independent of a skill's initial rank and equipped slot.
	using Ranks = std::map<std::string, int>;
	Ranks skills, traits;
	// A replacement refunds only the actual price of steps it cannot carry over.
	std::map<std::string, std::vector<int>> skillCosts;
	bool operator==(const CharacterGrowth&) const = default;
	int spentRanks(bool trait, const std::string& id) const;
	void gainLevels(int count);
	void gainExperience(std::int64_t amount);
	std::int64_t totalExperience() const;
	void replaceSkill(const std::string& actor, const std::string& from, const std::string& to);
};

struct GrowthOption
{
	std::string id;
	bool trait;
	int level;
	int maximum;
	int cost() const { return level < maximum ? growthRules().upgradeCost(level) : 0; }
	bool canUpgrade(const CharacterGrowth& growth) const;
};
}
