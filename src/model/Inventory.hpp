#pragma once
#include <filesystem>
#include <map>
#include <random>
#include <string>
#include <vector>
#include <nlohmann/json.hpp>

namespace maptool
{
struct PartyMember;
struct BattleStats;
using EquipmentBonuses = std::map<std::string, int>;
void applyEquipment(BattleStats& stats, const EquipmentBonuses& bonuses);
int equipmentStat(const BattleStats& stats, const std::string& stat);

struct ItemDefinition
{
	std::string id, icon, stat, slot, owner;
	int amount = 0;
	std::string previousSlot; // Optional slot used by older saved loadouts.
	bool equipment() const { return !slot.empty(); }
	int recoverable(int current, int limit) const;
};

struct ShopOffer
{
	std::string item;
	int buy = 0, sell = 0; // Prices from the customer's point of view.
	bool validPrices() const { return (buy == 0 && sell == 0) || (sell > 0 && sell <= buy); }
};

struct Trade
{
	ShopOffer offer;
	bool selling;
	int quantity;
};

// A single, indivisible field reward. An empty item ID denotes gold.
struct Pickup
{
	std::string item;
	int amount = 0;
};

struct Inventory
{
	static constexpr int stackLimit = 9999;
	bool collect(const Pickup& reward);
	// Counts include equipped copies. An empty loadout still records a claimed starting kit.
	std::map<std::string, int> counts;
	std::map<std::string, std::map<std::string, std::string>> loadouts;
	int gold = 0;
	int count(const std::string& id) const;
	int spare(const std::string& id) const;
	int tradeLimit(const ShopOffer& offer, bool selling) const;
	bool trade(const Trade& request);
	std::string equipped(const std::string& member, const std::string& slot) const;
	bool operator==(const Inventory&) const = default;
};

struct ItemReward
{
	std::string id, icon;
	int count;
	bool key = false; // Story items are committed by Story, never added to the shared stacks.
	bool operator==(const ItemReward&) const = default;
};

struct VictoryLoot
{
	std::vector<ItemReward> items;
	int gold = 0; // Amount credited, not the new balance.
	bool operator==(const VictoryLoot&) const = default;
};

enum class ItemAction { Unavailable, Full, Use, Equip, Remove, Restricted, InUse };

class ItemCatalog
{
public:
	void load(const std::filesystem::path& file);
	const std::vector<ItemDefinition>& items() const { return items_; }
	VictoryLoot awardDrops(Inventory& bag, const std::vector<std::string>& foes, std::mt19937_64& rng) const;
	int battleRange() const { return battleRange_; }
	int startingGold(const std::string& leader) const;
	const ItemDefinition& get(const std::string& id) const;
	void sync(Inventory& bag, std::vector<PartyMember>& party) const;
	ItemAction action(const Inventory& bag, const PartyMember& member, const ItemDefinition& item) const;
	bool apply(Inventory& bag, PartyMember& member, const std::string& id) const;
private:
	void updateBonuses(const Inventory& bag, PartyMember& member) const;
	int battleRange_ = 3;
	std::vector<ItemDefinition> items_;
	struct Kit
	{
		int gold = 0; // Only the initial leader sets the shared balance at new game.
		std::map<std::string, std::string> equipment;
		std::map<std::string, int> supplies;
	};
	std::map<std::string, Kit> kits_;
	struct Drop
	{
		int count;
		double chancePercent;
	};
	struct MonsterLoot
	{
		int gold = 0;
		std::map<std::string, Drop> items;
	};
	std::map<std::string, MonsterLoot> drops_;
};

void to_json(nlohmann::json& out, const Inventory& bag);
void from_json(const nlohmann::json& in, Inventory& bag);
}
