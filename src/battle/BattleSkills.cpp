#include "BattleSkills.hpp"
#include "../util/Log.hpp"
#include <nlohmann/json.hpp>
#include <algorithm>
#include <fstream>
#include <limits>
#include <string_view>
#include <unordered_map>

namespace maptool
{
namespace
{
using nlohmann::json;
using Stat = int BattleStats::*;
struct StatOverrides
{
	std::vector<std::pair<Stat, int>> values;
	std::optional<std::string> basicAttack;
	std::vector<std::string> skills;
};

const std::unordered_map<std::string, Stat> combatStats{
	{ "maxHp", &BattleStats::maxHp }, { "maxMp", &BattleStats::maxMp }, { "attack", &BattleStats::attack },
	{ "defense", &BattleStats::defense }, { "magic", &BattleStats::magic }, { "resistance", &BattleStats::resistance },
	{ "agi", &BattleStats::agility }, { "move", &BattleStats::move }
};
const std::unordered_map<std::string, PrimaryStat> primaryStats{
	{ "none", PrimaryStat::None }, { "strength", PrimaryStat::Strength }, { "agility", PrimaryStat::Agility },
	{ "vitality", PrimaryStat::Vitality }, { "endurance", PrimaryStat::Endurance },
	{ "intelligence", PrimaryStat::Intelligence }, { "willpower", PrimaryStat::Willpower }
};
const std::unordered_map<std::string, SkillEffect> skillEffects{
	{ "strike", SkillEffect::Strike }, { "spell", SkillEffect::Spell }, { "cover", SkillEffect::Cover },
	{ "heal", SkillEffect::Heal }, { "empower", SkillEffect::Empower }, { "expose", SkillEffect::Expose },
	{ "slow", SkillEffect::Slow }, { "haste", SkillEffect::Haste }
};

struct CombatConfig
{
	BattleStats ally{ 20, 0, 8, 2, 0, 0, 5, 4, 0 };
	BattleStats enemy{ 14, 0, 5, 1, 0, 0, 3, 3, 0 };
	std::unordered_map<std::string, StatOverrides> characters;
	std::unordered_map<std::string, SkillDefinition> skills;
};

CombatConfig legacyConfig()
{
	CombatConfig config;
	config.skills = {
		{ "basic_melee", { "basic_melee", PrimaryStat::None, 0, 1 } },
		{ "basic_bow", { "basic_bow", PrimaryStat::None, 0, 3, SkillTarget::Enemy, SkillEffect::Strike, 0, false } },
		{ "power_strike", { "power_strike", PrimaryStat::Strength, 4, 1, SkillTarget::Enemy, SkillEffect::Strike } },
		{ "cover", { "cover", PrimaryStat::None, 3, 1, SkillTarget::Ally, SkillEffect::Cover } },
		{ "fireball", { "fireball", PrimaryStat::Intelligence, 3, 3, SkillTarget::Enemy, SkillEffect::Spell, 0, false } }
	};
	return config;
}

CombatConfig config = legacyConfig();

int integer(const json& value, int minimum, const std::string& field)
{
	constexpr int maximum = (std::numeric_limits<int>::max)();
	if (!value.is_number_integer() || (value.is_number_unsigned() && value.get<std::uint64_t>() > maximum))
		throw std::runtime_error(field + " must be an integer");
	const auto number = value.get<std::int64_t>();
	if (number < minimum || number > maximum)
		throw std::runtime_error(field + " is out of range");
	return static_cast<int>(number);
}

void requireKeys(const json& object, std::initializer_list<std::string_view> keys, const std::string& field)
{
	if (!object.is_object()) throw std::runtime_error(field + " must be an object");
	for (const auto& entry : object.items())
		if (std::find(keys.begin(), keys.end(), entry.key()) == keys.end())
			throw std::runtime_error(field + "." + entry.key() + " is unknown");
}

StatOverrides readStats(const json& object, const std::string& field, const CombatConfig& config)
{
	if (!object.is_object()) throw std::runtime_error(field + " must be an object");
	StatOverrides result;
	for (const auto& entry : object.items())
	{
		const auto stat = combatStats.find(entry.key());
		const auto name = field + "." + entry.key();
		if (entry.key() == "skills" && field.starts_with("characters."))
		{
			result.skills = entry.value().get<std::vector<std::string>>();
			for (const auto& id : result.skills)
				if (!config.skills.contains(id)) throw std::runtime_error(name + " unknown skill " + id);
			continue;
		}
		if (entry.key() == "basicAttack")
		{
			if (!entry.value().is_string()) throw std::runtime_error(name + " must be a skill ID");
			const auto id = entry.value().get<std::string>();
			const auto found = config.skills.find(id);
			if (found == config.skills.end() || (found->second.effect != SkillEffect::Strike && found->second.effect != SkillEffect::Spell))
				throw std::runtime_error(name + " must reference an offensive skill: " + id);
			result.basicAttack = id;
			continue;
		}
		if (stat == combatStats.end()) throw std::runtime_error(name + " is unknown");
		result.values.emplace_back(stat->second, integer(entry.value(), entry.key() == "maxHp" ? 1 : 0, name));
	}
	return result;
}

void applyStats(BattleStats& stats, const StatOverrides& overrides)
{
	if (overrides.basicAttack) stats.basicAttack = *overrides.basicAttack;
	for (const auto& [stat, value] : overrides.values)
		stats.*stat = value;
}

SkillDefinition readSkill(const std::string& id, const json& value)
{
	const std::string field = "skills." + id;
	if (id.empty()) throw std::runtime_error("skill ID must be non-empty");
	requireKeys(value, { "primary", "cost", "range", "effect", "power", "canAttackAfterMove", "projectile", "usesHeart" }, field);
	const auto primary = primaryStats.find(value.value("primary", std::string("none")));
	const auto effect = skillEffects.find(value.at("effect").get<std::string>());
	if (primary == primaryStats.end()) throw std::runtime_error(field + ".primary is unknown");
	if (effect == skillEffects.end()) throw std::runtime_error(field + ".effect is unknown");
	const int cost = integer(value.at("cost"), 0, field + ".cost");
	const int range = integer(value.at("range"), 1, field + ".range");
	const int power = value.contains("power") ? integer(value.at("power"), 0, field + ".power") : 0;
	const bool cover = effect->second == SkillEffect::Cover;
	if (cover && (primary->second != PrimaryStat::None || power != 0))
		throw std::runtime_error(field + " cover cannot use a damage stat or power");
	if (value.contains("canAttackAfterMove") && !value.at("canAttackAfterMove").is_boolean())
		throw std::runtime_error(field + ".canAttackAfterMove must be a boolean");
	const bool ally = cover || effect->second == SkillEffect::Heal || effect->second == SkillEffect::Empower
		|| effect->second == SkillEffect::Haste;
	const auto visual = value.value("projectile", "");
	Projectile projectile = Projectile::None;
	if (visual == "fire") projectile = Projectile::Fire;
	else if (visual == "star") projectile = Projectile::Star;
	else if (!visual.empty()) throw std::runtime_error(field + ".projectile is unknown");
	return { id, primary->second, cost, range, ally ? SkillTarget::Ally : SkillTarget::Enemy,
		effect->second, power, value.value("canAttackAfterMove", true), projectile, value.value("usesHeart", false) };
}
}

void loadCombatConfig(const std::filesystem::path& file)
{
	if (!std::filesystem::exists(file))
	{
		config = legacyConfig();
		return;
	}
	try
	{
		std::ifstream input(file);
		if (!input) throw std::runtime_error("cannot open file");
		const auto root = json::parse(input);
		requireKeys(root, { "version", "defaults", "characters", "skills" }, "combat");
		if (integer(root.at("version"), 1, "version") != 1) throw std::runtime_error("unsupported version");
		CombatConfig next;
		const auto& definitions = root.at("skills");
		if (!definitions.is_object()) throw std::runtime_error("skills must be an object");
		for (const auto& entry : definitions.items())
			next.skills.emplace(entry.key(), readSkill(entry.key(), entry.value()));
		// Older bundles may omit a default melee definition.
		next.skills.try_emplace("basic_melee", SkillDefinition{ "basic_melee", PrimaryStat::None, 0, 1 });
		const auto& defaults = root.at("defaults");
		requireKeys(defaults, { "ally", "enemy" }, "defaults");
		applyStats(next.ally, readStats(defaults.at("ally"), "defaults.ally", next));
		applyStats(next.enemy, readStats(defaults.at("enemy"), "defaults.enemy", next));
		for (const auto* stats : { &next.ally, &next.enemy })
			if (next.skills.at(stats->basicAttack).target != SkillTarget::Enemy)
				throw std::runtime_error("default basicAttack must be offensive");
		if (const auto characters = root.find("characters"); characters != root.end())
		{
			if (!characters->is_object()) throw std::runtime_error("characters must be an object");
			for (const auto& entry : characters->items())
			{
				if (entry.key().empty()) throw std::runtime_error("character ID must be non-empty");
				next.characters.emplace(entry.key(), readStats(entry.value(), "characters." + entry.key(), next));
			}
		}
		config = std::move(next);
	}
	catch (const std::exception& error)
	{
		fail(file.generic_string() + ": " + error.what());
	}
}

BattleStats battleStatsFor(Team team, const std::string& actorId)
{
	auto stats = team == Team::Player ? config.ally : config.enemy;
	if (const auto found = config.characters.find(actorId); found != config.characters.end())
		applyStats(stats, found->second);
	return stats;
}

std::vector<std::string> combatSkillsFor(const std::string& actorId)
{
	const auto it = config.characters.find(actorId);
	if (it == config.characters.end()) return {};
	return it->second.skills;
}

const SkillDefinition* findSkillDefinition(const std::string& id)
{
	const auto found = config.skills.find(id);
	return found == config.skills.end() ? nullptr : &found->second;
}
}
