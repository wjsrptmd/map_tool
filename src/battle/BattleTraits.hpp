#pragma once
#include "BattleTypes.hpp"
#include <nlohmann/json.hpp>
#include <filesystem>
#include <map>

namespace maptool
{
struct SkillDefinition;
enum class TraitTrigger { Attack, Heal, Lethal, Status, TurnStart, Movement, Element, StatusModifier, BattleStart, Passive };

struct TraitDefinition
{
	TraitTrigger trigger{};
	std::string group, skill, status, kind;
	std::string entryAnimation;
	std::optional<bool> moved, rear, flank, highGround, dash, usesHeart;
	int ownerHpMax = 100, targetHpMax = 100;
	int priority = 0, uses = 0;
	bool perRound = false, hidden = false;
	int power = 0, damagePercent = 0, accuracy = 0, critical = 0, healing = 0;
	int hpPercent = 0, mpPercent = 0, mpBoost = 0, terrainDiscount = 0, move = 0;
	std::string element;
	int dealtPercent = 0, receivedPercent = 0;
	int statusAccuracy = 0, statusResistance = 0;
	int basicRange = 0, magic = 0, evasion = 0, criticalDamage = 0;
};

struct TurnRecovery
{
	int fixed = 0, maximum = 0, percent = 0, boost = 0;
	std::int64_t hundredths() const { return std::int64_t(fixed) * 100 + std::int64_t(maximum) * percent; }
	std::int64_t scaled() const { return hundredths() * (100 + boost); }
	int amount() const;
};

struct TraitEffects
{
	std::vector<std::string> ids;
	std::int64_t power = 0, damagePercent = 0, accuracy = 0, critical = 0, healing = 0;
};

struct TraitSlots
{
	std::string personal;
	std::map<std::string, std::vector<int>> retiredTraits; // Historical rank costs for save migration only.
	std::string race, element;
	std::vector<std::string> additionalClasses;
	std::map<std::string, std::string> story; // Flag -> permanent grant.
};

struct BattleTraits
{
	bool enabled = false;
	bool percentRecovery = false;
	std::map<std::string, TraitDefinition> definitions;
	std::map<std::string, std::vector<TraitDefinition>> levels;
	const TraitDefinition& atLevel(const std::string& id, int level) const;
	const TraitDefinition& definitionFor(const EquippedTrait& slot) const { return atLevel(slot.id, slot.level); }
	std::map<std::string, TraitSlots> characters;
	std::map<std::string, std::string> classes;
	std::map<std::string, std::vector<std::string>> races;
	const TraitSlots& slots(const std::string& actor) const;
	TurnRecovery recovery(const BattleUnit& unit, bool mp) const;
	int terrainDiscount(const BattleUnit& unit) const;

	static BattleTraits load(const std::filesystem::path& directory, bool training);
	static BattleTraits parse(const nlohmann::json& root);
	void equip(BattleUnit& unit, const std::set<std::string>& flags,
		const nlohmann::json* overrides = nullptr) const;
	TraitEffects evaluate(TraitTrigger trigger, const BattleUnit& owner, const BattleUnit& target,
		const SkillDefinition& skill, bool rear = false, bool flank = false,
		bool highGround = false, bool dash = false) const;
	// Commit at action end, once per owner and trait even when several targets qualify.
	void commit(BattleUnit& unit, const std::set<std::string>& activated) const;
	void resetRound(BattleUnit& unit) const;
};
}
