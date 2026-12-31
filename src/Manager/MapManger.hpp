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

struct FieldCliffStyle
{
    std::filesystem::path image;
    Color leftTint{181, 182, 161};
    Color rightTint{227, 221, 198};
};

// Display settings from map_info.json globalConfig.
struct GlobalConfig
{
    int viewColumns = 0;
    int viewRows = 0;
    float tileSize = 0.f;
    // Window and dialogue dimensions use the diamond height, independent of camera zoom.
    float viewUnit() const noexcept { return tileSize * 0.5f; }
    Vec2 margin;
    int framerate = 0;
    std::string windowTitle;
    Color background;
    Color emptyTile;
    FieldCliffStyle cliff;
};

// Logical map directions. North is decreasing y.
enum class CellEdge : std::uint8_t
{
    None = 0,
    North = 1 << 0,
    East = 1 << 1,
    South = 1 << 2,
    West = 1 << 3
};

constexpr std::uint8_t allMovementEdges =
    static_cast<std::uint8_t>(CellEdge::North)
    | static_cast<std::uint8_t>(CellEdge::East)
    | static_cast<std::uint8_t>(CellEdge::South)
    | static_cast<std::uint8_t>(CellEdge::West);

// One ground tile from resources/tiles/<id>/info.json.
struct TileInfo
{
    std::string name;
    std::filesystem::path image;
    bool canEnter = false;
    std::uint8_t movementEdges = allMovementEdges;
};

// Size of one chapter map, used when object placements are checked against the ground grid.
struct MapBounds
{
    int x = 0;
    int y = 0;
    int width = 0;
    int height = 0;
};

// Signed height changes to the two neighbors along an inclined tile.
struct TileSlope
{
    Cell axis;
    int back = 0, front = 0;
};

// The loaded map. Each cell stores a tile id.
struct MapData
{
    std::string name;
    int width = 0, height = 0;
    std::vector<std::vector<std::string>> tiles;
    std::vector<std::vector<std::uint8_t>> elevations;
    int maxElevation = 0;
    int minElevation = 0;
    std::vector<std::vector<std::uint8_t>> slopes;

    int elevationAt(int x, int y) const noexcept;
    std::optional<TileSlope> slopeAt(Cell cell) const noexcept;
    float surfaceHeight(float x, float y) const noexcept;
};

// The fixed grid shown to the player. origin is the map cell at the view's top-left.
struct ViewMap
{
    Cell origin;
    std::vector<std::vector<std::string>> tiles;
};

class ObjectManager;

struct BoundaryExit
{
    Cell tile;
    Cell outward;
    Cell destinationMap;
    bool wholeEdge = false;
    std::string blockedEvent;
};

// Owns the selected project's tile info, the current world map, and the adjacent maps kept ready for travel.
class MapManger
{
public:
    MapManger();

    MapManger(const MapManger&) = delete;
    MapManger& operator=(const MapManger&) = delete;
    MapManger(MapManger&&) = delete;
    MapManger& operator=(MapManger&&) noexcept = default;

    const GlobalConfig& config() const noexcept { return config_; }
    int viewColumns() const noexcept { return config_.viewColumns; }
    int viewRows() const noexcept { return config_.viewRows; }
    const TileInfo& tile(const std::string& id) const;
    unsigned objectScale() const noexcept { return objectScale_; }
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
    bool terrainAllowsStep(int mapX, int mapY, Cell from, Cell to) const noexcept;
    std::uint8_t allowedEdgesAt(int mapX, int mapY, Cell cell) const noexcept;
    void runSlopeTests() const;
    bool loading() const noexcept;
    bool beginNeighbor(Cell cell);
    Cell boundaryStep(Cell map, Cell tile, Cell destinationMap, Cell landing) const;
    void setSceneTiles(const std::map<std::string, std::string>& replacements);
    void setExplicitExits(bool enabled, std::vector<BoundaryExit> exits);
    const BoundaryExit* boundaryExit(Cell tile, Cell outward = {}) const noexcept;
    std::optional<BoundaryExit> takeBlockedExit();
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

    static std::optional<PendingMap> readNeighbor(std::filesystem::path path, int sourceElevation, std::map<std::string, bool> canEnter,
        std::map<std::string, std::uint8_t> movementEdges, std::vector<std::vector<bool>> blocked, CellEdge inward,
        int currentWidth, int currentHeight, Cell cell, int nextX, int nextY);
    bool crossingAllows(Cell outside, int nextX, int nextY, Cell landing) const noexcept;
    bool worldFileExists(int x, int y) const noexcept;
    std::filesystem::path worldFilePath(int x, int y) const;
    MapData loadWorld(int x, int y) const;
    void preloadNeighbors(int x, int y);
    void loadTileInfo();
    void loadChapterMaps(const std::vector<WorldMapFile>& files);
    const MapData* findMap(int x, int y) const noexcept;
    void refreshView();
    void adopt(int x, int y, MapData map);

    std::filesystem::path mapDir_;
    MapData current_;
    std::map<std::string, std::string> sceneTiles_;
    ViewMap view_;
    Cell focus_;
    std::map<std::string, TileInfo> currentMap_;
    std::vector<MapBounds> mapBounds_;
    const ObjectManager* objects_ = nullptr;
    GlobalConfig config_;
    unsigned objectScale_ = 1;
    int chapter_ = 0;
    bool explicitExits_ = false;
    std::vector<BoundaryExit> exits_;
    std::optional<BoundaryExit> blockedExit_;
    int currentX_ = 0, currentY_ = 0;
    std::map<MapCoord, MapData> loaded_;
    std::future<std::optional<PendingMap>> pending_;
};
}
