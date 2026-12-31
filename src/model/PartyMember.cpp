#include "PartyMember.hpp"
#include "../battle/BattleRules.hpp"
#include "../battle/BattleSkills.hpp"
#include "../util/Log.hpp"
#include <algorithm>
#include <fstream>
#include <initializer_list>
#include <string>

namespace maptool
{
void PartyMember::replaceEquippedSkill(std::size_t slot, const std::string& incoming)
{
	auto& outgoing = equippedSkills.at(slot);
	// Keep the requested battle slot when a reserve is interleaved with equipped skills.
	if (!skillOrder.empty())
	{
		const auto oldRow = std::find(skillOrder.begin(),skillOrder.end(),outgoing);
		const auto newRow = std::find(skillOrder.begin(),skillOrder.end(),incoming);
		if (oldRow != skillOrder.end() && newRow != skillOrder.end()) std::iter_swap(oldRow,newRow);
		else if (oldRow != skillOrder.end()) *oldRow = incoming;
		else if (newRow != skillOrder.end()) *newRow = outgoing;
	}
	outgoing = incoming;
}

namespace
{
void requireObject(const nlohmann::json& object, const std::string& path)
{
	if (!object.is_object()) fail(path + " must be an object");
}

void requireExact(const nlohmann::json& object, std::initializer_list<const char*> keys, const std::string& path,
	std::initializer_list<const char*> optional = {})
{
	requireObject(object, path);
	for (const auto& item : object.items())
	{
		bool known = false;
		for (const char* key : keys)
			if (item.key() == key) known = true;
		for (const char* key : optional)
			if (item.key() == key) known = true;
		if (!known) fail(path + "." + item.key() + " is unknown");
	}
	for (const char* key : keys)
		if (!object.contains(key)) fail(path + "." + key + " is required");
}

int requireInt(const nlohmann::json& object, const char* key, const std::string& path)
{
	const std::string field = path + "." + key;
	if (!object.contains(key)) fail(field + " is required");
	if (!object[key].is_number_integer()) fail(field + " must be an integer");
	return object[key].get<int>();
}

std::string memberTag(const nlohmann::json& member, std::size_t index)
{
	std::string tag = "members[" + std::to_string(index) + "]";
	if (member.is_object() && member.contains("id") && member["id"].is_string())
	{
		const auto& id = member["id"].get_ref<const std::string&>();
		if (!id.empty()) tag += " id " + id;
	}
	return tag;
}

void requireCurrent(int current, int maxValue, const std::string& path)
{
	if (current < 0 || current > maxValue)
		fail(path + " must be from 0 to " + std::to_string(maxValue));
}
}

std::vector<PartyMember> readPartyMembers(const nlohmann::json& root, const std::string& source)
{
	const std::string where = source.empty() ? std::string("party") : source;
	requireExact(root, { "members" }, where);
	if (!root["members"].is_array() || root["members"].empty())
		fail(where + " members must be a non-empty array");

	std::vector<PartyMember> members;
	members.reserve(root["members"].size());
	for (std::size_t i = 0; i < root["members"].size(); ++i)
	{
		const auto& member = root["members"][i];
		const std::string tag = where + " " + memberTag(member, i);
		if (member.is_string())
		{
			const auto id = member.get<std::string>();
			if (id.empty()) fail(tag + " must have a non-empty character ID");
			PartyMember plain;
			plain.id = id;
			members.push_back(std::move(plain));
			continue;
		}
		if (!member.is_object())
			fail(tag + " must be a character ID or a character object");

		requireExact(member, { "id", "classId", "stats", "resources" }, tag, { "skills", "learnedSkills", "equippedSkills" });
		if (!member["id"].is_string() || member["id"].get<std::string>().empty())
			fail(tag + " id must be a non-empty character ID");
		if (!member["classId"].is_string() || member["classId"].get<std::string>().empty())
			fail(tag + " classId must be a non-empty class ID");

		const std::string statsPath = tag + " stats";
		requireExact(member["stats"], { "str", "agi", "vit", "end", "int", "wil" }, statsPath, { "ward" });
		const std::string resourcesPath = tag + " resources";
		requireExact(member["resources"], { "hp", "mp" }, resourcesPath);

		const auto& hp = member["resources"]["hp"];
		const auto& mp = member["resources"]["mp"];
		requireExact(hp, { "current", "max" }, resourcesPath + ".hp");
		requireExact(mp, { "current", "max", "regenPerTurn" }, resourcesPath + ".mp");

		PartyMember loaded;
		loaded.id = member["id"].get<std::string>();
		loaded.classId = member["classId"].get<std::string>();
		loaded.profile = true;
		loaded.strength = requireInt(member["stats"], "str", statsPath);
		loaded.agility = requireInt(member["stats"], "agi", statsPath);
		loaded.vitality = requireInt(member["stats"], "vit", statsPath);
		loaded.endurance = requireInt(member["stats"], "end", statsPath);
		loaded.intelligence = requireInt(member["stats"], "int", statsPath);
		loaded.willpower = requireInt(member["stats"], "wil", statsPath);
		if (member["stats"].contains("ward")) loaded.ward = requireInt(member["stats"], "ward", statsPath);
		if (loaded.ward < 0 || loaded.strength < 0 || loaded.agility < 0 || loaded.vitality < 0
			|| loaded.endurance < 0 || loaded.intelligence < 0 || loaded.willpower < 0)
			fail(statsPath + " values must be 0 or greater");

		loaded.maxHp = requireInt(hp, "max", resourcesPath + ".hp");
		if (loaded.maxHp <= 0) fail(resourcesPath + ".hp.max must be greater than 0");
		loaded.hp = requireInt(hp, "current", resourcesPath + ".hp");
		requireCurrent(loaded.hp, loaded.maxHp, resourcesPath + ".hp.current");

		loaded.maxMp = requireInt(mp, "max", resourcesPath + ".mp");
		if (loaded.maxMp < 0) fail(resourcesPath + ".mp.max must be 0 or greater");
		loaded.mpRegen = requireInt(mp, "regenPerTurn", resourcesPath + ".mp");
		if (loaded.mpRegen < 0) fail(resourcesPath + ".mp.regenPerTurn must be 0 or greater");
		loaded.mp = requireInt(mp, "current", resourcesPath + ".mp");
		requireCurrent(loaded.mp, loaded.maxMp, resourcesPath + ".mp.current");

		auto loadout = readSkillLoadout(member, tag);
		loaded.skills = std::move(loadout.learned);
		loaded.equippedSkills = std::move(loadout.equipped);

		refreshPartyLimits(loaded);
		members.push_back(std::move(loaded));
	}
	return members;
}

int CharacterGrowth::spentRanks(bool trait, const std::string& id) const
{
	const auto& ranks = trait ? traits : skills;
	const auto it = ranks.find(id);
	return it == ranks.end() ? 0 : it->second;
}

int GrowthRules::requiredExperience(int level) const
{
	return level > 0 && level < levelCap && !expToNextLevel.empty() ? expToNextLevel.at(level) : 0;
}

void CharacterGrowth::gainLevels(int count)
{
	if (count <= 0 || level >= growthRules().levelCap) return;
	const int gained = std::min(count, growthRules().levelCap - level);
	level += gained;
	sp += gained * growthRules().pointsPerLevel;
	earnedStatPoints += gained * growthRules().statPointsPerLevel;
	if (level == growthRules().levelCap) exp = 0;
}

void CharacterGrowth::gainExperience(std::int64_t amount)
{
	if (amount < 0) return;
	const auto& rules = growthRules();
	while (const int required = rules.requiredExperience(level))
	{
		const int remaining = required - exp;
		if (amount < remaining)
		{
			exp += static_cast<int>(amount);
			return;
		}
		amount -= remaining;
		exp = 0;
		gainLevels(1);
	}
	exp = 0;
}

std::int64_t CharacterGrowth::totalExperience() const
{
	std::int64_t total = exp;
	for (int i = 1; i < level; ++i) total += growthRules().requiredExperience(i);
	return total;
}

void CharacterGrowth::replaceSkill(const std::string& actor, const std::string& from, const std::string& to)
{
	// Refund any steps the replacement cannot inherit.
	const int steps = spentRanks(false, from);
	if (!steps || from == to) return;
	const int room = std::max(0, skillGrowthLimit(to) - skillLevelFor(actor, to, *this).current);
	const int transferred = std::min(steps, room);
	const auto& paid = skillCosts.at(from);
	for (int i = transferred; i < steps; ++i) sp += paid.at(i);
	if (transferred)
	{
		skills[to] += transferred;
		auto& inherited = skillCosts[to];
		inherited.insert(inherited.end(), paid.begin(), paid.begin() + transferred);
	}
	skills.erase(from);
	skillCosts.erase(from);
}

int GrowthRules::experienceForMonster(const std::string& id, int characterLevel) const
{
	const auto it = monsterExp.find(id);
	if (it == monsterExp.end()) return 0;
	const auto& monster = it->second;
	if (!monster.exp || monster.ignoreLevelGap) return monster.exp;
	auto band = levelGap.upper_bound(characterLevel - monster.level);
	if (band == levelGap.begin()) return monster.exp;
	const auto& reward = (--band)->second;
	if (reward.fixedExp) return *reward.fixedExp;
	if (!reward.percent) return 0;
	const auto scaled = (std::int64_t(monster.exp) * reward.percent + 50) / 100;
	return std::max(1, static_cast<int>(scaled));
}

std::int64_t GrowthRules::victoryExperience(const std::vector<std::string>& foes, int level) const
{
	// Price every spawn at the level before this battle's reward.
	std::int64_t total = 0;
	for (const auto& id : foes) total += experienceForMonster(id,level);
	return total;
}

void awardVictoryExperience(std::vector<PartyMember>& party, const std::vector<std::string>& defeatedActors)
{
	const auto& rules = growthRules();
	for (auto& member : party)
	{
		if (!member.profile) continue;
		member.growth.gainExperience(rules.victoryExperience(defeatedActors,member.growth.level));
	}
}

bool GrowthOption::canUpgrade(const CharacterGrowth& growth) const
{
	return level < maximum && growth.sp >= cost();
}

std::vector<GrowthOption> growthOptions(const PartyMember& member, const std::set<std::string>& flags)
{
	std::vector<GrowthOption> options;
	if (!member.profile) return options;
	for (const auto& id : member.skills)
	{
		if (skillGrowthLimit(id) <= 1) continue;
		const auto level = skillLevelFor(member.id, id, member.growth);
		options.push_back({id, false, level.current, level.maximum});
	}
	if (const auto rules = battleTactics().rules)
	{
		BattleUnit unit;
		unit.actorDefinitionId = member.id;
		unit.classId = member.classId;
		unit.growth = member.growth;
		const auto& traits = rules->traits;
		traits.equip(unit, flags);
		for (const auto& slot : unit.traits)
		{
			const auto it = traits.levels.find(slot.id);
			if (it == traits.levels.end() || traits.definitions.at(slot.id).hidden) continue;
			const int limit = std::min(growthRules().maxTraitLevel, 1 + static_cast<int>(it->second.size()));
			if (limit > 1) options.push_back({slot.id, true, slot.level, limit});
		}
	}
	return options;
}

bool upgrade(PartyMember& member, const std::set<std::string>& flags, const GrowthOption& request)
{
	for (const auto& option : growthOptions(member, flags))
	{
		if (option.trait != request.trait || option.id != request.id || option.level != request.level) continue;
		if (!option.canUpgrade(member.growth)) return false;
		if (!option.trait) member.growth.skillCosts[option.id].push_back(option.cost());
		++(option.trait ? member.growth.traits : member.growth.skills)[option.id];
		member.growth.sp -= option.cost();
		return true;
	}
	return false;
}

void restoreGrowth(PartyMember& member, const CharacterGrowth& saved, const std::set<std::string>& flags)
{
	member.growth = saved;
	auto& growth = member.growth;
	if (const auto rules = battleTactics().rules; rules && !growth.traits.empty())
	{
		// Saves store purchased trait ranks, not their original prices. Only migrate
		// explicitly retired grants. An active grant from another source keeps its ranks.
		const auto& retired = rules->traits.slots(member.id).retiredTraits;
		for (const auto& [id, prices] : retired)
		{
			const auto it = growth.traits.find(id);
			if (it == growth.traits.end()) continue;
			if (it->second < 1 || std::size_t(it->second) > prices.size() || growth.sp < 0 || growth.sp > 100000000)
				fail("invalid retired trait purchase " + id);
			const auto active = growthOptions(member, flags);
			if (std::any_of(active.begin(),active.end(),[&](const auto& item) {
				return item.trait && item.id == id;
			})) continue;
			for (int i = 0; i < it->second; ++i) growth.sp += prices[i];
			growth.traits.erase(it);
		}
	}
	validateGrowth(member, flags);
	// A lower threshold in a rebalanced resource pack can complete the current level.
	growth.gainExperience(0);
}

void validateGrowth(const PartyMember& member, const std::set<std::string>& flags)
{
	const auto& growth = member.growth;
	if (growth.level < 1 || growth.level > growthRules().levelCap || growth.sp < 0 || growth.sp > 100000000 || growth.exp < 0
		|| growth.earnedStatPoints < 0 || growth.earnedStatPoints > (growth.level - 1) * 10000
		|| growth.skillCosts.size() != growth.skills.size()
		|| (growth.level == 1 && (growth.sp || !growth.skills.empty() || !growth.traits.empty())))
		fail("invalid saved growth for " + member.id);
	const auto options = growthOptions(member, flags);
	for (const bool trait : {false, true})
		for (const auto& [id, steps] : trait ? growth.traits : growth.skills)
		{
			const auto found = std::find_if(options.begin(), options.end(), [&](const auto& item) {
				return item.id == id && item.trait == trait;
			});
			const int initial = trait ? 1 : skillLevelFor(member.id, id).current;
			if (found == options.end() || steps < 1 || steps > found->maximum - initial
				|| (!trait && (!growth.skillCosts.contains(id) || growth.skillCosts.at(id).size() != std::size_t(steps))))
				fail("invalid saved upgrade for " + member.id + "." + id);
		}
}

std::vector<PartyMember> loadInitialParty(const std::filesystem::path& configDirectory)
{
	auto file = configDirectory / "start_member.json";
	if (!std::filesystem::exists(file)) file = configDirectory / "party.json";
	std::ifstream input(file);
	if (!input) fail("failed to open " + file.generic_string());
	return readPartyMembers(nlohmann::json::parse(input), file.generic_string());
}
}
