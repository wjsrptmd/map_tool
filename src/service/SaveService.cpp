#include "SaveService.hpp"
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
constexpr int saveVersion = 1;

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
	const auto file = resources / "config" / "save_config.json";
	if (fs::exists(file))
	{
		const auto config = readJson(file);
		gameId_ = integer(config.at("gameId"), 1);
		slotCount_ = integer(config.at("slots"), 1);
	}
	directory_ = resources / "saves" / std::to_string(gameId_);
}

fs::path SaveService::slotPath(int slot, bool backup) const
{
	if (slot < 1 || slot > slotCount_) throw std::out_of_range("invalid save slot");
	return directory_ / (std::format("slot-{:02}.json", slot) + (backup ? ".bak" : ""));
}

SaveRecord SaveService::read(const fs::path& file) const
{
	const auto data = readJson(file);
	if (integer(data.at("version")) != saveVersion || integer(data.at("gameId"), 1) != gameId_)
		throw std::runtime_error("incompatible save version or game ID");
	const auto& player = data.at("player");
	const auto& display = data.at("display");
	SaveRecord record;
	const auto timestamp = requiredText(data.at("savedAt"));
	record.summary = { integer(player.at("chapter")), requiredText(display.at("mapName")), slotDate(timestamp) };
	if (record.summary.chapter < 1 || integer(display.at("chapter")) != record.summary.chapter
		|| requiredText(display.at("savedAt")) != timestamp)
		throw std::runtime_error("invalid save summary");
	record.worldMap = cell(player.at("worldMap"), (std::numeric_limits<int>::min)());
	record.tile = cell(player.at("tile"));
	record.characterId = requiredText(player.at("characterId"));
	record.direction = requiredText(player.at("direction"));
	if (record.direction != "up" && record.direction != "down" && record.direction != "left" && record.direction != "right")
		throw std::runtime_error("invalid player direction");
	const auto& party = data.at("party");
	if (!party.is_array() || party.empty()) throw std::runtime_error("invalid save party");
	for (const auto& member : party)
		record.party.push_back({ requiredText(member.at("id")), integer(member.at("hp")), integer(member.at("mp")) });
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
		party.push_back({ { "id", member.id }, { "hp", member.hp }, { "mp", member.mp } });
	const json data{
		{ "version", saveVersion }, { "gameId", gameId_ }, { "savedAt", timestamp },
		{ "player", {
			{ "chapter", record.summary.chapter }, { "characterId", record.characterId }, { "direction", record.direction },
			{ "worldMap", { { "x", record.worldMap.x }, { "y", record.worldMap.y } } },
			{ "tile", { { "x", record.tile.x }, { "y", record.tile.y } } }
		} },
		{ "party", std::move(party) },
		{ "defeatedEnemies", { { "permanent", record.defeated }, { "currentMap", record.defeatedOnMap } } },
		{ "display", { { "chapter", record.summary.chapter }, { "mapName", record.summary.mapName }, { "savedAt", timestamp } } }
	};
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
