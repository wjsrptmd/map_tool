#include "BattleSkills.hpp"
#include "BattleRules.hpp"
#include "../util/Log.hpp"
#include <nlohmann/json.hpp>
#include <algorithm>
#include <fstream>
#include <limits>
#include <string_view>
#include <unordered_map>
#include <utility>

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
	std::unordered_map<std::string, int> skillLevels;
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
	{ "skip", SkillEffect::Skip }, { "slow", SkillEffect::Slow }, { "haste", SkillEffect::Haste },
	{ "status", SkillEffect::Status }
};

struct CombatConfig
{
	BattleTactics tactics;
	SkillLevel defaultSkillLevel;
	int maxEquipped = 5;
	BattleStats ally;
	BattleStats enemy;
	std::unordered_map<std::string, StatOverrides> characters;
	std::unordered_map<std::string, SkillDefinition> skills;
};

CombatConfig config;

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

int readLevel(const json& value, int maximum, const std::string& field)
{
	const auto level = integer(value, 1, field);
	if (level > maximum) throw std::runtime_error(field + " exceeds skillLevels.max " + std::to_string(maximum));
	return level;
}

SkillLevel readSkillLevels(const json& row)
{
	requireKeys(row, { "initial", "max" }, "skillLevels");
	SkillLevel result;
	if (row.contains("max")) result.maximum = integer(row.at("max"), 1, "skillLevels.max");
	if (row.contains("initial")) result.current = readLevel(row.at("initial"), result.maximum, "skillLevels.initial");
	return result;
}

BattleTactics readTactics(const json& row)
{
	requireKeys(row, { "turnOrder", "sideBonus", "rearBonus", "highGroundBonus", "dashSteps",
		"dashBonus", "counterFromRear" }, "tactics");
	BattleTactics rules;
	const auto order = row.value("turnOrder", json("agility"));
	if (order != "agility" && order != "team")
		throw std::runtime_error("tactics.turnOrder must be agility or team");
	rules.teamTurns = order == "team";
	const auto amount = [&](const char* name) {
		if (!row.contains(name)) return 0;
		const auto value = integer(row.at(name), 0, std::string("tactics.") + name);
		if (value > 1000) throw std::runtime_error(std::string("tactics.") + name + " exceeds 1000");
		return value;
	};
	rules.sideBonus = amount("sideBonus");
	rules.rearBonus = amount("rearBonus");
	rules.highGroundBonus = amount("highGroundBonus");
	rules.dashSteps = amount("dashSteps");
	rules.dashBonus = amount("dashBonus");
	if (row.contains("counterFromRear") && !row.at("counterFromRear").is_boolean())
		throw std::runtime_error("tactics.counterFromRear must be a boolean");
	rules.counterFromRear = row.value("counterFromRear", true);
	return rules;
}

void validateSlots(const std::vector<std::string>& learned, const std::vector<std::string>& equipped,
	const std::string& field, int limit)
{
	for (std::size_t i = 0; i < equipped.size(); ++i)
	{
		const auto path = field + ".equippedSkills[" + std::to_string(i) + "]";
		if (i >= static_cast<std::size_t>(limit)) throw std::runtime_error(path + " exceeds maxEquippedSkills");
		if (std::find(learned.begin(), learned.end(), equipped[i]) == learned.end())
			throw std::runtime_error(path + " not learned: " + equipped[i]);
		if (std::find(equipped.begin(), equipped.begin() + i, equipped[i]) != equipped.begin() + i)
			throw std::runtime_error(path + " duplicates " + equipped[i]);
	}
}

