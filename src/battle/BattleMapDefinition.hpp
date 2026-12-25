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

// One field-object slice, in battle-local cell space. Foot is the shared placement point.
struct BattleProp
{
	std::filesystem::path image;
	float originX = 0.f;
	float originY = 0.f;
	float footX = 0.f;
	float footY = 0.f;
	float elevation = 0.f;
	float sortX = 0.f;
	float sortY = 0.f;
	bool castShadow = false;
	bool ground = false;
};

struct BattleTerrainImages
{
	std::filesystem::path cliffLeft;
	std::filesystem::path cliffRight;
	std::filesystem::path slopeFront;
	std::filesystem::path slopeBack;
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
	// When true, traversal uses these edge masks and a height step of at most 1.
	bool fieldMovement = false;
	bool fieldTiles = false;
	std::vector<std::vector<std::uint8_t>> movementEdges;
	std::vector<BattleSlope> slopes;
	std::vector<Cell> blocked;
	std::vector<BattleMoveCost> moveCosts;
	std::vector<Cell> playerSpawns;
	std::vector<Cell> enemySpawns;
	bool requireSpawnConnectivity = true;
	bool drawOuterCliffs = true;
	// Field battle only. Halo is the battle rect plus one cell, so cliff faces use the real
	// neighbor height instead of treating everything outside the rect as elevation 0.
	Cell cliffSampleOrigin{};
	int cliffSampleHeight = 0;
	std::vector<std::vector<int>> elevationHalo;
	FieldCliffStyle fieldCliff;
	BattleTerrainImages terrainImages;
	std::map<std::string, std::filesystem::path> tileImages;
	std::vector<BattleProp> props;
};

struct BattleMapSelection
{
	std::shared_ptr<const BattleMapDefinition> definition;
	std::uint64_t encounterSeed = 0;
	std::uint64_t mapSelectionSeed = 0;
	std::uint64_t battleRandomSeed = 0;
};
}
