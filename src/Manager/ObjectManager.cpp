#include "ObjectManager.hpp"
#include "../field/FieldView.hpp"
#include "../model/MapFile.hpp"
#include "../service/CharacterService.hpp"
#include "../util/Log.hpp"
#include <nlohmann/json.hpp>
#include <SFML/Graphics/Image.hpp>
#include <algorithm>
#include <cmath>
#include <deque>
#include <fstream>
#include <queue>
#include <set>
#include <string_view>
#include <system_error>
#include <unordered_map>

namespace maptool
{
namespace
{
constexpr std::uint8_t coveringAlpha = 128;
// Keep the same coverage grid as the original field, even for finer leaf and roof edges.
constexpr unsigned coverCellSize = 2;
constexpr unsigned maskExtent(unsigned pixels)
{
    return (pixels + coverCellSize - 1) / coverCellSize;
}

void markOpaquePixels(std::vector<std::uint8_t>& opaque, const sf::Image& image, bool needed, unsigned density)
{
    opaque.clear();
    if (!needed) return;
    const auto size = image.getSize();
    const unsigned step = density * coverCellSize;
    const std::size_t width = maskExtent(size.x / density);
    opaque.assign(width * maskExtent(size.y / density), 0);
    const auto* pixels = image.getPixelsPtr();
    for (unsigned y = 0; y < size.y; ++y)
        for (unsigned x = 0; x < size.x; ++x, pixels += 4)
            if (pixels[3] >= coveringAlpha)
                opaque[(y / step) * width + x / step] = 1;
}

void requireSameCanvas(const std::string& id, const std::string& part, unsigned expectedW, unsigned expectedH, unsigned actualW, unsigned actualH)
{
    if (actualW != expectedW || actualH != expectedH)
        maptool::fail(id + " " + part + " canvas does not match the object image");
}

std::string requireText(const nlohmann::json& object, const std::string& id, const char* key)
{
    if (!object.contains(key) || !object[key].is_string())
        maptool::fail(id + " needs " + key);
    auto text = object[key].get<std::string>();
    if (text.empty()) maptool::fail(id + " has an empty " + key);
    return text;
}

int requirePositiveInt(const nlohmann::json& object, const std::string& id, const std::string& key)
{
    if (!object.contains(key) || !object[key].is_number_integer())
        maptool::fail(id + " " + key + " must be an integer");
    const int number = object[key].get<int>();
    if (number <= 0) maptool::fail(id + " " + key + " must be positive");
    return number;
}

float requireFinite(const nlohmann::json& object, const std::string& id, const std::string& key)
{
    if (!object.contains(key) || !object[key].is_number())
        maptool::fail(id + " " + key + " must be a number");
    const float number = object[key].get<float>();
    if (!std::isfinite(number)) maptool::fail(id + " " + key + " must be finite");
    return number;
}

int requireInteger(const nlohmann::json& object, const std::string& where, const char* key)
{
    if (!object.contains(key) || !object[key].is_number_integer())
        maptool::fail(where + " " + key + " must be an integer");
    return object[key].get<int>();
}

void requireAnchorPixels(const std::string& id, float x, float y, unsigned width, unsigned height)
{
    if (!std::isfinite(x) || !std::isfinite(y))
        maptool::fail(id + " anchor must be finite");
    if (x < 0.f || y < 0.f || x > static_cast<float>(width) || y > static_cast<float>(height))
        maptool::fail(id + " anchor is outside the image");
}

struct DefinedObject
{
    std::string id;
    ObjectInfo info;
};

bool requireBool(const nlohmann::json& object, const std::string& id, const char* key)
{
    if (!object.contains(key) || !object[key].is_boolean())
        maptool::fail(id + " " + key + " must be a boolean");
    return object[key].get<bool>();
}

void readRenderParts(const nlohmann::json& value, DefinedObject& defined)
{
    const auto& id = defined.id;
    if (!value.contains("renderParts"))
    {
        ObjectRenderPart part;
        part.name = "sprite";
        part.image = defined.info.image;
        part.visualAnchor = defined.info.visualAnchor;
        part.sortAnchor = defined.info.sortAnchor;
        part.isOcclusion = defined.info.isOcclusion;
        defined.info.authoredParts = false;
        defined.info.renderParts.push_back(std::move(part));
        return;
    }
    const auto& parts = value["renderParts"];
    if (!parts.is_array() || parts.empty())
        maptool::fail(id + " renderParts must be a non-empty array");
    defined.info.authoredParts = true;
    std::set<std::string> names;
    const float maxAnchorX = static_cast<float>(defined.info.size.x - 1);
    const float maxAnchorY = static_cast<float>(defined.info.size.y - 1);
    for (const auto& partValue : parts)
    {
        if (!partValue.is_object()) maptool::fail(id + " render part needs an object");
        for (const auto& field : partValue.items())
            if (field.key() != "name" && field.key() != "image" && field.key() != "anchor"
                && field.key() != "sortAnchor" && field.key() != "isOcclusion")
                maptool::fail(id + " render part has unknown key " + field.key());
        ObjectRenderPart part;
        part.name = requireText(partValue, id + " render part", "name");
        if (!names.insert(part.name).second) maptool::fail(id + " repeats render part " + part.name);
        part.image = requireText(partValue, id + " " + part.name, "image");
        if (!partValue.contains("anchor") || !partValue["anchor"].is_array() || partValue["anchor"].size() != 2
            || !partValue["anchor"][0].is_number() || !partValue["anchor"][1].is_number())
            maptool::fail(id + " " + part.name + " anchor must be [pixelX, pixelY]");
        part.visualAnchor.pixelX = partValue["anchor"][0].get<float>();
        part.visualAnchor.pixelY = partValue["anchor"][1].get<float>();
        if (!std::isfinite(part.visualAnchor.pixelX) || !std::isfinite(part.visualAnchor.pixelY))
            maptool::fail(id + " " + part.name + " anchor must be finite");
        if (part.visualAnchor.pixelX != defined.info.visualAnchor.pixelX
            || part.visualAnchor.pixelY != defined.info.visualAnchor.pixelY)
            maptool::fail(id + " " + part.name + " anchor must match the object anchor");
        if (!partValue.contains("sortAnchor") || !partValue["sortAnchor"].is_object())
            maptool::fail(id + " " + part.name + " needs sortAnchor");
        const auto& sortAnchor = partValue["sortAnchor"];
        for (const auto& field : sortAnchor.items())
            if (field.key() != "x" && field.key() != "y")
                maptool::fail(id + " " + part.name + " sortAnchor has unknown key " + field.key());
        part.sortAnchor = {
            requireFinite(sortAnchor, id + " " + part.name + " sortAnchor", "x"),
            requireFinite(sortAnchor, id + " " + part.name + " sortAnchor", "y")};
        if (part.sortAnchor.x < 0.f || part.sortAnchor.y < 0.f
            || part.sortAnchor.x > maxAnchorX || part.sortAnchor.y > maxAnchorY)
            maptool::fail(id + " " + part.name + " sortAnchor is outside the footprint");
        part.isOcclusion = requireBool(partValue, id + " " + part.name, "isOcclusion");
        defined.info.renderParts.push_back(std::move(part));
    }
}

DefinedObject readObjectDefinition(const nlohmann::json& value)
{
    if (!value.is_object()) maptool::fail("object needs an object");
    for (const auto& field : value.items())
        if (field.key() != "id" && field.key() != "name" && field.key() != "image" && field.key() != "size"
            && field.key() != "sortAnchor" && field.key() != "anchor" && field.key() != "collision"
            && field.key() != "isOcclusion" && field.key() != "renderParts" && field.key() != "groundImage")
            maptool::fail("object has unknown key " + field.key());
    DefinedObject defined;
    defined.id = requireText(value, "object", "id");
    const auto& id = defined.id;
    defined.info.name = requireText(value, id, "name");
    defined.info.image = requireText(value, id, "image");
    if (value.contains("groundImage"))
        defined.info.groundImage = requireText(value, id, "groundImage");
    if (!value.contains("size") || !value["size"].is_object()) maptool::fail(id + " needs size");
    const auto& size = value["size"];
    for (const auto& field : size.items())
        if (field.key() != "x" && field.key() != "y") maptool::fail(id + " size has unknown key " + field.key());
    defined.info.size = {requirePositiveInt(size, id + " size", "x"), requirePositiveInt(size, id + " size", "y")};
    if (!value.contains("sortAnchor") || !value["sortAnchor"].is_object()) maptool::fail(id + " needs sortAnchor");
    const auto& anchor = value["sortAnchor"];
    for (const auto& field : anchor.items())
        if (field.key() != "x" && field.key() != "y") maptool::fail(id + " sortAnchor has unknown key " + field.key());
    defined.info.sortAnchor = {requireFinite(anchor, id + " sortAnchor", "x"), requireFinite(anchor, id + " sortAnchor", "y")};
    // sortAnchor is the image's logical foot inside the footprint, not a draw-sort depth.
    const float maxAnchorX = static_cast<float>(defined.info.size.x - 1);
    const float maxAnchorY = static_cast<float>(defined.info.size.y - 1);
    if (defined.info.sortAnchor.x < 0.f || defined.info.sortAnchor.y < 0.f
        || defined.info.sortAnchor.x > maxAnchorX || defined.info.sortAnchor.y > maxAnchorY)
        maptool::fail(id + " sortAnchor is outside the footprint");
    if (!value.contains("anchor") || !value["anchor"].is_array() || value["anchor"].size() != 2
        || !value["anchor"][0].is_number() || !value["anchor"][1].is_number())
        maptool::fail(id + " anchor must be [pixelX, pixelY]");
    defined.info.visualAnchor.pixelX = value["anchor"][0].get<float>();
    defined.info.visualAnchor.pixelY = value["anchor"][1].get<float>();
    if (!std::isfinite(defined.info.visualAnchor.pixelX) || !std::isfinite(defined.info.visualAnchor.pixelY))
        maptool::fail(id + " anchor must be finite");
    if (!value.contains("collision") || !value["collision"].is_array()) maptool::fail(id + " needs collision");
    const auto& collision = value["collision"];
    if (static_cast<int>(collision.size()) != defined.info.size.y)
        maptool::fail(id + " collision has " + std::to_string(collision.size()) + " rows, expected " + std::to_string(defined.info.size.y));
    for (int row = 0; row < defined.info.size.y; ++row)
    {
        const auto& line = collision[static_cast<std::size_t>(row)];
        if (!line.is_string()) maptool::fail(id + " collision row " + std::to_string(row) + " must be a string");
        const auto text = line.get<std::string>();
        if (static_cast<int>(text.size()) != defined.info.size.x)
            maptool::fail(id + " collision row " + std::to_string(row) + " has " + std::to_string(text.size())
                + " columns, expected " + std::to_string(defined.info.size.x));
        for (const char cell : text)
            if (cell != '0' && cell != '1')
                maptool::fail(id + " collision row " + std::to_string(row) + " has an invalid cell");
        defined.info.collision.push_back(text);
    }
    defined.info.isOcclusion = requireBool(value, id, "isOcclusion");
    readRenderParts(value, defined);
    return defined;
}

std::map<std::string, ObjectInfo> readObjectDocument(const nlohmann::json& root)
{
    if (!root.is_object()) maptool::fail("needs an object");
    for (const auto& field : root.items())
        if (field.key() != "objects") maptool::fail("unknown key " + field.key());
    if (!root.contains("objects") || !root["objects"].is_array()) maptool::fail("needs objects");
    std::map<std::string, ObjectInfo> objects;
    for (const auto& value : root["objects"])
    {
        auto defined = readObjectDefinition(value);
        if (objects.contains(defined.id)) maptool::fail("repeats object " + defined.id);
        objects.emplace(defined.id, std::move(defined.info));
    }
    if (objects.empty()) maptool::fail("has no objects");
    return objects;
}

std::map<std::pair<int, int>, std::vector<ObjectInstance>> readPlacementDocument(const nlohmann::json& root,
    const std::vector<MapBounds>& maps, const std::map<std::string, ObjectInfo>& objects)
{
    if (!root.is_object()) maptool::fail("needs an object");
    for (const auto& field : root.items())
        if (field.key() != "maps") maptool::fail("unknown key " + field.key());
    if (!root.contains("maps") || !root["maps"].is_array()) maptool::fail("needs maps");
    std::set<std::string> instanceIds;
    std::set<std::pair<int, int>> seenMaps;
    std::map<std::pair<int, int>, std::vector<ObjectInstance>> placed;
    for (const auto& mapValue : root["maps"])
    {
        if (!mapValue.is_object()) maptool::fail("map needs an object");
        for (const auto& mapField : mapValue.items())
            if (mapField.key() != "map" && mapField.key() != "objects")
                maptool::fail("map has unknown key " + mapField.key());
        if (!mapValue.contains("map") || !mapValue["map"].is_object()) maptool::fail("map needs map");
        const auto& coordinate = mapValue["map"];
        for (const auto& coordinateField : coordinate.items())
            if (coordinateField.key() != "x" && coordinateField.key() != "y")
                maptool::fail("map has unknown key " + coordinateField.key());
        const int mapX = requireInteger(coordinate, "map", "x");
        const int mapY = requireInteger(coordinate, "map", "y");
        const std::pair<int, int> key{mapX, mapY};
        if (!seenMaps.insert(key).second) maptool::fail("repeats map " + std::to_string(mapX) + "," + std::to_string(mapY));
        const MapBounds* bounds = nullptr;
        for (const auto& candidate : maps)
            if (candidate.x == mapX && candidate.y == mapY) bounds = &candidate;
        if (bounds == nullptr)
            maptool::fail("map " + std::to_string(mapX) + "," + std::to_string(mapY) + " file not found");
        if (!mapValue.contains("objects") || !mapValue["objects"].is_array()) maptool::fail("map needs objects");
        for (const auto& instanceValue : mapValue["objects"])
        {
            if (!instanceValue.is_object()) maptool::fail("object needs an object");
            for (const auto& instanceField : instanceValue.items())
                if (instanceField.key() != "instanceId" && instanceField.key() != "objectId" && instanceField.key() != "position")
                    maptool::fail("object has unknown key " + instanceField.key());
            const auto instanceId = requireText(instanceValue, "object", "instanceId");
            if (!instanceIds.insert(instanceId).second) maptool::fail("repeats instance " + instanceId);
            const auto objectId = requireText(instanceValue, instanceId, "objectId");
            const auto definition = objects.find(objectId);
            if (definition == objects.end()) maptool::fail(instanceId + " has unknown object " + objectId);
            if (!instanceValue.contains("position") || !instanceValue["position"].is_object())
                maptool::fail(instanceId + " needs position");
            const auto& position = instanceValue["position"];
            for (const auto& positionField : position.items())
                if (positionField.key() != "x" && positionField.key() != "y")
                    maptool::fail(instanceId + " position has unknown key " + positionField.key());
            const int x = requireInteger(position, instanceId + " position", "x");
            const int y = requireInteger(position, instanceId + " position", "y");
            const auto& info = definition->second;
            if (x < 0 || y < 0 || x + info.size.x > bounds->width || y + info.size.y > bounds->height)
                maptool::fail(instanceId + " is outside map " + std::to_string(mapX) + "," + std::to_string(mapY));
            placed[key].push_back(ObjectInstance{instanceId, objectId, Cell{x, y}});
        }
    }
    return placed;
}

std::filesystem::path imageInside(const std::filesystem::path& objectsRoot, const std::filesystem::path& base, const std::string& text)
{
    const std::filesystem::path relative(text);
    if (relative.empty() || relative.is_absolute())
        maptool::fail("path must stay inside objects");
    const auto combined = base / relative;
    std::error_code error;
    if (!std::filesystem::is_regular_file(combined, error))
        maptool::fail("file not found: " + combined.generic_string());
    error.clear();
    const auto full = std::filesystem::weakly_canonical(combined, error);
    if (error) maptool::fail("file not found: " + combined.generic_string());
    error.clear();
    const auto rootPath = std::filesystem::weakly_canonical(objectsRoot, error);
    if (error) maptool::fail("objects not found");
    error.clear();
    const auto inner = std::filesystem::relative(full, rootPath, error);
    if (error || inner.empty() || inner.begin()->generic_string() == "..")
        maptool::fail("path must stay inside objects");
    return full;
}
}

ObjectManager::ObjectManager(const MapManger& maps)
{
    if (!(maps.config().tileSize > 0.f)) maptool::failArgument("tile size must be positive");
    const auto project = projectDirectory();
    objectsDir_ = project / "objects";
    std::error_code error;
    if (!std::filesystem::is_directory(objectsDir_, error))
        maptool::fail("objects not found: " + objectsDir_.generic_string());
    loadDefinitions(maps.objectScale());
}

void ObjectManager::loadDefinitions(unsigned scale)
{
    try
    {
        std::map<std::string, ObjectInfo> objects;
        std::error_code error;
        for (const auto& entry : std::filesystem::directory_iterator(objectsDir_, error))
        {
            if (error) maptool::fail("objects not found: " + objectsDir_.generic_string());
            if (!entry.is_directory()) continue;
            const auto folder = entry.path().filename().generic_string();
            if (folder == "images" || folder == "backups" || folder == "shared") continue;
            const auto file = entry.path() / "info.json";
            std::ifstream in(file);
            if (!in) maptool::fail(folder + " needs info.json");
            auto defined = readObjectDefinition(nlohmann::json::parse(in));
            if (defined.id != folder)
                maptool::fail(file.generic_string() + " id must match the folder");
            if (objects.contains(defined.id)) maptool::fail("repeats object " + defined.id);
            auto& info = defined.info;
            const auto& id = defined.id;
            info.image = imageInside(objectsDir_, entry.path(), info.image.generic_string());
            sf::Image image;
            if (!image.loadFromFile(info.image))
                maptool::fail(id + " image not found: " + info.image.generic_string());
            const auto imageSize = image.getSize();
            if (imageSize.x == 0 || imageSize.y == 0)
                maptool::fail(id + " image is empty: " + info.image.generic_string());
            if (imageSize.x % scale || imageSize.y % scale)
                maptool::fail(id + " canvas size must be divisible by the field scale " + std::to_string(scale));
            info.imageWidth = imageSize.x / scale;
            info.imageHeight = imageSize.y / scale;
            requireAnchorPixels(id, info.visualAnchor.pixelX, info.visualAnchor.pixelY, info.imageWidth, info.imageHeight);
            markOpaquePixels(info.opaque, image, info.isOcclusion, scale);
            if (!info.groundImage.empty())
            {
                info.groundImage = imageInside(objectsDir_, entry.path(), info.groundImage.generic_string());
                sf::Image ground;
                if (!ground.loadFromFile(info.groundImage))
                    maptool::fail(id + " ground image not found: " + info.groundImage.generic_string());
                requireSameCanvas(id, "groundImage", imageSize.x, imageSize.y,
                    ground.getSize().x, ground.getSize().y);
            }
            if (info.renderParts.empty()) maptool::fail(id + " has no render part");
            for (auto& part : info.renderParts)
            {
                if (!info.authoredParts)
                {
                    part.image = info.image;
                    part.imageWidth = info.imageWidth;
                    part.imageHeight = info.imageHeight;
                    part.visualAnchor = info.visualAnchor;
                    part.opaque = info.opaque;
                    continue;
                }
                part.image = imageInside(objectsDir_, entry.path(), part.image.generic_string());
                sf::Image partImage;
                if (!partImage.loadFromFile(part.image))
                    maptool::fail(id + " " + part.name + " image not found: " + part.image.generic_string());
                const auto partSize = partImage.getSize();
                if (partSize.x == 0 || partSize.y == 0)
                    maptool::fail(id + " " + part.name + " image is empty: " + part.image.generic_string());
                requireSameCanvas(id, part.name, imageSize.x, imageSize.y, partSize.x, partSize.y);
                part.imageWidth = info.imageWidth;
                part.imageHeight = info.imageHeight;
                markOpaquePixels(part.opaque, partImage, part.isOcclusion, scale);
            }
            objects.emplace(defined.id, std::move(info));
        }
        if (error) maptool::fail("objects not found: " + objectsDir_.generic_string());
        if (objects.empty()) maptool::fail("no objects in " + objectsDir_.generic_string());
        const auto count = objects.size();
        definitions_ = std::move(objects);
        Log::info("loaded " + std::to_string(count) + " objects from " + objectsDir_.generic_string());
    }
    catch (const std::exception& error)
    {
        maptool::fail(objectsDir_.generic_string() + ": " + error.what());
    }
}

void ObjectManager::loadChapter(int chapter, const std::vector<MapBounds>& maps)
{
    try
    {
        placementsFile_ = objectsDir_.parent_path() / "maps" / "world" / ("chapter" + std::to_string(chapter)) / "object_placements.json";
        std::ifstream in(placementsFile_);
        if (!in) maptool::fail("failed to open " + placementsFile_.generic_string());
        const auto grouped = readPlacementDocument(nlohmann::json::parse(in), maps, definitions_);
        mapBounds_ = maps;
        placed_.clear();
        int count = 0;
        for (const auto& bounds : maps)
        {
            PlacedObjects placed;
            placed.blocked.assign(static_cast<std::size_t>(bounds.height), std::vector<bool>(static_cast<std::size_t>(bounds.width), false));
            if (const auto found = grouped.find({bounds.x, bounds.y}); found != grouped.end())
            {
                placed.objects = found->second;
                for (const auto& instance : placed.objects)
                {
                    const auto& info = definitions_.at(instance.objectId);
                    for (int localY = 0; localY < info.size.y; ++localY)
                        for (int localX = 0; localX < info.size.x; ++localX)
                            if (info.collision[static_cast<std::size_t>(localY)][static_cast<std::size_t>(localX)] == '1')
                                placed.blocked[static_cast<std::size_t>(instance.position.y + localY)][static_cast<std::size_t>(instance.position.x + localX)] = true;
                }
            }
            count += static_cast<int>(placed.objects.size());
            placed_.emplace(MapCoord{bounds.x, bounds.y}, std::move(placed));
        }
        Log::info("placed " + std::to_string(count) + " objects on chapter " + std::to_string(chapter));
    }
    catch (const std::exception& error)
    {
        maptool::fail(placementsFile_.generic_string() + ": " + error.what());
    }
}

const ObjectInfo& ObjectManager::object(const std::string& id) const
{
    const auto found = definitions_.find(id);
    if (found == definitions_.end()) maptool::failRange("unknown object " + id);
    return found->second;
}

const std::vector<ObjectInstance>& ObjectManager::objects(int mapX, int mapY) const noexcept
{
    static const std::vector<ObjectInstance> none;
    const auto found = placed_.find(MapCoord{mapX, mapY});
    if (found == placed_.end()) return none;
    return found->second.objects;
}

bool ObjectManager::blocked(int mapX, int mapY, Cell cell) const noexcept
{
    const auto found = placed_.find(MapCoord{mapX, mapY});
    if (found == placed_.end() || cell.y < 0 || cell.x < 0) return false;
    const auto y = static_cast<std::size_t>(cell.y);
    const auto x = static_cast<std::size_t>(cell.x);
    if (y >= found->second.blocked.size() || x >= found->second.blocked[y].size()) return false;
    return found->second.blocked[y][x];
}

std::vector<std::vector<bool>> ObjectManager::blockedGrid(int mapX, int mapY) const
{
    const auto found = placed_.find(MapCoord{mapX, mapY});
    if (found == placed_.end()) return {};
    return found->second.blocked;
}

ObjectFront objectFrontSample(const ObjectInstance& instance, const ObjectInfo& info, const IsometricProjection& projection)
{
    ObjectFront front;
    bool found = false;
    int bestLocalX = -1;
    int bestLocalY = -1;
    for (int localY = 0; localY < info.size.y; ++localY)
    {
        const auto& row = info.collision[static_cast<std::size_t>(localY)];
        for (int localX = 0; localX < info.size.x; ++localX)
        {
            if (row[static_cast<std::size_t>(localX)] != '1') continue;
            const IsoPoint point = projection.project(
                static_cast<float>(instance.position.x + localX),
                static_cast<float>(instance.position.y + localY), 0.f);
            const bool closer = !found
                || point.y > front.sortY
                || (point.y == front.sortY && point.x > front.sortX)
                || (point.y == front.sortY && point.x == front.sortX
                    && (localY > bestLocalY || (localY == bestLocalY && localX > bestLocalX)));
            if (!closer) continue;
            found = true;
            front.sortX = point.x;
            front.sortY = point.y;
            front.fromCollision = true;
            front.cell = { instance.position.x + localX, instance.position.y + localY };
            bestLocalX = localX;
            bestLocalY = localY;
        }
    }
    if (found) return front;
    const IsoPoint foot = projection.project(
        static_cast<float>(instance.position.x) + info.sortAnchor.x,
        static_cast<float>(instance.position.y) + info.sortAnchor.y, 0.f);
    front.sortX = foot.x;
    front.sortY = foot.y;
    front.fromCollision = false;
    front.cell = instance.position;
    return front;
}

float objectSortDepth(const ObjectInstance& instance, const ObjectInfo& info, const IsometricProjection& projection)
{
    return objectFrontSample(instance, info, projection).sortY;
}

IsoPoint objectPartSortPoint(const ObjectInfo& info, const ObjectInstance& instance, int partIndex, const IsometricProjection& projection)
{
    if (info.authoredParts && partIndex >= 0 && partIndex < static_cast<int>(info.renderParts.size()))
    {
        const auto& part = info.renderParts[static_cast<std::size_t>(partIndex)];
        return projection.project(
            static_cast<float>(instance.position.x) + part.sortAnchor.x,
            static_cast<float>(instance.position.y) + part.sortAnchor.y, 0.f);
    }
    const ObjectFront front = objectFrontSample(instance, info, projection);
    return IsoPoint{ front.sortX, front.sortY };
}

bool spriteCoversBody(const std::vector<std::uint8_t>& opaque, unsigned imageWidth, unsigned imageHeight,
    const ObjectVisualAnchor& visualAnchor, Vec2 placeAnchor, Cell position, float tileX, float tileY,
    const IsometricProjection& projection, float relativeFootOffsetY = 0.f)
{
    if (opaque.empty() || imageWidth == 0 || imageHeight == 0) return false;
    const IsoPoint foot = projection.project(
        static_cast<float>(position.x) + placeAnchor.x,
        static_cast<float>(position.y) + placeAnchor.y, 0.f);
    IsoPoint player = projection.project(tileX, tileY);
    player.y += relativeFootOffsetY;
    // Measure cover in world pixels above the feet, independent of camera zoom.
    constexpr int bodyHalfWidth = 32;
    constexpr int bodyHeight = 120;
    constexpr int bodyCells = maskExtent(2 * bodyHalfWidth) * maskExtent(bodyHeight);
    constexpr int coverPercent = 30;
    constexpr int neededCoverCells = (bodyCells * coverPercent + 99) / 100;
    const float bodyLeft = player.x - bodyHalfWidth;
    const float bodyRight = player.x + bodyHalfWidth;
    const float bodyTop = player.y - bodyHeight;
    const float bodyBottom = player.y;
    const float spriteLeft = bodyLeft - foot.x + visualAnchor.pixelX;
    const float spriteRight = bodyRight - foot.x + visualAnchor.pixelX;
    const float spriteTop = bodyTop - foot.y + visualAnchor.pixelY;
    const float spriteBottom = bodyBottom - foot.y + visualAnchor.pixelY;
    const int width = static_cast<int>(maskExtent(imageWidth));
    const int height = static_cast<int>(maskExtent(imageHeight));
    const int x0 = std::max(0, static_cast<int>(std::floor(spriteLeft / coverCellSize)));
    const int y0 = std::max(0, static_cast<int>(std::floor(spriteTop / coverCellSize)));
    const int x1 = std::min(width, static_cast<int>(std::ceil(spriteRight / coverCellSize)));
    const int y1 = std::min(height, static_cast<int>(std::ceil(spriteBottom / coverCellSize)));
    if (x0 >= x1 || y0 >= y1) return false;
    int covered = 0;
    for (int y = y0; y < y1; ++y)
    {
        const std::size_t row = static_cast<std::size_t>(y) * static_cast<std::size_t>(width);
        for (int x = x0; x < x1; ++x)
            covered += opaque[row + static_cast<std::size_t>(x)] != 0 ? 1 : 0;
    }
    return covered >= neededCoverCells;
}

bool objectHidesPlayer(const ObjectInfo& info, Cell position, float tileX, float tileY,
    float playerFootY, float objectFootY, const IsometricProjection& projection)
{
    if (!info.isOcclusion || !(objectFootY > playerFootY)) return false;
    return spriteCoversBody(info.opaque, info.imageWidth, info.imageHeight, info.visualAnchor, info.sortAnchor,
        position, tileX, tileY, projection);
}

bool objectPartHidesPlayer(const ObjectInfo& info, int partIndex, Cell position, float tileX, float tileY,
    float playerFootY, float partSortY, const IsometricProjection& projection, float relativeFootOffsetY)
{
    if (partIndex < 0 || partIndex >= static_cast<int>(info.renderParts.size())) return false;
    const auto& part = info.renderParts[static_cast<std::size_t>(partIndex)];
    if (!part.isOcclusion || !(partSortY > playerFootY)) return false;
    return spriteCoversBody(part.opaque, part.imageWidth, part.imageHeight, part.visualAnchor, info.sortAnchor,
        position, tileX, tileY, projection, relativeFootOffsetY);
}

bool earlierWorldDraw(const WorldSortKey& left, const WorldSortKey& right)
{
    if (left.sortY != right.sortY) return left.sortY < right.sortY;
    if (left.kind != right.kind) return left.kind < right.kind;
    if (left.sortX != right.sortX) return left.sortX < right.sortX;
    if (left.id != right.id) return left.id < right.id;
    return left.order < right.order;
}

namespace
{
void stampCollision(std::vector<std::vector<bool>>& blocked, const ObjectInstance& instance, const ObjectInfo& info)
{
    for (int localY = 0; localY < info.size.y; ++localY)
        for (int localX = 0; localX < info.size.x; ++localX)
            if (info.collision[static_cast<std::size_t>(localY)][static_cast<std::size_t>(localX)] == '1')
                blocked[static_cast<std::size_t>(instance.position.y + localY)][static_cast<std::size_t>(instance.position.x + localX)] = true;
}

nlohmann::json sampleObject()
{
    return {
        {"id", "test"},
        {"name", "test"},
        {"image", "images/rock.png"},
        {"size", {{"x", 1}, {"y", 1}}},
        {"sortAnchor", {{"x", 0.0}, {"y", 0.0}}},
        {"anchor", {0, 0}},
        {"collision", {"0"}},
        {"isOcclusion", false}
    };
}

void requireRejected(const std::string& name, const nlohmann::json& value)
{
    try
    {
        SuppressFailLog quiet;
        readObjectDefinition(value);
        (void)quiet;
    }
    catch (const std::exception&)
    {
        return;
    }
    maptool::fail(name + " was accepted");
}

void requireAnchorRejected(const std::string& name, float x, float y, unsigned width, unsigned height)
{
    try
    {
        SuppressFailLog quiet;
        requireAnchorPixels(name, x, y, width, height);
        (void)quiet;
    }
    catch (const std::exception&)
    {
        return;
    }
    maptool::fail(name + " anchor was accepted");
}

bool insideMap(const MapBounds& bounds, Cell cell)
{
    return cell.x >= 0 && cell.y >= 0 && cell.x < bounds.width && cell.y < bounds.height;
}

std::deque<Cell> routeAround(const MapManger& maps, int mapX, int mapY, Cell from, Cell to, int reach)
{
    std::deque<Cell> empty;
    if (from == to) return empty;
    const int minX = std::min(from.x, to.x) - reach;
    const int minY = std::min(from.y, to.y) - reach;
    const int maxX = std::max(from.x, to.x) + reach;
    const int maxY = std::max(from.y, to.y) + reach;
    const auto key = [](Cell cell) { return cell.y * 100000 + cell.x; };
    std::queue<Cell> frontier;
    std::unordered_map<int, Cell> cameFrom;
    frontier.push(from);
    cameFrom.emplace(key(from), from);
    constexpr Cell dirs[] = { {0, -1}, {0, 1}, {-1, 0}, {1, 0} };
    bool found = false;
    while (!frontier.empty())
    {
        const Cell current = frontier.front();
        frontier.pop();
        if (current == to)
        {
            found = true;
            break;
        }
        for (const Cell step : dirs)
        {
            const Cell next = current + step;
            if (next.x < minX || next.y < minY || next.x > maxX || next.y > maxY) continue;
            if (cameFrom.contains(key(next))) continue;
            if (!maps.canStepOnMap(mapX, mapY, current, next)) continue;
            cameFrom.emplace(key(next), current);
            frontier.push(next);
        }
    }
    if (!found) return empty;
    std::deque<Cell> path;
    for (Cell cursor = to; cursor != from; cursor = cameFrom.at(key(cursor)))
        path.push_front(cursor);
    return path;
}
}

void ObjectManager::runSelfTests()
{
    std::vector<std::vector<bool>> grid(8, std::vector<bool>(8, false));
    ObjectInfo one;
    one.size = {1, 1};
    one.sortAnchor = {0.f, 0.f};
    one.collision = {"1"};
    stampCollision(grid, ObjectInstance{"a", "one", {2, 3}}, one);
    if (!grid[3][2] || grid[3][1] || grid[2][2]) maptool::fail("1x1 collision baked to the wrong cell");

    ObjectInfo two;
    two.size = {2, 2};
    two.sortAnchor = {0.5f, 1.f};
    two.collision = {"00", "11"};
    stampCollision(grid, ObjectInstance{"b", "two", {0, 0}}, two);
    if (grid[0][0] || grid[0][1] || !grid[1][0] || !grid[1][1]) maptool::fail("2x2 collision baked to the wrong cells");

    ObjectInfo three;
    three.size = {3, 3};
    three.sortAnchor = {1.f, 2.f};
    three.collision = {"000", "111", "111"};
    std::vector<std::vector<bool>> house(5, std::vector<bool>(5, false));
    stampCollision(house, ObjectInstance{"c", "three", {1, 1}}, three);
    if (house[1][1] || house[1][2] || house[1][3]) maptool::fail("3x3 roof row was blocked");
    if (!house[2][1] || !house[2][3] || !house[3][1] || !house[3][2] || !house[3][3]) maptool::fail("3x3 body was not blocked");

    stampCollision(grid, ObjectInstance{"overlap", "one", {2, 3}}, one);
    if (!grid[3][2] || !grid[1][0]) maptool::fail("merged collision cleared an earlier block");

    std::vector<std::vector<bool>> open(2, std::vector<bool>(2, false));
    ObjectInfo decor;
    decor.size = {2, 2};
    decor.sortAnchor = {0.5f, 1.f};
    decor.collision = {"00", "00"};
    stampCollision(open, ObjectInstance{"d", "decor", {0, 0}}, decor);
    if (open[0][0] || open[0][1] || open[1][0] || open[1][1]) maptool::fail("all-zero collision blocked a cell");

    requireAnchorPixels("edge", 0.f, 48.f, 48, 48);
    requireAnchorPixels("edge", 48.f, 0.f, 48, 48);
    requireAnchorRejected("negative", -0.1f, 0.f, 48, 48);
    requireAnchorRejected("wide", 48.1f, 0.f, 48, 48);
    requireAnchorRejected("tall", 0.f, 49.f, 48, 48);

    auto missingAnchor = sampleObject();
    missingAnchor.erase("anchor");
    requireRejected("missing anchor", missingAnchor);
    auto badAnchor = sampleObject();
    badAnchor["anchor"] = "center";
    requireRejected("anchor shape", badAnchor);
    auto outsideFoot = sampleObject();
    outsideFoot["sortAnchor"] = {{"x", 1.0}, {"y", 0.0}};
    requireRejected("sortAnchor outside", outsideFoot);
    auto badRows = sampleObject();
    badRows["collision"] = {"0", "0"};
    requireRejected("collision rows", badRows);
    auto badColumns = sampleObject();
    badColumns["collision"] = {"11"};
    requireRejected("collision columns", badColumns);
    auto badFlag = sampleObject();
    badFlag["isOcclusion"] = "yes";
    requireRejected("isOcclusion type", badFlag);
    auto missingFlag = sampleObject();
    missingFlag.erase("isOcclusion");
    requireRejected("missing isOcclusion", missingFlag);
    const auto single = readObjectDefinition(sampleObject());
    if (single.info.authoredParts || single.info.renderParts.size() != 1 || single.info.renderParts[0].name != "sprite")
        maptool::fail("missing renderParts did not become one sprite");

    auto parts = sampleObject();
    parts["size"] = {{"x", 3}, {"y", 3}};
    parts["sortAnchor"] = {{"x", 2.0}, {"y", 2.0}};
    parts["collision"] = {"111", "111", "111"};
    const nlohmann::json roof = {
        {"name", "rear_roof"}, {"image", "images/roof.png"}, {"anchor", {0, 0}},
        {"sortAnchor", {{"x", 1.0}, {"y", 0.0}}},
        {"isOcclusion", false}
    };
    const nlohmann::json left = {
        {"name", "front_left"}, {"image", "images/left.png"}, {"anchor", {0, 0}},
        {"sortAnchor", {{"x", 0.0}, {"y", 2.0}}},
        {"isOcclusion", true}
    };
    const nlohmann::json right = {
        {"name", "right_wall"}, {"image", "images/right.png"}, {"anchor", {0, 0}},
        {"sortAnchor", {{"x", 2.0}, {"y", 2.0}}},
        {"isOcclusion", false}
    };
    parts["renderParts"] = {roof, left, right};
    const auto split = readObjectDefinition(parts);
    if (!split.info.authoredParts || split.info.renderParts.size() != 3) maptool::fail("render parts were dropped");
    if (split.info.isOcclusion || !split.info.renderParts[1].isOcclusion || split.info.renderParts[0].isOcclusion)
        maptool::fail("render part isOcclusion was copied from the wrong part");
    auto yard = sampleObject();
    yard["groundImage"] = "yard.png";
    const auto layered = readObjectDefinition(yard);
    if (layered.info.groundImage != "yard.png" || layered.info.authoredParts || layered.info.renderParts.size() != 1)
        maptool::fail("ground image changed object sorting");
    yard["groundImage"] = "";
    requireRejected("empty ground image", yard);
    auto emptyParts = parts;
    emptyParts["renderParts"] = nlohmann::json::array();
    requireRejected("empty renderParts", emptyParts);
    auto duplicatePart = parts;
    duplicatePart["renderParts"] = {roof, roof, right};
    requireRejected("duplicate render part", duplicatePart);
    auto missingPartImage = parts;
    auto noImage = left;
    noImage.erase("image");
    missingPartImage["renderParts"] = {roof, noImage, right};
    requireRejected("render part image", missingPartImage);
    auto driftedAnchor = parts;
    auto moved = left;
    moved["anchor"] = {1, 0};
    driftedAnchor["renderParts"] = {roof, moved, right};
    requireRejected("render part anchor", driftedAnchor);
    auto deepSort = parts;
    auto tooFar = right;
    tooFar["sortAnchor"] = {{"x", 2.0}, {"y", 2.5}};
    deepSort["renderParts"] = {roof, left, tooFar};
    requireRejected("render part sortAnchor", deepSort);
    try
    {
        SuppressFailLog quiet;
        requireSameCanvas("house", "rear_roof", 192, 192, 192, 128);
        (void)quiet;
        maptool::fail("canvas mismatch was accepted");
    }
    catch (const std::exception&)
    {
    }

    IsometricProjection projection;
    ObjectInstance wide{ "wide", "three", {10, 20} };
    const ObjectFront body = objectFrontSample(wide, three, projection);
    if (!body.fromCollision || body.cell != Cell{12, 22}) maptool::fail("objectSortDepth picked the wrong front cell");
    const float expectY = projection.project(12.f, 22.f).y;
    if (objectSortDepth(wide, three, projection) != expectY || body.sortY != expectY)
        maptool::fail("objectSortDepth is not the front cell projected Y");

    ObjectInfo splitHouse;
    splitHouse.size = {3, 3};
    splitHouse.sortAnchor = {2.f, 2.f};
    splitHouse.authoredParts = true;
    splitHouse.collision = {"111", "111", "111"};
    splitHouse.renderParts.push_back(ObjectRenderPart{"rear_roof", {}, 0, 0, {}, {1.f, 0.f}, {}, {}});
    splitHouse.renderParts.push_back(ObjectRenderPart{"front_left", {}, 0, 0, {}, {0.f, 2.f}, {}, {}});
    splitHouse.renderParts.push_back(ObjectRenderPart{"right_wall", {}, 0, 0, {}, {2.f, 2.f}, {}, {}});
    ObjectInstance placed{"house", "00000005", {0, 0}};
    const IsoPoint roofSort = objectPartSortPoint(splitHouse, placed, 0, projection);
    const IsoPoint leftSort = objectPartSortPoint(splitHouse, placed, 1, projection);
    const IsoPoint actorFoot = projection.project(0.f, 3.f);
    if (!(roofSort.y < leftSort.y && leftSort.y < actorFoot.y))
        maptool::fail("front wall does not sort between the roof and a character at the door");
    if (!earlierWorldDraw(
            {roofSort.y, roofSort.x, 0, placed.instanceId, 0},
            {leftSort.y, leftSort.x, 0, placed.instanceId, 1})
        || !earlierWorldDraw(
            {leftSort.y, leftSort.x, 0, placed.instanceId, 1},
            {actorFoot.y, actorFoot.x, 1, "player", 0}))
        maptool::fail("a character at the door does not draw between roof and front wall");
    three.authoredParts = false;
    const IsoPoint singleSort = objectPartSortPoint(three, wide, 0, projection);
    if (singleSort.y != expectY) maptool::fail("single-image sort left the collision front");

    ObjectInfo tied;
    tied.size = {2, 2};
    tied.sortAnchor = {0.5f, 1.f};
    tied.collision = {"01", "10"};
    const ObjectFront tie = objectFrontSample(ObjectInstance{"tie", "tied", {0, 0}}, tied, projection);
    if (tie.cell != Cell{1, 0}) maptool::fail("equal depth did not keep a stable front cell");

    ObjectInstance grass{ "grass", "decor", {4, 5} };
    const ObjectFront plain = objectFrontSample(grass, decor, projection);
    const IsoPoint foot = projection.project(4.f + decor.sortAnchor.x, 5.f + decor.sortAnchor.y);
    if (plain.fromCollision || plain.sortY != foot.y || plain.sortX != foot.x)
        maptool::fail("decorative sort depth did not use sortAnchor");

    std::vector<WorldSortKey> items = {
        {10.f, 1.f, 0, "b", 0},
        {10.f, 0.f, 0, "a", 1},
        {10.f, 0.f, 1, "actor", 2},
        {9.f, 5.f, 0, "back", 3},
        {10.f, 0.f, 0, "c", 4}
    };
    auto first = items;
    auto second = items;
    std::reverse(second.begin(), second.end());
    std::stable_sort(first.begin(), first.end(), earlierWorldDraw);
    std::stable_sort(second.begin(), second.end(), earlierWorldDraw);
    const std::vector<std::string> expectIds = {"back", "a", "c", "b", "actor"};
    for (std::size_t i = 0; i < expectIds.size(); ++i)
        if (first[i].id != expectIds[i] || second[i].id != expectIds[i])
            maptool::fail("world draw order is not stable");
    auto again = first;
    std::stable_sort(again.begin(), again.end(), earlierWorldDraw);
    for (std::size_t i = 0; i < again.size(); ++i)
        if (again[i].id != first[i].id || again[i].order != first[i].order)
            maptool::fail("world draw order changed between sorts");

    FieldViewTransform view;
    const FieldCameraState camera{100.f, 200.f};
    const IsoPoint world = view.projection().project(3.f, 5.f);
    const sf::Vector2f origin = view.designFromWorld({camera.centerX, camera.centerY}, camera);
    for (const float zoom : {0.5f, 1.f, 2.f})
    {
        view.setCameraZoom(zoom);
        const sf::Vector2f at = view.designFromWorld(world, camera);
        const sf::Vector2f center = view.designFromWorld({camera.centerX, camera.centerY}, camera);
        if (std::fabs(center.x - origin.x) > 0.01f || std::fabs(center.y - origin.y) > 0.01f)
            maptool::fail("camera center left the play origin when zoom changed");
        if (std::fabs((at.x - center.x) - (world.x - camera.centerX) * zoom) > 0.01f
            || std::fabs((at.y - center.y) - (world.y - camera.centerY) * zoom) > 0.01f)
            maptool::fail("projected cell did not stay locked under zoom");
        if (std::fabs(view.worldDrawScale() - zoom) > 0.001f)
            maptool::fail("overlay scale does not follow cameraZoom");
    }

    ObjectInfo canopy;
    canopy.size = {1, 1};
    canopy.sortAnchor = {0.f, 0.f};
    canopy.visualAnchor = {0.f, 160.f};
    canopy.imageWidth = 160;
    canopy.imageHeight = 160;
    canopy.collision = {"0"};
    canopy.isOcclusion = true;
    sf::Image branches({canopy.imageWidth, canopy.imageHeight}, sf::Color::Transparent);
    for (unsigned y = 0; y < canopy.imageHeight; y += 2)
        for (unsigned x = 0; x < 20; x += 2)
            branches.setPixel({x, y}, sf::Color::White);
    markOpaquePixels(canopy.opaque, branches, true, 1);
    const float canopyFront = objectSortDepth(ObjectInstance{"canopy", "canopy", {0, 0}}, canopy, projection);
    const auto hidesAt = [&](float tileX, float tileY)
    {
        const float playerY = projection.project(tileX, tileY).y;
        return objectHidesPlayer(canopy, {0, 0}, tileX, tileY, playerY, canopyFront, projection);
    };
    const IsoPoint behindCover = projection.unproject(10.f, -40.f);
    const IsoPoint behindClear = projection.unproject(100.f, -40.f);
    const IsoPoint inFront = projection.unproject(10.f, 60.f);
    if (!hidesAt(behindCover.x, behindCover.y))
        maptool::fail("opaque sprite did not hide a player standing behind it");
    if (hidesAt(behindClear.x, behindClear.y))
        maptool::fail("transparent sprite region hid the player");
    if (hidesAt(inFront.x, inFront.y))
        maptool::fail("sprite hid a player drawn in front of it");
    canopy.isOcclusion = false;
    if (hidesAt(behindCover.x, behindCover.y))
        maptool::fail("object without occlusion hid the player");
    Log::info("object collision self-tests passed");
}

void ObjectManager::runFieldMovementTests(const MapManger& maps, const CharacterService& actors) const
{
    constexpr Cell dirs[] = { {0, -1}, {0, 1}, {-1, 0}, {1, 0} };
    const int hereX = maps.currentMapX();
    const int hereY = maps.currentMapY();
    int blockedSteps = 0;
    int openSteps = 0;
    int npcProbes = 0;
    int openSides = 0;
    bool rockFour = false;
    bool treeBody = false;
    bool cottageBody = false;
    bool house3 = false;
    bool house4 = false;
    bool ancientBody = false;
    bool grassWalk = false;
    bool clickAround = false;

    for (const auto& bounds : maps.chapterMaps())
    {
        std::vector<std::vector<bool>> expected(
            static_cast<std::size_t>(bounds.height), std::vector<bool>(static_cast<std::size_t>(bounds.width), false));
        for (const auto& instance : objects(bounds.x, bounds.y))
            stampCollision(expected, instance, object(instance.objectId));
        if (expected != blockedGrid(bounds.x, bounds.y))
            maptool::fail("baked collision does not match the masks on map "
                + std::to_string(bounds.x) + "," + std::to_string(bounds.y));

        for (const auto& instance : objects(bounds.x, bounds.y))
        {
            const auto& info = object(instance.objectId);
            openSides = 0;
            for (int localY = 0; localY < info.size.y; ++localY)
            {
                for (int localX = 0; localX < info.size.x; ++localX)
                {
                    const Cell cell{ instance.position.x + localX, instance.position.y + localY };
                    const bool solid = info.collision[static_cast<std::size_t>(localY)][static_cast<std::size_t>(localX)] == '1';
                    if (solid && !blocked(bounds.x, bounds.y, cell))
                        maptool::fail(instance.instanceId + " collision cell is walkable");
                    // The chapter can start indoors. Probe outdoor fixtures on their own map.
                    if (!solid && instance.objectId == "00000001" && !grassWalk)
                        for (const Cell dir : dirs)
                            if (maps.canStepOnMap(bounds.x, bounds.y, cell + dir, cell)
                                && maps.canStepOnMap(bounds.x, bounds.y, cell, cell + dir))
                                grassWalk = true;
                    if (!solid && bounds.x == hereX && bounds.y == hereY && maps.walkable(cell))
                    {
                        for (const Cell dir : dirs)
                        {
                            const Cell from = cell + dir;
                            if (!insideMap(bounds, from) || !maps.walkable(from)
                                || !maps.terrainAllowsStep(bounds.x, bounds.y, from, cell)) continue;
                            if (!maps.canStep(from, cell))
                                maptool::fail("walkable open object cell rejected at "
                                    + std::to_string(cell.x) + "," + std::to_string(cell.y));
                            ++openSteps;
                        }
                    }
                    if (!blocked(bounds.x, bounds.y, cell)) continue;
                    for (const Cell dir : dirs)
                    {
                        const Cell from = cell + dir;
                        if (!insideMap(bounds, from)) continue;
                        if (maps.canStepOnMap(bounds.x, bounds.y, from, cell))
                            maptool::fail("step entered blocked cell " + std::to_string(cell.x) + "," + std::to_string(cell.y));
                        ++blockedSteps;
                        if (blocked(bounds.x, bounds.y, from)) continue;
                        ++openSides;
                        if (bounds.x != hereX || bounds.y != hereY) continue;
                        const Cell step = actors.chaseStep(from, cell, actors.player());
                        if (step != Cell{})
                            maptool::fail("npc stepped into " + instance.instanceId);
                        ++npcProbes;
                    }
                }
            }
            if (instance.objectId == "00000002" && openSides >= 4) rockFour = true;
            if (instance.objectId == "00000004"
                && blocked(bounds.x, bounds.y, instance.position + Cell{0, 1})
                && blocked(bounds.x, bounds.y, instance.position + Cell{1, 1}))
                treeBody = true;
            if (instance.objectId == "00000007"
                && blocked(bounds.x, bounds.y, instance.position + Cell{0, 1})
                && blocked(bounds.x, bounds.y, instance.position + Cell{1, 1})
                && !info.collision[0].empty())
                cottageBody = true;
            if ((instance.objectId == "00000005" || instance.objectId == "00000008")
                && blocked(bounds.x, bounds.y, instance.position + Cell{1, 2})
                && blocked(bounds.x, bounds.y, instance.position + Cell{1, 0}))
                house3 = true;
            if (instance.objectId == "00000009"
                && blocked(bounds.x, bounds.y, instance.position + Cell{1, 2})
                && blocked(bounds.x, bounds.y, instance.position + Cell{1, 0})
                && blocked(bounds.x, bounds.y, instance.position + Cell{2, 0}))
                house4 = true;
            if (instance.objectId == "00000006"
                && blocked(bounds.x, bounds.y, instance.position + Cell{2, 6})
                && blocked(bounds.x, bounds.y, instance.position + Cell{3, 5})
                && !blocked(bounds.x, bounds.y, instance.position + Cell{0, 0})
                && !blocked(bounds.x, bounds.y, instance.position + Cell{5, 0}))
                ancientBody = true;

            if (!clickAround && instance.objectId == "00000002")
            {
                const Cell rock = instance.position;
                const Cell left = rock + Cell{-1, 0};
                const Cell right = rock + Cell{1, 0};
                if (insideMap(bounds, left) && insideMap(bounds, right)
                    && !blocked(bounds.x, bounds.y, left) && !blocked(bounds.x, bounds.y, right)
                    && maps.canStepOnMap(bounds.x, bounds.y, left + Cell{-1, 0}, left)
                    && maps.canStepOnMap(bounds.x, bounds.y, right, right + Cell{1, 0}))
                {
                    if (maps.canStepOnMap(bounds.x, bounds.y, left, rock))
                        maptool::fail("keyboard step entered a rock");
                    const auto path = routeAround(maps, bounds.x, bounds.y, left, right, 4);
                    if (!path.empty())
                    {
                        Cell previous = left;
                        for (const Cell step : path)
                        {
                            if (step == rock || blocked(bounds.x, bounds.y, step))
                                maptool::fail("click path entered a rock");
                            if (!maps.canStepOnMap(bounds.x, bounds.y, previous, step))
                                maptool::fail("click path step disagrees with canStep");
                            previous = step;
                        }
                        clickAround = true;
                    }
                }
            }
        }
    }

    if (!rockFour) maptool::fail("no rock can be approached from four open sides");
    if (!treeBody) maptool::fail("tree trunk cells are not blocked");
    if (!cottageBody) maptool::fail("cottage front cells are not blocked");
    if (!house3) maptool::fail("3x3 house body and roof do not match the mask");
    if (!house4) maptool::fail("4x3 farmhouse body and roof do not match the mask");
    if (!ancientBody) maptool::fail("ancient tree trunk and outer cells do not match the mask");
    if (!grassWalk) maptool::fail("no passable grass with an open adjacent step in the chapter");
    if (!clickAround) maptool::fail("click path could not walk around a rock");
    if (blockedSteps == 0 || openSteps == 0 || npcProbes == 0) maptool::fail("field movement probes did not run");

    IsometricProjection hideProjection;
    const auto expectHide = [&](const char* name, const ObjectInfo& info, Cell origin, float tileX, float tileY, bool expect)
    {
        const float front = objectSortDepth(ObjectInstance{"hide", info.name, origin}, info, hideProjection);
        const float playerY = hideProjection.project(tileX, tileY).y;
        if (objectHidesPlayer(info, origin, tileX, tileY, playerY, front, hideProjection) != expect)
            maptool::fail(name);
    };
    const auto& largeTree = object("00000004");
    expectHide("large tree stays solid under its canopy", largeTree, {10, 10}, 10.f, 10.f, true);
    expectHide("large tree stays solid beside the mask", largeTree, {10, 10}, 9.f, 10.f, true);
    expectHide("large tree stays opaque when less than thirty percent of the body is covered", largeTree, {10, 10}, 9.f, 9.f, false);
    expectHide("large tree fades on an uncovered mask cell", largeTree, {10, 10}, 11.f, 10.f, false);
    expectHide("large tree fades in front of the trunk", largeTree, {10, 10}, 10.f, 12.f, false);
    const auto& mediumHouse = object("00000005");
    expectHide("house stays solid where the roof covers the player", mediumHouse, {-1, 0}, -1.f, -1.f, true);
    expectHide("house fades in front of the building", mediumHouse, {-1, 0}, 2.f, 3.f, false);
    for (const char* id : {"00000003", "00000004", "00000005", "00000006", "00000007", "00000008", "00000009"})
    {
        const auto& info = object(id);
        if (!info.isOcclusion || info.opaque.empty())
            maptool::fail(std::string(id) + " is missing sprite coverage");
    }
    for (const char* id : {"00000001", "00000002"})
    {
        const auto& info = object(id);
        if (info.isOcclusion || !info.opaque.empty())
            maptool::fail(std::string(id) + " should stay fully opaque");
    }
    const auto& cottage = object("00000007");
    if (cottage.authoredParts || cottage.renderParts.size() != 1)
        maptool::fail("cottage must stay a single sprite");
    for (const char* id : {"00000005", "00000008", "00000009"})
    {
        const auto& info = object(id);
        if (!info.authoredParts || info.renderParts.size() < 3)
            maptool::fail(std::string(id) + " needs a roof and two walls");
        ObjectInstance probe{"probe", id, {0, 0}};
        const float rear = objectPartSortPoint(info, probe, 0, hideProjection).y;
        const float wall = objectPartSortPoint(info, probe, 1, hideProjection).y;
        if (!(rear < wall)) maptool::fail(std::string(id) + " roof does not sort behind the front wall");
        for (const auto& part : info.renderParts)
        {
            if (part.imageWidth != info.imageWidth || part.imageHeight != info.imageHeight)
                maptool::fail(std::string(id) + " " + part.name + " canvas does not match");
            if (part.visualAnchor.pixelX != info.visualAnchor.pixelX || part.visualAnchor.pixelY != info.visualAnchor.pixelY)
                maptool::fail(std::string(id) + " " + part.name + " anchor does not match");
            if (info.isOcclusion && !part.isOcclusion)
                maptool::fail(std::string(id) + " " + part.name + " is missing isOcclusion");
            if (part.sortAnchor.x < 0.f || part.sortAnchor.y < 0.f
                || part.sortAnchor.x > static_cast<float>(info.size.x - 1)
                || part.sortAnchor.y > static_cast<float>(info.size.y - 1))
                maptool::fail(std::string(id) + " " + part.name + " sortAnchor is outside the footprint");
        }
    }
    Log::info("field object movement tests passed"
        + std::string(" blockedSteps ") + std::to_string(blockedSteps)
        + " openSteps " + std::to_string(openSteps)
        + " npcProbes " + std::to_string(npcProbes));
}

}
