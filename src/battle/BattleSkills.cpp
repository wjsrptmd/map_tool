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
	std::vector<std::string> retiredSkills;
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
	{ "heal", SkillEffect::Heal }, { "shield", SkillEffect::Shield }, { "empower", SkillEffect::Empower }, { "expose", SkillEffect::Expose },
	{ "skip", SkillEffect::Skip }, { "slow", SkillEffect::Slow }, { "haste", SkillEffect::Haste },
	{ "status", SkillEffect::Status }, { "buff", SkillEffect::Buff }, { "debuff", SkillEffect::Debuff },
	{ "cleanse", SkillEffect::Cleanse }, { "dispel", SkillEffect::Dispel }
};

struct CombatConfig
{
	BattleTactics tactics;
	std::unordered_map<std::string, std::shared_ptr<const AttackVisual>> basicMeleeVisuals;
	std::optional<DefeatVisual> enemyDefeat;
	BattleSounds sounds;
	SkillLevel defaultSkillLevel;
	GrowthRules growth;
	std::map<std::string, std::vector<SkillDefinition>> skillRanks;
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
	if (row.contains("max")) result.maximum = readLevel(row.at("max"), 5, "skillLevels.max");
	if (row.contains("initial")) result.current = readLevel(row.at("initial"), result.maximum, "skillLevels.initial");
	return result;
}

GrowthRules readGrowth(const json& row)
{
	requireKeys(row, {"levelCap","experience","statPointsPerLevel","pointsPerLevel","upgradeCost","upgradeCosts","maxTraitLevel"}, "growth");
	const auto read = [&](const char* key, int minimum, int maximum) {
		const auto value = integer(row.at(key), minimum, std::string("growth.") + key);
		if (value > maximum) throw std::runtime_error(std::string("growth.") + key + " out of range");
		return value;
	};
	GrowthRules rules;
	rules.levelCap = read("levelCap", 1, 10000);
	if (row.contains("statPointsPerLevel")) rules.statPointsPerLevel = read("statPointsPerLevel", 0, 10000);
	rules.pointsPerLevel = read("pointsPerLevel", 0, 10000);
	if (row.contains("upgradeCost") == row.contains("upgradeCosts"))
		throw std::runtime_error("growth requires either upgradeCosts or legacy upgradeCost");
	if (row.contains("upgradeCost")) rules.upgradeCosts.fill(read("upgradeCost", 1, 10000));
	else
	{
		const auto& costs = row.at("upgradeCosts");
		if (!costs.is_array() || costs.size() != rules.upgradeCosts.size())
			throw std::runtime_error("growth.upgradeCosts requires four prices for ranks 2 through 5");
		for (std::size_t i = 0; i < costs.size(); ++i)
		{
			const auto field = "growth.upgradeCosts[" + std::to_string(i) + "]";
			rules.upgradeCosts[i] = integer(costs.at(i), 1, field);
			if (rules.upgradeCosts[i] > 10000) throw std::runtime_error(field + " out of range");
		}
	}
	rules.maxTraitLevel = read("maxTraitLevel", 1, 5);
	return rules;
}

