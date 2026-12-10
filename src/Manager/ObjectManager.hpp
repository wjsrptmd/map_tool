#pragma once
#include "MapManger.hpp"
#include "../render/IsometricProjection.hpp"
#include <cstdint>
#include <filesystem>
#include <map>
#include <optional>
#include <string>
#include <vector>

namespace maptool
{
// Optional fade used when this object's sprite hides the player.
// mask and coverSprite remain in the file for debug drawing and older data.
// The fade itself follows opaque sprite pixels, and every occlusion object uses that same test.
// It turns on when those pixels cover at least 30% of the 32x60 body, which is 576 image pixels.
struct ObjectOcclusion
{
    std::uint8_t alpha = 255;
    float fadeSpeed = 0.f;
    bool coverSprite = false;
    std::vector<std::string> mask;
};

// Required pixel point inside the object image. y == imageHeight is the bottom edge.
struct ObjectVisualAnchor
{
	float pixelX = 0.f;
	float pixelY = 0.f;
};

// One object definition from resources/objects/object_info.json.
struct ObjectInfo
{
    std::string name;
    std::filesystem::path image;
    unsigned imageWidth = 0;
    unsigned imageHeight = 0;
    Cell size;
    // Logical image placement point inside the footprint, in cell units.
    // The JSON name stays sortAnchor. Draw order uses objectSortDepth(), not this point.
    Vec2 sortAnchor;
    ObjectVisualAnchor visualAnchor;
    std::vector<std::string> collision;
    std::optional<ObjectOcclusion> occlusion;
    // Row-major. 1 where a pixel is opaque enough to hide the player. Filled only for occlusion objects.
    std::vector<std::uint8_t> opaque;
};

// One placed object. position is the top-left cell of the footprint, not the image's screen corner.
struct ObjectInstance
{
    std::string instanceId;
    std::string objectId;
    Cell position;
};

// Front sample used for draw order and occlusion. Image placement stays on sortAnchor.
struct ObjectFront
{
    float sortY = 0.f;
    float sortX = 0.f;
    bool fromCollision = false;
    Cell cell{};
};

// Stable painter's order: depth, then kind, projected X, id, order.
struct WorldSortKey
{
    float sortY = 0.f;
    float sortX = 0.f;
    int kind = 0;
    std::string id;
    int order = 0;
};

ObjectFront objectFrontSample(const ObjectInstance& instance, const ObjectInfo& info, const IsometricProjection& projection);
float objectSortDepth(const ObjectInstance& instance, const ObjectInfo& info, const IsometricProjection& projection);
bool earlierWorldDraw(const WorldSortKey& left, const WorldSortKey& right);
// True when this occlusion object is drawn over the player and opaque pixels cover at least 30% of the body.
bool objectHidesPlayer(const ObjectInfo& info, Cell position, float tileX, float tileY,
    float playerFootY, float objectFootY, const IsometricProjection& projection);

class CharacterService;

// Owns object definitions, images, and the placed collision grids for one chapter.
class ObjectManager
{
public:
    explicit ObjectManager(float tileSize);

    ObjectManager(const ObjectManager&) = delete;
    ObjectManager& operator=(const ObjectManager&) = delete;
    ObjectManager(ObjectManager&&) = delete;
    ObjectManager& operator=(ObjectManager&&) = delete;

    void loadChapter(int chapter, const std::vector<MapBounds>& maps);
    static void runSelfTests();
    void runFieldMovementTests(const MapManger& maps, const CharacterService& actors) const;
    const ObjectInfo& object(const std::string& id) const;
    const std::vector<ObjectInstance>& objects(int mapX, int mapY) const noexcept;
    bool blocked(int mapX, int mapY, Cell cell) const noexcept;
    std::vector<std::vector<bool>> blockedGrid(int mapX, int mapY) const;

private:
    struct MapCoord
    {
        int x = 0;
        int y = 0;

        friend bool operator<(MapCoord left, MapCoord right) noexcept
        {
            return left.y < right.y || (left.y == right.y && left.x < right.x);
        }
    };

    struct PlacedObjects
    {
        std::vector<ObjectInstance> objects;
        std::vector<std::vector<bool>> blocked;
    };

    void loadDefinitions();

    float tileSize_ = 0.f;
    std::filesystem::path objectsDir_;
    std::filesystem::path placementsFile_;
    std::map<std::string, ObjectInfo> definitions_;
    std::map<MapCoord, PlacedObjects> placed_;
    std::vector<MapBounds> mapBounds_;
};
}
