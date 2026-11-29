#include "MapManger.hpp"
#include "../model/MapFile.hpp"
#include "ObjectManager.hpp"
#include <nlohmann/json.hpp>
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
void requireKnownTiles(const std::map<std::string, TileInfo>& tileInfo, const MapFile& map, const std::filesystem::path& file)
{
    for (const auto& row : map.tiles)
        for (const auto& id : row)
            if (!tileInfo.contains(id))
                maptool::fail(file.filename().string() + " has unknown tile " + id);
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
};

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
        if (field.key() != "id" && field.key() != "name" && field.key() != "image" && field.key() != "canEnter")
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

struct GroundView
{
    int x = 0;
    int y = 0;
    int width = 0;
    int height = 0;
    const std::vector<std::vector<std::string>>* tiles = nullptr;
};

int requireSlopeInt(const nlohmann::json& object, const std::string& where, const char* key)
{
    if (!object.contains(key) || !object[key].is_number_integer())
        maptool::fail(where + " " + key + " must be an integer");
    return object[key].get<int>();
}

SlopeLowerEdge readLowerEdge(const nlohmann::json& value, const std::string& id)
{
    if (!value.contains("lowerEdge") || !value["lowerEdge"].is_string())
        maptool::fail(id + " needs lowerEdge");
    const auto edge = value["lowerEdge"].get<std::string>();
    if (edge == "bottom") return SlopeLowerEdge::Bottom;
    if (edge == "top") return SlopeLowerEdge::Top;
    maptool::fail(id + " lowerEdge must be top or bottom");
}

std::pair<std::string, SlopeInfo> readSlopeDefinition(const nlohmann::json& value, const std::map<std::string, TileInfo>& tiles)
{
    if (!value.is_object()) maptool::fail("slope needs an object");
    for (const auto& field : value.items())
        if (field.key() != "id" && field.key() != "name" && field.key() != "size" && field.key() != "lowerEdge" && field.key() != "tiles")
            maptool::fail("slope has unknown key " + field.key());
    const auto id = requireText(value, "slope", "id");
    SlopeInfo info;
    info.name = requireText(value, id, "name");
    if (!value.contains("size") || !value["size"].is_object()) maptool::fail(id + " needs size");
    const auto& size = value["size"];
    for (const auto& field : size.items())
        if (field.key() != "x" && field.key() != "y")
            maptool::fail(id + " size has unknown key " + field.key());
    info.size = {requireSlopeInt(size, id + " size", "x"), requireSlopeInt(size, id + " size", "y")};
    if (info.size.x != 2 || info.size.y != 3) maptool::fail(id + " size must be 2x3");
    info.lowerEdge = readLowerEdge(value, id);
    if (!value.contains("tiles") || !value["tiles"].is_array()) maptool::fail(id + " needs tiles");
    if (static_cast<int>(value["tiles"].size()) != info.size.y)
        maptool::fail(id + " tiles has " + std::to_string(value["tiles"].size()) + " rows, expected " + std::to_string(info.size.y));
    for (int row = 0; row < info.size.y; ++row)
    {
        const auto& line = value["tiles"][static_cast<std::size_t>(row)];
        if (!line.is_array()) maptool::fail(id + " tiles row " + std::to_string(row) + " must be an array");
        if (static_cast<int>(line.size()) != info.size.x)
            maptool::fail(id + " tiles row " + std::to_string(row) + " has " + std::to_string(line.size())
                + " columns, expected " + std::to_string(info.size.x));
        std::vector<std::string> ids;
        for (int column = 0; column < info.size.x; ++column)
        {
            const auto& tile = line[static_cast<std::size_t>(column)];
            if (!tile.is_string()) maptool::fail(id + " tiles row " + std::to_string(row) + " must be tile ids");
            const auto tileId = tile.get<std::string>();
            const auto found = tiles.find(tileId);
            if (found == tiles.end()) maptool::fail(id + " has unknown tile " + tileId);
            if (!found->second.canEnter) maptool::fail(id + " tile " + tileId + " cannot be entered");
            ids.push_back(tileId);
        }
        info.tiles.push_back(std::move(ids));
    }
    return {id, std::move(info)};
}

