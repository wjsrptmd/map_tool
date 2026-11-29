#include "ObjectManager.hpp"
#include "../model/MapFile.hpp"
#include "../util/Log.hpp"
#include <nlohmann/json.hpp>
#include <SFML/Graphics/Image.hpp>
#include <cmath>
#include <fstream>
#include <set>
#include <string_view>
#include <system_error>

namespace maptool
{
namespace
{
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

void requireImageSize(const std::string& id, unsigned width, unsigned height, Cell size, float tileSize)
{
    const unsigned expectW = static_cast<unsigned>(std::lround(static_cast<float>(size.x) * tileSize));
    const unsigned expectH = static_cast<unsigned>(std::lround(static_cast<float>(size.y) * tileSize));
    if (width != expectW || height != expectH)
        maptool::fail(id + " image is " + std::to_string(width) + "x" + std::to_string(height)
            + ", expected " + std::to_string(expectW) + "x" + std::to_string(expectH));
}

struct DefinedObject
{
    std::string id;
    ObjectInfo info;
};

DefinedObject readObjectDefinition(const nlohmann::json& value)
{
    if (!value.is_object()) maptool::fail("object needs an object");
    for (const auto& field : value.items())
        if (field.key() != "id" && field.key() != "name" && field.key() != "image" && field.key() != "size"
            && field.key() != "sortAnchor" && field.key() != "collision" && field.key() != "occlusion")
            maptool::fail("object has unknown key " + field.key());
    DefinedObject defined;
    defined.id = requireText(value, "object", "id");
    const auto& id = defined.id;
    defined.info.name = requireText(value, id, "name");
    defined.info.image = requireText(value, id, "image");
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
    if (defined.info.sortAnchor.x < 0.f || defined.info.sortAnchor.y < 0.f
        || defined.info.sortAnchor.x > static_cast<float>(defined.info.size.x)
        || defined.info.sortAnchor.y > static_cast<float>(defined.info.size.y))
        maptool::fail(id + " sortAnchor is outside the object");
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
    if (value.contains("occlusion"))
    {
        const auto& occlusion = value["occlusion"];
        if (!occlusion.is_object()) maptool::fail(id + " occlusion needs an object");
        for (const auto& field : occlusion.items())
            if (field.key() != "alpha" && field.key() != "fadeSpeed" && field.key() != "mask")
                maptool::fail(id + " occlusion has unknown key " + field.key());
        if (!occlusion.contains("alpha") || !occlusion["alpha"].is_number_integer())
            maptool::fail(id + " occlusion alpha must be an integer");
        const int alpha = occlusion["alpha"].get<int>();
        if (alpha < 1 || alpha > 254) maptool::fail(id + " occlusion alpha must be from 1 to 254");
        if (!occlusion.contains("fadeSpeed") || !occlusion["fadeSpeed"].is_number())
            maptool::fail(id + " occlusion fadeSpeed must be a number");
        float fadeSpeed = 0.f;
        try
        {
            fadeSpeed = occlusion["fadeSpeed"].get<float>();
        }
        catch (const nlohmann::json::out_of_range&)
        {
            maptool::fail(id + " occlusion fadeSpeed must be finite");
        }
        if (!std::isfinite(fadeSpeed)) maptool::fail(id + " occlusion fadeSpeed must be finite");
        if (!(fadeSpeed > 0.f)) maptool::fail(id + " occlusion fadeSpeed must be positive");
        if (!occlusion.contains("mask") || !occlusion["mask"].is_array())
            maptool::fail(id + " occlusion needs mask");
        const auto& mask = occlusion["mask"];
        if (static_cast<int>(mask.size()) != defined.info.size.y)
            maptool::fail(id + " occlusion mask has " + std::to_string(mask.size()) + " rows, expected " + std::to_string(defined.info.size.y));
        ObjectOcclusion parsed;
        parsed.alpha = static_cast<std::uint8_t>(alpha);
        parsed.fadeSpeed = fadeSpeed;
        bool covered = false;
        for (int row = 0; row < defined.info.size.y; ++row)
        {
            const auto& line = mask[static_cast<std::size_t>(row)];
            if (!line.is_string()) maptool::fail(id + " occlusion mask row " + std::to_string(row) + " must be a string");
            const auto text = line.get<std::string>();
            if (static_cast<int>(text.size()) != defined.info.size.x)
                maptool::fail(id + " occlusion mask row " + std::to_string(row) + " has " + std::to_string(text.size())
                    + " columns, expected " + std::to_string(defined.info.size.x));
            for (const char cell : text)
            {
                if (cell != '0' && cell != '1')
                    maptool::fail(id + " occlusion mask row " + std::to_string(row) + " has an invalid cell");
                if (cell == '1') covered = true;
            }
            parsed.mask.push_back(text);
        }
        if (!covered) maptool::fail(id + " occlusion mask has no covered cell");
        defined.info.occlusion = std::move(parsed);
    }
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

bool readChapterNumber(const std::string& key, int& number)
{
    constexpr std::string_view prefix = "chapter";
    if (!key.starts_with(prefix) || key.size() == prefix.size()) return false;
    int value = 0;
    for (const char c : key.substr(prefix.size()))
    {
        if (c < '0' || c > '9') return false;
        value = value * 10 + (c - '0');
    }
    if (value <= 0) return false;
    number = value;
    return true;
}

std::map<std::pair<int, int>, std::vector<ObjectInstance>> readPlacementDocument(const nlohmann::json& root, int chapter,
    const std::vector<MapBounds>& maps, const std::map<std::string, ObjectInfo>& objects)
{
    if (!root.is_object()) maptool::fail("needs an object");
    const auto chapterName = "chapter" + std::to_string(chapter);
    bool foundChapter = false;
    for (const auto& field : root.items())
    {
        int number = 0;
        if (!readChapterNumber(field.key(), number)) maptool::fail("unknown key " + field.key());
        if (field.key() == chapterName) foundChapter = true;
    }
    if (!foundChapter) maptool::fail("missing " + chapterName);
    std::set<std::string> instanceIds;
    std::map<std::pair<int, int>, std::vector<ObjectInstance>> placed;
    for (const auto& field : root.items())
    {
        int number = 0;
        readChapterNumber(field.key(), number);
        const auto& chapterValue = field.value();
        if (!chapterValue.is_object()) maptool::fail(field.key() + " needs an object");
        for (const auto& chapterField : chapterValue.items())
            if (chapterField.key() != "maps") maptool::fail(field.key() + " has unknown key " + chapterField.key());
        if (!chapterValue.contains("maps") || !chapterValue["maps"].is_array()) maptool::fail(field.key() + " needs maps");
        std::set<std::pair<int, int>> seenMaps;
        for (const auto& mapValue : chapterValue["maps"])
        {
            if (!mapValue.is_object()) maptool::fail(field.key() + " map needs an object");
            for (const auto& mapField : mapValue.items())
                if (mapField.key() != "map" && mapField.key() != "objects")
                    maptool::fail(field.key() + " map has unknown key " + mapField.key());
            if (!mapValue.contains("map") || !mapValue["map"].is_object()) maptool::fail(field.key() + " map needs map");
            const auto& coordinate = mapValue["map"];
            for (const auto& coordinateField : coordinate.items())
                if (coordinateField.key() != "x" && coordinateField.key() != "y")
                    maptool::fail(field.key() + " map has unknown key " + coordinateField.key());
            const int mapX = requireInteger(coordinate, field.key() + " map", "x");
            const int mapY = requireInteger(coordinate, field.key() + " map", "y");
            const std::pair<int, int> key{mapX, mapY};
            if (!seenMaps.insert(key).second) maptool::fail(field.key() + " repeats map " + std::to_string(mapX) + "," + std::to_string(mapY));
            const MapBounds* bounds = nullptr;
            if (number == chapter)
            {
                for (const auto& candidate : maps)
                    if (candidate.x == mapX && candidate.y == mapY) bounds = &candidate;
                if (bounds == nullptr)
                    maptool::fail(field.key() + " map " + std::to_string(mapX) + "," + std::to_string(mapY) + " file not found");
            }
            if (!mapValue.contains("objects") || !mapValue["objects"].is_array()) maptool::fail(field.key() + " map needs objects");
            for (const auto& instanceValue : mapValue["objects"])
            {
                if (!instanceValue.is_object()) maptool::fail(field.key() + " object needs an object");
                for (const auto& instanceField : instanceValue.items())
                    if (instanceField.key() != "instanceId" && instanceField.key() != "objectId" && instanceField.key() != "position")
                        maptool::fail("object has unknown key " + instanceField.key());
                const auto instanceId = requireText(instanceValue, field.key(), "instanceId");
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
                if (bounds != nullptr)
                {
                    const auto& info = definition->second;
                    if (x < 0 || y < 0 || x + info.size.x > bounds->width || y + info.size.y > bounds->height)
                        maptool::fail(instanceId + " is outside map " + std::to_string(mapX) + "," + std::to_string(mapY));
                }
                if (number == chapter)
                    placed[key].push_back(ObjectInstance{instanceId, objectId, Cell{x, y}});
            }
        }
    }
    return placed;
}

std::filesystem::path imageInside(const std::filesystem::path& root, const std::string& text)
{
    const std::filesystem::path relative(text);
    if (relative.empty() || relative.is_absolute())
        maptool::fail("path must stay inside objects");
    const auto combined = root / relative;
    std::error_code error;
    if (!std::filesystem::is_regular_file(combined, error))
        maptool::fail("file not found: " + combined.generic_string());
    error.clear();
    const auto full = std::filesystem::weakly_canonical(combined, error);
    if (error) maptool::fail("file not found: " + combined.generic_string());
    error.clear();
    const auto rootPath = std::filesystem::weakly_canonical(root, error);
    if (error) maptool::fail("objects not found");
    error.clear();
    const auto inner = std::filesystem::relative(full, rootPath, error);
    if (error || inner.empty() || inner.begin()->generic_string() == "..")
        maptool::fail("path must stay inside objects");
    return full;
}
}

ObjectManager::ObjectManager(float tileSize) : tileSize_(tileSize)
{
    if (!(tileSize_ > 0.f)) maptool::failArgument("tile size must be positive");
    const auto project = projectDirectory();
    objectsDir_ = project / "objects";
    placementsFile_ = project / "maps" / "world" / "object_placements.json";
    std::error_code error;
    if (!std::filesystem::is_directory(objectsDir_, error))
        maptool::fail("objects not found: " + objectsDir_.generic_string());
    loadDefinitions();
}

void ObjectManager::loadDefinitions()
{
    const auto file = objectsDir_ / "object_info.json";
    try
    {
        std::ifstream in(file);
        if (!in) maptool::fail("failed to open " + file.generic_string());
        auto objects = readObjectDocument(nlohmann::json::parse(in));
        for (auto& [id, info] : objects)
        {
            info.image = imageInside(objectsDir_, info.image.generic_string());
            sf::Image image;
            if (!image.loadFromFile(info.image))
                maptool::fail(id + " image not found: " + info.image.generic_string());
            requireImageSize(id, image.getSize().x, image.getSize().y, info.size, tileSize_);
        }
        const auto count = objects.size();
        definitions_ = std::move(objects);
        Log::info("loaded " + std::to_string(count) + " objects from " + file.generic_string());
    }
    catch (const std::exception& error)
    {
        maptool::fail(file.generic_string() + ": " + error.what());
    }
}

void ObjectManager::loadChapter(int chapter, const std::vector<MapBounds>& maps)
{
    try
    {
        std::ifstream in(placementsFile_);
        if (!in) maptool::fail("failed to open " + placementsFile_.generic_string());
        const auto grouped = readPlacementDocument(nlohmann::json::parse(in), chapter, maps, definitions_);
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

void ObjectManager::checkObject(const std::string& text, const std::string& label) const
{
    try
    {
        readObjectDefinition(nlohmann::json::parse(text));
    }
    catch (const std::exception& error)
    {
        const std::string message = error.what();
        const auto prefix = label + ": ";
        if (message.starts_with(prefix)) throw;
        maptool::fail(prefix + message);
    }
}

void ObjectManager::checkObjects(const std::string& text, const std::string& label) const
{
    try
    {
        readObjectDocument(nlohmann::json::parse(text));
    }
    catch (const std::exception& error)
    {
        const std::string message = error.what();
        const auto prefix = label + ": ";
        if (message.starts_with(prefix)) throw;
        maptool::fail(prefix + message);
    }
}

void ObjectManager::checkImageSize(const std::string& id, unsigned width, unsigned height, Cell size, float tileSize) const
{
    requireImageSize(id, width, height, size, tileSize);
}

void ObjectManager::checkPlacements(const std::string& text, const std::string& label, int chapter) const
{
    try
    {
        readPlacementDocument(nlohmann::json::parse(text), chapter, mapBounds_, definitions_);
    }
    catch (const std::exception& error)
    {
        const std::string message = error.what();
        const auto prefix = label + ": ";
        if (message.starts_with(prefix)) throw;
        maptool::fail(prefix + message);
    }
}

std::filesystem::path ObjectManager::resolveImage(const std::string& relative) const
{
    return imageInside(objectsDir_, relative);
}
}
