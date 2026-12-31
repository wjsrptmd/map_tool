#include "SaveService.hpp"
#include "../util/Log.hpp"
#include "../model/Localization.hpp"
#include <nlohmann/json.hpp>
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <chrono>
#include <cstdint>
#include <ctime>
#include <format>
#include <fstream>
#include <limits>
#include <sstream>
#include <stdexcept>
#include <system_error>

namespace maptool
{
namespace
{
using nlohmann::json;
namespace fs = std::filesystem;
constexpr int storySaveVersion = 2;

json readJson(const fs::path& file)
{
	std::ifstream input(file, std::ios::binary);
	if (!input) throw std::runtime_error("cannot open " + file.generic_string());
	return json::parse(input);
}

int integer(const json& value, int minimum = 0)
{
	if (!value.is_number_integer()
		|| (value.is_number_unsigned() && value.get<std::uint64_t>() > (std::numeric_limits<int>::max)()))
		throw std::runtime_error("invalid save integer");
	const auto number = value.get<std::int64_t>();
	if (number < minimum || number > (std::numeric_limits<int>::max)())
		throw std::runtime_error("save integer out of range");
	return static_cast<int>(number);
}

std::string requiredText(const json& value)
{
	auto text = value.get<std::string>();
	if (text.empty()) throw std::runtime_error("missing save text");
	return text;
}

std::string slotDate(const std::string& timestamp)
{
	std::chrono::sys_seconds time;
	std::istringstream input(timestamp);
	input >> std::chrono::parse("%FT%TZ", time);
	if (!input || std::format("{:%FT%TZ}", time) != timestamp)
		throw std::runtime_error("invalid save timestamp");
	const auto raw = std::chrono::system_clock::to_time_t(time);
	std::tm local{};
	char date[32]{};
	if (localtime_s(&local, &raw) == 0 && std::strftime(date, sizeof(date), "%Y-%m-%d %H:%M:%S", &local))
		return date;
	return std::format("{:%F %T} UTC", time);
}

Cell cell(const json& value, int minimum = 0)
{
	return { integer(value.at("x"), minimum), integer(value.at("y"), minimum) };
}

std::unordered_set<std::string> ids(const json& value)
{
	if (!value.is_array()) throw std::runtime_error("invalid defeated enemy list");
	std::unordered_set<std::string> result;
	for (const auto& id : value)
		if (!result.insert(requiredText(id)).second) throw std::runtime_error("duplicate defeated enemy");
	return result;
}

class SlotLock
{
public:
	explicit SlotLock(fs::path file)
	{
		handle_ = CreateFileW(file.c_str(), GENERIC_WRITE | DELETE, 0, nullptr, OPEN_ALWAYS,
			FILE_ATTRIBUTE_TEMPORARY | FILE_FLAG_DELETE_ON_CLOSE, nullptr);
		if (handle_ == INVALID_HANDLE_VALUE)
			throw std::system_error(GetLastError(), std::system_category(), "cannot lock save slot");
	}
	~SlotLock() { CloseHandle(handle_); }
	SlotLock(const SlotLock&) = delete;
	SlotLock& operator=(const SlotLock&) = delete;

private:
	HANDLE handle_;
};
}

SaveService::SaveService(const fs::path& resources)
{
	const auto file = profileDirectory(resources / "config") / "save_config.json";
	if (!fs::is_regular_file(file))
		throw std::runtime_error(file.generic_string() + ": explicit gameId required for save isolation");
	std::string key;
	try
	{
		const auto config = readJson(file);
		key = "gameId";
		gameId_ = integer(config.at(key), 1);
		key = "slots";
		slotCount_ = integer(config.at(key), 1);
	}
	catch (const std::exception& e)
	{
		throw std::runtime_error(file.generic_string() + " " + key + ": " + e.what());
	}
	const auto game = std::to_string(gameId_);
	directory_ = resources.parent_path() / "saves" / game;
	migrateSlots(resources / "saves" / game);
}

void SaveService::migrateSlots(const fs::path& legacy) const
{
	std::error_code error;
	if (!fs::is_directory(legacy, error)) return;
	for (int index = 0; index < slotCount_; ++index)
	{
		const auto file = slotPath(index + 1);
		const auto backup = slotPath(index + 1, true);
		const auto oldFile = legacy / file.filename();
		const auto oldBackup = legacy / backup.filename();
		try
		{
			const bool hasFile = fs::is_regular_file(oldFile);
			const bool hasBackup = fs::is_regular_file(oldBackup);
			if (!hasFile && !hasBackup) continue;
			fs::create_directories(directory_);
			const SlotLock lock(file.wstring() + L".lock");
			// Never mix a legacy backup with a different external slot.
			if (fs::exists(file) || fs::exists(backup))
			{
				Log::warning("kept conflicting legacy slot in " + oldFile.generic_string());
				continue;
			}
			// MoveFileW fails if the destination appears after the existence check.
			if (hasFile && !MoveFileW(oldFile.c_str(), file.c_str()))
				throw std::system_error(GetLastError(), std::system_category(), "cannot move save");
			if (hasBackup && !MoveFileW(oldBackup.c_str(), backup.c_str()))
			{
				const auto reason = GetLastError();
				if (hasFile && !MoveFileW(file.c_str(), oldFile.c_str()))
					Log::warning("primary moved but backup remains at " + oldBackup.generic_string());
				throw std::system_error(reason, std::system_category(), "cannot move backup");
			}
			Log::info("migrated save slot to " + file.generic_string());
		}
		catch (const std::exception& e)
		{
			Log::warning("save migration failed for " + oldFile.generic_string() + ": " + e.what());
		}
	}
}

void SaveService::runSelfTests()
{
	const auto root = fs::temp_directory_path() / std::format("map_tool_save_test_{}_{}", GetCurrentProcessId(), GetTickCount64());
	if (!fs::create_directory(root)) throw std::runtime_error("cannot create isolated save test directory");
	const auto expect = [](bool ok, const char* message) {
		if (!ok) throw std::runtime_error(std::string("save self-test failed: ") + message);
	};
	try
	{
		const auto resources = root / "resources";
		const auto config = resources / "config" / "save_config.json";
		const auto configure = [&](int game) {
			fs::create_directories(config.parent_path());
			std::ofstream out(config);
			out.exceptions(std::ios::badbit | std::ios::failbit);
			out << json{ { "gameId", game }, { "slots", 3 } };
			out.close();
		};
		const auto expectRejected = [&] {
			try { SaveService invalid(resources); }
			catch (const std::runtime_error& error) {
				if (std::string(error.what()).find("save_config.json") != std::string::npos) return;
				throw;
			}
			maptool::fail("unidentified game obtained a save directory");
		};
		expectRejected();
		configure(0);
		expectRejected();
		configure(1);
		SaveRecord record;
		record.summary = { 1, "test map", {} };
		record.characterId = "leader";
		record.direction = "down";
		record.party.push_back({ "leader", 10, 2 });
		SaveService first(resources);
		first.save(1, record, false);
		record.visitedPaths.emplace_back(Cell{ -1, 2 }, record.worldMap);
		record.visitedWorldMaps = {{1,-1,2}, {1,0,0}, {5,0,0}};
		record.party.front().hp = 7;
		record.party.front().equippedSkills.emplace();
		record.party.front().traitOrder = {"second", "first"};
		record.party.front().growthOrder = {"trait:first", "skill:first", "trait:second"};
		record.party.front().skillOrder = {"ice", "fire"};
		first.save(1, record, true);
		const auto external = root / "saves" / "1";
		const auto legacy = resources / "saves" / "1";
		expect(fs::is_regular_file(external / "slot-01.json") && !fs::exists(legacy), "new files outside resources");
		fs::create_directories(legacy.parent_path());
		fs::rename(external, legacy);
		fs::copy_file(legacy / "slot-01.json.bak", legacy / "slot-02.json.bak");
		SaveService migrated(resources);
		expect(migrated.load(1, false).visitedPaths == record.visitedPaths && migrated.load(1, true).visitedPaths.empty(),
			"map paths and legacy backup without exploration data");
		expect(migrated.load(1, false).visitedWorldMaps == record.visitedWorldMaps &&
			migrated.load(1, true).visitedWorldMaps.empty(), "world visits and legacy backup");
		const auto emptySelection = migrated.load(1, false).party.front().equippedSkills;
		expect(migrated.load(1, false).party.front().traitOrder == record.party.front().traitOrder &&
			migrated.load(1, true).party.front().traitOrder.empty(), "trait order round-trip and legacy default");
		expect(migrated.load(1, false).party.front().growthOrder == record.party.front().growthOrder &&
			migrated.load(1, true).party.front().growthOrder.empty(), "growth order round-trip and legacy default");
		expect(migrated.load(1, false).party.front().skillOrder == record.party.front().skillOrder &&
			migrated.load(1, true).party.front().skillOrder.empty(), "skill order round-trip and legacy default");
		expect(emptySelection && emptySelection->empty() && !migrated.load(1, true).party.front().equippedSkills,
			"empty loadout stays distinct from an older save without loadout data");
		expect(migrated.slots()[0].summary.value().mapName == "map.1.0_0", "old map name resolved by coordinates");
		expect(migrated.load(1, false).party.front().hp == 7 && migrated.load(1, true).party.front().hp == 10,
			"primary and backup migrate together");
		expect(migrated.slots()[1].status == SlotStatus::Damaged && migrated.slots()[1].hasBackup
			&& migrated.load(2, true).party.front().hp == 10, "recover a backup without primary");
		expect(fs::is_empty(legacy), "legacy files moved");
		fs::copy_file(external / "slot-01.json.bak", legacy / "slot-01.json");
		expect(SaveService(resources).load(1, false).party.front().hp == 7 && fs::exists(legacy / "slot-01.json"),
			"conflicting legacy slot preserved separately");
		fs::rename(resources, root / "old_bundle");
		configure(2);
		SaveService second(resources);
		expect(second.slots()[0].status == SlotStatus::Empty, "different game has empty slots");
		record.party.front().hp = 4;
		auto& savedGrowth = record.party.front().growth.emplace();
		savedGrowth.level = 3;
		savedGrowth.sp = 1;
		savedGrowth.exp = 27;
		savedGrowth.skills["spell"] = 1;
		savedGrowth.skillCosts["spell"] = {growthRules().upgradeCost(1)};
		savedGrowth.earnedStatPoints = 2 * growthRules().statPointsPerLevel;
		record.fieldAllocations.emplace_back("leader", "vit");
		second.save(1, record, false);
		expect(second.load(1, false).party.front().growth == savedGrowth, "save partial EXP");
		expect(second.load(1, false).fieldAllocations == record.fieldAllocations, "field stat allocation");
		auto previous = readJson(second.slotPath(1, false));
		for (const auto key : {"exp", "earnedStatPoints", "skillCosts"})
			previous.at("party").at(0).at("growth").erase(key);
		std::ofstream(second.slotPath(1, false)) << previous;
		savedGrowth.exp = 0;
		expect(second.load(1, false).party.front().growth == savedGrowth, "old growth keeps ranks, level and SP");
		configure(1);
		expect(SaveService(resources).load(1, false).party.front().hp == 7 && second.load(1, false).party.front().hp == 4,
			"resource replacement keeps games separate");
	}
	catch (...)
	{
		std::error_code ignored;
		fs::remove_all(root, ignored);
		throw;
	}
	fs::remove_all(root);
	Log::info("save migration and game isolation self-tests passed");
}

fs::path SaveService::slotPath(int slot, bool backup) const
{
	if (slot < 1 || slot > slotCount_) throw std::out_of_range("invalid save slot");
	return directory_ / (std::format("slot-{:02}.json", slot) + (backup ? ".bak" : ""));
}

SaveRecord SaveService::read(const fs::path& file) const
{
	const auto data = readJson(file);
	const int version = integer(data.at("version"));
	if ((version != 1 && version != storySaveVersion) || integer(data.at("gameId"), 1) != gameId_)
		throw std::runtime_error("incompatible save version or game ID");
	const auto& player = data.at("player");
	const auto& display = data.at("display");
	SaveRecord record;
	if (version == storySaveVersion)
	{
		auto& progress = record.story.emplace();
		const auto& story = data.at("story");
		if (story.contains("allocations"))
			progress.allocations = story.at("allocations").get<decltype(progress.allocations)>();
		progress.objective = story.at("objective").get<std::string>();
		if (!story.at("history").is_array()) throw std::runtime_error("invalid story history");
		for (const auto& step : story.at("history"))
			progress.history.push_back({ requiredText(step.at("id")), integer(step.at("option"), -1) });
	}
	else if (data.contains("allocations"))
		record.fieldAllocations = data.at("allocations").get<decltype(record.fieldAllocations)>();
	const auto timestamp = requiredText(data.at("savedAt"));
	record.summary = { integer(player.at("chapter")), requiredText(display.at("mapName")), slotDate(timestamp) };
	if (record.summary.chapter < 1 || integer(display.at("chapter")) != record.summary.chapter
		|| requiredText(display.at("savedAt")) != timestamp)
		throw std::runtime_error("invalid save summary");
	constexpr int minCoord = (std::numeric_limits<int>::min)();
	record.worldMap = cell(player.at("worldMap"), minCoord);
	if (data.contains("visitedWorldMaps"))
	{
		const auto& visits = data.at("visitedWorldMaps");
		if (!visits.is_array()) throw std::runtime_error("invalid visitedWorldMaps");
		for (const auto& visit : visits)
		{
			if (!visit.is_array() || visit.size() != 3) throw std::runtime_error("invalid world visit");
			record.visitedWorldMaps.insert({integer(visit[0], 1), integer(visit[1], minCoord), integer(visit[2], minCoord)});
		}
	}
	if (data.contains("visitedPaths"))
	{
		const auto& paths = data.at("visitedPaths");
		if (!paths.is_array()) throw std::runtime_error("invalid visitedPaths");
		for (const auto& path : paths)
		{
			if (!path.is_array() || path.size() != 2) throw std::runtime_error("invalid visited path");
			record.visitedPaths.emplace_back(cell(path[0], minCoord), cell(path[1], minCoord));
		}
	}
	if (data.contains("visitedTiles"))
	{
		const auto& tiles = data.at("visitedTiles");
		if (!tiles.is_array()) throw std::runtime_error("invalid visitedTiles");
		for (const auto& t : tiles)
		{
			if (!t.is_array() || t.size() != 4) throw std::runtime_error("invalid visited tile");
			record.visitedTiles.insert({integer(t[0], minCoord), integer(t[1], minCoord), integer(t[2]), integer(t[3])});
		}
	}
	// Version 1 saves can contain a literal name from an earlier language.
	record.summary.mapName = mapNameKey(record.summary.chapter, record.worldMap.x, record.worldMap.y);
	record.tile = cell(player.at("tile"));
	record.characterId = requiredText(player.at("characterId"));
	record.direction = requiredText(player.at("direction"));
	if (record.direction != "up" && record.direction != "down" && record.direction != "left" && record.direction != "right")
		throw std::runtime_error("invalid player direction");
	const auto& party = data.at("party");
	if (!party.is_array() || party.empty()) throw std::runtime_error("invalid save party");
	for (const auto& member : party)
	{
		record.party.push_back({ requiredText(member.at("id")), integer(member.at("hp")), integer(member.at("mp")) });
		if (member.contains("equippedSkills"))
			record.party.back().equippedSkills = member.at("equippedSkills").get<std::vector<std::string>>();
		if (member.contains("traitOrder"))
			record.party.back().traitOrder = member.at("traitOrder").get<std::vector<std::string>>();
		if (member.contains("growthOrder"))
			record.party.back().growthOrder = member.at("growthOrder").get<std::vector<std::string>>();
		if (member.contains("skillOrder"))
			record.party.back().skillOrder = member.at("skillOrder").get<std::vector<std::string>>();
		if (member.contains("growth"))
		{
			const auto& data = member.at("growth");
			auto& growth = record.party.back().growth.emplace();
			growth.level = integer(data.at("level"), 1);
			growth.sp = integer(data.at("sp"));
			growth.exp = data.contains("exp") ? integer(data.at("exp")) : 0;
			if (growth.level > 10000) throw std::runtime_error("invalid saved level");
			// Pre-stat saves get credit for past levels once. Later tuning only affects new levels.
			growth.earnedStatPoints = data.contains("earnedStatPoints") ? integer(data.at("earnedStatPoints"))
				: (growth.level - 1) * growthRules().statPointsPerLevel;
			const auto readRanks = [&](const char* key, CharacterGrowth::Ranks& ranks) {
				const auto& rows = data.at(key);
				if (!rows.is_object()) throw std::runtime_error("invalid growth ranks");
				for (const auto& [id, value] : rows.items())
				{
					const int steps = integer(value, 1);
					if (id.empty() || steps > 4) throw std::runtime_error("invalid growth step");
					ranks.emplace(id, steps);
				}
			};
			readRanks("skills", growth.skills);
			readRanks("traits", growth.traits);
			if (data.contains("skillCosts"))
			{
				const auto& costs = data.at("skillCosts");
				if (!costs.is_object() || costs.size() != growth.skills.size())
					throw std::runtime_error("invalid skill payments");
				for (const auto& [id, steps] : growth.skills)
				{
					const auto& paid = costs.at(id);
					if (!paid.is_array() || paid.size() != std::size_t(steps))
						throw std::runtime_error("invalid skill payment count");
					for (const auto& value : paid)
					{
						const int cost = integer(value, 1);
						if (cost > 10000) throw std::runtime_error("invalid skill payment");
						growth.skillCosts[id].push_back(cost);
					}
				}
			}
			else
				for (const auto& [id, steps] : growth.skills)
					growth.skillCosts[id].assign(steps, growthRules().upgradeCost(1));
		}
	}
	if (data.contains("inventory")) record.inventory = data.at("inventory").get<Inventory>();
	if (record.party.front().id != record.characterId) throw std::runtime_error("invalid save party leader");
	const auto& enemies = data.at("defeatedEnemies");
	record.defeated = ids(enemies.at("permanent"));
	record.defeatedOnMap = ids(enemies.at("currentMap"));
	for (const auto& id : record.defeatedOnMap)
		if (record.defeated.contains(id)) throw std::runtime_error("conflicting defeated enemy");
	return record;
}

std::optional<SaveRecord> SaveService::validRecord(const fs::path& file) const
{
	try { return read(file); }
	catch (const std::exception&) { return std::nullopt; }
}

std::vector<SaveSlotInfo> SaveService::slots() const
{
	std::vector<SaveSlotInfo> result(static_cast<std::size_t>(slotCount_));
	for (std::size_t i = 0; i < result.size(); ++i)
	{
		auto& info = result[i];
		const int slot = static_cast<int>(i + 1);
		const auto file = slotPath(slot);
		if (auto record = validRecord(file))
		{
			info.status = SlotStatus::Saved;
			info.summary = std::move(record->summary);
		}
		const auto backup = slotPath(slot, true);
		info.hasBackup = validRecord(backup).has_value();
		if (info.status == SlotStatus::Empty)
		{
			std::error_code primaryError, backupError;
			if (fs::exists(file, primaryError) || fs::exists(backup, backupError) || primaryError || backupError)
				info.status = SlotStatus::Damaged;
		}
	}
	return result;
}

SaveRecord SaveService::load(int slot, bool backup) const
{
	return read(slotPath(slot, backup));
}

void SaveService::save(int slot, const SaveRecord& record, bool overwrite, bool preserveBackup) const
{
	const auto file = slotPath(slot);
	const auto backup = slotPath(slot, true);
	fs::create_directories(directory_);
	const SlotLock lock(file.wstring() + L".lock");
	if (!overwrite && (fs::exists(file) || fs::exists(backup)))
		throw std::runtime_error("save slot changed before writing");
	const fs::path temporary = file.wstring() + L".tmp";
	const fs::path backupTemporary = backup.wstring() + L".tmp";
	const fs::path previousBackup = backup.wstring() + L".prev.tmp";
	const auto timestamp = std::format("{:%FT%TZ}", std::chrono::floor<std::chrono::seconds>(std::chrono::system_clock::now()));
	json party = json::array();
	for (const auto& member : record.party)
	{
		party.push_back({ { "id", member.id }, { "hp", member.hp }, { "mp", member.mp } });
		if (member.equippedSkills) party.back()["equippedSkills"] = *member.equippedSkills;
		if (!member.traitOrder.empty()) party.back()["traitOrder"] = member.traitOrder;
		if (!member.growthOrder.empty()) party.back()["growthOrder"] = member.growthOrder;
		if (!member.skillOrder.empty()) party.back()["skillOrder"] = member.skillOrder;
		if (member.growth)
			party.back()["growth"] = {{"level", member.growth->level}, {"sp", member.growth->sp},
				{"exp", member.growth->exp}, {"skills", member.growth->skills},
				{"traits", member.growth->traits}, {"earnedStatPoints", member.growth->earnedStatPoints},
				{"skillCosts", member.growth->skillCosts}};
	}
	json data{
		{ "version", record.story ? storySaveVersion : 1 }, { "gameId", gameId_ }, { "savedAt", timestamp },
		{ "player", {
			{ "chapter", record.summary.chapter }, { "characterId", record.characterId }, { "direction", record.direction },
			{ "worldMap", { { "x", record.worldMap.x }, { "y", record.worldMap.y } } },
			{ "tile", { { "x", record.tile.x }, { "y", record.tile.y } } }
		} },
		{ "party", std::move(party) },
		{ "defeatedEnemies", { { "permanent", record.defeated }, { "currentMap", record.defeatedOnMap } } },
		{ "display", { { "chapter", record.summary.chapter }, { "mapName", record.summary.mapName }, { "savedAt", timestamp } } }
	};
	if (!record.visitedWorldMaps.empty()) data["visitedWorldMaps"] = record.visitedWorldMaps;
	if (!record.visitedTiles.empty()) data["visitedTiles"] = record.visitedTiles;
	for (const auto& [from, to] : record.visitedPaths)
		data["visitedPaths"].push_back(json::array({
			json{ { "x", from.x }, { "y", from.y } }, json{ { "x", to.x }, { "y", to.y } }
		}));
	if (record.inventory) data["inventory"] = *record.inventory;
	if (record.story)
	{
		auto history = json::array();
		for (const auto& step : record.story->history)
			history.push_back({ { "id", step.id }, { "option", step.option } });
		data["story"] = { { "objective", record.story->objective }, { "history", std::move(history) },
			{ "allocations", record.story->allocations } };
	}
	else if (!record.fieldAllocations.empty()) data["allocations"] = record.fieldAllocations;
	bool backupReplaced = false;
	bool hadBackup = false;
	try
	{
		std::ofstream output(temporary, std::ios::binary | std::ios::trunc);
		output.exceptions(std::ios::failbit | std::ios::badbit);
		output << data.dump(2) << '\n';
		output.close();
		read(temporary);
		if (!preserveBackup && validRecord(file))
		{
			// Keep the previous backup recoverable until primary replacement succeeds.
			hadBackup = fs::exists(backup);
			if (hadBackup) fs::copy_file(backup, previousBackup, fs::copy_options::overwrite_existing);
			fs::copy_file(file, backupTemporary, fs::copy_options::overwrite_existing);
			fs::rename(backupTemporary, backup);
			backupReplaced = true;
		}
		fs::rename(temporary, file);
	}
	catch (...)
	{
		std::error_code ignored;
		if (backupReplaced)
		{
			if (hadBackup) fs::rename(previousBackup, backup, ignored);
			else fs::remove(backup, ignored);
		}
		if (!ignored) fs::remove(previousBackup, ignored);
		fs::remove(temporary, ignored);
		fs::remove(backupTemporary, ignored);
		throw;
	}
	std::error_code ignored;
	fs::remove(previousBackup, ignored);
}
}
