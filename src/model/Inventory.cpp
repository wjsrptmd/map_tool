#include "Inventory.hpp"
#include "PartyMember.hpp"
#include "../battle/BattleTypes.hpp"
#include "../util/Log.hpp"
#include <algorithm>
#include <fstream>
#include <limits>
#include <stdexcept>

namespace maptool
{
namespace
{
constexpr int maxCount = Inventory::stackLimit;

bool validGold(const nlohmann::json& value)
{
	return value.is_number_integer() && value >= 0 && value <= std::numeric_limits<int>::max();
}

int quantity(const nlohmann::json& value)
{
	if (!value.is_number_integer() || value < 1 || value > maxCount)
		throw std::runtime_error("invalid inventory quantity");
	return value.get<int>();
}

const std::map<std::string, int BattleStats::*> attributes{
	{"attack", &BattleStats::attack}, {"magic", &BattleStats::magic}, {"defense", &BattleStats::defense},
	{"resistance", &BattleStats::resistance}, {"move", &BattleStats::move},
	{"evasion", &BattleStats::evasion}, {"critical", &BattleStats::critical}, {"statusResistance", &BattleStats::statusResistance}
};
}

int equipmentStat(const BattleStats& stats, const std::string& stat)
{
	return stats.*attributes.at(stat);
}

void applyEquipment(BattleStats& stats, const EquipmentBonuses& bonuses)
{
	for (const auto& [stat, amount] : bonuses)
	{
		auto& value = stats.*attributes.at(stat);
		value = static_cast<int>(std::min<std::int64_t>(INT32_MAX, std::int64_t(value) + amount));
	}
}

int ItemDefinition::recoverable(int current, int limit) const
{
	if (equipment() || current >= limit || (stat != "hp" && stat != "mp")) return 0;
	return std::min(amount, limit - current);
}

bool Inventory::collect(const Pickup& reward)
{
	if (reward.amount <= 0) return false;
	if (reward.item.empty())
	{
		if (reward.amount > std::numeric_limits<int>::max() - gold) return false;
		gold += reward.amount;
	}
	else
	{
		if (reward.amount > stackLimit - count(reward.item)) return false;
		counts[reward.item] += reward.amount;
	}
	return true;
}

int Inventory::count(const std::string& id) const
{
	const auto it = counts.find(id);
	return it == counts.end() ? 0 : it->second;
}

std::string Inventory::equipped(const std::string& member, const std::string& slot) const
{
	const auto it = loadouts.find(member);
	if (it == loadouts.end()) return {};
	const auto entry = it->second.find(slot);
	return entry == it->second.end() ? std::string{} : entry->second;
}

int Inventory::spare(const std::string& id) const
{
	int n = count(id);
	// Absent companions still own the gear in their saved loadouts.
	for (const auto& [member, slots] : loadouts)
		for (const auto& [slot, equippedId] : slots)
			if (equippedId == id) --n;
	return std::max(0, n);
}

int Inventory::tradeLimit(const ShopOffer& offer, bool selling) const
{
	if (offer.item.empty() || !offer.validPrices()) return 0;
	if (offer.buy == 0) return selling ? 0 : maxCount - count(offer.item);
	if (selling) return std::min(spare(offer.item), (std::numeric_limits<int>::max() - gold) / offer.sell);
	return std::min(maxCount - count(offer.item), gold / offer.buy);
}

bool Inventory::trade(const Trade& request)
{
	const auto& [offer, selling, n] = request;
	// Check both balances before multiplication. The save format excludes empty stacks.
	if (n <= 0 || n > tradeLimit(offer, selling)) return false;
	if (selling)
	{
		if ((counts.at(offer.item) -= n) == 0) counts.erase(offer.item);
		gold += n * offer.sell;
	}
	else
	{
		counts[offer.item] += n;
		gold -= n * offer.buy;
	}
	return true;
}

void to_json(nlohmann::json& out, const Inventory& bag)
{
	out = {{"counts", bag.counts}, {"loadouts", bag.loadouts}, {"gold", bag.gold}};
}

void from_json(const nlohmann::json& in, Inventory& bag)
{
	const auto& counts = in.at("counts");
	const auto& gear = in.at("loadouts");
	if (!counts.is_object() || !gear.is_object()) throw std::runtime_error("invalid inventory");
	Inventory next;
	if (in.contains("gold"))
	{
		const auto& value = in.at("gold");
		if (!validGold(value)) throw std::runtime_error("invalid gold balance");
		next.gold = value.get<int>();
	}
	for (const auto& [id, amount] : counts.items())
		next.counts[id] = quantity(amount);
	next.loadouts = gear.get<decltype(next.loadouts)>();
	bag = std::move(next);
}

const ItemDefinition& ItemCatalog::get(const std::string& id) const
{
	const auto it = std::find_if(items_.begin(), items_.end(), [&](const auto& item) { return item.id == id; });
	if (it == items_.end()) fail("unknown inventory item " + id);
	return *it;
}

void ItemCatalog::load(const std::filesystem::path& file)
{
	*this = {};
	if (!std::filesystem::exists(file)) return;
	try
	{
		std::ifstream stream(file);
		const auto data = nlohmann::json::parse(stream);
		if (data.at("version") != 1 || !data.at("items").is_array() || !data.at("starting").is_object())
			fail("invalid inventory format");
		if (data.contains("battleRange"))
		{
			const auto& range = data.at("battleRange");
			if (!range.is_number_integer() || range < 0 || range > 9999) fail("invalid battleRange");
			battleRange_ = range.get<int>();
		}
		std::set<std::string> ids;
		for (const auto& row : data.at("items"))
		{
			auto& item = items_.emplace_back();
			item.id = row.at("id").get<std::string>();
			item.icon = row.at("icon").get<std::string>();
			item.stat = row.at("stat").get<std::string>();
			item.amount = quantity(row.at("amount"));
			item.slot = row.value("slot", "");
			item.owner = row.value("owner", "");
			item.previousSlot = row.value("previousSlot", "");
			if (!item.previousSlot.empty() && (!item.equipment() || item.slot == item.previousSlot))
				fail("invalid previous slot for " + item.id);
			if (item.id.empty() || item.icon.empty() || !ids.insert(item.id).second
				|| (item.equipment() ? !attributes.contains(item.stat)
					: (!item.owner.empty() || (item.stat != "hp" && item.stat != "mp"))))
				fail("invalid inventory item " + item.id);
		}
		if (data.contains("victoryDrops"))
		{
			const auto& table = data.at("victoryDrops");
			if (!table.is_object()) fail("invalid victoryDrops");
			for (const auto& [foe, drops] : table.items())
			{
				if (foe.empty() || !drops.is_object()) fail("invalid victoryDrops for " + foe);
				auto& rule = drops_[foe];
				const bool legacy = !drops.contains("items") && !drops.contains("gold");
				if (!legacy)
				{
					for (const auto& [key, value] : drops.items())
						if (key != "gold" && key != "items") fail("unknown victoryDrops key " + foe + "." + key);
					if (drops.contains("gold"))
					{
						const auto& value = drops.at("gold");
						if (!validGold(value)) fail("invalid victoryDrops gold for " + foe);
						rule.gold = value.get<int>();
					}
					if (!drops.contains("items")) continue;
				}
				const auto& items = legacy ? drops : drops.at("items");
				if (!items.is_object()) fail("invalid victoryDrops items for " + foe);
				for (const auto& [id, spec] : items.items())
				{
					get(id);
					// Original flat rows used an integer for a guaranteed stack.
					if (legacy)
					{
						rule.items.emplace(id, Drop{quantity(spec), 100.0});
						continue;
					}
					if (!spec.is_object() || spec.size()!=2 || !spec.contains("count") || !spec.contains("chancePercent"))
						fail("expected count and chancePercent for " + foe + "." + id);
					const auto& chance = spec.at("chancePercent");
					if (!chance.is_number() || chance < 0 || chance > 100)
						fail("invalid chancePercent for " + foe + "." + id);
					rule.items.emplace(id, Drop{quantity(spec.at("count")), chance.get<double>()});
				}
			}
		}
		for (const auto& [member, kit] : data.at("starting").items())
		{
			if (member.empty() || !kit.at("equip").is_array() || !kit.at("bag").is_object()) fail("invalid starting kit");
			auto& start = kits_[member];
			if (kit.contains("gold"))
			{
				const auto& value = kit.at("gold");
				if (!validGold(value)) fail("invalid starting." + member + ".gold");
				start.gold = value.get<int>();
			}
			for (const auto& id : kit.at("equip"))
			{
				const auto& item = get(id.get<std::string>());
				if (!item.equipment() || (!item.owner.empty() && item.owner != member)
					|| !start.equipment.emplace(item.slot, item.id).second) fail("invalid starting equipment for " + member);
			}
			for (const auto& [id, amount] : kit.at("bag").items())
				start.supplies[get(id).id] = quantity(amount);
		}
		for (const auto& item : items_)
			if (!item.owner.empty() && !kits_.contains(item.owner)) fail("unknown owner for " + item.id);
	}
	catch (const std::exception& e) { fail(std::string("config/inventory.json: ") + e.what()); }
}

int ItemCatalog::startingGold(const std::string& leader) const
{
	const auto kit = kits_.find(leader);
	return kit == kits_.end() ? 0 : kit->second.gold;
}

VictoryLoot ItemCatalog::awardDrops(Inventory& bag, const std::vector<std::string>& foes, std::mt19937_64& rng) const
{
	VictoryLoot result;
	const int oldGold = bag.gold;
	std::map<std::string, int> totals;
	for (const auto& foe : foes)
	{
		const auto row = drops_.find(foe);
		if (row == drops_.end()) continue;
		const auto& rule = row->second;
		bag.gold += std::min(rule.gold, std::numeric_limits<int>::max() - bag.gold);
		// Roll once per spawn and item, then combine the successful stacks for the party.
		for (const auto& [id, drop] : rule.items)
		{
			if (drop.chancePercent <= 0) continue;
			if (drop.chancePercent < 100 && !std::bernoulli_distribution(drop.chancePercent / 100.0)(rng)) continue;
			totals[id] = std::min(maxCount, totals[id] + drop.count);
		}
	}
	result.gold = bag.gold - oldGold;
	for (const auto& item : items_)
	{
		const auto it = totals.find(item.id);
		if (it == totals.end()) continue;
		const int gained = std::min(it->second, maxCount - bag.count(item.id));
		if (gained <= 0) continue;
		bag.counts[item.id] += gained;
		result.items.push_back({item.id, item.icon, gained});
	}
	return result;
}

void ItemCatalog::updateBonuses(const Inventory& bag, PartyMember& member) const
{
	member.gear.clear();
	if (const auto it = bag.loadouts.find(member.id); it != bag.loadouts.end())
		for (const auto& [slot, id] : it->second)
		{
			const auto& item = get(id);
			member.gear[item.stat] += item.amount;
		}
}

void ItemCatalog::sync(Inventory& bag, std::vector<PartyMember>& party) const
{
	// Validate saved copies before granting new kits, including equipment of absent companions.
	auto remaining = bag.counts;
	for (const auto& [id, count] : bag.counts)
	{
		get(id);
		if (count <= 0 || count > maxCount) fail("invalid count for " + id);
	}
	for (auto& [member, slots] : bag.loadouts)
	{
		if (!kits_.contains(member)) fail("unknown inventory member " + member);
		// Only explicitly renamed slots can migrate. Never replace another equipped copy.
		std::map<std::string, std::string> restored;
		for (const auto& [slot, id] : slots)
		{
			const auto& item = get(id);
			if (slot.empty() || (slot != item.slot && slot != item.previousSlot)
				|| (!item.owner.empty() && item.owner != member) || --remaining[id] < 0
				|| !restored.emplace(item.slot, id).second)
				fail("invalid equipped item " + id);
		}
		slots = std::move(restored);
	}
	const auto give = [&](const std::string& id, int count) {
		if (bag.counts[id] > maxCount - count) fail("too many copies of " + id);
		bag.counts[id] += count;
	};
	for (auto& member : party)
	{
		const auto kit = kits_.find(member.id);
		if (kit != kits_.end() && bag.loadouts.try_emplace(member.id, kit->second.equipment).second)
		{
			for (const auto& [slot, id] : kit->second.equipment) give(id, 1);
			for (const auto& [id, count] : kit->second.supplies) give(id, count);
		}
		updateBonuses(bag, member);
	}
}

ItemAction ItemCatalog::action(const Inventory& bag, const PartyMember& member, const ItemDefinition& item) const
{
	if (!member.profile || bag.count(item.id) <= 0) return ItemAction::Unavailable;
	if (!item.equipment())
	{
		const bool full = item.stat == "hp" ? member.hp >= member.maxHp : member.mp >= member.maxMp;
		return full ? ItemAction::Full : ItemAction::Use;
	}
	if (!bag.loadouts.contains(member.id) || (!item.owner.empty() && item.owner != member.id)) return ItemAction::Restricted;
	if (bag.equipped(member.id, item.slot) == item.id) return ItemAction::Remove;
	return bag.spare(item.id) > 0 ? ItemAction::Equip : ItemAction::InUse;
}

bool ItemCatalog::apply(Inventory& bag, PartyMember& member, const std::string& id) const
{
	const auto& item = get(id);
	switch (action(bag, member, item))
	{
	case ItemAction::Use:
	{
		auto& value = item.stat == "hp" ? member.hp : member.mp;
		const int limit = item.stat == "hp" ? member.maxHp : member.maxMp;
		value += item.recoverable(value, limit);
		if (--bag.counts.at(id) == 0) bag.counts.erase(id);
		return true;
	}
	case ItemAction::Remove: bag.loadouts.at(member.id).erase(item.slot); break;
	case ItemAction::Equip: bag.loadouts.at(member.id)[item.slot] = id; break;
	default: return false;
	}
	updateBonuses(bag, member);
	return true;
}
}
