#include "CharacterManager.hpp"
#include "../model/Inventory.hpp"
#include "../render/ArtPalette.hpp"
#include "../model/MapFile.hpp"
#include <nlohmann/json.hpp>
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <fstream>
#include <initializer_list>
#include <limits>
#include <set>
#include <stdexcept>
#include <system_error>
#include "../util/Log.hpp"

namespace maptool
{
namespace
{
void requireFields(const nlohmann::json& object, std::initializer_list<const char*> keys,
    std::initializer_list<const char*> optional = {})
{
    if (!object.is_object()) maptool::fail("needs an object");
    for (const auto& item : object.items())
    {
        if (std::find(keys.begin(), keys.end(), item.key()) == keys.end()
            && std::find(optional.begin(), optional.end(), item.key()) == optional.end())
            maptool::fail("unknown key " + item.key());
    }
    for (const char* key : keys)
        if (!object.contains(key)) maptool::fail(std::string(key) + " is required");
}

std::string requireText(const nlohmann::json& object, const char* key)
{
    if (!object.contains(key) || !object[key].is_string() || object[key].get<std::string>().empty())
        maptool::fail(std::string(key) + " must be text");
    return object[key].get<std::string>();
}

CharacterAnchor readAnchor(const nlohmann::json& value, const std::string& where)
{
    if (!value.is_array() || value.size() != 2 || !value[0].is_number() || !value[1].is_number())
        maptool::fail(where + " must be [x, y]");
    const CharacterAnchor anchor{value[0].get<float>(), value[1].get<float>()};
    if (!std::isfinite(anchor.x) || !std::isfinite(anchor.y))
        maptool::fail(where + " must contain finite coordinates");
    return anchor;
}

bool numericId(const std::string& id)
{
    for (const unsigned char c : id)
        if (c < '0' || c > '9') return false;
    return !id.empty();
}

int requireInt(const nlohmann::json& object, const char* key, int minValue)
{
    if (!object.contains(key) || !object[key].is_number_integer())
        maptool::fail(std::string(key) + " must be an integer");
    const int value = object[key].get<int>();
    if (value < minValue) maptool::fail(std::string(key) + " is out of range");
    return value;
}

float requireNumber(const nlohmann::json& object, const char* key, float minValue)
{
    if (!object.contains(key) || !object[key].is_number())
        maptool::fail(std::string(key) + " must be a number");
    const float value = object[key].get<float>();
    if (value < minValue) maptool::fail(std::string(key) + " is out of range");
    return value;
}

bool requireBool(const nlohmann::json& object, const char* key)
{
    if (!object.contains(key) || !object[key].is_boolean())
        maptool::fail(std::string(key) + " must be a boolean");
    return object[key].get<bool>();
}

IdlePlayback readIdlePlayback(const nlohmann::json& data, const Animation& animation)
{
    requireFields(data, {"waitSeconds", "waitFrames", "motion"});
    if (!animation.loop || !std::isfinite(animation.fps) || animation.fps <= 0.f)
        maptool::fail("requires a looping idle animation with positive fps");

    const auto readRange = [&](const nlohmann::json& value, const std::string& key) -> IdlePlayback::Range {
        if (!value.is_array() || value.size() != 2 || !value[0].is_number_integer() || !value[1].is_number_integer()
            || value[0] < 0 || value[1] < value[0] || value[1] >= animation.frames)
            maptool::fail(key + " must be an inclusive [first, last] inside the sheet");
        return {value[0].get<int>(), value[1].get<int>()};
    };

    IdlePlayback playback;
    playback.waitSeconds = requireNumber(data, "waitSeconds", 0.f);
    playback.waitFrames = readRange(data["waitFrames"], "waitFrames");
    if (!std::isfinite(playback.waitSeconds) || playback.waitSeconds < playback.waitFrames.size() / animation.fps)
        maptool::fail("waitSeconds must fit the waitFrames clip");
    const auto& motion = data["motion"];
    if (!motion.is_array() || motion.empty()) maptool::fail("motion needs at least one range");
    for (const auto& value : motion)
    {
        const auto range = readRange(value, "motion[" + std::to_string(playback.motion.size()) + "]");
        if (range.size() > (std::numeric_limits<int>::max)() - playback.motionFrames)
            maptool::fail("motion has too many frames");
        playback.motion.push_back(range);
        playback.motionFrames += range.size();
    }
    return playback;
}

IdleBlink readIdleBlink(const nlohmann::json& data, const CharacterConfig& sheet, int frames)
{
    requireFields(data, {"rect", "open", "half", "closed", "periodSeconds", "duration", "starts"});
    const auto& rect = data.at("rect");
    if (!rect.is_array() || rect.size() != 4)
        maptool::fail("rect must be [x, y, width, height]");
    for (const auto& n : rect)
        if (!n.is_number_integer() || n < 0 || n > std::max(sheet.frameWidth, sheet.frameHeight))
            maptool::fail("rect needs non-negative integers within the frame");
    IdleBlink blink;
    blink.x = rect[0].get<int>();
    blink.y = rect[1].get<int>();
    blink.width = rect[2].get<int>();
    blink.height = rect[3].get<int>();
    if (!blink.width || !blink.height || blink.x > sheet.frameWidth - blink.width
        || blink.y > sheet.frameHeight - blink.height)
        maptool::fail("rect must fit inside a character frame");

    const auto frame = [&](const char* key) {
        if (!data.at(key).is_number_integer() || data.at(key) < 0 || data.at(key) >= frames)
            maptool::fail(std::string(key) + " must be a frame on the sheet");
        return data.at(key).get<int>();
    };
    blink.open = frame("open");
    blink.half = frame("half");
    blink.closed = frame("closed");
    blink.periodSeconds = requireNumber(data, "periodSeconds", 0.f);
    blink.duration = requireNumber(data, "duration", 0.f);
    if (!std::isfinite(blink.periodSeconds) || !(blink.duration > 0.f) || blink.duration > blink.periodSeconds)
        maptool::fail("duration must be positive and fit in periodSeconds");
    const auto& starts = data.at("starts");
    if (!starts.is_array() || starts.empty()) maptool::fail("starts needs at least one time");
    float next = 0.f;
    for (const auto& value : starts)
    {
        if (!value.is_number()) maptool::fail("starts must contain times in seconds");
        const float start = value.get<float>();
        if (start < next || start + blink.duration > blink.periodSeconds)
            maptool::fail("starts must be ordered, non-overlapping and fit in periodSeconds");
        blink.starts.push_back(start);
        next = start + blink.duration;
    }
    return blink;
}

int stepDistance(MovementStep left, MovementStep right)
{
    return std::abs(left.x - right.x) + std::abs(left.y - right.y);
}

MovementStep readStep(const nlohmann::json& value, const std::string& where)
{
    if (!value.is_object()) maptool::fail(where + " needs an object");
    for (const auto& item : value.items())
        if (item.key() != "x" && item.key() != "y")
            maptool::fail(where + " has unknown key " + item.key());
    if (!value.contains("x") || !value["x"].is_number_integer())
        maptool::fail(where + ".x must be an integer");
    if (!value.contains("y") || !value["y"].is_number_integer())
        maptool::fail(where + ".y must be an integer");
    return {value["x"].get<int>(), value["y"].get<int>()};
}

MovementDefinition readMove(const nlohmann::json& move)
{
    if (!move.is_object()) maptool::fail("move needs an object");
    const bool hasRoute = move.contains("route");
    const bool hasRadius = move.contains("radius");
    if (hasRoute && hasRadius) maptool::fail("move route and radius are both set");
    if (!hasRoute && !hasRadius) maptool::fail("move route or radius is required");
    for (const auto& item : move.items())
    {
        const auto& key = item.key();
        const bool routeKey = key == "speed" || key == "route" || key == "loop" || key == "wait";
        const bool radiusKey = key == "speed" || key == "radius" || key == "wait";
        if ((hasRoute && !routeKey) || (hasRadius && !radiusKey))
            maptool::fail("move has unknown key " + key);
    }
    if (!move.contains("speed") || !move["speed"].is_number())
        maptool::fail("move.speed must be a positive number");
    const float speed = move["speed"].get<float>();
    if (!(speed > 0.f)) maptool::fail("move.speed must be a positive number");

    MovementDefinition result;
    result.speed = speed;
    if (move.contains("wait"))
    {
        if (!move["wait"].is_number()) maptool::fail("move.wait must be a non-negative number");
        const float wait = move["wait"].get<float>();
        if (wait < 0.f) maptool::fail("move.wait must be a non-negative number");
        result.wait = wait;
    }
    if (hasRadius)
    {
        if (!move["radius"].is_number_integer()) maptool::fail("move.radius must be an integer");
        const int radius = move["radius"].get<int>();
        if (radius < 0) maptool::fail("move.radius is out of range");
        result.radius = radius;
        return result;
    }
    if (!move.contains("loop") || !move["loop"].is_boolean())
        maptool::fail("move.loop must be a boolean");
    result.loop = move["loop"].get<bool>();
    if (!move["route"].is_array()) maptool::fail("move.route must be an array");
    if (move["route"].size() < 2) maptool::fail("move.route needs at least two points");
    for (std::size_t index = 0; index < move["route"].size(); ++index)
    {
        const auto where = "move.route[" + std::to_string(index) + "]";
        const MovementStep step = readStep(move["route"][index], where);
        if (index == 0 && (step.x != 0 || step.y != 0))
            maptool::fail(where + " must be the origin");
        if (index > 0 && stepDistance(result.route[index - 1], step) != 1)
            maptool::fail(where + " is not adjacent");
        result.route.push_back(step);
    }
    if (result.loop && stepDistance(result.route.back(), result.route.front()) != 1)
        maptool::fail("move.route is not a loop");
    return result;
}

AggroDefinition readAggro(const nlohmann::json& aggro)
{
    if (!aggro.is_object()) maptool::fail("aggro needs an object");
    const bool hasRadius = aggro.contains("radius");
    const bool hasSight = aggro.contains("sight");
    if (hasRadius && hasSight) maptool::fail("aggro radius and sight are both set");
    for (const auto& item : aggro.items())
    {
        const auto& key = item.key();
        if (key != "speed" && key != "wait" && key != "stepWait" && key != "radius" && key != "sight")
            maptool::fail("aggro has unknown key " + key);
    }
    AggroDefinition result;
    if (aggro.contains("speed"))
    {
        if (!aggro["speed"].is_number()) maptool::fail("aggro.speed must be a positive number");
        const float speed = aggro["speed"].get<float>();
        if (!(speed > 0.f)) maptool::fail("aggro.speed must be a positive number");
        result.speed = speed;
    }
    if (aggro.contains("wait"))
    {
        if (!aggro["wait"].is_number()) maptool::fail("aggro.wait must be a non-negative number");
        const float wait = aggro["wait"].get<float>();
        if (wait < 0.f) maptool::fail("aggro.wait must be a non-negative number");
        result.wait = wait;
    }
    if (aggro.contains("stepWait"))
    {
        if (!aggro["stepWait"].is_number()) maptool::fail("aggro.stepWait must be a non-negative number");
        const float stepWait = aggro["stepWait"].get<float>();
        if (stepWait < 0.f) maptool::fail("aggro.stepWait must be a non-negative number");
        result.stepWait = stepWait;
    }
    if (hasRadius)
    {
        if (!aggro["radius"].is_number_integer()) maptool::fail("aggro.radius must be an integer");
        const int radius = aggro["radius"].get<int>();
        if (radius < 0) maptool::fail("aggro.radius is out of range");
        result.radius = radius;
    }
    if (hasSight)
    {
        if (!aggro["sight"].is_number_integer()) maptool::fail("aggro.sight must be an integer");
        const int sight = aggro["sight"].get<int>();
        if (sight < 0) maptool::fail("aggro.sight is out of range");
        result.sight = sight;
    }
    return result;
}

std::filesystem::path fileInside(const std::filesystem::path& root, const std::filesystem::path& base, const std::string& text)
{
    const std::filesystem::path relative(text);
    if (relative.empty() || relative.is_absolute())
        maptool::fail("path must stay inside characters");
    const auto combined = base / relative;
    std::error_code error;
    if (!std::filesystem::is_regular_file(combined, error))
        maptool::fail("file not found: " + combined.generic_string());
    error.clear();
    const auto full = std::filesystem::weakly_canonical(combined, error);
    if (error) maptool::fail("file not found: " + combined.generic_string());
    error.clear();
    const auto rootPath = std::filesystem::weakly_canonical(root, error);
    if (error) maptool::fail("characters not found");
    error.clear();
    const auto inner = std::filesystem::relative(full, rootPath, error);
    if (error || inner.empty() || inner.begin()->generic_string() == "..")
        maptool::fail("path must stay inside characters");
    return full;
}
}

CharacterManager::CharacterManager()
{
    const auto project = projectDirectory();
    charactersDir_ = project / "characters";
    std::error_code error;
    if (!std::filesystem::is_directory(charactersDir_, error))
        maptool::fail("characters not found: " + charactersDir_.generic_string());
    loadIndex();
}

void CharacterManager::setEquipment(const Inventory& bag, const ItemCatalog& catalog)
{
    // Resolve once per equipment change. Live actors also carry copies of the clips.
    decltype(worn_) selected;
    decltype(portraits_) portraits;
    for (const auto& [member, slots] : bag.loadouts)
    {
        if (!contains(member)) continue;
        const auto& body = character(member);
        const auto wearing = [&](const std::string& id, const std::string& context) {
            const auto& item = catalog.get(id);
            if (!item.equipment() || (!item.owner.empty() && item.owner != member))
                maptool::fail("invalid equipment " + id + " on " + context);
            const auto slot = slots.find(item.slot);
            return slot != slots.end() && slot->second == item.id;
        };
        for (const auto& [state, directions] : body.animations)
            for (const auto& [facing, clip] : directions)
                for (const auto& layer : clip.equipment)
                    if (wearing(layer.item, clip.equipmentKey)) selected[clip.equipmentKey].push_back(layer);

        // The first matching outfit wins. Only retain art for the current loadout.
        for (const auto& art : body.equipmentPortraits)
        {
            if (!wearing(art.item, member + "/equipmentPortraits") || portraits.contains(member)) continue;
            if (const auto old = portraits_.find(member); old != portraits_.end() && old->second->item == art.item)
            {
                portraits.emplace(member, old->second);
                continue;
            }
            const auto load = [&](sf::Texture& texture, const std::filesystem::path& path) {
                if (path.empty()) return;
                if (!loadArtTexture(texture, path))
                    maptool::fail("cannot load portrait " + member + "/" + art.item + " " + path.generic_string());
                texture.setSmooth(true);
                if (!texture.generateMipmap()) Log::warning("portrait mipmap unavailable: " + path.generic_string());
            };
            auto set = std::make_shared<Portraits>();
            set->item = art.item;
            load(set->inventory, art.inventory);
            load(set->dialogue, art.dialogue);
            set->expressionHeight = art.expressionHeight;
            if (art.expressionHeight && art.expressionHeight >= static_cast<int>(set->dialogue.getSize().y))
                maptool::fail("invalid expressionHeight on " + member + "/" + art.item + ": " + art.dialogue.generic_string());
            portraits.emplace(member, std::move(set));
        }
    }
    worn_ = std::move(selected);
    portraits_ = std::move(portraits);
}

const CharacterManager::Portraits* CharacterManager::equippedPortraits(const std::string& member) const
{
    const auto it = portraits_.find(member);
    return it == portraits_.end() ? nullptr : it->second.get();
}

const CharacterManager::Portraits* CharacterManager::speakerPortraits(const std::string& nameKey) const
{
    for (const auto& [member, art] : portraits_)
        if (index_.at(member).name == nameKey && art->dialogue.getSize().x) return art.get();
    return nullptr;
}

const std::vector<EquipmentLayer>& CharacterManager::activeLayers(const Animation& animation) const
{
    static const std::vector<EquipmentLayer> empty;
    if (animation.equipmentKey.empty()) return empty;
    const auto it = worn_.find(animation.equipmentKey);
    return it == worn_.end() ? empty : it->second;
}

bool CharacterManager::contains(const std::string& id) const
{
    return index_.contains(id);
}

const Character& CharacterManager::character(const std::string& id)
{
    if (const auto found = loaded_.find(id); found != loaded_.end()) return found->second;
    const auto entry = index_.find(id);
    if (entry == index_.end()) maptool::failRange("unknown character " + id);
    const auto& loaded = loaded_.emplace(id, readCharacter(id, entry->second)).first->second;
    Log::info("loaded character " + loaded.id + " " + loaded.name
        + (loaded.movement ? " with move" : " without move")
        + (loaded.aggro ? " with aggro" : ""));
    return loaded;
}

const MovementDefinition* CharacterManager::movement(const std::string& id)
{
    const auto& definition = character(id).movement;
    if (!definition) return nullptr;
    return &(*definition);
}

const AggroDefinition* CharacterManager::aggro(const std::string& id)
{
    const auto& definition = character(id).aggro;
    if (!definition) return nullptr;
    return &(*definition);
}

int CharacterManager::appear(const std::string& id, int x, int y, const ActorSpawn& spawn)
{
    if (!spawn.instanceId.empty() && hasInstanceId(spawn.instanceId))
    {
        for (const auto& actor : actors_)
            if (actor.instanceId == spawn.instanceId) return actor.instance;
    }
    Actor actor;
    actor.instance = nextInstance_++;
    actor.instanceId = spawn.instanceId;
    actor.player = spawn.player;
    actor.collision = spawn.collision;
    actor.interactionId = spawn.interactionId;
    actor.dialogueSetId = spawn.dialogueSetId;
    actor.party = spawn.party;
    actor.chapter = spawn.chapter;
    actor.mapX = spawn.mapX;
    actor.mapY = spawn.mapY;
    actor.x = x;
    actor.y = y;
    actor.body = character(id);
    actor.body.state = actor.body.defaultState;
    actor.body.direction = actor.body.defaultDirection;
    actor.body.elapsed = 0.f;
    if (!spawn.state.empty()) actor.body.pose(spawn.state, spawn.direction);
    const int instance = actor.instance;
    Log::info(std::string(spawn.player ? "appear player " : "appear npc ") + id
        + " instance " + std::to_string(instance)
        + (spawn.instanceId.empty() ? "" : " " + spawn.instanceId)
        + " at " + std::to_string(x) + "," + std::to_string(y)
        + " " + actor.body.state + "/" + actor.body.direction
        + (spawn.collision ? " collision" : ""));
    actors_.push_back(std::move(actor));
    return instance;
}

const CharacterManager::Actor* CharacterManager::findByInstanceId(const std::string& id) const
{
    if (id.empty()) return nullptr;
    for (const auto& actor : actors_)
        if (actor.instanceId == id) return &actor;
    return nullptr;
}

void CharacterManager::dismissOthers()
{
    actors_.erase(std::remove_if(actors_.begin(), actors_.end(), [](const Actor& actor) { return !actor.player; }), actors_.end());
}

void CharacterManager::dismissByInstanceId(const std::string& instanceId)
{
    if (instanceId.empty()) return;
    const auto before = actors_.size();
    actors_.erase(std::remove_if(actors_.begin(), actors_.end(),
        [&](const Actor& actor) { return !actor.player && actor.instanceId == instanceId; }), actors_.end());
    if (actors_.size() != before)
        Log::info("dismiss npc " + instanceId);
}

void CharacterManager::placeOnMap(int instance, int chapter, int mapX, int mapY)
{
    auto& actor = findActor(instance);
    actor.chapter = chapter;
    actor.mapX = mapX;
    actor.mapY = mapY;
}

void CharacterManager::move(int instance, int x, int y)
{
    auto& actor = findActor(instance);
    actor.x = x;
    actor.y = y;
}

Character& CharacterManager::at(int instance)
{
    return findActor(instance).body;
}

void CharacterManager::advance(float seconds)
{
    if (seconds <= 0.f) return;
    for (auto& actor : actors_) actor.body.advance(seconds);
}

const CharacterManager::Actor& CharacterManager::actor(int instance) const
{
    for (const auto& actor : actors_)
        if (actor.instance == instance) return actor;
    maptool::failRange("unknown character instance");
}

CharacterManager::Actor& CharacterManager::findActor(int instance)
{
    for (auto& actor : actors_)
        if (actor.instance == instance) return actor;
    maptool::failRange("unknown character instance");
}

void CharacterManager::loadIndex()
{
    const auto custom = profileDirectory(charactersDir_) / "character_info.json";
    const auto file = std::filesystem::is_regular_file(custom) ? custom : charactersDir_ / "character_info.json";
    try
    {
        std::ifstream in(file);
        if (!in) maptool::fail("failed to open " + file.generic_string());
        const auto root = nlohmann::json::parse(in);
        requireFields(root, {"globalConfig", "characters"});
        const auto& config = root["globalConfig"];
        requireFields(config, {"frameWidth", "frameHeight", "defaultFps", "textureSmooth"});
        config_.frameWidth = requireInt(config, "frameWidth", 1);
        config_.frameHeight = requireInt(config, "frameHeight", 1);
        config_.defaultFps = requireInt(config, "defaultFps", 0);
        config_.textureSmooth = requireBool(config, "textureSmooth");
        if (!root["characters"].is_array() || root["characters"].empty())
            maptool::fail("needs characters");
        for (const auto& value : root["characters"])
        {
            requireFields(value, {"id", "name", "definition"});
            const auto id = requireText(value, "id");
            if (!numericId(id)) maptool::fail(id + " is not a numeric character id");
            if (index_.contains(id)) maptool::fail("repeats character " + id);
            Entry entry;
            entry.name = requireText(value, "name");
            entry.definition = fileInside(charactersDir_, charactersDir_, requireText(value, "definition"));
            index_.emplace(id, std::move(entry));
        }
        Log::info("character index " + std::to_string(index_.size())
            + " frame " + std::to_string(config_.frameWidth) + "x" + std::to_string(config_.frameHeight));
    }
    catch (const std::exception& error)
    {
        maptool::fail(file.generic_string() + ": " + error.what());
    }
}

Character CharacterManager::readCharacter(const std::string& id, const Entry& entry) const
{
    const auto& file = entry.definition;
    try
    {
        std::ifstream in(file);
        if (!in) maptool::fail("failed to open " + file.generic_string());
        const auto root = nlohmann::json::parse(in);
        if (!root.is_object()) maptool::fail("needs an object");
        for (const auto& item : root.items())
        {
            const auto& key = item.key();
            if (key != "id" && key != "name" && key != "defaultState" && key != "defaultDirection"
                && key != "anchor" && key != "collisionRadius" && key != "animations" && key != "move"
                && key != "aggro" && key != "isEnemy" && key != "respawnOnMapReentry" && key != "idlePlayback"
                && key != "dialogueFacing" && key != "battleRadius" && key != "equipmentPortraits")
                maptool::fail("unknown key " + key);
        }
        for (const char* key : {"id", "name", "defaultState", "defaultDirection", "anchor", "collisionRadius", "animations"})
            if (!root.contains(key)) maptool::fail(std::string(key) + " is required");
        Character character;
        character.id = requireText(root, "id");
        character.name = requireText(root, "name");
        if (character.id != id) maptool::fail("character id does not match the index");
        if (character.name != entry.name) maptool::fail("character name does not match the index");
        character.anchor = readAnchor(root["anchor"], "anchor");
        character.collisionRadius = requireNumber(root, "collisionRadius", 0.f);
        if (character.collisionRadius <= 0.f) maptool::fail("collisionRadius must be positive");
        character.defaultState = requireText(root, "defaultState");
        character.defaultDirection = requireText(root, "defaultDirection");
        if (root.contains("dialogueFacing"))
        {
            const auto facing = requireText(root, "dialogueFacing");
            if (facing == "fixed") character.dialogueFacing = DialogueFacing::Fixed;
            else if (facing == "temporary") character.dialogueFacing = DialogueFacing::Temporary;
            else if (facing != "player") maptool::fail("dialogueFacing must be player, fixed or temporary");
        }
        if (!root["animations"].is_object() || root["animations"].empty())
            maptool::fail("needs animations");
        const auto folder = file.parent_path();
        if (const auto outfits = root.find("equipmentPortraits"); outfits != root.end())
        {
            if (!outfits->is_array()) maptool::fail("equipmentPortraits must be an array");
            std::set<std::string> items;
            for (const auto& row : *outfits)
            {
                requireFields(row, {"item"}, {"inventory", "dialogue", "expressionHeight"});
                EquipmentPortrait p;
                p.item = requireText(row, "item");
                if (!items.insert(p.item).second) maptool::fail("duplicate equipmentPortraits item " + p.item);
                if (row.contains("inventory"))
                    p.inventory = fileInside(charactersDir_, folder, requireText(row, "inventory"));
                if (row.contains("dialogue"))
                    p.dialogue = fileInside(charactersDir_, folder, requireText(row, "dialogue"));
                if (row.contains("expressionHeight")) p.expressionHeight = requireInt(row, "expressionHeight", 1);
                if (p.dialogue.empty() && (p.inventory.empty() || p.expressionHeight))
                    maptool::fail("missing equipmentPortraits image for " + p.item);
                character.equipmentPortraits.push_back(std::move(p));
            }
        }
        for (const auto& state : root["animations"].items())
        {
            if (state.key().empty() || !state.value().is_object() || state.value().empty())
                maptool::fail("animation state needs directions");
            for (const auto& direction : state.value().items())
            {
                if (direction.key().empty()) maptool::fail("animation direction is empty");
                requireFields(direction.value(), {"image", "frames", "fps", "loop"}, {"frameAnchors", "blink", "releaseFrame", "equipment"});
                Animation animation;
                animation.image = fileInside(charactersDir_, folder, requireText(direction.value(), "image"));
                if (const auto layers = direction.value().find("equipment"); layers != direction.value().end())
                {
                    const auto where = state.key() + "/" + direction.key() + ".equipment";
                    if (!layers->is_array() || layers->empty()) maptool::fail(where + " needs a list");
                    animation.equipmentKey = id + "/" + where;
                    std::set<std::string> seen;
                    for (const auto& layer : *layers)
                    {
                        requireFields(layer, {"item", "image"}, {"tint"});
                        const auto item = requireText(layer, "item");
                        if (!seen.insert(item).second) maptool::fail(where + " duplicate " + item);
                        animation.equipment.push_back({item, fileInside(charactersDir_, folder, requireText(layer, "image")),
                            layer.value("tint", false)});
                    }
                }
                animation.frames = requireInt(direction.value(), "frames", 1);
                animation.fps = requireNumber(direction.value(), "fps", 0.f);
                animation.loop = requireBool(direction.value(), "loop");
                if (direction.value().contains("releaseFrame"))
                {
                    animation.releaseFrame = requireInt(direction.value(), "releaseFrame", 1);
                    if (state.key() != "battle_cast" || animation.loop || animation.fps <= 0.f
                        || animation.releaseFrame >= animation.frames)
                        maptool::fail(state.key() + "/" + direction.key() + ".releaseFrame requires a frame inside a non-looping battle_cast with positive fps");
                }
                if (const auto anchors = direction.value().find("frameAnchors"); anchors != direction.value().end())
                {
                    const std::string where = state.key() + "/" + direction.key() + ".frameAnchors";
                    if (!anchors->is_array() || anchors->size() != static_cast<std::size_t>(animation.frames))
                        maptool::fail(where + " must contain one anchor per frame");
                    for (const auto& anchor : *anchors)
                        animation.frameAnchors.push_back(readAnchor(anchor, where));
                }
                if (direction.value().contains("blink"))
                {
                    if (state.key() != "idle") maptool::fail("blink is only supported on idle animations");
                    try
                    {
                        animation.blink = readIdleBlink(direction.value().at("blink"), config_, animation.frames);
                    }
                    catch (const std::exception& error)
                    {
                        maptool::fail("idle/" + direction.key() + ".blink: " + error.what());
                    }
                }
                character.animations[state.key()].emplace(direction.key(), std::move(animation));
            }
        }
        if (root.contains("idlePlayback"))
        {
            if (!character.animations.contains("idle")) maptool::fail("idlePlayback requires idle animations");
            for (auto& [direction, animation] : character.animations.at("idle"))
            {
                try
                {
                    animation.idlePlayback = readIdlePlayback(root["idlePlayback"], animation);
                }
                catch (const std::exception& error)
                {
                    maptool::fail("idlePlayback/" + direction + ": " + error.what());
                }
            }
        }
        character.animation(character.defaultState, character.defaultDirection);
        if (root.contains("move")) character.movement = readMove(root["move"]);
        if (root.contains("aggro")) character.aggro = readAggro(root["aggro"]);
        if (root.contains("battleRadius")) character.battleRadius = requireInt(root, "battleRadius", 1);
        if (root.contains("respawnOnMapReentry"))
            character.respawnOnMapReentry = requireBool(root, "respawnOnMapReentry");
        if (root.contains("isEnemy"))
        {
            if (!root["isEnemy"].is_boolean()) maptool::fail("isEnemy must be a boolean");
            character.isEnemy = root["isEnemy"].get<bool>();
        }
        return character;
    }
    catch (const std::exception& error)
    {
        maptool::fail(file.generic_string() + ": " + error.what());
    }
}
}
