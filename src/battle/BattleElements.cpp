#include "BattleElements.hpp"
#include "BattleSkills.hpp"
#include "BattleTraits.hpp"
#include "../util/Log.hpp"
#include <algorithm>
#include <fstream>

namespace maptool
{
namespace
{
using Json = nlohmann::json;
int percent(const Json& value, const std::string& field, int low = 1, int high = 500)
{
	if (!value.is_number_integer() || value < low || value > high)
		fail(field + " must be an integer in " + std::to_string(low) + ".." + std::to_string(high));
	return value.get<int>();
}
}

BattleElements BattleElements::parse(const Json& root, bool training)
{
	if (!root.is_object() || !root.at("version").is_number_integer() || root.at("version") != 1)
		fail("expected elements version 1");
	for (const auto& [key, value] : root.items())
		if (key != "version" && key != "campaign" && key != "training" && key != "sameElement"
			&& key != "traitMin" && key != "traitMax" && key != "disabledMaps" && key != "chart"
			&& key != "characters" && key != "skills") fail("unknown element setting " + key);
	BattleElements table;
	table.enabled = root.value(training ? "training" : "campaign", false);
	table.sameElement = percent(root.at("sameElement"), "sameElement", 100);
	table.traitMin = percent(root.value("traitMin", Json(50)), "traitMin", 1, 100);
	table.traitMax = percent(root.value("traitMax", Json(150)), "traitMax", 100);
	table.disabledMaps = root.value("disabledMaps", std::set<std::string>{});
	const auto& rows = root.at("chart");
	if (!rows.is_object() || rows.empty()) fail("chart must contain at least one element");
	for (const auto& [attack, row] : rows.items())
	{
		if (attack.empty() || !row.is_object()) fail("invalid chart row " + attack);
		auto& target = table.chart[attack];
		for (const auto& [defense, value] : row.items())
		{
			const auto field = "chart." + attack + "." + defense;
			if (!rows.contains(defense)) fail(field + " unknown defense element");
			target.emplace(defense, percent(value, field));
		}
	}
	const auto bind = [&](const std::string& field, auto& target) {
		const auto& items = root.at(field);
		if (!items.is_object()) fail(field + " must be an object");
		for (const auto& [id, value] : items.items())
		{
			if (id.empty() || !value.is_string() || !rows.contains(value.get<std::string>()))
				fail(field + "." + id + " requires a single registered element");
			target.emplace(id, value.get<std::string>());
		}
	};
	bind("characters", table.characters);
	bind("skills", table.skills);
	for (const auto& [id, element] : table.skills)
	{
		const auto* skill = findSkillDefinition(id);
		if (!skill || (skill->effect != SkillEffect::Strike && skill->effect != SkillEffect::Spell))
			fail("skills." + id + " must be a registered attack");
	}
	return table;
}

BattleElements BattleElements::load(const std::filesystem::path& directory, bool training, const BattleTraits& traits)
{
	const auto file = directory / "elements.json";
	try
	{
		BattleElements table;
		if (std::filesystem::exists(file))
		{
			std::ifstream input(file);
			if (!input) fail("cannot open file");
			table = parse(Json::parse(input), training);
		}
		// Older packs supplied an element solely for the status portrait.
		for (const auto& [actor, slots] : traits.characters)
		{
			if (slots.element.empty()) continue;
			if (table.enabled && !table.chart.contains(slots.element)) fail("unknown element for " + actor);
			const auto [it, inserted] = table.characters.emplace(actor, slots.element);
			if (!inserted && it->second != slots.element) fail("conflicting elements for " + actor);
		}
		for (const auto& [id, def] : traits.definitions)
			if (table.enabled && !def.element.empty() && !table.chart.contains(def.element))
				fail("unknown element for trait " + id);
		return table;
	}
	catch (const std::exception& e) { fail(file.generic_string() + ": " + e.what()); }
}

int BattleElements::effectiveness(const std::string& attack, const std::string& defense) const
{
	const auto& row = chart.at(attack);
	const auto cell = row.find(defense);
	return cell == row.end() ? 100 : cell->second;
}

std::string BattleElements::actorElement(const std::string& id) const
{
	const auto entry = characters.find(id);
	return entry == characters.end() ? "" : entry->second;
}

std::string BattleElements::skillElement(const std::string& id) const
{
	const auto entry = skills.find(id);
	return entry == skills.end() ? "" : entry->second;
}
}
