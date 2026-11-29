#pragma once
#include "../model/MapFile.hpp"
#include <cstdint>
#include <filesystem>
#include <future>
#include <map>
#include <optional>
#include <string>
#include <vector>

namespace maptool
{
struct Cell
{
    int x = 0;
    int y = 0;

    friend constexpr bool operator==(Cell left, Cell right) noexcept
    {
        return left.x == right.x && left.y == right.y;
    }
    friend constexpr bool operator!=(Cell left, Cell right) noexcept { return !(left == right); }
    friend constexpr Cell operator+(Cell left, Cell right) noexcept { return {left.x + right.x, left.y + right.y}; }
    friend constexpr Cell operator-(Cell left, Cell right) noexcept { return {left.x - right.x, left.y - right.y}; }
};

struct Vec2
{
    float x = 0.f;
    float y = 0.f;
};

struct Color
{
    std::uint8_t r = 0;
    std::uint8_t g = 0;
    std::uint8_t b = 0;
};

// Display settings from map_info.json globalConfig.
struct GlobalConfig
{
    int viewColumns = 0;
    int viewRows = 0;
    float tileSize = 0.f;
    Vec2 margin;
    int framerate = 0;
    std::string windowTitle;
    Color background;
    Color emptyTile;
};

// One ground tile from the selected project's map_info.json.
struct TileInfo
{
    std::string name;
    std::filesystem::path image;
    bool canEnter = false;
};

// Size of one chapter map, used when object placements are checked against the ground grid.
struct MapBounds
{
    int x = 0;
    int y = 0;
    int width = 0;
    int height = 0;
};

// The low side of a vertical slope. Left and right slopes are not supported.
enum class SlopeLowerEdge
{
    Top,
    Bottom
};

// One slope shape from slope_info.json. size is the cell footprint.
struct SlopeInfo
{
    std::string name;
    Cell size;
    SlopeLowerEdge lowerEdge = SlopeLowerEdge::Bottom;
    std::vector<std::vector<std::string>> tiles;
};

// One placed slope. position is the top-left cell of the footprint.
struct SlopeInstance
{
    std::string instanceId;
    std::string slopeId;
    Cell position;
};

// Placed slope metadata for one map. Movement is governed by ground and object collision.
struct TerrainData
{
    int width = 0;
    int height = 0;
    std::vector<SlopeInstance> slopes;
};

// The loaded map. Each cell stores a tile id from map_info.json.
struct MapData
{
    std::string name;
    int width = 0, height = 0;
    std::vector<std::vector<std::string>> tiles;
};

// The fixed grid shown to the player. origin is the map cell at the view's top-left.
struct ViewMap
{
    Cell origin;
    std::vector<std::vector<std::string>> tiles;
};

class ObjectManager;

// Owns the selected project's tile info, the current world map, and the adjacent maps kept ready for travel.
class MapManger
{
public:
    MapManger();

    MapManger(const MapManger&) = delete;
    MapManger& operator=(const MapManger&) = delete;
    MapManger(MapManger&&) = delete;
    MapManger& operator=(MapManger&&) = delete;

    const GlobalConfig& config() const noexcept { return config_; }
    int viewColumns() const noexcept { return config_.viewColumns; }
    int viewRows() const noexcept { return config_.viewRows; }
    const std::string& projectName() const noexcept { return projectName_; }
    const TileInfo& tile(const std::string& id) const;
    void checkTile(const std::string& text, const std::string& label) const;
    void checkGroundTiles(const std::vector<std::vector<std::string>>& tiles, const std::string& label) const;
    void bind(const ObjectManager& objects) noexcept;
    const std::vector<MapBounds>& chapterMaps() const noexcept { return mapBounds_; }
    void loadChapter(int chapter);
    void setCurrentMap(int x, int y);
    void follow(Cell cell);
    const MapData& current() const noexcept { return current_; }
    const ViewMap& view() const noexcept { return view_; }
    int currentChapter() const noexcept { return chapter_; }
    int currentMapX() const noexcept { return currentX_; }
    int currentMapY() const noexcept { return currentY_; }
    const std::string& tileAt(int x, int y) const noexcept;
    bool walkable(Cell cell) const noexcept;
    bool canStep(Cell from, Cell to) const noexcept;
    bool canStepOnMap(int mapX, int mapY, Cell from, Cell to) const noexcept;
    const TerrainData* terrainAt(int mapX, int mapY) const noexcept;
    int placedSlopeCount() const noexcept;
    const SlopeInfo& slope(const std::string& id) const;
    void checkSlope(const std::string& text, const std::string& label) const;
    void checkSlopes(const std::string& text, const std::string& label) const;
    void checkSlopePlacements(const std::string& text, const std::string& label) const;
    bool loading() const noexcept;
    bool beginNeighbor(Cell cell);
    std::optional<Cell> pollNeighbor();

private:
    struct PendingMap
    {
        int x = 0;
        int y = 0;
        Cell landing;
        MapData map;
    };

    struct MapCoord
    {
        int x = 0;
        int y = 0;

        friend bool operator<(MapCoord left, MapCoord right) noexcept
        {
            return left.y < right.y || (left.y == right.y && left.x < right.x);
        }
    };

    static std::optional<PendingMap> readNeighbor(std::filesystem::path path, std::map<std::string, bool> canEnter,
        std::vector<std::vector<bool>> blocked, int currentWidth, int currentHeight, Cell cell, int nextX, int nextY);
    bool worldFileExists(int x, int y) const noexcept;
    std::filesystem::path worldFilePath(int x, int y) const;
    MapData loadWorld(int x, int y) const;
    void preloadNeighbors(int x, int y);
    void loadTileInfo();
    void loadSlopeInfo();
    void loadChapterTerrain(const std::vector<WorldMapFile>& files);
    const MapData* findMap(int x, int y) const noexcept;
    const TerrainData* findTerrain(int x, int y) const noexcept;
    void refreshView();
    void adopt(int x, int y, MapData map);

    std::filesystem::path mapDir_;
    std::string projectName_;
    MapData current_;
    ViewMap view_;
    Cell focus_;
    std::map<std::string, TileInfo> currentMap_;
    std::map<std::string, SlopeInfo> slopeInfo_;
    std::vector<MapBounds> mapBounds_;
    std::map<MapCoord, TerrainData> terrain_;
    const ObjectManager* objects_ = nullptr;
    GlobalConfig config_;
    int chapter_ = 0;
    int currentX_ = 0, currentY_ = 0;
    std::map<MapCoord, MapData> loaded_;
    std::future<std::optional<PendingMap>> pending_;
};
}
