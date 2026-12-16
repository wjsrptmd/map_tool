#include "BattleMapPool.hpp"
#include "BattleBoard.hpp"
#include "BattleSession.hpp"
#include "BattleTileCatalog.hpp"
#include "../model/MapFile.hpp"
#include "../util/Log.hpp"
#include <nlohmann/json.hpp>
#include <algorithm>
#include <cmath>
#include <fstream>
#include <limits>
#include <random>
#include <set>
#include <system_error>
#include <unordered_set>

namespace maptool
{
namespace
{
std::uint64_t splitMix64(std::uint64_t& state)
{
	std::uint64_t z = (state += 0x9e3779b97f4a7c15ULL);
	z = (z ^ (z >> 30)) * 0xbf58476d1ce4e5b9ULL;
	z = (z ^ (z >> 27)) * 0x94d049bb133111ebULL;
	return z ^ (z >> 31);
}

std::uint64_t mixSeed(std::uint64_t seed, std::uint64_t salt)
{
	std::uint64_t state = seed ^ salt;
	return splitMix64(state);
}

std::size_t stableIndex(std::uint64_t seed, std::size_t count)
{
	if (count == 0) maptool::fail("battle map pick has no candidates");
	std::mt19937_64 rng(seed);
	const std::uint64_t bound = (std::numeric_limits<std::uint64_t>::max() / count) * count;
	for (;;)
	{
		const std::uint64_t value = rng();
		if (value >= bound) continue;
		return static_cast<std::size_t>(value % count);
	}
}

int cellKey(Cell cell, int width)
{
	return cell.y * width + cell.x;
}

std::filesystem::path fileInsideBattles(const std::filesystem::path& battlesRoot, const std::string& relative, const std::string& where)
{
	const std::filesystem::path path(relative);
	if (path.empty() || path.is_absolute())
		maptool::fail(where + " path must be a relative path under battles");
	const auto combined = battlesRoot / path;
	std::error_code error;
	if (!std::filesystem::is_regular_file(combined, error))
		maptool::fail(where + " file not found: " + combined.generic_string());
	error.clear();
	const auto full = std::filesystem::weakly_canonical(combined, error);
	if (error) maptool::fail(where + " file not found: " + combined.generic_string());
	error.clear();
	const auto root = std::filesystem::weakly_canonical(battlesRoot, error);
	if (error) maptool::fail(where + " battles root not found: " + battlesRoot.generic_string());
	const auto fullText = full.generic_string();
	const auto rootText = root.generic_string();
	if (fullText.size() < rootText.size() || fullText.compare(0, rootText.size(), rootText) != 0
		|| (fullText.size() > rootText.size() && fullText[rootText.size()] != '/'))
		maptool::fail(where + " path escapes battles root: " + fullText);
	return full;
}

void requireObjectKeys(const nlohmann::json& object, const std::initializer_list<const char*>& allowed, const std::string& where)
{
	if (!object.is_object()) maptool::fail(where + " needs an object");
	for (const auto& item : object.items())
	{
		bool ok = false;
		for (const char* key : allowed)
			if (item.key() == key) { ok = true; break; }
		if (!ok) maptool::fail(where + " has unknown key " + item.key());
	}
}

Cell readCell(const nlohmann::json& value, const std::string& where, int width, int height)
{
	if (!value.is_array() || value.size() != 2)
		maptool::fail(where + " must be [x, y]");
	if (!value[0].is_number_integer() || !value[1].is_number_integer())
		maptool::fail(where + " coordinates must be integers");
	const Cell cell{ value[0].get<int>(), value[1].get<int>() };
	if (cell.x < 0 || cell.y < 0 || cell.x >= width || cell.y >= height)
		maptool::fail(where + " is outside the map");
	return cell;
}

Cell directionOffset(const std::string& direction)
{
	if (direction == "up") return { 0, -1 };
	if (direction == "down") return { 0, 1 };
	if (direction == "left") return { -1, 0 };
	if (direction == "right") return { 1, 0 };
	return {};
}

bool isLogicalDirection(const std::string& direction)
{
	return direction == "up" || direction == "down" || direction == "left" || direction == "right";
}

BattleBoard boardFromDefinition(const BattleMapDefinition& def)
{
	BattleBoard board(def.width, def.height, def.defaultMoveCost);
	for (const auto& cost : def.moveCosts)
		board.setEnterable(cost.cell, true, cost.cost);
	for (const Cell cell : def.blocked)
		board.setEnterable(cell, false, def.defaultMoveCost);
	for (int y = 0; y < def.height; ++y)
		for (int x = 0; x < def.width; ++x)
			board.setElevation({ x, y }, def.elevations[static_cast<std::size_t>(y)][static_cast<std::size_t>(x)]);
	for (const auto& slope : def.slopes)
		board.setSlope(slope.cell, slope.direction);
	return board;
}

bool spawnsConnected(const BattleMapDefinition& def, Cell from, Cell to)
{
	return boardFromDefinition(def).cellsConnected(from, to);
}

BattleMapDefinition loadMapFile(
	const std::filesystem::path& file,
	const std::string& expectedId,
	const BattleTileCatalog& catalog)
{
	std::ifstream in(file);
	if (!in) maptool::fail("failed to open " + file.generic_string());
	nlohmann::json root;
	try { root = nlohmann::json::parse(in); }
	catch (const std::exception& error)
	{
		maptool::fail(file.generic_string() + ": " + error.what());
	}
	const auto where = file.generic_string();
	requireObjectKeys(root, {
		"version", "id", "size", "tileCatalog", "defaultMoveCost", "tiles",
		"elevations", "slopes", "blocked", "moveCosts", "playerSpawns", "enemySpawns",
		"requireSpawnConnectivity", "drawOuterCliffs"
	}, where);

	if (!root.contains("version") || !root["version"].is_number_integer())
		maptool::fail(where + " version must be an integer");
	const int version = root["version"].get<int>();
	if (version != 2)
		maptool::fail(where + " version must be 2 (convert orthogonal maps before loading)");
	if (!root.contains("id") || !root["id"].is_string() || root["id"].get<std::string>().empty())
		maptool::fail(where + " id is required");
	const auto id = root["id"].get<std::string>();
	if (id != expectedId)
		maptool::fail(where + " id " + id + " does not match map entry " + expectedId);
	if (file.parent_path().filename().string() != id)
		maptool::fail(where + " parent folder must be named " + id);

	if (!root.contains("size") || !root["size"].is_array() || root["size"].size() != 2
		|| !root["size"][0].is_number_integer() || !root["size"][1].is_number_integer())
		maptool::fail(where + " size must be [width, height]");
	const int width = root["size"][0].get<int>();
	const int height = root["size"][1].get<int>();
	if (width < 6 || width > 12 || height < 6 || height > 12)
		maptool::fail(where + " size must be between 6 and 12");

	if (!root.contains("tileCatalog") || !root["tileCatalog"].is_string() || root["tileCatalog"].get<std::string>().empty())
		maptool::fail(where + " tileCatalog is required");
	const auto tileCatalog = root["tileCatalog"].get<std::string>();
	if (tileCatalog != catalog.id())
		maptool::fail(where + " tileCatalog must be " + catalog.id());

	if (!root.contains("defaultMoveCost") || !root["defaultMoveCost"].is_number_integer())
		maptool::fail(where + " defaultMoveCost must be an integer");
	const int defaultMoveCost = root["defaultMoveCost"].get<int>();
	if (defaultMoveCost < 1) maptool::fail(where + " defaultMoveCost must be >= 1");

	if (!root.contains("tiles") || !root["tiles"].is_array())
		maptool::fail(where + " tiles must be an array");
	if (static_cast<int>(root["tiles"].size()) != height)
		maptool::fail(where + " tiles has " + std::to_string(root["tiles"].size()) + " rows, expected " + std::to_string(height));

	BattleMapDefinition def;
	def.version = version;
	def.id = id;
	def.width = width;
	def.height = height;
	def.tileCatalog = tileCatalog;
	def.defaultMoveCost = defaultMoveCost;
	def.tiles.resize(static_cast<std::size_t>(height));
	for (int y = 0; y < height; ++y)
	{
		const auto& row = root["tiles"][static_cast<std::size_t>(y)];
		const auto rowWhere = where + " tiles[" + std::to_string(y) + "]";
		if (!row.is_array() || static_cast<int>(row.size()) != width)
			maptool::fail(rowWhere + " must have " + std::to_string(width) + " columns");
		def.tiles[static_cast<std::size_t>(y)].resize(static_cast<std::size_t>(width));
		for (int x = 0; x < width; ++x)
		{
			const auto& cell = row[static_cast<std::size_t>(x)];
			if (cell.is_null() || !cell.is_string() || cell.get<std::string>().empty())
				maptool::fail(rowWhere + "[" + std::to_string(x) + "] must be a non-empty tile id");
			def.tiles[static_cast<std::size_t>(y)][static_cast<std::size_t>(x)] = cell.get<std::string>();
		}
	}
	def.tileImages = catalog.imagesFor(def.tiles, where);

	if (!root.contains("elevations") || !root["elevations"].is_array())
		maptool::fail(where + " elevations must be an array");
	if (static_cast<int>(root["elevations"].size()) != height)
		maptool::fail(where + " elevations has " + std::to_string(root["elevations"].size())
			+ " rows, expected " + std::to_string(height));
	def.elevations.resize(static_cast<std::size_t>(height));
	for (int y = 0; y < height; ++y)
	{
		const auto& row = root["elevations"][static_cast<std::size_t>(y)];
		const auto rowWhere = where + " elevations[" + std::to_string(y) + "]";
		if (!row.is_array() || static_cast<int>(row.size()) != width)
			maptool::fail(rowWhere + " must have " + std::to_string(width) + " columns");
		def.elevations[static_cast<std::size_t>(y)].resize(static_cast<std::size_t>(width));
		for (int x = 0; x < width; ++x)
		{
			const auto& value = row[static_cast<std::size_t>(x)];
			if (!value.is_number_integer())
				maptool::fail(rowWhere + "[" + std::to_string(x) + "] must be an integer");
			const int elevation = value.get<int>();
			if (elevation < 0 || elevation > BattleBoard::kMaxElevation)
				maptool::fail(rowWhere + "[" + std::to_string(x) + "] must be between 0 and "
					+ std::to_string(BattleBoard::kMaxElevation));
			def.elevations[static_cast<std::size_t>(y)][static_cast<std::size_t>(x)] = elevation;
		}
	}

	std::unordered_set<int> blockedKeys;
	if (!root.contains("blocked") || !root["blocked"].is_array())
		maptool::fail(where + " blocked must be an array");
	for (std::size_t i = 0; i < root["blocked"].size(); ++i)
	{
		const auto cellWhere = where + " blocked[" + std::to_string(i) + "]";
		const Cell cell = readCell(root["blocked"][i], cellWhere, width, height);
		const int key = cellKey(cell, width);
		if (!blockedKeys.insert(key).second) maptool::fail(cellWhere + " repeats a cell");
		def.blocked.push_back(cell);
	}

	std::unordered_set<int> costKeys;
	if (!root.contains("moveCosts") || !root["moveCosts"].is_array())
		maptool::fail(where + " moveCosts must be an array");
	for (std::size_t i = 0; i < root["moveCosts"].size(); ++i)
	{
		const auto itemWhere = where + " moveCosts[" + std::to_string(i) + "]";
		const auto& item = root["moveCosts"][i];
		requireObjectKeys(item, { "cell", "cost" }, itemWhere);
		const Cell cell = readCell(item["cell"], itemWhere + ".cell", width, height);
		if (!item.contains("cost") || !item["cost"].is_number_integer())
			maptool::fail(itemWhere + ".cost must be an integer");
		const int cost = item["cost"].get<int>();
		if (cost < 1) maptool::fail(itemWhere + ".cost must be >= 1");
		const int key = cellKey(cell, width);
		if (blockedKeys.contains(key)) maptool::fail(itemWhere + " overlaps blocked");
		if (!costKeys.insert(key).second) maptool::fail(itemWhere + " repeats a cell");
		def.moveCosts.push_back({ cell, cost });
	}

	std::unordered_set<int> slopeKeys;
	if (!root.contains("slopes") || !root["slopes"].is_array())
		maptool::fail(where + " slopes must be an array");
	for (std::size_t i = 0; i < root["slopes"].size(); ++i)
	{
		const auto itemWhere = where + " slopes[" + std::to_string(i) + "]";
		const auto& item = root["slopes"][i];
		requireObjectKeys(item, { "cell", "direction" }, itemWhere);
		const Cell cell = readCell(item["cell"], itemWhere + ".cell", width, height);
		const int key = cellKey(cell, width);
		if (blockedKeys.contains(key)) maptool::fail(itemWhere + " is blocked");
		if (!slopeKeys.insert(key).second) maptool::fail(itemWhere + " repeats a cell");
		if (!item.contains("direction") || !item["direction"].is_string())
			maptool::fail(itemWhere + ".direction must be a string");
		const auto direction = item["direction"].get<std::string>();
		if (!isLogicalDirection(direction))
			maptool::fail(itemWhere + ".direction must be up/down/left/right");
		const Cell neighbor = cell + directionOffset(direction);
		if (neighbor.x < 0 || neighbor.y < 0 || neighbor.x >= width || neighbor.y >= height)
			maptool::fail(itemWhere + " points outside the map");
		const int fromElev = def.elevations[static_cast<std::size_t>(cell.y)][static_cast<std::size_t>(cell.x)];
		const int toElev = def.elevations[static_cast<std::size_t>(neighbor.y)][static_cast<std::size_t>(neighbor.x)];
		if (std::abs(fromElev - toElev) != 1)
			maptool::fail(itemWhere + " elevation difference must be exactly 1");
		def.slopes.push_back({ cell, direction });
	}

	auto readSpawns = [&](const char* key, std::vector<Cell>& out)
	{
		if (!root.contains(key) || !root[key].is_array() || root[key].empty())
			maptool::fail(where + " " + key + " must be a non-empty array");
		std::unordered_set<int> local;
		for (std::size_t i = 0; i < root[key].size(); ++i)
		{
			const auto cellWhere = where + " " + key + "[" + std::to_string(i) + "]";
			const Cell cell = readCell(root[key][i], cellWhere, width, height);
			const int keyIndex = cellKey(cell, width);
			if (blockedKeys.contains(keyIndex)) maptool::fail(cellWhere + " is blocked");
			if (!local.insert(keyIndex).second) maptool::fail(cellWhere + " repeats a cell");
			out.push_back(cell);
		}
	};
	readSpawns("playerSpawns", def.playerSpawns);
	readSpawns("enemySpawns", def.enemySpawns);

	std::unordered_set<int> allSpawns;
	for (const Cell cell : def.playerSpawns)
		if (!allSpawns.insert(cellKey(cell, width)).second)
			maptool::fail(where + " spawn cells overlap");
	for (const Cell cell : def.enemySpawns)
		if (!allSpawns.insert(cellKey(cell, width)).second)
			maptool::fail(where + " spawn cells overlap");

	if (root.contains("requireSpawnConnectivity"))
	{
		if (!root["requireSpawnConnectivity"].is_boolean())
			maptool::fail(where + " requireSpawnConnectivity must be a boolean");
		def.requireSpawnConnectivity = root["requireSpawnConnectivity"].get<bool>();
	}
	if (root.contains("drawOuterCliffs"))
	{
		if (!root["drawOuterCliffs"].is_boolean())
			maptool::fail(where + " drawOuterCliffs must be a boolean");
		def.drawOuterCliffs = root["drawOuterCliffs"].get<bool>();
	}
	if (def.requireSpawnConnectivity
		&& !spawnsConnected(def, def.playerSpawns.front(), def.enemySpawns.front()))
		maptool::fail(where + " first player and enemy spawns are not connected");

	return def;
}

void expect(bool ok, const char* message)
{
	if (!ok) maptool::fail(std::string("battle map pool self-test failed: ") + message);
}
}

BattleMapPool::BattleMapPool()
{
	const auto battlesRoot = projectDirectory() / "battles";
	const auto poolFile = battlesRoot / "map_pool.json";
	std::ifstream in(poolFile);
	if (!in) maptool::fail("failed to open " + poolFile.generic_string());
	nlohmann::json root;
	try { root = nlohmann::json::parse(in); }
	catch (const std::exception& error)
	{
		maptool::fail(poolFile.generic_string() + ": " + error.what());
	}
	const auto where = poolFile.generic_string();
	requireObjectKeys(root, { "version", "defaultPool", "pools", "maps", "tileImages", "terrain" }, where);
	if (!root.contains("version") || !root["version"].is_number_integer() || root["version"].get<int>() != 1)
		maptool::fail(where + " version must be 1");
	if (!root.contains("defaultPool") || !root["defaultPool"].is_string() || root["defaultPool"].get<std::string>().empty())
		maptool::fail(where + " defaultPool is required");
	defaultPool_ = root["defaultPool"].get<std::string>();
	if (!root.contains("pools") || !root["pools"].is_object() || root["pools"].empty())
		maptool::fail(where + " pools must be a non-empty object");
	if (!root.contains("maps") || !root["maps"].is_object() || root["maps"].empty())
		maptool::fail(where + " maps must be a non-empty object");

	BattleTileCatalog fieldCatalog("field");
	std::map<std::string, std::filesystem::path> tileImages;
	if (const auto overrides = root.find("tileImages"); overrides != root.end())
	{
		if (!overrides->is_object()) maptool::fail(where + " tileImages must be an object");
		for (const auto& entry : overrides->items())
		{
			if (!fieldCatalog.contains(entry.key()) || !entry.value().is_string())
				maptool::fail(where + " invalid tileImages." + entry.key());
			tileImages.emplace(entry.key(), fileInsideBattles(battlesRoot, entry.value().get<std::string>(),
				where + " tileImages." + entry.key()));
		}
	}
	const auto terrain = root.value("terrain", nlohmann::json::object());
	requireObjectKeys(terrain, { "cliffLeft", "cliffRight", "slopeFront", "slopeBack" }, where + " terrain");
	const auto terrainPath = [&](const char* key, const char* legacy) {
		if (!terrain.contains(key)) return battlesRoot / "tiles" / legacy;
		return fileInsideBattles(battlesRoot, terrain.at(key).get<std::string>(), where + " terrain." + key);
	};
	const BattleTerrainImages terrainImages{
		terrainPath("cliffLeft", "cliff_front_left.png"), terrainPath("cliffRight", "cliff_front_right.png"),
		terrainPath("slopeFront", "slope_front_left.png"), terrainPath("slopeBack", "slope_back_left.png")
	};

	for (const auto& item : root["maps"].items())
	{
		const auto& id = item.key();
		const auto mapWhere = where + " maps." + id;
		if (id.empty()) maptool::fail(mapWhere + " id is empty");
		requireObjectKeys(item.value(), { "path", "tags", "fieldTiles", "props" }, mapWhere);
		if (!item.value().contains("path") || !item.value()["path"].is_string() || item.value()["path"].get<std::string>().empty())
			maptool::fail(mapWhere + " path is required");
		if (!item.value().contains("tags") || !item.value()["tags"].is_array())
			maptool::fail(mapWhere + " tags must be an array");
		MapEntry entry;
		entry.path = item.value()["path"].get<std::string>();
		std::set<std::string> tagSet;
		for (std::size_t i = 0; i < item.value()["tags"].size(); ++i)
		{
			const auto& tag = item.value()["tags"][i];
			if (!tag.is_string() || tag.get<std::string>().empty())
				maptool::fail(mapWhere + " tags[" + std::to_string(i) + "] must be a non-empty string");
			const auto text = tag.get<std::string>();
			if (!tagSet.insert(text).second)
				maptool::fail(mapWhere + " repeats tag " + text);
			entry.tags.push_back(text);
		}
		const auto mapPath = fileInsideBattles(battlesRoot, entry.path, mapWhere);
		auto definition = loadMapFile(mapPath, id, fieldCatalog);
		definition.terrainImages = terrainImages;
		if (!item.value().value("fieldTiles", false))
			for (auto& [tile, path] : definition.tileImages)
				if (const auto image = tileImages.find(tile); image != tileImages.end()) path = image->second;
		// Scenery uses the same render queue and foot coordinates as field encounters.
		// Traversal is still defined entirely by the map's blocked cells.
		for (const auto& prop : item.value().value("props", nlohmann::json::array()))
		{
			requireObjectKeys(prop, { "image", "at", "anchor" }, mapWhere);
			const auto cell = readCell(prop.at("at"), mapWhere, definition.width, definition.height);
			const auto image = fileInsideBattles(battlesRoot, prop.at("image").get<std::string>(), mapWhere);
			const auto& anchor = prop.at("anchor");
			if (!anchor.is_array() || anchor.size() != 2) maptool::fail(mapWhere + " expected prop anchor [x,y]");
			const float x = static_cast<float>(cell.x);
			const float y = static_cast<float>(cell.y);
			definition.props.push_back({ image, anchor.at(0).get<float>(), anchor.at(1).get<float>(),
				x, y, static_cast<float>(definition.elevations[cell.y][cell.x]), x, y });
		}
		entry.definition = std::make_shared<const BattleMapDefinition>(std::move(definition));
		maps_.emplace(id, std::move(entry));
	}

	for (const auto& item : root["pools"].items())
	{
		const auto& poolId = item.key();
		const auto poolWhere = where + " pools." + poolId;
		if (poolId.empty()) maptool::fail(poolWhere + " id is empty");
		requireObjectKeys(item.value(), { "maps" }, poolWhere);
		if (!item.value().contains("maps") || !item.value()["maps"].is_array() || item.value()["maps"].empty())
			maptool::fail(poolWhere + " maps must be a non-empty array");
		std::vector<std::string> list;
		std::set<std::string> seen;
		for (std::size_t i = 0; i < item.value()["maps"].size(); ++i)
		{
			const auto& value = item.value()["maps"][i];
			if (!value.is_string() || value.get<std::string>().empty())
				maptool::fail(poolWhere + " maps[" + std::to_string(i) + "] must be a non-empty string");
			const auto mapId = value.get<std::string>();
			if (!maps_.contains(mapId))
				maptool::fail(poolWhere + " references unknown map " + mapId);
			if (!seen.insert(mapId).second)
				maptool::fail(poolWhere + " repeats map " + mapId);
			list.push_back(mapId);
		}
		pools_.emplace(poolId, std::move(list));
	}
	if (!pools_.contains(defaultPool_))
		maptool::fail(where + " defaultPool " + defaultPool_ + " is missing");
	Log::info("battle map pool loaded pools " + std::to_string(pools_.size())
		+ " maps " + std::to_string(maps_.size())
		+ " default " + defaultPool_);
}

const BattleMapDefinition& BattleMapPool::map(const std::string& id) const
{
	const auto found = maps_.find(id);
	if (found == maps_.end()) maptool::fail("unknown battle map " + id);
	return *found->second.definition;
}

BattleMapSelection BattleMapPool::pick(
	const std::string& poolId,
	const std::vector<std::string>& requiredTags,
	std::uint64_t encounterSeed) const
{
	const auto poolFound = pools_.find(poolId);
	if (poolFound == pools_.end()) maptool::fail("unknown battle map pool " + poolId);
	std::vector<std::string> candidates;
	for (const auto& mapId : poolFound->second)
	{
		const auto& entry = maps_.at(mapId);
		bool ok = true;
		for (const auto& tag : requiredTags)
		{
			if (std::find(entry.tags.begin(), entry.tags.end(), tag) == entry.tags.end())
			{
				ok = false;
				break;
			}
		}
		if (ok) candidates.push_back(mapId);
	}
	if (candidates.empty())
		maptool::fail("battle map pool " + poolId + " has no candidates for the required tags");

	BattleMapSelection selection;
	selection.encounterSeed = encounterSeed;
	selection.mapSelectionSeed = mixSeed(encounterSeed, 0x4d41505f53454c00ULL); // "MAP_SEL\0"
	selection.battleRandomSeed = mixSeed(encounterSeed, 0x42544c5f524e4400ULL); // "BTL_RND\0"
	const std::size_t index = stableIndex(selection.mapSelectionSeed, candidates.size());
	const auto& mapId = candidates[index];
	selection.definition = maps_.at(mapId).definition;
	return selection;
}

BattleMapSelection BattleMapPool::pickArena(const std::string& id, std::uint64_t encounterSeed) const
{
	const auto it = maps_.find(id);
	if (it == maps_.end()) fail("unknown battle arena " + id);
	return { it->second.definition, encounterSeed, 0, mixSeed(encounterSeed, 0x42544c5f524e4400ULL) };
}

BattleMapSelection BattleMapPool::pickDefault(std::uint64_t encounterSeed) const
{
	return pick(defaultPool_, {}, encounterSeed);
}

void BattleMapPool::runSelfTests()
{
	BattleMapPool pool;
	expect(pool.defaultPool() == "field_encounter", "default pool");
	expect(pool.map("plain_01").width == 8 && pool.map("plain_01").height == 8, "plain size");
	expect(pool.map("forest_01").width == 9 && pool.map("forest_01").height == 9, "forest size");
	expect(pool.map("corridor_01").width == 10 && pool.map("corridor_01").height == 8, "corridor size");
	expect(pool.map("plain_01").blocked.size() == 2, "plain blocked count");
	expect(pool.map("plain_01").version == 2, "plain version 2");
	expect(pool.map("plain_01").elevations.size() == 8, "plain elevations rows");
	expect(pool.map("plain_01").elevations[2][5] == 1, "plain plateau elevation");
	expect(!pool.map("plain_01").slopes.empty(), "plain slopes present");
	expect(pool.map("forest_01").moveCosts.size() >= 3, "forest move costs");
	expect(pool.map("forest_01").slopes.empty(), "forest flat slopes");
	expect(pool.map("corridor_01").blocked.size() == 48, "corridor blocked count");

	const auto a = pool.pickDefault(42);
	const auto b = pool.pickDefault(42);
	expect(a.definition->id == b.definition->id, "same seed same map");
	expect(a.mapSelectionSeed == b.mapSelectionSeed, "same mapSelectionSeed");
	expect(a.battleRandomSeed == b.battleRandomSeed, "same battleRandomSeed");
	expect(a.mapSelectionSeed != a.battleRandomSeed, "seed streams diverge");

	std::set<std::string> seen;
	for (std::uint64_t seed = 1; seed <= 64; ++seed)
		seen.insert(pool.pickDefault(seed).definition->id);
	expect(seen.size() >= 2, "multiple maps selectable");

	bool threw = false;
	try { pool.pick("missing_pool", {}, 1); }
	catch (const std::exception&) { threw = true; }
	expect(threw, "unknown pool errors");

	threw = false;
	try { pool.pick("open_only", { "forest" }, 1); }
	catch (const std::exception&) { threw = true; }
	expect(threw, "empty tag filter errors");

	{
		const auto& plain = pool.map("plain_01");
		const std::vector<BattleParticipant> allies{ { "00000001", "player" } };
		const std::vector<BattleParticipant> enemies{ { "00000005", "enemy_test" } };
		BattleSession session = BattleSession::makeEncounter(allies, enemies, plain, 99);
		expect(!session.board().at({ 3, 3 }).enterable, "plain blocked applied");
		expect(!session.board().at({ 4, 4 }).enterable, "plain blocked applied 2");
		expect(session.board().at({ 5, 2 }).elevation == 1, "plain elevation applied");
		expect(session.board().canTraverse({ 4, 2 }, { 5, 2 }), "plain slope traverse");
		expect(!session.board().canTraverse({ 5, 2 }, { 5, 3 }) || session.board().at({ 5, 3 }).elevation == 1,
			"plain plateau same height");
		expect(session.board().occupant(plain.playerSpawns.front()).has_value(), "player spawn occupied");
		expect(session.board().occupant(plain.enemySpawns.front()).has_value(), "enemy spawn occupied");
	}
	{
		const auto& forest = pool.map("forest_01");
		const std::vector<BattleParticipant> allies{ { "00000001", "player" }, { "00000002", "" } };
		const std::vector<BattleParticipant> enemies{
			{ "00000005", "enemy_a" }, { "00000005", "enemy_b" }, { "00000005", "enemy_c" }
		};
		BattleSession session = BattleSession::makeEncounter(allies, enemies, forest, 99);
		expect(session.board().at(forest.moveCosts.front().cell).moveCost == forest.moveCosts.front().cost, "forest move cost applied");
		expect(session.units().size() == 5, "forest multi unit count");
	}
	{
		const auto& corridor = pool.map("corridor_01");
		const std::vector<BattleParticipant> allies{ { "00000001", "player" } };
		const std::vector<BattleParticipant> enemies{ { "00000005", "enemy_test" } };
		BattleSession session = BattleSession::makeEncounter(allies, enemies, corridor, 99);
		int blocked = 0;
		for (int y = 0; y < session.board().height(); ++y)
			for (int x = 0; x < session.board().width(); ++x)
				if (!session.board().at({ x, y }).enterable) ++blocked;
		expect(blocked == 48, "corridor blocked applied");
	}

	Log::info("battle map pool self-tests passed");
}
}
