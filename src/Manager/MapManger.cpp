#include "MapManger.hpp"
#include "../model/MapFile.hpp"
#include "ObjectManager.hpp"
#include <SFML/Graphics/Image.hpp>
#include <nlohmann/json.hpp>
#include <algorithm>
#include <charconv>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <fstream>
#include <set>
#include <stdexcept>
#include <system_error>
#include <thread>
#include <utility>
#include "../util/Log.hpp"

namespace maptool
{
namespace
{
void requireKnownTiles(const std::map<std::string, TileInfo>& tileInfo, const MapData& map, const std::filesystem::path& file)
{
    for (const auto& row : map.tiles)
        for (const auto& id : row)
            if (!tileInfo.contains(id))
                maptool::fail(file.filename().string() + " has unknown tile " + id);
}

MapData readFieldMap(const std::filesystem::path& path)
{
    auto ground = loadMapFile(path);
    MapData map{std::move(ground.name), ground.width, ground.height, std::move(ground.tiles)};
    auto heights = path.parent_path() / "elevation" / path.filename();
    heights.replace_extension(".elevation");
    auto slopes = heights;
    slopes.replace_extension(".slope");
    if (!std::filesystem::exists(heights))
    {
        if (std::filesystem::exists(slopes)) maptool::fail(slopes.generic_string() + " needs an elevation layer");
        return map;
    }

    const auto layer = loadMapFile(heights, "elevation");
    if (layer.width != map.width || layer.height != map.height)
        maptool::fail(heights.generic_string() + " must match the ground dimensions");
    map.minElevation = 255;
    for (const auto& row : layer.tiles)
    {
        auto& levels = map.elevations.emplace_back();
        levels.reserve(row.size());
        for (const auto& token : row)
        {
            // loadMapFile has already validated that each token contains only digits.
            int level = 0;
            const auto result = std::from_chars(token.data(), token.data() + token.size(), level);
            if (result.ec != std::errc{} || level > 255)
                maptool::fail(heights.generic_string() + " elevation must be 0 to 255");
            levels.push_back(static_cast<std::uint8_t>(level));
            map.minElevation = std::min(map.minElevation, level);
            map.maxElevation = std::max(map.maxElevation, level);
        }
    }
    if (std::filesystem::exists(slopes))
    {
        const auto axes = loadMapFile(slopes, "slope");
        if (axes.width != map.width || axes.height != map.height)
            maptool::fail(slopes.generic_string() + " must match the ground dimensions");
        for (const auto& row : axes.tiles)
        {
            auto& values = map.slopes.emplace_back();
            for (const auto& token : row)
            {
                if (token != "0" && token != "1" && token != "2")
                    maptool::fail(slopes.generic_string() + " expected 0 (flat), 1 (north-south) or 2 (west-east)");
                values.push_back(static_cast<std::uint8_t>(token[0] - '0'));
            }
        }
    }
    return map;
}

bool isTileId(const std::string& id)
{
    if (id.empty()) return false;
    for (const unsigned char c : id)
        if (c < '0' || c > '9') return false;
    return true;
}

std::string requireText(const nlohmann::json& object, const std::string& id, const char* key)
{
    if (!object.contains(key) || !object[key].is_string())
        maptool::fail(id + " needs " + key);
    auto text = object[key].get<std::string>();
    if (text.empty()) maptool::fail(id + " has an empty " + key);
    return text;
}

float requireNumber(const nlohmann::json& object, const char* key)
{
    if (!object.contains(key) || !object[key].is_number())
        maptool::fail(std::string(key) + " must be a number");
    const float value = object[key].get<float>();
    if (value <= 0.f) maptool::fail(std::string(key) + " must be positive");
    return value;
}

Color requireColor(const nlohmann::json& object, const char* key)
{
    if (!object.contains(key) || !object[key].is_array() || object[key].size() != 3)
        maptool::fail(std::string(key) + " must be [r, g, b]");
    std::uint8_t channels[3] = {};
    for (std::size_t i = 0; i < 3; ++i)
    {
        const auto& channel = object[key][i];
        if (!channel.is_number_integer()) maptool::fail(std::string(key) + " channels must be integers");
        const int value = channel.get<int>();
        if (value < 0 || value > 255) maptool::fail(std::string(key) + " channels must be 0 to 255");
        channels[i] = static_cast<std::uint8_t>(value);
    }
    return {channels[0], channels[1], channels[2]};
}

struct TileFields
{
    std::string id;
    std::string name;
    std::string image;
    bool canEnter = false;
    std::uint8_t movementEdges = allMovementEdges;
};

std::uint8_t readMovementEdges(const nlohmann::json& value, const std::string& id, bool canEnter);

int requirePositive(const nlohmann::json& object, const char* key)
{
    if (!object.contains(key) || !object[key].is_number_integer())
        maptool::fail(std::string(key) + " must be an integer");
    const int value = object[key].get<int>();
    if (value <= 0) maptool::fail(std::string(key) + " must be positive");
    return value;
}

TileFields readTile(const nlohmann::json& value)
{
    if (!value.is_object()) maptool::fail("tile needs an object");
    for (const auto& field : value.items())
        if (field.key() != "id" && field.key() != "name" && field.key() != "image" && field.key() != "canEnter"
            && field.key() != "movementEdges")
            maptool::fail("tile has unknown key " + field.key());
    const auto id = requireText(value, "tile", "id");
    if (!isTileId(id)) maptool::fail(id + " is not a numeric tile id");
    if (!value.contains("canEnter") || !value["canEnter"].is_boolean())
        maptool::fail(id + " needs name, image and canEnter");
    TileFields fields;
    fields.id = id;
    fields.name = requireText(value, id, "name");
    fields.image = requireText(value, id, "image");
    fields.canEnter = value["canEnter"].get<bool>();
    fields.movementEdges = readMovementEdges(value, id, fields.canEnter);
    return fields;
}

std::optional<Cell> landingCell(Cell cell, int currentWidth, int currentHeight, int nextWidth, int nextHeight)
{
    int landX = cell.x;
    int landY = cell.y;
    if (cell.x < 0) landX = nextWidth - 1;
    else if (cell.x >= currentWidth) landX = 0;
    if (cell.y < 0) landY = nextHeight - 1;
    else if (cell.y >= currentHeight) landY = 0;
    if (landX < 0 || landY < 0 || landX >= nextWidth || landY >= nextHeight) return std::nullopt;
    return Cell{landX, landY};
}

bool acceptLanding(const std::string& tile, const std::map<std::string, bool>& canEnter, const std::vector<std::vector<bool>>& blocked,
    Cell landing, int nextX, int nextY)
{
    const auto found = canEnter.find(tile);
    const bool objectBlocked = landing.y >= 0 && landing.x >= 0
        && static_cast<std::size_t>(landing.y) < blocked.size()
        && static_cast<std::size_t>(landing.x) < blocked[static_cast<std::size_t>(landing.y)].size()
        && blocked[static_cast<std::size_t>(landing.y)][static_cast<std::size_t>(landing.x)];
    if (found == canEnter.end() || !found->second || objectBlocked)
    {
        Log::warning("neighbor landing blocked at " + std::to_string(nextX) + "," + std::to_string(nextY)
            + " cell " + std::to_string(landing.x) + "," + std::to_string(landing.y) + " tile " + tile);
        return false;
    }
    return true;
}

constexpr std::uint8_t edgeBit(CellEdge edge) noexcept
{
    return static_cast<std::uint8_t>(edge);
}

CellEdge oppositeEdge(CellEdge edge) noexcept
{
    switch (edge)
    {
    case CellEdge::North: return CellEdge::South;
    case CellEdge::South: return CellEdge::North;
    case CellEdge::East: return CellEdge::West;
    case CellEdge::West: return CellEdge::East;
    case CellEdge::None: return CellEdge::None;
    }
    return CellEdge::None;
}

bool hasEdge(std::uint8_t edges, CellEdge edge) noexcept
{
    return (edges & edgeBit(edge)) != 0;
}

CellEdge edgeByName(const std::string& name, const std::string& where)
{
    if (name == "north") return CellEdge::North;
    if (name == "east") return CellEdge::East;
    if (name == "south") return CellEdge::South;
    if (name == "west") return CellEdge::West;
    maptool::fail(where + " has unknown direction " + name);
}

std::uint8_t readMovementEdges(const nlohmann::json& value, const std::string& id, bool canEnter)
{
    if (!value.contains("movementEdges"))
        return canEnter ? allMovementEdges : 0;
    if (!canEnter) maptool::fail(id + " cannot set movementEdges");
    const auto& edges = value["movementEdges"];
    if (!edges.is_array() || edges.empty())
        maptool::fail(id + " movementEdges must list a direction");
    std::uint8_t mask = 0;
    std::set<std::string> seen;
    for (const auto& item : edges)
    {
        if (!item.is_string()) maptool::fail(id + " movementEdges must be direction names");
        const auto name = item.get<std::string>();
        if (!seen.insert(name).second) maptool::fail(id + " repeats direction " + name);
        mask = static_cast<std::uint8_t>(mask | edgeBit(edgeByName(name, id)));
    }
    return mask;
}

std::filesystem::path fileInside(const std::filesystem::path& root, const std::filesystem::path& base, const std::string& text, const std::string& where)
{
    const std::filesystem::path relative(text);
    if (relative.empty() || relative.is_absolute())
        maptool::fail(where + " path must stay inside " + root.generic_string());
    const auto combined = base / relative;
    std::error_code error;
    if (!std::filesystem::is_regular_file(combined, error))
        maptool::fail(where + " file not found: " + combined.generic_string());
    error.clear();
    const auto full = std::filesystem::weakly_canonical(combined, error);
    if (error) maptool::fail(where + " file not found: " + combined.generic_string());
    error.clear();
    const auto rootPath = std::filesystem::weakly_canonical(root, error);
    if (error) maptool::fail(where + " root not found: " + root.generic_string());
    const auto fullText = full.generic_string();
    const auto rootText = rootPath.generic_string();
    if (fullText.size() < rootText.size() || fullText.compare(0, rootText.size(), rootText) != 0
        || (fullText.size() > rootText.size() && fullText[rootText.size()] != '/'))
        maptool::fail(where + " path escapes " + rootText + ": " + fullText);
    return full;
}

}

MapManger::MapManger()
{
    const auto project = projectDirectory();
    mapDir_ = project / "maps";
    std::error_code error;
    if (!std::filesystem::is_directory(mapDir_, error))
        maptool::fail("maps not found: " + mapDir_.generic_string());
    loadTileInfo();
    Log::info("loaded " + std::to_string(currentMap_.size()) + " tiles from " + (project / "tiles").generic_string());
}
void MapManger::loadChapter(int chapter)
{
    if (chapter <= 0) maptool::failArgument("chapter must be positive");
    if (pending_.valid()) maptool::fail("cannot load a chapter while a map is loading");
    const auto dir = mapDir_ / "world" / ("chapter" + std::to_string(chapter));
    std::error_code error;
    if (!std::filesystem::is_directory(dir, error))
        maptool::fail("chapter not found: " + dir.generic_string());
    const auto worldFiles = worldMapFiles(dir);
    chapter_ = chapter;
    loaded_.clear();
    loadChapterMaps(worldFiles);
    Log::info("load chapter " + std::to_string(chapter) + " maps " + std::to_string(worldFiles.size()));
    setCurrentMap(worldFiles.front().x, worldFiles.front().y);
}
bool MapManger::worldFileExists(int x, int y) const noexcept
{
    std::error_code error;
    return std::filesystem::is_regular_file(worldFilePath(x, y), error);
}
std::filesystem::path MapManger::worldFilePath(int x, int y) const
{
    return mapDir_ / "world" / ("chapter" + std::to_string(chapter_)) / (std::to_string(y) + "_" + std::to_string(x) + ".map");
}
MapData MapManger::loadWorld(int x, int y) const
{
    const auto path = worldFilePath(x, y);
    auto map = readFieldMap(path);
    requireKnownTiles(currentMap_, map, path);
    return map;
}
void MapManger::preloadNeighbors(int x, int y)
{
    const int steps[4][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
    for (const auto& step : steps)
    {
        const int nextX = x + step[0];
        const int nextY = y + step[1];
        const MapCoord key{nextX, nextY};
        if (loaded_.contains(key) || !worldFileExists(nextX, nextY)) continue;
        loaded_.emplace(key, loadWorld(nextX, nextY));
        Log::info("preloaded map " + std::to_string(nextX) + "," + std::to_string(nextY));
    }
}
void MapManger::setCurrentMap(int x, int y)
{
    if (!worldFileExists(x, y)) maptool::failRange("World map does not exist");
    const MapCoord key{x, y};
    if (const auto found = loaded_.find(key); found != loaded_.end())
        adopt(x, y, found->second);
    else
        adopt(x, y, loadWorld(x, y));
}
void MapManger::adopt(int x, int y, MapData map)
{
    loaded_.insert_or_assign(MapCoord{x, y}, map);
    current_ = std::move(map);
    sceneTiles_.clear();
    currentX_ = x;
    currentY_ = y;
    Log::info("current map " + std::to_string(x) + "," + std::to_string(y) + " " + current_.name
        + " " + std::to_string(current_.width) + "x" + std::to_string(current_.height));
    focus_ = {};
    refreshView();
    preloadNeighbors(x, y);
}
bool MapManger::loading() const noexcept
{
    return pending_.valid();
}
std::optional<MapManger::PendingMap> MapManger::readNeighbor(std::filesystem::path path, int sourceElevation, std::map<std::string, bool> canEnter,
    std::map<std::string, std::uint8_t> movementEdges, std::vector<std::vector<bool>> blocked, CellEdge inward,
    int currentWidth, int currentHeight, Cell cell, int nextX, int nextY)
{
    auto loaded = readFieldMap(path);
    for (const auto& row : loaded.tiles)
        for (const auto& id : row)
            if (!canEnter.contains(id))
                maptool::fail(path.filename().string() + " has unknown tile " + id);
    const auto landing = landingCell(cell, currentWidth, currentHeight, loaded.width, loaded.height);
    if (!landing)
    {
        Log::warning("neighbor " + std::to_string(nextX) + "," + std::to_string(nextY) + " has no landing from "
            + std::to_string(cell.x) + "," + std::to_string(cell.y));
        return std::nullopt;
    }
    const auto& tile = loaded.tiles[static_cast<std::size_t>(landing->y)][static_cast<std::size_t>(landing->x)];
    if (!acceptLanding(tile, canEnter, blocked, *landing, nextX, nextY))
        return std::nullopt;
    const auto edges = movementEdges.find(tile);
    if (std::abs(loaded.elevationAt(landing->x, landing->y) - sourceElevation) > 1
        || edges == movementEdges.end() || !hasEdge(edges->second, inward))
    {
        Log::warning("neighbor landing edge blocked at " + std::to_string(nextX) + "," + std::to_string(nextY)
            + " cell " + std::to_string(landing->x) + "," + std::to_string(landing->y));
        return std::nullopt;
    }

    PendingMap pending;
    pending.x = nextX;
    pending.y = nextY;
    pending.landing = *landing;
    pending.map = std::move(loaded);
    return pending;
}
Cell MapManger::boundaryStep(Cell map, Cell tile, Cell destinationMap, Cell landing) const
{
    const auto* from = findMap(map.x, map.y);
    const auto* to = findMap(destinationMap.x, destinationMap.y);
    if (!from || !to) maptool::fail("unknown boundary map");
    if (tile.x < 0 || tile.x >= from->width || tile.y < 0 || tile.y >= from->height)
        maptool::fail("boundary anchor outside source map");
    for (const Cell step : {Cell{-1, 0}, Cell{1, 0}, Cell{0, -1}, Cell{0, 1}})
    {
        const auto outside = tile + step;
        if (outside.x >= 0 && outside.x < from->width && outside.y >= 0 && outside.y < from->height) continue;
        if (landingCell(outside, from->width, from->height, to->width, to->height) == landing)
            return step;
    }
    maptool::fail("boundary tiles must line up on opposite edges");
}

void MapManger::setSceneTiles(const std::map<std::string, std::string>& replacements)
{
    if (replacements == sceneTiles_) return;
    // Rebuild only the active ground from the original layer, never from a previous scene.
    current_.tiles = loaded_.at({currentX_, currentY_}).tiles;
    for (auto& row : current_.tiles)
        for (auto& id : row)
            if (const auto it = replacements.find(id); it != replacements.end()) id = it->second;
    sceneTiles_ = replacements;
    refreshView();
}

void MapManger::setExplicitExits(bool enabled, std::vector<BoundaryExit> exits)
{
    explicitExits_ = enabled;
    exits_.clear();
    blockedExit_.reset();
    for (const auto& exit : exits)
    {
        if (!exit.wholeEdge)
        {
            exits_.push_back(exit);
            continue;
        }

        // Expand only active links, using the chapter's actual destination rather
        // than the file next to this map. Reuse the normal crossing rules.
        const auto dest = exit.destinationMap;
        const auto* neighbor = findMap(dest.x, dest.y);
        if (!neighbor) maptool::fail("unknown boundary destination");
        const bool horizontal = exit.outward.x == 0;
        const int length = horizontal ? current_.width : current_.height;
        for (int i = 0; i < length; ++i)
        {
            const Cell tile = horizontal ? Cell{i, exit.tile.y} : Cell{exit.tile.x, i};
            const Cell outside = tile + exit.outward;
            const auto landing = landingCell(outside, current_.width, current_.height, neighbor->width, neighbor->height);
            if (!landing || !walkable(tile) || !crossingAllows(outside, dest.x, dest.y, *landing)) continue;
            if (objects_ && objects_->blocked(dest.x, dest.y, *landing)) continue;
            exits_.push_back({tile, exit.outward, dest, false, exit.blockedEvent});
        }
    }
}

const BoundaryExit* MapManger::boundaryExit(Cell tile, Cell outward) const noexcept
{
    // Two open edges can share a corner. Match the requested direction there.
    const auto it = std::find_if(exits_.begin(), exits_.end(), [tile, outward](const auto& e) {
        return e.tile == tile && (outward == Cell{} || e.outward == outward);
    });
    return it == exits_.end() ? nullptr : &*it;
}

std::optional<BoundaryExit> MapManger::takeBlockedExit()
{
    return std::exchange(blockedExit_, std::nullopt);
}

bool MapManger::beginNeighbor(Cell cell)
{
    if (pending_.valid()) return false;
    const bool insideX = cell.x >= 0 && cell.x < current_.width;
    const bool insideY = cell.y >= 0 && cell.y < current_.height;
    if (insideX == insideY) return false;

    const Cell step{insideX ? 0 : (cell.x < 0 ? -1 : 1), insideY ? 0 : (cell.y < 0 ? -1 : 1)};
    const Cell source = cell - step;
    const auto outward = step.x < 0 ? CellEdge::West : step.x > 0 ? CellEdge::East
        : step.y < 0 ? CellEdge::North : CellEdge::South;
    Cell next = Cell{currentX_, currentY_} + step;
    if (explicitExits_)
    {
        // The chapter chooses which edges connect. Both kinds of exit use the
        // same landing coordinates, collision, elevation and asynchronous load.
        const auto* link = boundaryExit(source, step);
        if (!link) return false;
        if (!link->blockedEvent.empty())
        {
            // Arrival can still be animating. Report the attempt without loading another map.
            blockedExit_ = *link;
            return false;
        }
        next = link->destinationMap;
    }
    const int nextX = next.x;
    const int nextY = next.y;
    if (!worldFileExists(nextX, nextY))
    {
        Log::warning("missing neighbor map " + std::to_string(nextX) + "," + std::to_string(nextY));
        return false;
    }
    if (!hasEdge(allowedEdgesAt(currentX_, currentY_, source), outward))
    {
        Log::warning("slope blocks map exit at " + std::to_string(source.x) + "," + std::to_string(source.y)
            + " on map " + std::to_string(currentX_) + "," + std::to_string(currentY_));
        return false;
    }
    std::vector<std::vector<bool>> blocked;
    if (objects_ != nullptr)
        blocked = objects_->blockedGrid(nextX, nextY);
    std::map<std::string, bool> canEnter;
    std::map<std::string, std::uint8_t> movementEdges;
    for (const auto& [id, info] : currentMap_)
    {
        canEnter.emplace(id, info.canEnter);
        movementEdges.emplace(id, info.movementEdges);
    }

    if (const auto found = loaded_.find(MapCoord{nextX, nextY}); found != loaded_.end())
    {
        const auto landing = landingCell(cell, current_.width, current_.height, found->second.width, found->second.height);
        if (!landing)
        {
            Log::warning("neighbor " + std::to_string(nextX) + "," + std::to_string(nextY) + " has no landing from "
                + std::to_string(cell.x) + "," + std::to_string(cell.y));
            return false;
        }
        const auto& id = found->second.tiles[static_cast<std::size_t>(landing->y)][static_cast<std::size_t>(landing->x)];
        if (!acceptLanding(id, canEnter, blocked, *landing, nextX, nextY))
            return false;
        if (!crossingAllows(cell, nextX, nextY, *landing))
        {
            Log::warning("neighbor landing edge blocked at " + std::to_string(nextX) + "," + std::to_string(nextY)
                + " cell " + std::to_string(landing->x) + "," + std::to_string(landing->y));
            return false;
        }
        PendingMap ready;
        ready.x = nextX;
        ready.y = nextY;
        ready.landing = *landing;
        ready.map = found->second;
        std::promise<std::optional<PendingMap>> promise;
        auto future = promise.get_future();
        promise.set_value(std::move(ready));
        pending_ = std::move(future);
        Log::info("open cached neighbor " + std::to_string(nextX) + "," + std::to_string(nextY)
            + " landing " + std::to_string(landing->x) + "," + std::to_string(landing->y));
        return true;
    }

    const auto path = worldFilePath(nextX, nextY);
    const int width = current_.width;
    const int height = current_.height;
    const CellEdge inward = oppositeEdge(outward);
    const int sourceElevation = current_.elevationAt(source.x, source.y);
    pending_ = std::async(std::launch::async, [path, sourceElevation, canEnter, movementEdges, blocked, inward, width, height, cell, nextX, nextY] {
        return readNeighbor(path, sourceElevation, canEnter, movementEdges, blocked, inward, width, height, cell, nextX, nextY);
    });
    Log::info("load neighbor " + path.generic_string());
    return true;
}
std::optional<Cell> MapManger::pollNeighbor()
{
    if (!pending_.valid()) return std::nullopt;
    if (pending_.wait_for(std::chrono::seconds(0)) != std::future_status::ready) return std::nullopt;
    auto loaded = pending_.get();
    if (!loaded)
    {
        Log::warning("neighbor load produced no landing");
        return std::nullopt;
    }
    const Cell landing = loaded->landing;
    adopt(loaded->x, loaded->y, std::move(loaded->map));
    return landing;
}
void MapManger::follow(Cell cell)
{
    focus_ = cell;
    refreshView();
}
void MapManger::refreshView()
{
    view_.origin = {focus_.x - config_.viewColumns / 2, focus_.y - config_.viewRows / 2};
    view_.tiles.assign(config_.viewRows, std::vector<std::string>(static_cast<std::size_t>(config_.viewColumns)));
    for (int y = 0; y < config_.viewRows; ++y)
        for (int x = 0; x < config_.viewColumns; ++x)
        {
            const int mapX = view_.origin.x + x, mapY = view_.origin.y + y;
            if (mapX < 0 || mapY < 0 || mapX >= current_.width || mapY >= current_.height) continue;
            view_.tiles[static_cast<std::size_t>(y)][static_cast<std::size_t>(x)] = current_.tiles[static_cast<std::size_t>(mapY)][static_cast<std::size_t>(mapX)];
        }
}
int MapData::elevationAt(int x, int y) const noexcept
{
    if (elevations.empty() || x < 0 || y < 0 || x >= width || y >= height) return 0;
    return elevations[y][x];
}

std::optional<TileSlope> MapData::slopeAt(Cell cell) const noexcept
{
    if (slopes.empty() || cell.x < 0 || cell.y < 0 || cell.x >= width || cell.y >= height) return {};
    const auto code = slopes[cell.y][cell.x];
    if (!code) return {};
    const Cell axis = code == 1 ? Cell{0, 1} : Cell{1, 0};
    // Only connect a shared edge, and only across a step the actor can actually take.
    const auto rise = [&](Cell neighbor) {
        if (neighbor.x < 0 || neighbor.y < 0 || neighbor.x >= width || neighbor.y >= height
            || slopes[neighbor.y][neighbor.x] != code) return 0;
        const int delta = elevationAt(neighbor.x, neighbor.y) - elevationAt(cell.x, cell.y);
        return std::abs(delta) == 1 ? delta : 0;
    };
    const TileSlope slope{axis, rise(cell - axis), rise(cell + axis)};
    if (!slope.back && !slope.front) return {};
    return slope;
}

float MapData::surfaceHeight(float x, float y) const noexcept
{
    if (elevations.empty()) return 0.f;
    const int left = static_cast<int>(std::floor(x));
    const int back = static_cast<int>(std::floor(y));
    const float fx = x - left;
    const float fy = y - back;
    // On a cardinal step one coordinate stays integral, so only the two traversed cells contribute.
    return std::lerp(std::lerp(float(elevationAt(left, back)), float(elevationAt(left + 1, back)), fx),
        std::lerp(float(elevationAt(left, back + 1)), float(elevationAt(left + 1, back + 1)), fx), fy);
}

const std::string& MapManger::tileAt(int x, int y) const noexcept
{
    static const std::string outside;
    if (y < 0 || x < 0 || y >= current_.height || x >= current_.width) return outside;
    return current_.tiles[static_cast<std::size_t>(y)][static_cast<std::size_t>(x)];
}
void MapManger::bind(const ObjectManager& objects) noexcept
{
    objects_ = &objects;
}
bool MapManger::walkable(Cell cell) const noexcept
{
    if (cell.y < 0 || cell.x < 0 || cell.y >= current_.height || cell.x >= current_.width) return false;
    const auto found = currentMap_.find(tileAt(cell.x, cell.y));
    if (found == currentMap_.end() || !found->second.canEnter) return false;
    return objects_ == nullptr || !objects_->blocked(currentX_, currentY_, cell);
}
const TileInfo& MapManger::tile(const std::string& id) const
{
    const auto found = currentMap_.find(id);
    if (found == currentMap_.end()) maptool::failRange("unknown tile " + id);
    return found->second;
}
void MapManger::loadTileInfo()
{
	const auto file = mapDir_ / "map_info.json";
	try
	{
		std::ifstream in(file);
		if (!in) maptool::fail("failed to open " + file.generic_string()
			+ " (diagonal field catalog required)");
		const auto root = nlohmann::json::parse(in);
		if (!root.is_object()) maptool::fail("needs an object");
		for (const auto& field : root.items())
			if (field.key() != "globalConfig")
				maptool::fail("unknown key " + field.key());
		if (!root.contains("globalConfig") || !root["globalConfig"].is_object())
			maptool::fail("needs globalConfig");
		const auto& config = root["globalConfig"];
		for (const auto& field : config.items())
			if (field.key() != "viewColumns" && field.key() != "viewRows" && field.key() != "tileSize"
				&& field.key() != "marginX" && field.key() != "marginY" && field.key() != "framerate"
				&& field.key() != "windowTitle" && field.key() != "backgroundColor"
				&& field.key() != "emptyTileColor" && field.key() != "cliff")
				maptool::fail("globalConfig has unknown key " + field.key());
		auto requirePositive = [](const nlohmann::json& object, const char* key)
		{
			if (!object.contains(key) || !object[key].is_number_integer())
				maptool::fail(std::string(key) + " must be an integer");
			const int size = object[key].get<int>();
			if (size <= 0) maptool::fail(std::string(key) + " must be positive");
			return size;
		};
		config_.viewColumns = requirePositive(config, "viewColumns");
		config_.viewRows = requirePositive(config, "viewRows");
		config_.tileSize = requireNumber(config, "tileSize");
		config_.margin = {requireNumber(config, "marginX"), requireNumber(config, "marginY")};
		config_.framerate = requirePositive(config, "framerate");
		config_.windowTitle = requireText(config, "globalConfig", "windowTitle");
		config_.background = requireColor(config, "backgroundColor");
		config_.emptyTile = requireColor(config, "emptyTileColor");
		config_.cliff.image = mapDir_ / "terrain" / "cliff_strip.png";
		if (const auto cliff = config.find("cliff"); cliff != config.end())
		{
			if (!cliff->is_object()) maptool::fail("globalConfig.cliff must be an object");
			for (const auto& entry : cliff->items())
				if (entry.key() != "image" && entry.key() != "leftTint" && entry.key() != "rightTint")
					maptool::fail("globalConfig.cliff has unknown key " + entry.key());
			if (cliff->contains("image"))
				config_.cliff.image = fileInside(mapDir_, mapDir_, requireText(*cliff, "cliff", "image"), "cliff image");
			if (cliff->contains("leftTint")) config_.cliff.leftTint = requireColor(*cliff, "leftTint");
			if (cliff->contains("rightTint")) config_.cliff.rightTint = requireColor(*cliff, "rightTint");
		}
	}
	catch (const std::exception& error)
	{
		maptool::fail(file.generic_string() + ": " + error.what());
	}
	const auto tilesDir = mapDir_.parent_path() / "tiles";
	std::error_code error;
	if (!std::filesystem::is_directory(tilesDir, error))
		maptool::fail("tiles not found: " + tilesDir.generic_string());
	std::vector<std::filesystem::path> folders;
	for (const auto& entry : std::filesystem::directory_iterator(tilesDir))
	{
		if (!entry.is_directory())
			maptool::fail(tilesDir.generic_string() + " contains " + entry.path().filename().generic_string());
		const auto id = entry.path().filename().generic_string();
		if (!isTileId(id)) maptool::fail(id + " is not a numeric tile id");
		folders.push_back(entry.path());
	}
	std::sort(folders.begin(), folders.end());
	for (const auto& folder : folders)
	{
		const auto id = folder.filename().generic_string();
		const auto infoFile = folder / "info.json";
		std::ifstream tileIn(infoFile);
		if (!tileIn) maptool::fail("failed to open " + infoFile.generic_string());
		nlohmann::json value;
		try { value = nlohmann::json::parse(tileIn); }
		catch (const std::exception& error)
		{
			maptool::fail(infoFile.generic_string() + ": " + error.what());
		}
		const auto fields = readTile(value);
		if (fields.id != id) maptool::fail(infoFile.generic_string() + " id does not match its folder");
		if (currentMap_.contains(fields.id)) maptool::fail("repeats tile " + fields.id);
		TileInfo info;
		info.name = fields.name;
		info.image = fileInside(folder, folder, fields.image, fields.id);
		info.canEnter = fields.canEnter;
		info.movementEdges = fields.movementEdges;
		currentMap_.emplace(fields.id, std::move(info));
	}
	if (currentMap_.empty()) maptool::fail(tilesDir.generic_string() + " has no tiles");
	// Objects have arbitrary canvas sizes. Use the most common field tile scale
	// for their artwork, independent of the camera and of individual actor sheets.
	constexpr unsigned baseWidth = static_cast<unsigned>(IsometricMetrics{}.tileWidth);
	std::map<unsigned, std::size_t> counts;
	std::size_t best = 0;
	for (const auto& [id, tile] : currentMap_)
	{
		const auto width = sf::Image(tile.image).getSize().x;
		if (!width || width % baseWidth)
			maptool::fail("invalid field tile width for " + id);
		const auto factor = width / baseWidth;
		const auto count = ++counts[factor];
		if (count > best)
		{
			best = count;
			objectScale_ = factor;
		}
		if (best > currentMap_.size() / 2) break;
	}
	Log::info("loaded field tile catalog " + tilesDir.generic_string()
		+ " tiles " + std::to_string(currentMap_.size())
		+ " tileSize " + std::to_string(config_.tileSize));
}

void MapManger::loadChapterMaps(const std::vector<WorldMapFile>& files)
{
    std::vector<MapBounds> bounds;
    for (const auto& file : files)
    {
        auto map = loadWorld(file.x, file.y);
        bounds.push_back(MapBounds{file.x, file.y, map.width, map.height});
        loaded_.insert_or_assign(MapCoord{file.x, file.y}, std::move(map));
    }
    mapBounds_ = std::move(bounds);
    Log::info("loaded " + std::to_string(mapBounds_.size()) + " maps for chapter " + std::to_string(chapter_));
}

const MapData* MapManger::findMap(int x, int y) const noexcept
{
    if (!sceneTiles_.empty() && x == currentX_ && y == currentY_) return &current_;
    const auto found = loaded_.find(MapCoord{x, y});
    if (found == loaded_.end()) return nullptr;
    return &found->second;
}

bool MapManger::canStep(Cell from, Cell to) const noexcept
{
    return canStepOnMap(currentX_, currentY_, from, to);
}

bool MapManger::canStepOnMap(int mapX, int mapY, Cell from, Cell to) const noexcept
{
    const auto* map = findMap(mapX, mapY);
    if (map == nullptr) return false;
    const auto inside = [&](Cell cell) {
        return cell.x >= 0 && cell.y >= 0 && cell.x < map->width && cell.y < map->height;
    };
    if (!inside(from) || !inside(to)) return false;
    const int dx = to.x - from.x;
    const int dy = to.y - from.y;
    const int adx = dx < 0 ? -dx : dx;
    const int ady = dy < 0 ? -dy : dy;
    if (adx + ady != 1) return false;
    const auto& tile = map->tiles[static_cast<std::size_t>(to.y)][static_cast<std::size_t>(to.x)];
    const auto tileInfo = currentMap_.find(tile);
    if (tileInfo == currentMap_.end() || !tileInfo->second.canEnter) return false;
    if (objects_ != nullptr && objects_->blocked(mapX, mapY, to)) return false;
    return terrainAllowsStep(mapX, mapY, from, to);
}

std::uint8_t MapManger::allowedEdgesAt(int mapX, int mapY, Cell cell) const noexcept
{
    const auto* map = findMap(mapX, mapY);
    if (map == nullptr) return 0;
    if (cell.x < 0 || cell.y < 0 || cell.x >= map->width || cell.y >= map->height) return 0;
    const auto& tile = map->tiles[static_cast<std::size_t>(cell.y)][static_cast<std::size_t>(cell.x)];
    const auto info = currentMap_.find(tile);
    if (info == currentMap_.end() || !info->second.canEnter) return 0;
    return info->second.movementEdges;
}

bool MapManger::terrainAllowsStep(int mapX, int mapY, Cell from, Cell to) const noexcept
{
    CellEdge direction = CellEdge::None;
    const int dx = to.x - from.x;
    const int dy = to.y - from.y;
    if (dx == 1 && dy == 0) direction = CellEdge::East;
    else if (dx == -1 && dy == 0) direction = CellEdge::West;
    else if (dy == 1 && dx == 0) direction = CellEdge::South;
    else if (dy == -1 && dx == 0) direction = CellEdge::North;
    else return false;
    const auto* map = findMap(mapX, mapY);
    return map && std::abs(map->elevationAt(from.x, from.y) - map->elevationAt(to.x, to.y)) <= 1
        && hasEdge(allowedEdgesAt(mapX, mapY, from), direction)
        && hasEdge(allowedEdgesAt(mapX, mapY, to), oppositeEdge(direction));
}

bool MapManger::crossingAllows(Cell outside, int nextX, int nextY, Cell landing) const noexcept
{
    CellEdge outward = CellEdge::None;
    Cell source;
    if (outside.x < 0)
    {
        source = {0, outside.y};
        outward = CellEdge::West;
    }
    else if (outside.x >= current_.width)
    {
        source = {current_.width - 1, outside.y};
        outward = CellEdge::East;
    }
    else if (outside.y < 0)
    {
        source = {outside.x, 0};
        outward = CellEdge::North;
    }
    else if (outside.y >= current_.height)
    {
        source = {outside.x, current_.height - 1};
        outward = CellEdge::South;
    }
    else
        return false;
    const auto* neighbor = findMap(nextX, nextY);
    return neighbor && std::abs(current_.elevationAt(source.x, source.y) - neighbor->elevationAt(landing.x, landing.y)) <= 1
        && hasEdge(allowedEdgesAt(currentX_, currentY_, source), outward)
        && hasEdge(allowedEdgesAt(nextX, nextY, landing), oppositeEdge(outward));
}

void MapManger::runSlopeTests() const
{
    auto base = nlohmann::json::parse(R"({"id":"1","name":"test","image":"test.png","canEnter":true})");
    const auto open = readTile(base);
    if (open.movementEdges != allMovementEdges) maptool::fail("missing movementEdges was not fully open");
    auto reject = [&](const char* name, nlohmann::json value) {
        try
        {
            SuppressFailLog quiet;
            readTile(value);
            (void)quiet;
        }
        catch (const std::exception&)
        {
            return;
        }
        maptool::fail(std::string(name) + " was accepted");
    };
    auto closed = base;
    closed["canEnter"] = false;
    closed["movementEdges"] = nlohmann::json::array({"north"});
    reject("movementEdges on a blocked tile", closed);
    auto empty = base;
    empty["movementEdges"] = nlohmann::json::array();
    reject("empty movementEdges", empty);
    auto duplicate = base;
    duplicate["movementEdges"] = nlohmann::json::array({"north", "north"});
    reject("duplicate movementEdges", duplicate);
    auto unknown = base;
    unknown["movementEdges"] = nlohmann::json::array({"up"});
    reject("unknown movementEdges", unknown);
    auto extra = base;
    extra["slope"] = true;
    reject("unknown tile key", extra);

    for (const auto& bounds : mapBounds_)
    {
        const auto* loaded = findMap(bounds.x, bounds.y);
        if (!loaded || loaded->width != bounds.width || loaded->height != bounds.height)
            maptool::fail("chapter map bounds do not match the loaded map");
    }
    // A synthetic slope, terrace and neighbor keep the probes independent of chapter geography.
    MapManger slopeTestMap;
    slopeTestMap.currentMap_.clear();
    const auto tile = [&](const std::string& id, nlohmann::json edges) {
        auto row = base;
        row["movementEdges"] = edges;
        const auto fields = readTile(row);
        slopeTestMap.currentMap_[id] = TileInfo{ id, {}, true, fields.movementEdges };
    };
    tile("floor", { "north", "east", "south", "west" });
    tile("left", { "north", "east", "south" });
    tile("right", { "north", "south", "west" });
    slopeTestMap.currentMap_["wall"] = TileInfo{};
    slopeTestMap.loaded_.emplace(MapCoord{0, 0}, MapData{"Slope test", 4, 5, {
        {"floor", "floor", "floor", "floor"},
        {"floor", "left", "right", "floor"},
        {"floor", "left", "right", "floor"},
        {"floor", "left", "right", "floor"},
        {"floor", "floor", "floor", "floor"},
    }});
    const auto allow = [&](Cell from, Cell to) {
        if (!slopeTestMap.canStepOnMap(0, 0, from, to))
            maptool::fail("rejected slope step " + std::to_string(from.x) + "," + std::to_string(from.y)
                + " -> " + std::to_string(to.x) + "," + std::to_string(to.y));
    };
    const auto block = [&](Cell from, Cell to) {
        if (slopeTestMap.canStepOnMap(0, 0, from, to))
            maptool::fail("allowed slope step " + std::to_string(from.x) + "," + std::to_string(from.y)
                + " -> " + std::to_string(to.x) + "," + std::to_string(to.y));
    };
    allow({1, 4}, {1, 3});
    allow({1, 3}, {1, 4});
    allow({1, 3}, {1, 2});
    allow({1, 2}, {1, 1});
    allow({1, 1}, {1, 0});
    allow({1, 0}, {1, 1});
    allow({1, 2}, {2, 2});
    allow({2, 1}, {1, 1});
    block({0, 2}, {1, 2});
    block({1, 2}, {0, 2});
    block({3, 2}, {2, 2});
    block({2, 2}, {3, 2});
    block({0, 1}, {1, 1});
    block({3, 3}, {2, 3});
    block({1, 3}, {1, 1});
    block({1, 2}, {3, 2});

    auto& terraced = slopeTestMap.loaded_.at(MapCoord{0, 0});
    terraced.elevations = {{0, 1, 2, 2}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}};
    allow({0, 0}, {1, 0});
    allow({1, 0}, {2, 0});
    allow({2, 0}, {1, 0});
    block({3, 1}, {3, 0});
    block({3, 0}, {3, 1});
    if (terraced.surfaceHeight(1.5f, 0.f) != 1.5f)
        maptool::fail("terrace step did not interpolate between the two foot positions");

    if (terraced.slopeAt({0, 0})) maptool::fail("unmarked terrace became a ramp");
    terraced.slopes = {{2, 2, 1, 1}, {0, 1, 1, 1}, {0, 1, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}};
    const auto low = terraced.slopeAt({0, 0});
    const auto high = terraced.slopeAt({1, 0});
    if (!low || !high || low->front != 1 || high->back != -1 || high->front || terraced.slopeAt({1, 1})
        || terraced.slopeAt({2, 0}) || terraced.slopeAt({3, 0}))
        maptool::fail("slope joined mismatched axes or a cliff");
    terraced.slopes[0][1] = 1;
    const auto north = terraced.slopeAt({1, 1});
    if (!north || north->back != 1 || north->front || terraced.slopeAt({0, 0}))
        maptool::fail("north-south slope or isolated endpoint");

    allow({1, 4}, {2, 4});
    terraced.tiles[4][2] = "wall";
    block({1, 4}, {2, 4});
    slopeTestMap.current_ = terraced;
    slopeTestMap.loaded_.emplace(MapCoord{1, 0}, terraced);
    if (!slopeTestMap.crossingAllows({4, 4}, 1, 0, {0, 4})
        || slopeTestMap.crossingAllows({4, 0}, 1, 0, {0, 0}))
        maptool::fail("neighbor crossing ignored floor or cliff");
    Log::info("slope movement self-tests passed");
}

}