SkillLoadout parseLoadout(const json& row, const std::string& field, const CombatConfig& definitions)
{
	if (row.contains("learnedSkills") && row.contains("skills"))
		throw std::runtime_error(field + " cannot mix learnedSkills and legacy skills");
	const std::string key = row.contains("learnedSkills") ? "learnedSkills" : "skills";
	const auto ids = [&](const std::string& name) {
		if (!row.contains(name) || !row.at(name).is_array()) throw std::runtime_error(field + "." + name + " must be an array");
		std::vector<std::string> result;
		for (const auto& value : row.at(name))
		{
			const auto path = field + "." + name + "[" + std::to_string(result.size()) + "]";
			if (!value.is_string()) throw std::runtime_error(path + " must be a skill ID");
			const auto id = value.get<std::string>();
			if (!definitions.skills.contains(id)) throw std::runtime_error(path + " unknown skill " + id);
			if (std::find(result.begin(), result.end(), id) != result.end()) throw std::runtime_error(path + " duplicates " + id);
			result.push_back(id);
		}
		return result;
	};
	SkillLoadout result;
	result.learned = ids(key);
	if (row.contains("equippedSkills")) result.equipped = ids("equippedSkills");
	else result.equipped.assign(result.learned.begin(), result.learned.begin()
		+ std::min(result.learned.size(), static_cast<std::size_t>(definitions.maxEquipped)));
	validateSlots(result.learned, result.equipped, field, definitions.maxEquipped);
	return result;
}