BattleTactics readTactics(const json& row)
{
	requireKeys(row, { "turnOrder", "sideBonus", "rearBonus", "highGroundBonus", "dashSteps",
		"dashBonus", "counterFromRear", "countersPerRound" }, "tactics");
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
	if (row.contains("countersPerRound")) rules.countersPerRound = amount("countersPerRound");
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
		if (character && entry.key() == "retiredSkills")
		{
			result.retiredSkills = entry.value().get<std::vector<std::string>>();
			for (const auto& id : result.retiredSkills)
				if (id.empty()) throw std::runtime_error(name + " requires non-empty skill IDs");
			continue;
		}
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

void readExperience(const std::filesystem::path& file, GrowthRules& rules)
{
	std::ifstream input(file);
	const auto field = file.generic_string();
	if (!input) throw std::runtime_error("cannot open " + field);
	const auto data = json::parse(input);
	requireKeys(data, {"version","monsterExp","levelGap","expToNextLevel"}, field);
	if (integer(data.at("version"),1,field+".version") != 1) throw std::runtime_error(field + " unsupported version");
	const auto& rewards = data.at("monsterExp");
	if (!rewards.is_object()) throw std::runtime_error(field + ".monsterExp must map actor IDs to EXP");
	for (const auto& [id, value] : rewards.items())
	{
		if (id.empty()) throw std::runtime_error(field + ".monsterExp has an empty ID");
		const auto path = field + ".monsterExp." + id;
		GrowthRules::MonsterReward monster;
		if (value.is_object())
		{
			requireKeys(value, {"level","exp","ignoreLevelGap"}, path);
			monster.level = integer(value.at("level"),1,path+".level");
			monster.exp = integer(value.at("exp"),0,path+".exp");
			monster.ignoreLevelGap = value.value("ignoreLevelGap",false);
		}
		else monster.exp = integer(value,0,path); // Original numeric entries default to level 1.
		rules.monsterExp.emplace(id, monster);
	}
	if (data.contains("levelGap"))
	{
		const auto& bands = data.at("levelGap");
		if (!bands.is_array()) throw std::runtime_error(field + ".levelGap must be an array");
		for (const auto& [index, row] : bands.items())
		{
			const auto path = field + ".levelGap[" + index + "]";
			requireKeys(row, {"minGap","percent","fixedExp"}, path);
			const int minimum = integer(row.at("minGap"),1,path+".minGap");
			if (row.contains("percent") == row.contains("fixedExp"))
				throw std::runtime_error(path + " requires either percent or fixedExp");
			GrowthRules::GapReward band;
			if (row.contains("fixedExp")) band.fixedExp = integer(row.at("fixedExp"),0,path+".fixedExp");
			else
			{
				band.percent = integer(row.at("percent"),0,path+".percent");
				if (band.percent > 100) throw std::runtime_error(path + ".percent exceeds 100");
			}
			if (!rules.levelGap.emplace(minimum,band).second) throw std::runtime_error(path + " duplicate minGap");
		}
	}
	const auto& costs = data.at("expToNextLevel");
	if (!costs.is_object() || costs.size() > 9999) throw std::runtime_error(field + ".expToNextLevel expects levels 1..9999");
	rules.expToNextLevel.resize(rules.levelCap);
	// Permit a lower cap without deleting later levels from a shared table.
	const int last = std::max(rules.levelCap - 1, static_cast<int>(costs.size()));
	for (int level = 1; level <= last; ++level)
	{
		const auto key = std::to_string(level);
		const auto path = field + ".expToNextLevel." + key;
		if (!costs.contains(key)) throw std::runtime_error(path + " is required");
		const int cost = integer(costs.at(key),1,path);
		if (level < rules.levelCap) rules.expToNextLevel[level] = cost;
	}
}

std::shared_ptr<const AttackVisual> readVisual(const std::filesystem::path& directory, bool impactOnly = false)
{
	const auto path = directory / "effect.json";
	std::ifstream input(path);
	if (!input) throw std::runtime_error("missing effect " + path.generic_string());
	const auto root = json::parse(input);
	const auto field = path.generic_string();
	requireKeys(root, { "aboveBars", "duration", "lean", "lunge", "bounce", "hitStop", "sourceHeight", "targetHeight", "layers", "impactEffect" }, field);
	auto result = std::make_shared<AttackVisual>();
	// A shared target burst leaves flight, wind-up, lunge and contact hold
	// with the individual attack. The referenced effect must be self-contained.
	const bool shared = root.contains("impactEffect");
	if (shared)
	{
		if (impactOnly) throw std::runtime_error(field + ".impactEffect cannot be nested");
		const auto name = fileName(root.at("impactEffect"), field + ".impactEffect");
		const auto impact = readVisual(directory.parent_path() / name, true);
		result->layers = impact->layers;
		result->duration = impact->duration;
		result->targetHeight = impact->targetHeight;
		result->bounce = impact->bounce;
	}
	result->aboveBars = root.value("aboveBars", false);
	result->duration = number(root, "duration", result->duration, 60.f, field);
	result->lean = number(root, "lean", 0.f, 1.f, field);
	result->lunge = number(root, "lunge", result->lunge, 1.f, field);
	result->bounce = number(root, "bounce", result->bounce, 1.f, field);
	result->hitStop = number(root, "hitStop", 0.f, .15f, field);
	result->sourceHeight = number(root, "sourceHeight", 44.f, 4096.f, field);
	result->targetHeight = number(root, "targetHeight", result->targetHeight, 4096.f, field);
	const auto layers = root.value("layers", json::array());
	if (!layers.is_array() || (!shared && layers.empty()) || result->duration <= 0.f)
		throw std::runtime_error(field + " requires layers and a positive duration");
	for (std::size_t i = 0; i < layers.size(); ++i)
	{
		const auto& row = layers.at(i);
		const auto key = field + ".layers[" + std::to_string(i) + "]";
		requireKeys(row, { "phase", "image", "anchor", "frames", "columns", "blend", "at", "orient", "stretch" }, key);
		EffectLayer layer;
		const auto phase = row.at("phase").get<std::string>();
		if (phase == "cast") layer.phase = EffectPhase::Cast;
		else if (phase == "flight") layer.phase = EffectPhase::Flight;
		else if (phase == "impact") layer.phase = EffectPhase::Impact;
		else throw std::runtime_error(key + ".phase is unknown");
		if (impactOnly && phase != "impact") throw std::runtime_error(key + " shared effect must be impact only");
		if (shared && phase == "impact") throw std::runtime_error(key + " duplicates the shared impact");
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

BattleSound readSoundCue(const json& sound, const std::filesystem::path& directory, const std::string& key)
{
	requireKeys(sound, { "file", "volume", "at" }, key);
	if (!sound.contains("file")) throw std::runtime_error(key + ".file required");
	const auto file = directory / fileName(sound.at("file"), key + ".file");
	const float at = number(sound, "at", 0.f, 1.f, key);
	if (at >= 1.f) throw std::runtime_error(key + ".at must be less than 1");
	return BattleSound{file, number(sound, "volume", 100.f, 100.f, key), at};
}

std::optional<BattleSound> readSound(const json& row, const char* name, const std::filesystem::path& directory,
	const std::string& field)
{
	if (!row.contains(name)) return {};
	return readSoundCue(row.at(name), directory, field + "." + name);
}

void readBattleSounds(const std::filesystem::path& file, CombatConfig& combat)
{
	const auto field = file.generic_string();
	const auto directory = file.parent_path();
	std::ifstream input(file);
	if (!input) throw std::runtime_error("missing battle sounds " + field);
	const auto root = json::parse(input);
	requireKeys(root, {"entries", "items", "basicMelee", "reactions", "skills", "castLead"}, field);
	auto& sounds = combat.sounds;
	sounds.castLead = readSound(root, "castLead", directory, field);
	const auto readCues = [&](const std::string& group, auto& cues) {
		if (!root.contains(group)) return;
		const auto& rows = root.at(group);
		const auto key = field + "." + group;
		if (!rows.is_object()) throw std::runtime_error(key + " must be an object");
		for (const auto& [id, cue] : rows.items())
		{
			if (id.empty()) throw std::runtime_error(key + " requires an ID");
			cues.emplace(id, readSoundCue(cue, directory, key + "." + id));
		}
	};
	readCues("entries", sounds.entries);
	readCues("items", sounds.items);
	if (root.contains("basicMelee"))
	{
		const auto& rows = root.at("basicMelee");
		if (!rows.is_object()) throw std::runtime_error(field + ".basicMelee must be an object");
		for (const auto& [actor, row] : rows.items())
		{
			if (actor.empty()) throw std::runtime_error(field + ".basicMelee requires a character ID");
			const auto key = field + ".basicMelee." + actor;
			requireKeys(row, {"swing", "hit", "hitLeadSeconds", "useHitOnCritical"}, key);
			if (row.contains("useHitOnCritical") && !row.at("useHitOnCritical").is_boolean())
				throw std::runtime_error(key + ".useHitOnCritical must be boolean");
			if (!row.contains("hit") && (row.contains("hitLeadSeconds") || row.value("useHitOnCritical", false)))
				throw std::runtime_error(key + ".hit required for hit settings");
			sounds.basicMelee.emplace(actor, BasicMeleeSounds{
				readSound(row, "swing", directory, key), readSound(row, "hit", directory, key),
				number(row, "hitLeadSeconds", 0.f, 5.f, key), row.value("useHitOnCritical", false)});
		}
	}
	if (root.contains("reactions"))
	{
		const auto& row = root.at("reactions");
		const auto key = field + ".reactions";
		requireKeys(row, {"hit", "critical", "miss", "immune", "resisted", "tick"}, key);
		sounds.hit = readSound(row, "hit", directory, key);
		sounds.critical = readSound(row, "critical", directory, key);
		sounds.miss = readSound(row, "miss", directory, key);
		sounds.immune = readSound(row, "immune", directory, key);
		sounds.resisted = readSound(row, "resisted", directory, key);
		sounds.tick = readSound(row, "tick", directory, key);
	}
	if (!root.contains("skills")) return;
	if (!root.at("skills").is_object()) throw std::runtime_error(field + ".skills must be an object");
	for (const auto& [id, row] : root.at("skills").items())
	{
		const auto key = field + ".skills." + id;
		const auto it = combat.skills.find(id);
		if (it == combat.skills.end()) throw std::runtime_error(key + " unknown skill");
		requireKeys(row, {"cast", "flight", "impact"}, key);
		if (row.contains("flight") && it->second.motion.mode != AttackMode::Projectile)
			throw std::runtime_error(key + ".flight requires a projectile");
		sounds.skills.emplace(id, SkillSounds{readSound(row, "cast", directory, key),
			readSound(row, "flight", directory, key), readSound(row, "impact", directory, key)});
	}
}

DefeatVisual readDefeatVisual(const std::filesystem::path& directory)
{
	const auto path = directory / "effect.json";
	const auto field = path.generic_string();
	std::ifstream input(path);
	if (!input) throw std::runtime_error("missing effect " + field);
	const auto root = json::parse(input);
	requireKeys(root, { "duration", "color", "highlight", "particleCount", "rise", "spread", "ringRadius",
		"glow", "glints", "sound" }, field);
	const auto color = [&](const char* key) {
		const auto& rgb = root.at(key);
		const auto name = field + "." + key;
		if (!rgb.is_array() || rgb.size() != 3) throw std::runtime_error(name + " expects [r,g,b]");
		DefeatVisual::Color result;
		for (int i = 0; i < 3; ++i)
		{
			const int value = integer(rgb.at(i), 0, name);
			if (value > 255) throw std::runtime_error(name + " exceeds 255");
			result[i] = static_cast<std::uint8_t>(value);
		}
		return result;
	};
	DefeatVisual result;
	result.sound = readSound(root, "sound", directory, field);
	result.duration = number(root, "duration", 0.f, 5.f, field);
	if (result.duration < .05f) throw std::runtime_error(field + ".duration must be 0.05..5");
	result.color = color("color");
	result.highlight = color("highlight");
	result.particleCount = integer(root.at("particleCount"), 0, field + ".particleCount");
	if (result.particleCount > 512) throw std::runtime_error(field + ".particleCount exceeds 512");
	result.rise = number(root, "rise", 0.f, 512.f, field);
	result.spread = number(root, "spread", 0.f, 512.f, field);
	result.ringRadius = number(root, "ringRadius", 0.f, 256.f, field);
	result.glow = number(root, "glow", 0.f, 2.f, field);
	const auto& glints = root.at("glints");
	if (!glints.is_array() || glints.size() > 64) throw std::runtime_error(field + " expects up to 64 glints");
	for (const auto& row : glints)
	{
		if (!row.is_array() || row.size() != 4 || !std::all_of(row.begin(), row.end(), [](const json& n) { return n.is_number(); }))
			throw std::runtime_error(field + ".glints expects [x,y,start,radius]");
		DefeatVisual::Glint star{row[0], row[1], row[2], row[3]};
		if (std::abs(star.x) > 512 || std::abs(star.y) > 512 || star.start < 0 || star.start >= 1
			|| star.radius < 1 || star.radius > 64) throw std::runtime_error(field + ".glints out of range");
		result.glints.push_back(star);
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

RemovalRule readRemoval(const json& row, bool cleanse, const std::string& field)
{
	requireKeys(row, {"types","tags","limit","stacks"}, field);
	RemovalRule rule;
	const auto names = [&](const std::string& key) {
		const auto& list = row.at(key);
		if (!list.is_array() || list.empty()) throw std::runtime_error(field + "." + key + " must be a nonempty array");
		std::set<std::string> result;
		for (const auto& item : list)
			if (!item.is_string() || item == "" || !result.insert(item.get<std::string>()).second)
				throw std::runtime_error(field + "." + key + " invalid or duplicate entry");
		return result;
	};
	if (row.contains("types"))
	{
		if (!cleanse) throw std::runtime_error(field + ".types is only used by cleanse");
		const auto types = names("types");
		for (const auto& type : types)
			if (type != "ailment" && type != "debuff") throw std::runtime_error(field + ".types unknown type " + type);
		rule.ailments = types.contains("ailment");
		rule.debuffs = types.contains("debuff");
	}
	if (row.contains("tags")) rule.tags = names("tags");
	if (row.contains("limit")) rule.limit = integer(row.at("limit"), 0, field + ".limit");
	if (row.contains("stacks")) rule.stacks = integer(row.at("stacks"), 0, field + ".stacks");
	return rule;
}

SkillDefinition readSkill(const std::string& id, const json& value, const std::filesystem::path& dir, VisualCache& cache)
{
	const std::string field = "skills." + id;
	if (id.empty()) throw std::runtime_error("skill ID must be non-empty");
	requireKeys(value, { "primary", "cost", "range", "effect", "power", "damagePercent", "canAttackAfterMove", "usesHeart",
		"mode", "radius", "cast", "travel", "launchFromNextCell", "arcHeight", "acceleration", "visual", "statusTag", "target", "remove",
		"impactScale", "impactPerTarget", "outerRings", "descriptionKey" }, field);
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
	const bool buff = effect->second == SkillEffect::Buff;
	const bool cleanse = effect->second == SkillEffect::Cleanse;
	const bool removal = cleanse || effect->second == SkillEffect::Dispel;
	if (removal && (power || primary->second != PrimaryStat::None || value.contains("statusTag") || value.value("usesHeart",false)))
		throw std::runtime_error(field + " removal skills cannot deal damage or inflict a status");
	if (!removal && value.contains("remove")) throw std::runtime_error(field + ".remove requires cleanse or dispel");
	const bool standalone = buff || effect->second == SkillEffect::Debuff ||
		effect->second == SkillEffect::Skip || effect->second == SkillEffect::Status;
	if (standalone
		&& (tag.empty() || power || primary->second != PrimaryStat::None))
		throw std::runtime_error(field + " requires a statusTag and no power or primary");
	if (!tag.empty() && !standalone
		&& effect->second != SkillEffect::Strike && effect->second != SkillEffect::Spell
		&& effect->second != SkillEffect::Slow && effect->second != SkillEffect::Expose)
		throw std::runtime_error(field + ".statusTag not supported for this effect");
	const bool cover = effect->second == SkillEffect::Cover;
	if (cover && (primary->second != PrimaryStat::None || power != 0))
		throw std::runtime_error(field + " cover cannot use a damage stat or power");
	if (value.contains("canAttackAfterMove") && !value.at("canAttackAfterMove").is_boolean())
		throw std::runtime_error(field + ".canAttackAfterMove must be a boolean");
	const bool ally = cover || effect->second == SkillEffect::Heal || effect->second == SkillEffect::Empower
		|| effect->second == SkillEffect::Haste;
	SkillTarget target = ally ? SkillTarget::Ally : SkillTarget::Enemy;
	if (buff || cleanse || effect->second == SkillEffect::Shield || effect->second == SkillEffect::Heal)
	{
		// Legacy healing spells only targeted teammates unless explicitly configured otherwise.
		const auto scope = value.value("target", effect->second == SkillEffect::Heal ? "otherAlly" : "ally");
		if (scope == "ally") target = SkillTarget::Friendly;
		else if (scope == "self") target = SkillTarget::Self;
		else if (scope == "otherAlly") target = SkillTarget::Ally;
		else throw std::runtime_error(field + ".target expected ally, otherAlly or self");
	}
	else if (value.contains("target")) throw std::runtime_error(field + ".target requires heal, buff, shield or cleanse");
	const int radius = integer(value.value("radius", json(0)), 0, field + ".radius");
	if (cover && radius) throw std::runtime_error(field + " cover requires one ally");
	if (value.contains("usesHeart") && !value.at("usesHeart").is_boolean())
		throw std::runtime_error(field + ".usesHeart must be a boolean");
	SkillDefinition skill{ id, primary->second, cost, range, target,
		effect->second, power, value.value("canAttackAfterMove", true), readMotion(value, field, dir, cache),
		value.value("usesHeart", false), radius, tag };
	if (value.contains("damagePercent"))
	{
		skill.damagePercent = integer(value.at("damagePercent"), 1, field + ".damagePercent");
		if (skill.damagePercent > 500 || (skill.effect != SkillEffect::Spell && skill.effect != SkillEffect::Strike))
			throw std::runtime_error(field + ".damagePercent requires a spell or strike and a percentage in 1..500");
	}
	skill.descriptionKey = value.value("descriptionKey", "");
	skill.motion.impactScale = number(value, "impactScale", 1.f, 5.f, field);
	if (skill.motion.impactScale <= 0.f) throw std::runtime_error(field + ".impactScale must be positive");
	skill.motion.impactPerTarget = value.value("impactPerTarget", false);
	if (value.contains("outerRings"))
	{
		const auto& rings = value.at("outerRings");
		if (!rings.is_array() || !radius || rings.size() != static_cast<std::size_t>(radius)
			|| (skill.effect != SkillEffect::Spell && skill.effect != SkillEffect::Strike))
			throw std::runtime_error(field + ".outerRings requires one row per outer attack distance");
		for (const auto& ring : rings)
		{
			requireKeys(ring, {"damagePercent","statusChance"}, field + ".outerRings");
			const auto damage = integer(ring.at("damagePercent"), 1, field + ".outerRings.damagePercent");
			const auto chance = ring.contains("statusChance") ? integer(ring.at("statusChance"), 0, field + ".outerRings.statusChance") : -1;
			if (damage > 500 || chance > 100 || (chance >= 0 && tag.empty()))
				throw std::runtime_error(field + ".outerRings invalid damage or status chance");
			skill.outerRings.push_back({damage, chance});
		}
	}
	if (value.contains("launchFromNextCell"))
	{
		if (!value.at("launchFromNextCell").is_boolean())
			throw std::runtime_error(field + ".launchFromNextCell must be a boolean");
		skill.launchFromNextCell = value.at("launchFromNextCell").get<bool>();
		if (skill.launchFromNextCell && (skill.motion.mode != AttackMode::Projectile
			|| skill.range < skill.minimumRange() || target == SkillTarget::Self || target == SkillTarget::Friendly))
			throw std::runtime_error(field + ".launchFromNextCell requires a non-self projectile with range >= 2");
	}
	if (value.contains("remove")) skill.removal = readRemoval(value.at("remove"),cleanse,field + ".remove");
	return skill;
}
}

void loadCombatConfig(const std::filesystem::path& file)
{
	try
	{
		std::ifstream input(file);
		if (!input) throw std::runtime_error("cannot open file");
		const auto root = json::parse(input);
		requireKeys(root, { "version", "defaults", "characters", "skills", "skillLevels", "maxEquippedSkills", "tactics",
			"enemyDefeatEffect", "battleSounds", "basicMeleeVisuals", "growth" }, "combat");
		if (integer(root.at("version"), 1, "version") != 1) throw std::runtime_error("unsupported version");
		CombatConfig next;
		if (root.contains("maxEquippedSkills"))
		{
			next.maxEquipped = integer(root.at("maxEquippedSkills"), 1, "maxEquippedSkills");
			if (next.maxEquipped > 5) throw std::runtime_error("maxEquippedSkills must be 1..5");
		}
		if (root.contains("skillLevels")) next.defaultSkillLevel = readSkillLevels(root.at("skillLevels"));
		if (root.contains("growth"))
		{
			const auto& growth = root.at("growth");
			next.growth = readGrowth(growth);
			readExperience(file.parent_path() / fileName(growth.at("experience"), "growth.experience"), next.growth);
		}
		if (root.contains("tactics")) next.tactics = readTactics(root.at("tactics"));
		const auto& definitions = root.at("skills");
		if (!definitions.is_object()) throw std::runtime_error("skills must be an object");
		const auto effects = file.parent_path().parent_path() / "battles" / "effects";
		if (root.contains("enemyDefeatEffect"))
			next.enemyDefeat = readDefeatVisual(effects / fileName(root.at("enemyDefeatEffect"), "enemyDefeatEffect"));
		VisualCache cache;
		for (const auto& [id, row] : definitions.items())
		{
			auto base = row;
			if (row.contains("levels")) base.erase("levels");
			next.skills.emplace(id, readSkill(id, base, effects, cache));
			if (!row.contains("levels")) continue;
			const auto& levels = row.at("levels");
			const auto field = "skills." + id + ".levels";
			if (!levels.is_array() || levels.empty() || levels.size() > 4)
				throw std::runtime_error(field + " requires one to four upgrades");
			for (const auto& patch : levels)
			{
				requireKeys(patch, {"powerBonus","range","radius","cost","damagePercent","statusTag",
					"impactScale","impactPerTarget","outerRings","descriptionKey"}, field);
				if (patch.empty()) throw std::runtime_error(field + " empty upgrade");
				auto ranked = base;
				for (const auto& [key, value] : patch.items())
					if (key != "powerBonus") ranked[key] = value;
				const int bonus = integer(patch.value("powerBonus", json(0)), 0, field + ".powerBonus");
				const int power = next.skills.at(id).power;
				if (bonus > INT32_MAX - power) throw std::runtime_error(field + " power overflow");
				if (bonus) ranked["power"] = power + bonus;
				auto def = readSkill(id, ranked, effects, cache);
				def.powerBonus = bonus;
				next.skillRanks[id].push_back(std::move(def));
			}
		}
		if (root.contains("basicMeleeVisuals"))
		{
			const auto& rows = root.at("basicMeleeVisuals");
			if (!rows.is_object()) throw std::runtime_error("basicMeleeVisuals must be an object");
			for (const auto& [actor, name] : rows.items())
			{
				if (actor.empty()) throw std::runtime_error("basicMeleeVisuals requires a character ID");
				const auto id = fileName(name, "basicMeleeVisuals." + actor);
				auto& visual = cache[id];
				if (!visual) visual = readVisual(effects / id);
				next.basicMeleeVisuals.emplace(actor, visual);
			}
		}
		if (root.contains("battleSounds"))
			readBattleSounds(effects.parent_path() / "sounds" / fileName(root.at("battleSounds"), "battleSounds"), next);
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
	fixture.enemyDefeat = config.enemyDefeat;
	fixture.basicMeleeVisuals = config.basicMeleeVisuals;
	fixture.sounds.entries = config.sounds.entries;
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

const BattleSounds& battleSounds() { return config.sounds; }

std::shared_ptr<const AttackVisual> basicMeleeVisualFor(const std::string& actorId)
{
	const auto it = config.basicMeleeVisuals.find(actorId);
	return it == config.basicMeleeVisuals.end() ? nullptr : it->second;
}

const DefeatVisual* enemyDefeatEffect()
{
	return config.enemyDefeat ? &*config.enemyDefeat : nullptr;
}

SkillLoadout readSkillLoadout(const json& row, const std::string& field)
{
	return parseLoadout(row, field, config);
}

void validateEquippedSkills(const std::vector<std::string>& learned, const std::vector<std::string>& equipped,
	const std::string& field)
{
	validateSlots(learned, equipped, field, maxEquippedSkills());
}

std::vector<std::string> restoreEquippedSkills(const std::string& actor, const std::vector<std::string>& learned,
	std::vector<std::string> equipped)
{
	// Only migrate explicitly retired skills. Still reject unknown, duplicate or unearned slots.
	if (const auto it = config.characters.find(actor); it != config.characters.end())
	{
		const auto& retired = it->second.retiredSkills;
		std::erase_if(equipped, [&](const auto& id) {
			return std::find(retired.begin(), retired.end(), id) != retired.end() &&
				std::find(learned.begin(), learned.end(), id) == learned.end();
		});
	}
	validateEquippedSkills(learned, equipped, "save " + actor);
	return equipped;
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

const GrowthRules& growthRules() { return config.growth; }

int skillGrowthLimit(const std::string& id)
{
	const auto it = config.skillRanks.find(id);
	return it == config.skillRanks.end() ? 1 :
		std::min(config.defaultSkillLevel.maximum, 1 + static_cast<int>(it->second.size()));
}

SkillLevel skillLevelFor(const std::string& actorId, const std::string& skillId, const CharacterGrowth& growth)
{
	auto level = config.defaultSkillLevel;
	if (const auto actor = config.characters.find(actorId); actor != config.characters.end())
	{
		const auto& levels = actor->second.skillLevels;
		if (const auto it = levels.find(skillId); it != levels.end()) level.current = it->second;
	}
	if (config.skillRanks.contains(skillId)) level.maximum = skillGrowthLimit(skillId);
	level.current = std::min(level.maximum, level.current + growth.spentRanks(false, skillId));
	return level;
}

const SkillDefinition* skillAtLevel(const std::string& id, int level)
{
	const auto it = config.skillRanks.find(id);
	if (level <= 1 || it == config.skillRanks.end()) return findSkillDefinition(id);
	return &it->second.at(level - 2);
}

const SkillDefinition* actorSkill(const std::string& actor, const std::string& id, const CharacterGrowth& growth)
{
	return skillAtLevel(id, skillLevelFor(actor, id, growth).current);
}

std::string skillEffectKey(SkillEffect effect)
{
	for (const auto& [name, value] : skillEffects)
		if (value == effect) return name;
	throw std::logic_error("unknown skill effect");
}

void validateStatusSkills(const BattleRules& rules)
{
	const auto validate = [&](const SkillDefinition& skill) {
		const auto& id = skill.id;
		for (const auto& tag : skill.removal.tags)
		{
			const auto it = rules.statuses.find(tag);
			if (it == rules.statuses.end()) fail("skills." + id + ".remove.tags unknown status " + tag);
			const auto& effect = it->second.effect;
			if ((skill.effect == SkillEffect::Dispel) != effect.beneficial ||
				(!effect.beneficial && !(effect.modifiers.empty() ? skill.removal.ailments : skill.removal.debuffs)))
				fail("skills." + id + ".remove.tags incompatible status " + tag);
		}
		if (skill.statusTag.empty()) return;
		const auto it = rules.statuses.find(skill.statusTag);
		if (it == rules.statuses.end())
			fail("skills." + id + " unknown statusTag " + skill.statusTag);
		if ((skill.effect == SkillEffect::Buff) != it->second.effect.beneficial)
			fail("skills." + id + " buff and hostile status types do not match");
		if (skill.effect == SkillEffect::Debuff && it->second.effect.modifiers.empty())
			fail("skills." + id + " requires a stat penalty");
		if (skill.effect == SkillEffect::Skip && !it->second.effect.skip)
			fail("skills." + id + " requires a skipping status");
	};
	for (const auto& [id, skill] : config.skills)
	{
		validate(skill);
		if (const auto it = config.skillRanks.find(id); it != config.skillRanks.end())
			for (const auto& rank : it->second) validate(rank);
	}
}

const SkillDefinition* findSkillDefinition(const std::string& id)
{
	const auto found = config.skills.find(id);
	return found == config.skills.end() ? nullptr : &found->second;
}
}
