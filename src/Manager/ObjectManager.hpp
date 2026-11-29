#pragma once
#include "MapManger.hpp"
#include <cstdint>
#include <filesystem>
#include <map>
#include <optional>
#include <string>
#include <vector>

namespace maptool
{
// Optional fade used when this object is drawn in front of the player.
struct ObjectOcclusion
{
    std::uint8_t alpha = 255;
    float fadeSpeed = 0.f;
    std::vector<std::string> mask;
};

// One object definition from resources/objects/object_info.json.
struct ObjectInfo
{
    std::string name;
    std::filesystem::path image;
    Cell size;
    Vec2 sortAnchor;
    std::vector<std::string> collision;
    std::optional<ObjectOcclusion> occlusion;
};

// One placed object. position is the top-left cell of the image and collision mask.
struct ObjectInstance
{
    std::string instanceId;
    std::string objectId;
    Cell position;
};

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
    const ObjectInfo& object(const std::string& id) const;
    const std::vector<ObjectInstance>& objects(int mapX, int mapY) const noexcept;
    bool blocked(int mapX, int mapY, Cell cell) const noexcept;
    std::vector<std::vector<bool>> blockedGrid(int mapX, int mapY) const;
    void checkObject(const std::string& text, const std::string& label) const;
    void checkObjects(const std::string& text, const std::string& label) const;
    void checkImageSize(const std::string& id, unsigned width, unsigned height, Cell size, float tileSize) const;
    void checkPlacements(const std::string& text, const std::string& label, int chapter) const;
    std::filesystem::path resolveImage(const std::string& relative) const;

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
