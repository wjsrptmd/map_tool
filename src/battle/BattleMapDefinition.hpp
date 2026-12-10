#pragma once
#include "BattleTypes.hpp"
#include <cstdint>
#include <filesystem>
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace maptool
{
struct BattleMoveCost
{
	Cell cell;
	int cost = 1;
};

struct BattleSlope
{
	Cell cell;
	std::string direction; // up, down, left, right: logical board direction toward the connected neighbor
};

struct BattleMapDefinition
{
	int version = 1;
	std::string id;
	int width = 0;
	int height = 0;
	std::string tileCatalog;
	int defaultMoveCost = 1;
	std::vector<std::vector<std::string>> tiles;
	std::vector<std::vector<int>> elevations;
	std::vector<BattleSlope> slopes;
	std::vector<Cell> blocked;
	std::vector<BattleMoveCost> moveCosts;
	std::vector<Cell> playerSpawns;
	std::vector<Cell> enemySpawns;
	bool requireSpawnConnectivity = true;
	bool drawOuterCliffs = true;
	std::map<std::string, std::filesystem::path> tileImages;
};

struct BattleMapSelection
{
	std::shared_ptr<const BattleMapDefinition> definition;
	std::uint64_t encounterSeed = 0;
	std::uint64_t mapSelectionSeed = 0;
	std::uint64_t battleRandomSeed = 0;
};
}
