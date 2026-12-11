#include "FieldBattle.hpp"
#include "BattleBoard.hpp"
#include "../manager/ObjectManager.hpp"
#include "../render/IsometricProjection.hpp"
#include "../util/Log.hpp"
#include <algorithm>
#include <cmath>
#include <cstdlib>

namespace maptool
{
namespace
{
struct Range
{
	int minX = 0;
	int maxX = 0;
	int minY = 0;
	int maxY = 0;

	bool operator==(const Range& other) const noexcept
	{
		return minX == other.minX && maxX == other.maxX && minY == other.minY && maxY == other.maxY;
	}
};

void expect(bool ok, const char* message)
{
	if (!ok) maptool::fail(std::string("field battle self-test failed: ") + message);
}

std::vector<Cell> orderSide(const std::vector<Cell>& cells, bool horizontal, bool lowSide, const Range& range, Cell contact)
{
	const int edge = horizontal
		? (lowSide ? range.minX : range.maxX)
		: (lowSide ? range.minY : range.maxY);
	const int preferred = lowSide ? edge + 1 : edge - 1;
	const int perpContact = horizontal ? contact.y : contact.x;
	const auto axisOf = [&](Cell cell) { return horizontal ? cell.x : cell.y; };
	const auto perpOf = [&](Cell cell) { return horizontal ? cell.y : cell.x; };
	std::vector<Cell> ordered = cells;
	std::sort(ordered.begin(), ordered.end(), [&](Cell left, Cell right)
	{
		const bool leftPreferred = axisOf(left) == preferred;
		const bool rightPreferred = axisOf(right) == preferred;
		if (leftPreferred != rightPreferred) return leftPreferred;
		const int leftEdge = std::abs(axisOf(left) - edge);
		const int rightEdge = std::abs(axisOf(right) - edge);
		if (leftEdge != rightEdge) return leftEdge < rightEdge;
		const int leftPerp = std::abs(perpOf(left) - perpContact);
		const int rightPerp = std::abs(perpOf(right) - perpContact);
		if (leftPerp != rightPerp) return leftPerp < rightPerp;
		if (perpOf(left) != perpOf(right)) return perpOf(left) < perpOf(right);
		return axisOf(left) < axisOf(right);
	});
	return ordered;
}

bool placeSide(std::vector<Cell> cells, int count, bool horizontal, bool lowSide, const Range& range, Cell contact, std::vector<Cell>& out)
{
	if (static_cast<int>(cells.size()) < count) return false;
	const auto ordered = orderSide(cells, horizontal, lowSide, range, contact);
	out.assign(ordered.begin(), ordered.begin() + count);
	return true;
}
}

std::optional<FieldBattleLayout> planFieldBattle(const FieldBattleRequest& request)
{
	if (request.radius < 1 || request.allyCount < 1 || request.enemyCount < 1) return std::nullopt;
	if (request.mapWidth <= 0 || request.mapHeight <= 0 || !request.standable) return std::nullopt;
	const Cell contact = request.contact;
	const Cell ally = request.ally;
	const Cell enemy = request.enemy;
	if (contact.x < 0 || contact.y < 0 || contact.x >= request.mapWidth || contact.y >= request.mapHeight)
		return std::nullopt;
	if (contact != ally && contact != enemy) return std::nullopt;
	const int dx = enemy.x - ally.x;
	const int dy = enemy.y - ally.y;
	const bool horizontal = dy == 0 && dx != 0;
	const bool vertical = dx == 0 && dy != 0;
	if (!horizontal && !vertical) return std::nullopt;

	const bool allyLow = horizontal ? ally.x < enemy.x : ally.y < enemy.y;
	const int lowAnchor = horizontal ? std::min(ally.x, enemy.x) : std::min(ally.y, enemy.y);
	const int highAnchor = horizontal ? std::max(ally.x, enemy.x) : std::max(ally.y, enemy.y);
	const auto axisOf = [&](Cell cell) { return horizontal ? cell.x : cell.y; };

	const auto rangeFor = [&](int radius)
	{
		Range range;
		range.minX = std::max(0, contact.x - radius);
		range.maxX = std::min(request.mapWidth - 1, contact.x + radius);
		range.minY = std::max(0, contact.y - radius);
		range.maxY = std::min(request.mapHeight - 1, contact.y + radius);
		return range;
	};

	Range previous{ -1, -1, -1, -1 };
	for (int radius = request.radius;; ++radius)
	{
		const Range range = rangeFor(radius);
		std::vector<Cell> lowCells;
		std::vector<Cell> highCells;
		for (int y = range.minY; y <= range.maxY; ++y)
		{
			for (int x = range.minX; x <= range.maxX; ++x)
			{
				const Cell cell{ x, y };
				if (!request.standable(cell)) continue;
				const int axis = axisOf(cell);
				if (axis <= lowAnchor) lowCells.push_back(cell);
				else if (axis >= highAnchor) highCells.push_back(cell);
			}
		}
		std::vector<Cell> allies;
		std::vector<Cell> enemies;
		const bool alliesFit = placeSide(allyLow ? lowCells : highCells, request.allyCount, horizontal, allyLow, range, contact, allies);
		const bool enemiesFit = placeSide(allyLow ? highCells : lowCells, request.enemyCount, horizontal, !allyLow, range, contact, enemies);
		if (alliesFit && enemiesFit)
		{
			FieldBattleLayout layout;
			layout.origin = { range.minX, range.minY };
			layout.width = range.maxX - range.minX + 1;
			layout.height = range.maxY - range.minY + 1;
			layout.radius = radius;
			layout.allyCells = std::move(allies);
			layout.enemyCells = std::move(enemies);
			return layout;
		}
		const bool coversMap = range.minX == 0 && range.minY == 0
			&& range.maxX == request.mapWidth - 1 && range.maxY == request.mapHeight - 1;
		if (coversMap || range == previous) return std::nullopt;
		previous = range;
	}
}

namespace
{
void appendFieldProps(BattleMapDefinition& definition, const FieldBattleLayout& layout,
	const MapManger& maps, const ObjectManager& objects)
{
	const auto& map = maps.current();
	const float tile = maps.config().tileSize > 0.f ? maps.config().tileSize : 64.f;
	const int tileW = std::max(1, static_cast<int>(std::lround(tile)));
	const int tileH = std::max(1, tileW / 2);
	const int rectLeft = layout.origin.x;
	const int rectTop = layout.origin.y;
	const int rectRight = layout.origin.x + layout.width;
	const int rectBottom = layout.origin.y + layout.height;
	IsometricProjection projection({ tile, tile * 0.5f, tile * 0.25f });

	for (const ObjectInstance& instance : objects.objects(maps.currentMapX(), maps.currentMapY()))
	{
		const ObjectInfo& info = objects.object(instance.objectId);
		int padX = 1;
		int padY = 1;
		for (const ObjectRenderPart& part : info.renderParts)
		{
			padX = std::max(padX, static_cast<int>((part.imageWidth + static_cast<unsigned>(tileW) - 1) / static_cast<unsigned>(tileW)));
			padY = std::max(padY, static_cast<int>((part.imageHeight + static_cast<unsigned>(tileH) - 1) / static_cast<unsigned>(tileH)));
		}
		const int left = instance.position.x - padX;
		const int top = instance.position.y - padY;
		const int right = instance.position.x + std::max(info.size.x, 1) + padX;
		const int bottom = instance.position.y + std::max(info.size.y, 1) + padY;
		if (left >= rectRight || right <= rectLeft || top >= rectBottom || bottom <= rectTop) continue;

		const float footFieldX = static_cast<float>(instance.position.x) + info.sortAnchor.x;
		const float footFieldY = static_cast<float>(instance.position.y) + info.sortAnchor.y;
		const float elevation = map.surfaceHeight(footFieldX, footFieldY);
		for (int partIndex = 0; partIndex < static_cast<int>(info.renderParts.size()); ++partIndex)
		{
			const ObjectRenderPart& part = info.renderParts[static_cast<std::size_t>(partIndex)];
			BattleProp prop;
			prop.image = part.image;
			prop.originX = part.visualAnchor.pixelX;
			prop.originY = part.visualAnchor.pixelY;
			prop.footX = footFieldX - static_cast<float>(layout.origin.x);
			prop.footY = footFieldY - static_cast<float>(layout.origin.y);
			prop.elevation = elevation;
			if (info.authoredParts)
			{
				prop.sortX = static_cast<float>(instance.position.x) + part.sortAnchor.x - static_cast<float>(layout.origin.x);
				prop.sortY = static_cast<float>(instance.position.y) + part.sortAnchor.y - static_cast<float>(layout.origin.y);
			}
			else
			{
				const ObjectFront front = objectFrontSample(instance, info, projection);
				prop.sortX = static_cast<float>(front.cell.x) - static_cast<float>(layout.origin.x);
				prop.sortY = static_cast<float>(front.cell.y) - static_cast<float>(layout.origin.y);
			}
			definition.props.push_back(std::move(prop));
		}
	}
}
}

BattleMapDefinition bakeFieldBattle(
	const FieldBattleLayout& layout,
	const MapManger& maps,
	const ObjectManager& objects,
	const std::function<bool(Cell)>& enterable)
{
	if (layout.width <= 0 || layout.height <= 0) maptool::fail("field battle layout is empty");
	const auto& map = maps.current();
	BattleMapDefinition definition;
	definition.id = "field";
	definition.width = layout.width;
	definition.height = layout.height;
	definition.fieldMovement = true;
	definition.defaultMoveCost = 1;
	definition.drawOuterCliffs = true;
	definition.requireSpawnConnectivity = false;
	definition.tiles.assign(static_cast<std::size_t>(layout.height), std::vector<std::string>(static_cast<std::size_t>(layout.width)));
	definition.elevations.assign(static_cast<std::size_t>(layout.height), std::vector<int>(static_cast<std::size_t>(layout.width)));
	definition.movementEdges.assign(static_cast<std::size_t>(layout.height), std::vector<std::uint8_t>(static_cast<std::size_t>(layout.width)));
	for (int y = 0; y < layout.height; ++y)
	{
		for (int x = 0; x < layout.width; ++x)
		{
			const Cell field{ layout.origin.x + x, layout.origin.y + y };
			if (field.x < 0 || field.y < 0 || field.x >= map.width || field.y >= map.height)
				maptool::fail("field battle cell is outside the map");
			const std::string& tileId = map.tiles[static_cast<std::size_t>(field.y)][static_cast<std::size_t>(field.x)];
			definition.tiles[static_cast<std::size_t>(y)][static_cast<std::size_t>(x)] = tileId;
			definition.elevations[static_cast<std::size_t>(y)][static_cast<std::size_t>(x)] = map.elevationAt(field.x, field.y);
			definition.movementEdges[static_cast<std::size_t>(y)][static_cast<std::size_t>(x)] = maps.allowedEdgesAt(maps.currentMapX(), maps.currentMapY(), field);
			definition.tileImages.emplace(tileId, maps.tile(tileId).image);
			if (!enterable(field)) definition.blocked.push_back({ x, y });
		}
	}
	const auto local = [&](Cell field)
	{
		return Cell{ field.x - layout.origin.x, field.y - layout.origin.y };
	};
	definition.cliffSampleOrigin = layout.origin;
	definition.cliffSampleHeight = map.height;
	definition.elevationHalo.assign(static_cast<std::size_t>(layout.height + 2),
		std::vector<int>(static_cast<std::size_t>(layout.width + 2), 0));
	for (int y = -1; y <= layout.height; ++y)
	{
		for (int x = -1; x <= layout.width; ++x)
			definition.elevationHalo[static_cast<std::size_t>(y + 1)][static_cast<std::size_t>(x + 1)] =
				map.elevationAt(layout.origin.x + x, layout.origin.y + y);
	}
	for (const Cell cell : layout.allyCells) definition.playerSpawns.push_back(local(cell));
	for (const Cell cell : layout.enemyCells) definition.enemySpawns.push_back(local(cell));
	appendFieldProps(definition, layout, maps, objects);
	return definition;
}

void runFieldBattleTests()
{
	const auto open = [](Cell) { return true; };
	FieldBattleRequest base;
	base.mapWidth = 11;
	base.mapHeight = 7;
	base.radius = 2;
	base.allyCount = 1;
	base.enemyCount = 1;
	base.standable = open;

	base.ally = { 2, 3 };
	base.enemy = { 3, 3 };
	base.contact = { 3, 3 };
	const auto fromLeft = planFieldBattle(base);
	expect(fromLeft.has_value(), "ally approach from the left plans");
	expect(fromLeft->allyCells == std::vector<Cell>{ { 2, 3 } }, "ally stands inside the left edge");
	expect(fromLeft->enemyCells == std::vector<Cell>{ { 4, 3 } }, "enemy stands inside the right edge");

	base.ally = { 3, 3 };
	base.enemy = { 4, 3 };
	base.contact = { 3, 3 };
	const auto enemyFromRight = planFieldBattle(base);
	expect(enemyFromRight.has_value(), "enemy approach from the right plans");
	expect(enemyFromRight->allyCells.front().x < enemyFromRight->enemyCells.front().x, "ally stays on the left of the enemy");

	base.ally = { 4, 3 };
	base.enemy = { 3, 3 };
	base.contact = { 3, 3 };
	const auto allyFromRight = planFieldBattle(base);
	expect(allyFromRight.has_value(), "ally approach from the right plans");
	expect(allyFromRight->allyCells.front().x > allyFromRight->enemyCells.front().x, "ally stands on the right");

	base.allyCount = 2;
	base.ally = { 2, 3 };
	base.enemy = { 3, 3 };
	base.contact = { 3, 3 };
	const auto spread = planFieldBattle(base);
	expect(spread.has_value() && spread->allyCells.size() == 2, "two allies spread on the left");
	expect(spread->allyCells[0] == Cell{ 2, 3 } && spread->allyCells[1] == Cell{ 2, 2 }, "formation starts nearest the contact");

	FieldBattleRequest blocked = base;
	blocked.mapWidth = 9;
	blocked.mapHeight = 9;
	blocked.radius = 1;
	blocked.allyCount = 1;
	blocked.enemyCount = 1;
	blocked.ally = { 4, 3 };
	blocked.enemy = { 4, 4 };
	blocked.contact = { 4, 4 };
	blocked.standable = [](Cell cell)
	{
		return !(cell.y == 3 && cell.x >= 3 && cell.x <= 5);
	};
	const auto climbed = planFieldBattle(blocked);
	expect(climbed.has_value(), "blocked upper rank expands the range");
	expect(climbed->radius > 1, "radius grew past the blocked rank");
	expect(climbed->allyCells.front().y <= 3, "ally remains on the upper side");
	expect(climbed->enemyCells.front().y >= 4, "enemy remains on the lower side");
	expect(blocked.standable(climbed->allyCells.front()), "ally avoids the rock");

	FieldBattleRequest crowded;
	crowded.mapWidth = 3;
	crowded.mapHeight = 3;
	crowded.radius = 1;
	crowded.ally = { 0, 1 };
	crowded.enemy = { 1, 1 };
	crowded.contact = { 1, 1 };
	crowded.allyCount = 4;
	crowded.enemyCount = 1;
	crowded.standable = open;
	expect(!planFieldBattle(crowded).has_value(), "full map with too few cells refuses to start");

	FieldBattleRequest diagonal = base;
	diagonal.ally = { 0, 0 };
	diagonal.enemy = { 1, 1 };
	diagonal.contact = { 1, 1 };
	expect(!planFieldBattle(diagonal).has_value(), "diagonal contact is rejected");

	BattleBoard board(3, 1, 1);
	board.useFieldMovement(true);
	board.setElevation({ 0, 0 }, 0, 255);
	board.setElevation({ 1, 0 }, 1, 255);
	board.setElevation({ 2, 0 }, 3, 255);
	board.setMovementEdges({ 0, 0 }, allMovementEdges);
	board.setMovementEdges({ 1, 0 }, allMovementEdges);
	board.setMovementEdges({ 2, 0 }, allMovementEdges);
	expect(board.canTraverse({ 0, 0 }, { 1, 0 }), "field battle allows one elevation step");
	expect(!board.canTraverse({ 1, 0 }, { 2, 0 }), "field battle blocks a two-step cliff");
	const auto openSides = static_cast<std::uint8_t>(
		static_cast<std::uint8_t>(CellEdge::North)
		| static_cast<std::uint8_t>(CellEdge::South)
		| static_cast<std::uint8_t>(CellEdge::East));
	board.setMovementEdges({ 1, 0 }, openSides);
	expect(!board.canTraverse({ 0, 0 }, { 1, 0 }), "field battle blocks a closed edge");

	Log::info("field battle self-tests passed");
}
}