std::map<std::string, SlopeInfo> readSlopeDocument(const nlohmann::json& root, const std::map<std::string, TileInfo>& tiles)
{
    if (!root.is_object()) maptool::fail("needs an object");
    for (const auto& field : root.items())
        if (field.key() != "slopes") maptool::fail("unknown key " + field.key());
    if (!root.contains("slopes") || !root["slopes"].is_array()) maptool::fail("needs slopes");
    std::map<std::string, SlopeInfo> slopes;
    for (const auto& value : root["slopes"])
    {
        auto [id, info] = readSlopeDefinition(value, tiles);
        if (slopes.contains(id)) maptool::fail("repeats slope " + id);
        slopes.emplace(id, std::move(info));
    }
    if (slopes.empty()) maptool::fail("has no slopes");
    return slopes;
}

std::string slopeWhere(const std::filesystem::path& file, int chapter, int mapX, int mapY, const std::string& instanceId)
{
    return file.generic_string() + " chapter" + std::to_string(chapter) + " map " + std::to_string(mapX) + ","
        + std::to_string(mapY) + " " + instanceId;
}

const GroundView* findGround(const std::vector<GroundView>& grounds, int x, int y)
{
    for (const auto& ground : grounds)
        if (ground.x == x && ground.y == y) return &ground;
    return nullptr;
}

void checkSlopeBounds(const SlopeInstance& slope, const SlopeInfo& info, const GroundView& ground, const std::string& where)
{
    if (slope.position.x < 0 || slope.position.y < 0 || slope.position.x + info.size.x > ground.width
        || slope.position.y + info.size.y > ground.height)
        maptool::fail(where + " is outside the map");
}

void checkSlopeTiles(const SlopeInstance& slope, const SlopeInfo& info, const GroundView& ground, const std::string& where)
{
    for (int localY = 0; localY < info.size.y; ++localY)
        for (int localX = 0; localX < info.size.x; ++localX)
        {
            const int x = slope.position.x + localX;
            const int y = slope.position.y + localY;
            const auto& tile = (*ground.tiles)[static_cast<std::size_t>(y)][static_cast<std::size_t>(x)];
            if (tile != info.tiles[static_cast<std::size_t>(localY)][static_cast<std::size_t>(localX)])
                maptool::fail(where + " tiles do not match at " + std::to_string(x) + "," + std::to_string(y));
        }
}

struct PlacedSlopeGroup
{
    int x = 0;
    int y = 0;
    std::vector<SlopeInstance> slopes;
};

