#pragma once
#include <nlohmann/json.hpp>
#include <filesystem>
#include <map>
#include <set>
#include <string>

namespace maptool
{
struct BattleTraits;

// Rows are attack elements, columns are the actual recipient's element.
// An absent skill is neutral. An omitted cell in a declared row is 100%.
struct BattleElements
{
	using Row = std::map<std::string, int>;
	std::map<std::string, Row> chart;
	std::map<std::string, std::string> characters, skills;
	std::set<std::string> disabledMaps;
	bool enabled = false;
	int sameElement = 100, traitMin = 50, traitMax = 150;

	static BattleElements load(const std::filesystem::path& directory, bool training, const BattleTraits& traits);
	static BattleElements parse(const nlohmann::json& root, bool training);
	int effectiveness(const std::string& attack, const std::string& defense) const;
	std::string actorElement(const std::string& actor) const;
	std::string skillElement(const std::string& skill) const;
};
}
