#pragma once
#include "BattleMapDefinition.hpp"
#include "../manager/MapManger.hpp"
#include <functional>
#include <optional>
#include <string>
#include <vector>

namespace maptool
{
// Geometry captured when a field bump starts a battle, before any battle placement.
struct FieldBattleContact
{
	int enemyInstance = -1;
	Cell contact{};
	Cell ally{};
	Cell enemy{};
};

struct FieldBattleRequest
{
	int mapWidth = 0;
	int mapHeight = 0;
	int radius = 1;
	Cell contact{};
	Cell ally{};
	Cell enemy{};
	int allyCount = 1;
	int enemyCount = 1;
	std::function<bool(Cell)> standable;
};

struct FieldBattleLayout
{
	Cell origin{};
	int width = 0;
	int height = 0;
	int radius = 0;
	std::vector<Cell> allyCells;
	std::vector<Cell> enemyCells;
};

// Expands the contact-centered range until both sides fit. Empty when the map cannot hold them.
std::optional<FieldBattleLayout> planFieldBattle(const FieldBattleRequest& request);

class ObjectManager;

BattleMapDefinition bakeFieldBattle(
	const FieldBattleLayout& layout,
	const MapManger& maps,
	const ObjectManager& objects,
	const std::function<bool(Cell)>& enterable);

void runFieldBattleTests();
}
