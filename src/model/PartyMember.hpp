#pragma once
#include "Growth.hpp"
#include "Inventory.hpp"
#include <set>
#include <nlohmann/json.hpp>
#include <filesystem>
#include <string>
#include <vector>

namespace maptool
{
// One initial party member. A plain character ID leaves profile false and keeps the battle defaults.
struct PartyMember
{
	std::string id;
	std::string classId;
	bool profile = false;
	int strength = 0;
	int agility = 0;
	int vitality = 0;
	int endurance = 0;
	int intelligence = 0;
	int willpower = 0;
	int ward = 0;
	int investedAgility = 0; // Replayed from direct allocations, not the starting AGI or buffs.
	int hp = 0;
	int maxHp = 1;
	int mp = 0;
	int mpRegen = 0;
	int maxMp = 0;
	std::vector<std::string> skills; // All learned skills, in acquisition order.
	std::vector<std::string> equippedSkills; // Dense, ordered battle slots. An empty selection is valid.
	int storyPoints = 0;
	int allocatedPoints = 0;
	std::int64_t availablePoints() const { return std::int64_t(growth.earnedStatPoints) + storyPoints - allocatedPoints; }
	int heart = 0;
	bool heartUnlocked = false;
	CharacterGrowth growth;
	EquipmentBonuses gear; // Derived from the bag, never persisted as character stats.
	std::vector<std::string> traitOrder; // Display preference only. BattleTraits determines ownership and priority.
	std::vector<std::string> growthOrder; // Independent growth list, keyed by skill:<id> or trait:<id>.
	std::vector<std::string> skillOrder; // Skills tab only, including unequipped skills.
	void replaceEquippedSkill(std::size_t slot, const std::string& incoming);
};

void awardVictoryExperience(std::vector<PartyMember>& party, const std::vector<std::string>& defeatedActors);
std::vector<GrowthOption> growthOptions(const PartyMember& member, const std::set<std::string>& flags);
bool upgrade(PartyMember& member, const std::set<std::string>& flags, const GrowthOption& request);
void restoreGrowth(PartyMember& member, const CharacterGrowth& saved, const std::set<std::string>& flags);
void validateGrowth(const PartyMember& member, const std::set<std::string>& flags);

// Throws via fail() when a required field is missing or a resource is out of range.
// `source` is included in the message together with the member index or id and the field path.
std::vector<PartyMember> readPartyMembers(const nlohmann::json& root, const std::string& source);
std::vector<PartyMember> loadInitialParty(const std::filesystem::path& configDirectory);
}