std::vector<PlacedSlopeGroup> readSlopePlacements(const nlohmann::json& root, int chapter, const std::filesystem::path& file,
    const std::map<std::string, SlopeInfo>& definitions, const std::vector<GroundView>& grounds)
{
    if (!root.is_object()) maptool::fail("needs an object");
    const auto chapterKey = "chapter" + std::to_string(chapter);
    for (const auto& field : root.items())
    {
        const auto& key = field.key();
        if (key.rfind("chapter", 0) != 0) maptool::fail("unknown key " + key);
        const auto number = key.substr(7);
        if (number.empty()) maptool::fail("unknown key " + key);
        for (const unsigned char c : number)
            if (c < '0' || c > '9') maptool::fail("unknown key " + key);
    }
    if (!root.contains(chapterKey)) maptool::fail(chapterKey + " is required");
    const auto& chapterNode = root[chapterKey];
    if (!chapterNode.is_object()) maptool::fail(chapterKey + " needs an object");
    for (const auto& field : chapterNode.items())
        if (field.key() != "maps") maptool::fail(chapterKey + " has unknown key " + field.key());
    if (!chapterNode.contains("maps") || !chapterNode["maps"].is_array()) maptool::fail(chapterKey + " needs maps");
    std::set<std::string> instanceIds;
    std::set<std::pair<int, int>> maps;
    std::vector<PlacedSlopeGroup> groups;
    for (const auto& mapNode : chapterNode["maps"])
    {
        if (!mapNode.is_object()) maptool::fail(chapterKey + " map needs an object");
        for (const auto& field : mapNode.items())
            if (field.key() != "map" && field.key() != "slopes")
                maptool::fail(chapterKey + " map has unknown key " + field.key());
        if (!mapNode.contains("map") || !mapNode["map"].is_object()) maptool::fail(chapterKey + " needs map");
        const auto& map = mapNode["map"];
        for (const auto& field : map.items())
            if (field.key() != "x" && field.key() != "y")
                maptool::fail(chapterKey + " map has unknown key " + field.key());
        const int mapX = requireSlopeInt(map, chapterKey + " map", "x");
        const int mapY = requireSlopeInt(map, chapterKey + " map", "y");
        if (!maps.insert({mapX, mapY}).second)
            maptool::fail(chapterKey + " repeats map " + std::to_string(mapX) + "," + std::to_string(mapY));
        const GroundView* ground = findGround(grounds, mapX, mapY);
        if (ground == nullptr || ground->tiles == nullptr)
            maptool::fail(file.generic_string() + " " + chapterKey + " map " + std::to_string(mapX) + "," + std::to_string(mapY) + " is not in the chapter");
        if (!mapNode.contains("slopes") || !mapNode["slopes"].is_array()) maptool::fail(chapterKey + " needs slopes");
        PlacedSlopeGroup group;
        group.x = mapX;
        group.y = mapY;
        std::vector<std::vector<int>> index(static_cast<std::size_t>(ground->height), std::vector<int>(static_cast<std::size_t>(ground->width), -1));
        for (const auto& value : mapNode["slopes"])
        {
            if (!value.is_object()) maptool::fail(chapterKey + " slope needs an object");
            for (const auto& field : value.items())
                if (field.key() != "instanceId" && field.key() != "slopeId" && field.key() != "position")
                    maptool::fail(chapterKey + " slope has unknown key " + field.key());
            SlopeInstance slope;
            slope.instanceId = requireText(value, chapterKey + " slope", "instanceId");
            slope.slopeId = requireText(value, slope.instanceId, "slopeId");
            if (!instanceIds.insert(slope.instanceId).second)
                maptool::fail(slope.instanceId + " repeats instance");
            const auto defined = definitions.find(slope.slopeId);
            if (defined == definitions.end()) maptool::fail(slope.instanceId + " unknown slope " + slope.slopeId);
            if (!value.contains("position") || !value["position"].is_object()) maptool::fail(slope.instanceId + " needs position");
            const auto& position = value["position"];
            for (const auto& field : position.items())
                if (field.key() != "x" && field.key() != "y")
                    maptool::fail(slope.instanceId + " position has unknown key " + field.key());
            slope.position = {requireSlopeInt(position, slope.instanceId + " position", "x"), requireSlopeInt(position, slope.instanceId + " position", "y")};
            const auto where = slopeWhere(file, chapter, mapX, mapY, slope.instanceId);
            checkSlopeBounds(slope, defined->second, *ground, where);
            for (int localY = 0; localY < defined->second.size.y; ++localY)
                for (int localX = 0; localX < defined->second.size.x; ++localX)
                {
                    const int x = slope.position.x + localX;
                    const int y = slope.position.y + localY;
                    auto& slot = index[static_cast<std::size_t>(y)][static_cast<std::size_t>(x)];
                    if (slot >= 0)
                        maptool::fail(where + " overlaps " + group.slopes[static_cast<std::size_t>(slot)].instanceId
                            + " at " + std::to_string(x) + "," + std::to_string(y));
                    slot = static_cast<int>(group.slopes.size());
                }
            group.slopes.push_back(std::move(slope));
        }
        const int steps[4][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
        for (int y = 0; y < ground->height; ++y)
            for (int x = 0; x < ground->width; ++x)
            {
                const int current = index[static_cast<std::size_t>(y)][static_cast<std::size_t>(x)];
                if (current < 0) continue;
                for (const auto& step : steps)
                {
                    const int nextX = x + step[0];
                    const int nextY = y + step[1];
                    if (nextX < 0 || nextY < 0 || nextX >= ground->width || nextY >= ground->height) continue;
                    const int neighbor = index[static_cast<std::size_t>(nextY)][static_cast<std::size_t>(nextX)];
                    if (neighbor >= 0 && neighbor != current)
                        maptool::fail(slopeWhere(file, chapter, mapX, mapY, group.slopes[static_cast<std::size_t>(current)].instanceId)
                            + " touches " + group.slopes[static_cast<std::size_t>(neighbor)].instanceId);
                }
            }
        for (const auto& slope : group.slopes)
            checkSlopeTiles(slope, definitions.at(slope.slopeId), *ground, slopeWhere(file, chapter, mapX, mapY, slope.instanceId));
        groups.push_back(std::move(group));
    }
    return groups;
}
}

