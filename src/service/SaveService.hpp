#pragma once
#include "../manager/MapManger.hpp"
#include "Story.hpp"
#include <array>
#include <set>
#include <filesystem>
#include <optional>
#include <string>
#include <unordered_set>
#include <vector>

namespace maptool
{
struct SavedMember
{
	std::string id;
	int hp = 0;
	int mp = 0;
	std::optional<std::vector<std::string>> equippedSkills;
	std::optional<CharacterGrowth> growth;
	std::vector<std::string> traitOrder;
	std::vector<std::string> growthOrder;
	std::vector<std::string> skillOrder;
};

struct SaveSummary
{
	int chapter = 0;
	std::string mapName;
	std::string savedAt;
};

struct SaveRecord
{
	SaveSummary summary;
	Cell worldMap;
	Cell tile;
	std::string characterId;
	std::string direction;
	std::vector<SavedMember> party;
	std::optional<StoryProgress> story;
	std::optional<Inventory> inventory;
	std::vector<std::pair<std::string, std::string>> fieldAllocations; // Games without a story.
	std::unordered_set<std::string> defeated;
	std::unordered_set<std::string> defeatedOnMap;
	// World visits use stable chapter and map coordinates, never UI labels or pin positions.
	std::set<std::array<int, 3>> visitedWorldMaps;
	// Tile and crossing history is scoped to the current chapter.
	std::set<std::array<int, 4>> visitedTiles;
	std::vector<std::pair<Cell, Cell>> visitedPaths;
};

enum class SlotStatus { Empty, Saved, Damaged };

struct SaveSlotInfo
{
	SlotStatus status = SlotStatus::Empty;
	std::optional<SaveSummary> summary;
	bool hasBackup = false;
};

class SaveService
{
public:
	explicit SaveService(const std::filesystem::path& resources);
	std::vector<SaveSlotInfo> slots() const;
	static void runSelfTests();
	SaveRecord load(int slot, bool backup) const;
	void save(int slot, const SaveRecord& record, bool overwrite, bool preserveBackup = false) const;

private:
	void migrateSlots(const std::filesystem::path& legacy) const;
	std::filesystem::path slotPath(int slot, bool backup = false) const;
	SaveRecord read(const std::filesystem::path& file) const;
	std::optional<SaveRecord> validRecord(const std::filesystem::path& file) const;

	std::filesystem::path directory_;
	int gameId_{};
	int slotCount_{};
};
}