StatOverrides readStats(const json& object, const std::string& field, const CombatConfig& config)
{
	if (!object.is_object()) throw std::runtime_error(field + " must be an object");
	StatOverrides result;
	const bool character = field.starts_with("characters.");
	if (character && (object.contains("skills") || object.contains("learnedSkills") || object.contains("equippedSkills")))
		result.skills = parseLoadout(object, field, config).equipped;
	for (const auto& entry : object.items())
	{
		const auto stat = combatStats.find(entry.key());
		const auto name = field + "." + entry.key();
		if (entry.key() == "skillLevels" && field.starts_with("characters."))
		{
			if (!entry.value().is_object()) throw std::runtime_error(name + " must be an object");
			for (const auto& [id, value] : entry.value().items())
			{
				if (!config.skills.contains(id)) throw std::runtime_error(name + " unknown skill " + id);
				result.skillLevels.emplace(id, readLevel(value, config.defaultSkillLevel.maximum, name + "." + id));
			}
			continue;
		}
		if (character && (entry.key() == "skills" || entry.key() == "learnedSkills" || entry.key() == "equippedSkills"))
			continue;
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

void readCharacters(const json& characters, CombatConfig& target)
{
	if (!characters.is_object()) throw std::runtime_error("characters must be an object");
	for (const auto& [id, row] : characters.items())
	{
		if (id.empty()) throw std::runtime_error("character ID must be non-empty");
		target.characters.emplace(id, readStats(row, "characters." + id, target));
	}
}

void applyStats(BattleStats& stats, const StatOverrides& overrides)
{
	if (overrides.basicAttack) stats.basicAttack = *overrides.basicAttack;
	for (const auto& [stat, value] : overrides.values)
		stats.*stat = value;
}

float number(const json& row, const char* key, float fallback, float maximum, const std::string& field)
{
	if (!row.contains(key)) return fallback;
	const auto& value = row.at(key);
	if (!value.is_number() || !(value.get<double>() >= 0 && value.get<double>() <= maximum))
		throw std::runtime_error(field + "." + key + " is out of range");
	return value.get<float>();
}

std::string fileName(const json& value, const std::string& field)
{
	const auto name = value.get<std::string>();
	if (name.empty() || name == "." || name == ".." || name.find_first_of("/\\:") != std::string::npos)
		throw std::runtime_error(field + " must be a single file or directory name");
	return name;
}

std::shared_ptr<const AttackVisual> readVisual(const std::filesystem::path& directory)
{
	const auto path = directory / "effect.json";
	std::ifstream input(path);
	if (!input) throw std::runtime_error("missing effect " + path.generic_string());
	const auto root = json::parse(input);
	const auto field = path.generic_string();
	requireKeys(root, { "aboveBars", "duration", "lean", "bounce", "sourceHeight", "targetHeight", "layers" }, field);
	auto result = std::make_shared<AttackVisual>();
	result->aboveBars = root.value("aboveBars", false);
	result->duration = number(root, "duration", .38f, 60.f, field);
	result->lean = number(root, "lean", 0.f, 1.f, field);
	result->bounce = number(root, "bounce", 0.f, 1.f, field);
	result->sourceHeight = number(root, "sourceHeight", 44.f, 4096.f, field);
	result->targetHeight = number(root, "targetHeight", 36.f, 4096.f, field);
	const auto& layers = root.at("layers");
	if (!layers.is_array() || layers.empty() || result->duration <= 0.f)
		throw std::runtime_error(field + " requires layers and a positive duration");
	for (const auto& row : layers)
	{
		const auto key = field + ".layers[" + std::to_string(result->layers.size()) + "]";
		requireKeys(row, { "phase", "image", "anchor", "frames", "columns", "blend", "at", "orient", "stretch" }, key);
		EffectLayer layer;
		const auto phase = row.at("phase").get<std::string>();
		if (phase == "cast") layer.phase = EffectPhase::Cast;
		else if (phase == "flight") layer.phase = EffectPhase::Flight;
		else if (phase == "impact") layer.phase = EffectPhase::Impact;
		else throw std::runtime_error(key + ".phase is unknown");
		const auto at = row.value("at", phase == "cast" ? "source" : phase == "flight" ? "moving" : "target");
		if (at == "source") layer.at = EffectAnchor::Source;
		else if (at == "moving") layer.at = EffectAnchor::Moving;
		else if (at == "target") layer.at = EffectAnchor::Target;
		else throw std::runtime_error(key + ".at is unknown");
		const auto blend = row.value("blend", "alpha");
		if (blend != "alpha" && blend != "add") throw std::runtime_error(key + ".blend is unknown");
		layer.additive = blend == "add";
		layer.orient = row.value("orient", false);
		layer.stretch = row.value("stretch", false);
		layer.image = directory / fileName(row.at("image"), key + ".image");
		if (!std::filesystem::is_regular_file(layer.image))
			throw std::runtime_error(key + " missing " + layer.image.generic_string());
		layer.frames = integer(row.value("frames", json(1)), 1, key + ".frames");
		layer.columns = integer(row.value("columns", json(layer.frames)), 1, key + ".columns");
		if (layer.columns > layer.frames) throw std::runtime_error(key + ".columns exceeds frames");
		const auto& anchor = row.at("anchor");
		if (!anchor.is_array() || anchor.size() != 2) throw std::runtime_error(key + ".anchor expects [x, y]");
		layer.anchorX = integer(anchor.at(0), 0, key + ".anchor.x");
		layer.anchorY = integer(anchor.at(1), 0, key + ".anchor.y");
		result->layers.push_back(std::move(layer));
	}
	return result;
}

using VisualCache = std::unordered_map<std::string, std::shared_ptr<const AttackVisual>>;

AttackMotion readMotion(const json& value, const std::string& field, const std::filesystem::path& dir, VisualCache& cache)
{
	AttackMotion motion;
	const auto mode = value.at("mode").get<std::string>();
	if (mode == "melee") motion.mode = AttackMode::Melee;
	else if (mode == "projectile") motion.mode = AttackMode::Projectile;
	else if (mode == "instant") motion.mode = AttackMode::Instant;
	else throw std::runtime_error(field + ".mode is unknown");
	motion.cast = number(value, "cast", motion.mode == AttackMode::Melee ? -1.f : 0.f, 60.f, field);
	motion.travel = number(value, "travel", 0.f, 60.f, field);
	motion.arcHeight = number(value, "arcHeight", 0.f, 4096.f, field);
	motion.acceleration = number(value, "acceleration", 0.f, .99f, field);
	if (motion.mode == AttackMode::Projectile && motion.travel <= 0.f)
		throw std::runtime_error(field + ".travel must be positive for projectiles");
	if (motion.mode != AttackMode::Projectile && (motion.travel || motion.arcHeight || motion.acceleration))
		throw std::runtime_error(field + " only projectiles may have flight options");
	if (value.contains("visual"))
	{
		const auto id = fileName(value.at("visual"), field + ".visual");
		auto& visual = cache[id];
		if (!visual) visual = readVisual(dir / id);
		motion.visual = visual;
	}
	return motion;
}

SkillDefinition readSkill(const std::string& id, const json& value, const std::filesystem::path& dir, VisualCache& cache)
{
	const std::string field = "skills." + id;
	if (id.empty()) throw std::runtime_error("skill ID must be non-empty");
	requireKeys(value, { "primary", "cost", "range", "effect", "power", "canAttackAfterMove", "usesHeart",
		"mode", "radius", "cast", "travel", "arcHeight", "acceleration", "visual", "statusTag" }, field);
	for (const auto* required : { "effect", "cost", "range", "mode" })
		if (!value.contains(required)) throw std::runtime_error(field + "." + required + " is required");
	const auto primary = primaryStats.find(value.value("primary", std::string("none")));
	const auto effect = skillEffects.find(value.at("effect").get<std::string>());
	if (primary == primaryStats.end()) throw std::runtime_error(field + ".primary is unknown");
	if (effect == skillEffects.end()) throw std::runtime_error(field + ".effect is unknown");
	const int cost = integer(value.at("cost"), 0, field + ".cost");
	const int range = integer(value.at("range"), 1, field + ".range");
	const int power = value.contains("power") ? integer(value.at("power"), 0, field + ".power") : 0;
	const auto tag = value.value("statusTag", "");
	if ((effect->second == SkillEffect::Skip || effect->second == SkillEffect::Status)
		&& (tag.empty() || power || primary->second != PrimaryStat::None))
		throw std::runtime_error(field + " requires a statusTag and no power or primary");
	if (!tag.empty() && effect->second != SkillEffect::Skip && effect->second != SkillEffect::Status
		&& effect->second != SkillEffect::Strike && effect->second != SkillEffect::Spell
		&& effect->second != SkillEffect::Slow && effect->second != SkillEffect::Expose)
		throw std::runtime_error(field + ".statusTag needs a hostile status effect");
	const bool cover = effect->second == SkillEffect::Cover;
	if (cover && (primary->second != PrimaryStat::None || power != 0))
		throw std::runtime_error(field + " cover cannot use a damage stat or power");
	if (value.contains("canAttackAfterMove") && !value.at("canAttackAfterMove").is_boolean())
		throw std::runtime_error(field + ".canAttackAfterMove must be a boolean");
	const bool ally = cover || effect->second == SkillEffect::Heal || effect->second == SkillEffect::Empower
		|| effect->second == SkillEffect::Haste;
	const int radius = integer(value.value("radius", json(0)), 0, field + ".radius");
	if (cover && radius) throw std::runtime_error(field + " cover requires one ally");
	if (value.contains("usesHeart") && !value.at("usesHeart").is_boolean())
		throw std::runtime_error(field + ".usesHeart must be a boolean");
	return { id, primary->second, cost, range, ally ? SkillTarget::Ally : SkillTarget::Enemy,
		effect->second, power, value.value("canAttackAfterMove", true), readMotion(value, field, dir, cache),
		value.value("usesHeart", false), radius, tag };
}
}

void loadCombatConfig(const std::filesystem::path& file)
{
	try
	{
		std::ifstream input(file);
		if (!input) throw std::runtime_error("cannot open file");
		const auto root = json::parse(input);
		requireKeys(root, { "version", "defaults", "characters", "skills", "skillLevels", "maxEquippedSkills", "tactics" }, "combat");
		if (integer(root.at("version"), 1, "version") != 1) throw std::runtime_error("unsupported version");
		CombatConfig next;
		if (root.contains("maxEquippedSkills"))
		{
			next.maxEquipped = integer(root.at("maxEquippedSkills"), 1, "maxEquippedSkills");
			if (next.maxEquipped > 5) throw std::runtime_error("maxEquippedSkills must be 1..5");
		}
		if (root.contains("skillLevels")) next.defaultSkillLevel = readSkillLevels(root.at("skillLevels"));
		if (root.contains("tactics")) next.tactics = readTactics(root.at("tactics"));
		const auto& definitions = root.at("skills");
		if (!definitions.is_object()) throw std::runtime_error("skills must be an object");
		const auto effects = file.parent_path().parent_path() / "battles" / "effects";
		VisualCache cache;
		for (const auto& entry : definitions.items())
			next.skills.emplace(entry.key(), readSkill(entry.key(), entry.value(), effects, cache));
		const auto& defaults = root.at("defaults");
		requireKeys(defaults, { "ally", "enemy" }, "defaults");
		const auto readDefaults = [&](const std::string& team, BattleStats& stats) {
			const auto path = "defaults." + team;
			if (!defaults.contains(team)) throw std::runtime_error(path + " is required");
			const auto& row = defaults.at(team);
			const auto parsed = readStats(row, path, next);
			if (!parsed.basicAttack) throw std::runtime_error(path + ".basicAttack is required");
			for (const auto& [key, member] : combatStats)
				if (!row.contains(key)) throw std::runtime_error(path + "." + key + " is required");
			applyStats(stats, parsed);
		};
		readDefaults("ally", next.ally);
		readDefaults("enemy", next.enemy);
		if (root.contains("characters")) readCharacters(root.at("characters"), next);
		config = std::move(next);
		config.tactics.rules = loadBattleRules(file.parent_path(), false);
	}
	catch (const std::exception& error)
	{
		fail(file.generic_string() + ": " + error.what());
	}
}

// Restore the installed definitions even when a rule test throws.
void withTestCombat(BattleStats allies, BattleStats enemies, const std::vector<SkillDefinition>& skills,
	const nlohmann::json& characters, const std::function<void()>& tests)
{
	CombatConfig fixture;
	fixture.ally = std::move(allies);
	fixture.enemy = std::move(enemies);
	for (const auto& skill : skills) fixture.skills.emplace(skill.id, skill);
	readCharacters(characters, fixture);
	std::swap(config, fixture);
	try { tests(); }
	catch (...) { std::swap(config, fixture); throw; }
	std::swap(config, fixture);
}

int maxEquippedSkills() { return config.maxEquipped; }

SkillLoadout readSkillLoadout(const json& row, const std::string& field)
{
	return parseLoadout(row, field, config);
}

void validateEquippedSkills(const std::vector<std::string>& learned, const std::vector<std::string>& equipped,
	const std::string& field)
{
	validateSlots(learned, equipped, field, maxEquippedSkills());
}

BattleTactics battleTactics()
{
	return config.tactics;
}

void overrideBattleStats(BattleStats& stats, const nlohmann::json& overrides, const std::string& field)
{
	applyStats(stats, readStats(overrides, field, config));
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

SkillLevel skillLevelFor(const std::string& actorId, const std::string& skillId)
{
	auto level = config.defaultSkillLevel;
	if (const auto actor = config.characters.find(actorId); actor != config.characters.end())
	{
		const auto& levels = actor->second.skillLevels;
		if (const auto it = levels.find(skillId); it != levels.end()) level.current = it->second;
	}
	return level;
}

std::string skillEffectKey(SkillEffect effect)
{
	for (const auto& [name, value] : skillEffects)
		if (value == effect) return name;
	throw std::logic_error("unknown skill effect");
}

void validateStatusSkills(const BattleRules& rules)
{
	for (const auto& [id, skill] : config.skills)
	{
		if (skill.statusTag.empty()) continue;
		const auto it = rules.statuses.find(skill.statusTag);
		if (it == rules.statuses.end())
			fail("skills." + id + " unknown statusTag " + skill.statusTag);
		if (skill.effect == SkillEffect::Skip && !it->second.effect.skip)
			fail("skills." + id + " requires a skipping status");
	}
}

const SkillDefinition* findSkillDefinition(const std::string& id)
{
	const auto found = config.skills.find(id);
	return found == config.skills.end() ? nullptr : &found->second;
}
}