MapManger::MapManger()
{
    const auto project = projectDirectory();
    projectName_ = project.filename().string();
    mapDir_ = project / "maps";
    std::error_code error;
    if (!std::filesystem::is_directory(mapDir_, error))
        maptool::fail("maps not found: " + mapDir_.generic_string());
    loadTileInfo();
    Log::info("loaded " + std::to_string(currentMap_.size()) + " tiles from " + mapDir_.generic_string());
    loadSlopeInfo();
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
    terrain_.clear();
    loadChapterTerrain(worldFiles);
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
    auto loaded = loadMapFile(path);
    if (loaded.kind != "world") maptool::fail(path.filename().string() + " is not a world map");
    requireKnownTiles(currentMap_, loaded, path);
    MapData map;
    map.name = std::move(loaded.name);
    map.width = loaded.width;
    map.height = loaded.height;
    map.tiles = std::move(loaded.tiles);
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
std::optional<MapManger::PendingMap> MapManger::readNeighbor(std::filesystem::path path, std::map<std::string, bool> canEnter,
    std::vector<std::vector<bool>> blocked, int currentWidth, int currentHeight, Cell cell, int nextX, int nextY)
{
    auto loaded = loadMapFile(path);
    if (loaded.kind != "world") maptool::fail(path.filename().string() + " is not a world map");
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

    PendingMap pending;
    pending.x = nextX;
    pending.y = nextY;
    pending.landing = *landing;
    pending.map.name = std::move(loaded.name);
    pending.map.width = loaded.width;
    pending.map.height = loaded.height;
    pending.map.tiles = std::move(loaded.tiles);
    return pending;
}
bool MapManger::beginNeighbor(Cell cell)
{
    if (pending_.valid()) return false;
    const bool insideX = cell.x >= 0 && cell.x < current_.width;
    const bool insideY = cell.y >= 0 && cell.y < current_.height;
    int nextX = currentX_;
    int nextY = currentY_;
    if (insideX && cell.y < 0)
        --nextY;
    else if (insideX && cell.y >= current_.height)
        ++nextY;
    else if (insideY && cell.x < 0)
        --nextX;
    else if (insideY && cell.x >= current_.width)
        ++nextX;
    else
    {
        Log::warning("blocked cell " + std::to_string(cell.x) + "," + std::to_string(cell.y)
            + " on map " + std::to_string(currentX_) + "," + std::to_string(currentY_));
        return false;
    }
    if (!worldFileExists(nextX, nextY))
    {
        Log::warning("missing neighbor map " + std::to_string(nextX) + "," + std::to_string(nextY));
        return false;
    }
    std::vector<std::vector<bool>> blocked;
    if (objects_ != nullptr)
        blocked = objects_->blockedGrid(nextX, nextY);
    std::map<std::string, bool> canEnter;
    for (const auto& [id, info] : currentMap_)
        canEnter.emplace(id, info.canEnter);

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
    pending_ = std::async(std::launch::async, [path, canEnter, blocked, width, height, cell, nextX, nextY] {
        return readNeighbor(path, canEnter, blocked, width, height, cell, nextX, nextY);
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
void MapManger::checkTile(const std::string& text, const std::string& label) const
{
    try
    {
        readTile(nlohmann::json::parse(text));
    }
    catch (const std::exception& error)
    {
        const std::string message = error.what();
        const auto prefix = label + ": ";
        if (message.starts_with(prefix)) throw;
        maptool::fail(prefix + message);
    }
}
void MapManger::loadTileInfo()
{
    const auto file = mapDir_ / "map_info.json";
    try
    {
        std::ifstream in(file);
        if (!in) maptool::fail("failed to open " + file.generic_string());
        const auto root = nlohmann::json::parse(in);
        if (!root.is_object()) maptool::fail("needs an object");
        for (const auto& field : root.items())
            if (field.key() != "globalConfig" && field.key() != "tiles")
                maptool::fail("unknown key " + field.key());
        if (!root.contains("globalConfig") || !root["globalConfig"].is_object())
            maptool::fail("needs globalConfig");
        const auto& config = root["globalConfig"];
        for (const auto& field : config.items())
            if (field.key() != "viewColumns" && field.key() != "viewRows" && field.key() != "tileSize"
                && field.key() != "marginX" && field.key() != "marginY" && field.key() != "framerate"
                && field.key() != "windowTitle" && field.key() != "backgroundColor"
                && field.key() != "emptyTileColor")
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
        if (!root.contains("tiles") || !root["tiles"].is_array()) maptool::fail("needs tiles");
        for (const auto& value : root["tiles"])
        {
            const auto fields = readTile(value);
            if (currentMap_.contains(fields.id)) maptool::fail("repeats tile " + fields.id);
            auto imagePath = std::filesystem::path(fields.image);
            if (imagePath.is_relative()) imagePath = mapDir_ / imagePath;
            if (!std::filesystem::is_regular_file(imagePath))
                maptool::fail(fields.id + " image not found: " + imagePath.generic_string());
            TileInfo info;
            info.name = fields.name;
            info.image = std::move(imagePath);
            info.canEnter = fields.canEnter;
            currentMap_.emplace(fields.id, std::move(info));
        }
        if (currentMap_.empty()) maptool::fail("has no tiles");
    }
    catch (const std::exception& error)
    {
        maptool::fail(file.generic_string() + ": " + error.what());
    }
}

void MapManger::checkGroundTiles(const std::vector<std::vector<std::string>>& tiles, const std::string& label) const
{
    for (const auto& row : tiles)
        for (const auto& id : row)
            if (!currentMap_.contains(id))
                maptool::fail(label + " has unknown tile " + id);
}

void MapManger::loadSlopeInfo()
{
    const auto file = mapDir_ / "slope_info.json";
    try
    {
        std::ifstream in(file);
        if (!in) maptool::fail("failed to open " + file.generic_string());
        auto slopes = readSlopeDocument(nlohmann::json::parse(in), currentMap_);
        const auto count = slopes.size();
        slopeInfo_ = std::move(slopes);
        Log::info("loaded " + std::to_string(count) + " slopes from " + file.generic_string());
    }
    catch (const std::exception& error)
    {
        maptool::fail(file.generic_string() + ": " + error.what());
    }
}

void MapManger::loadChapterTerrain(const std::vector<WorldMapFile>& files)
{
    std::vector<MapBounds> bounds;
    for (const auto& file : files)
    {
        auto map = loadWorld(file.x, file.y);
        TerrainData terrain;
        terrain.width = map.width;
        terrain.height = map.height;
        bounds.push_back(MapBounds{file.x, file.y, map.width, map.height});
        loaded_.insert_or_assign(MapCoord{file.x, file.y}, std::move(map));
        terrain_.insert_or_assign(MapCoord{file.x, file.y}, std::move(terrain));
    }
    mapBounds_ = std::move(bounds);
    Log::info("loaded " + std::to_string(mapBounds_.size()) + " maps for chapter " + std::to_string(chapter_));

    const auto placementFile = mapDir_ / "world" / "slope_placements.json";
    try
    {
        std::ifstream in(placementFile);
        if (!in) maptool::fail("failed to open " + placementFile.generic_string());
        std::vector<GroundView> grounds;
        for (const auto& bounds : mapBounds_)
        {
            const auto* map = findMap(bounds.x, bounds.y);
            const auto* terrain = findTerrain(bounds.x, bounds.y);
            if (map == nullptr || terrain == nullptr)
                maptool::fail(placementFile.generic_string() + " missing map " + std::to_string(bounds.x) + "," + std::to_string(bounds.y));
            grounds.push_back(GroundView{bounds.x, bounds.y, bounds.width, bounds.height, &map->tiles});
        }
        const auto groups = readSlopePlacements(nlohmann::json::parse(in), chapter_, placementFile, slopeInfo_, grounds);
        int count = 0;
        for (const auto& group : groups)
        {
            auto& terrain = terrain_.at(MapCoord{group.x, group.y});
            count += static_cast<int>(group.slopes.size());
            terrain.slopes = group.slopes;
        }
        Log::info("placed " + std::to_string(count) + " slopes on chapter " + std::to_string(chapter_));
    }
    catch (const std::exception& error)
    {
        maptool::fail(placementFile.generic_string() + ": " + error.what());
    }
}

const MapData* MapManger::findMap(int x, int y) const noexcept
{
    const auto found = loaded_.find(MapCoord{x, y});
    if (found == loaded_.end()) return nullptr;
    return &found->second;
}

const TerrainData* MapManger::findTerrain(int x, int y) const noexcept
{
    const auto found = terrain_.find(MapCoord{x, y});
    if (found == terrain_.end()) return nullptr;
    return &found->second;
}

const TerrainData* MapManger::terrainAt(int mapX, int mapY) const noexcept
{
    return findTerrain(mapX, mapY);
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
    return true;
}

int MapManger::placedSlopeCount() const noexcept
{
    int count = 0;
    for (const auto& entry : terrain_)
        count += static_cast<int>(entry.second.slopes.size());
    return count;
}

const SlopeInfo& MapManger::slope(const std::string& id) const
{
    const auto found = slopeInfo_.find(id);
    if (found == slopeInfo_.end()) maptool::failRange("unknown slope " + id);
    return found->second;
}

void MapManger::checkSlope(const std::string& text, const std::string& label) const
{
    try
    {
        readSlopeDefinition(nlohmann::json::parse(text), currentMap_);
    }
    catch (const std::exception& error)
    {
        const std::string message = error.what();
        const auto prefix = label + ": ";
        if (message.starts_with(prefix)) throw;
        maptool::fail(prefix + message);
    }
}

void MapManger::checkSlopes(const std::string& text, const std::string& label) const
{
    try
    {
        readSlopeDocument(nlohmann::json::parse(text), currentMap_);
    }
    catch (const std::exception& error)
    {
        const std::string message = error.what();
        const auto prefix = label + ": ";
        if (message.starts_with(prefix)) throw;
        maptool::fail(prefix + message);
    }
}

void MapManger::checkSlopePlacements(const std::string& text, const std::string& label) const
{
    try
    {
        std::vector<GroundView> grounds;
        for (const auto& bounds : mapBounds_)
        {
            const auto* map = findMap(bounds.x, bounds.y);
            const auto* terrain = findTerrain(bounds.x, bounds.y);
            if (map == nullptr || terrain == nullptr) continue;
            grounds.push_back(GroundView{bounds.x, bounds.y, bounds.width, bounds.height, &map->tiles});
        }
        readSlopePlacements(nlohmann::json::parse(text), chapter_, label, slopeInfo_, grounds);
    }
    catch (const std::exception& error)
    {
        const std::string message = error.what();
        const auto prefix = label + ": ";
        if (message.starts_with(prefix)) throw;
        maptool::fail(prefix + message);
    }
}

}
