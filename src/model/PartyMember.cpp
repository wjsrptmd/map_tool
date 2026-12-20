#include "PartyMember.hpp"
#include "../battle/BattleSkills.hpp"
#include "../util/Log.hpp"
#include <algorithm>
#include <fstream>
#include <initializer_list>
#include <string>

namespace maptool
{
namespace
{
void requireObject(const nlohmann::json& object, const std::string& path)
{
	if (!object.is_object()) fail(path + " must be an object");
}

void requireExact(const nlohmann::json& object, std::initializer_list<const char*> keys, const std::string& path)
{
	requireObject(object, path);
	for (const auto& item : object.items())
	{
		bool known = false;
		for (const char* key : keys)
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

		requireExact(member, { "id", "classId", "stats", "resources", "skills" }, tag);
		if (!member["id"].is_string() || member["id"].get<std::string>().empty())
			fail(tag + " id must be a non-empty character ID");
		if (!member["classId"].is_string() || member["classId"].get<std::string>().empty())
			fail(tag + " classId must be a non-empty class ID");

		const std::string statsPath = tag + " stats";
		requireExact(member["stats"], { "str", "agi", "vit", "end", "int", "wil" }, statsPath);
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
		if (loaded.strength < 0 || loaded.agility < 0 || loaded.vitality < 0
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

		const std::string skillsPath = tag + " skills";
		if (!member["skills"].is_array()) fail(skillsPath + " must be an array");
		for (std::size_t skillIndex = 0; skillIndex < member["skills"].size(); ++skillIndex)
		{
			const auto& skill = member["skills"][skillIndex];
			const std::string field = skillsPath + "[" + std::to_string(skillIndex) + "]";
			if (!skill.is_string() || skill.get<std::string>().empty())
				fail(field + " must be a skill ID");
			const auto skillId = skill.get<std::string>();
			if (!findSkillDefinition(skillId))
				fail(field + " is not a defined skill: " + skillId);
			if (std::find(loaded.skills.begin(), loaded.skills.end(), skillId) != loaded.skills.end())
				fail(field + " duplicates " + skillId);
			loaded.skills.push_back(skillId);
		}

		members.push_back(std::move(loaded));
	}
	return members;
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
