#include "SkillNames.hpp"
#include "BattleSkills.hpp"
#include "../model/Localization.hpp"
#include "../util/Log.hpp"
#include <nlohmann/json.hpp>
#include <fstream>
#include <unordered_map>

namespace maptool
{
namespace
{
std::unordered_map<std::string, std::string> names_;
bool loaded_ = false;

void warn(const std::filesystem::path& file, const std::string& reason)
{
	Log::warning("skill names: " + file.generic_string() + " " + reason);
}
}

void loadSkillNames(const std::filesystem::path& file)
{
	if (loaded_) return;
	loaded_ = true;

	std::ifstream in(file);
	if (!in)
	{
		warn(file, "failed to open");
		return;
	}

	nlohmann::json root;
	try
	{
		root = nlohmann::json::parse(in);
	}
	catch (const std::exception& error)
	{
		warn(file, std::string("failed to parse: ") + error.what());
		return;
	}

	if (!root.is_object() || !root.contains("version") || !root["version"].is_number_integer() || root["version"].get<int>() != 1)
	{
		warn(file, "version must be 1");
		return;
	}
	if (!root.contains("names") || !root["names"].is_object())
	{
		warn(file, "names must be an object");
		return;
	}

	const auto& names = root["names"];
	for (const SkillDefinition& skill : allSkillDefinitions())
	{
		const std::string id = skill.id;
		if (!names.contains(id))
		{
			warn(file, "names." + id + " is missing");
			continue;
		}
		const auto& value = names[id];
		if (!value.is_string())
		{
			warn(file, "names." + id + " must be text");
			continue;
		}
		const auto text = value.get<std::string>();
		if (text.empty())
		{
			warn(file, "names." + id + " is empty");
			continue;
		}
		names_[id] = text;
	}
	Log::info("skill names loaded " + std::to_string(names_.size()) + " from " + file.generic_string());
}

std::string skillDisplayName(const std::string& id)
{
	const auto found = names_.find(id);
	return localizedText("skill." + id + ".name", found == names_.end() ? id : found->second);
}
}
