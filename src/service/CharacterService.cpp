#include "CharacterService.hpp"
#include "SaveService.hpp"
#include "../model/MapFile.hpp"
#include <nlohmann/json.hpp>
#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <fstream>
#include <limits>
#include <queue>
#include <initializer_list>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include "../util/Log.hpp"

namespace maptool
{
namespace
{
std::string directionName(Cell step)
{
    if (step.y < 0) return "up";
    if (step.y > 0) return "down";
    if (step.x < 0) return "left";
    return "right";
}

constexpr float randomWaitMin = 0.5f;
constexpr float randomWaitMax = 2.f;
constexpr int defaultHostileVision = 5;

float aggroStepPause(const AggroDefinition* aggro) noexcept
{
    if (aggro && aggro->stepWait) return *aggro->stepWait;
    return 0.f;
}

bool isDirection(const std::string& value)
{
    return value == "up" || value == "down" || value == "left" || value == "right";
}

void requireFields(const nlohmann::json& object, std::initializer_list<const char*> keys,
    std::initializer_list<const char*> optionalKeys, const std::string& where)
{
    if (!object.is_object()) maptool::fail(where + " needs an object");
    for (const auto& item : object.items())
    {
        bool known = false;
        for (const char* key : keys)
            if (item.key() == key) known = true;
        for (const char* key : optionalKeys)
            if (item.key() == key) known = true;
        if (!known) maptool::fail(where + " has unknown key " + item.key());
    }
    for (const char* key : keys)
        if (!object.contains(key)) maptool::fail(where + " " + std::string(key) + " is required");
}

void requireFields(const nlohmann::json& object, std::initializer_list<const char*> keys, const std::string& where)
{
    requireFields(object, keys, {}, where);
}

std::string requireText(const nlohmann::json& object, const char* key, const std::string& where)
{
    if (!object.contains(key) || !object[key].is_string() || object[key].get<std::string>().empty())
        maptool::fail(where + "." + key + " must be text");
    return object[key].get<std::string>();
}

int requireInt(const nlohmann::json& object, const char* key, const std::string& where)
{
    if (!object.contains(key) || !object[key].is_number_integer())
        maptool::fail(where + "." + key + " must be an integer");
    return object[key].get<int>();
}

bool requireBool(const nlohmann::json& object, const char* key, const std::string& where)
{
    if (!object.contains(key) || !object[key].is_boolean())
        maptool::fail(where + "." + key + " must be a boolean");
    return object[key].get<bool>();
}

const nlohmann::json& requireObject(const nlohmann::json& object, const char* key, const std::string& where)
{
    if (!object.contains(key) || !object[key].is_object())
        maptool::fail(where + "." + key + " needs an object");
    return object[key];
}

Cell requireCell(const nlohmann::json& object, const std::string& where)
{
    requireFields(object, {"x", "y"}, where);
    return {requireInt(object, "x", where), requireInt(object, "y", where)};
}

std::string placementKey(int mapX, int mapY, int x, int y)
{
    return std::to_string(mapX) + "," + std::to_string(mapY) + "," + std::to_string(x) + "," + std::to_string(y);
}
}

CharacterService::CharacterService(MapManger& maps, CharacterManager& characters)
    : maps_(maps), characters_(characters), random_(std::random_device{}())
{
}

Cell CharacterService::directionStep(const std::string& direction) noexcept
{
    if (direction == "up") return { 0, -1 };
    if (direction == "down") return { 0, 1 };
    if (direction == "left") return { -1, 0 };
    if (direction == "right") return { 1, 0 };
    return {};
}

void CharacterService::placePlayer(const std::string& characterId, int chapter, Cell startMap)
{
    loadPlacements(chapter, startMap, characterId);
    maps_.setCurrentMap(startMap.x, startMap.y);
    const auto& placed = chapters_.at(chapter);
    visitedWorldMaps_.clear();
    spawnPlayer(characterId, chapter, startMap, placed.player, placed.direction);
    visitedPaths_.clear();
    visitedTiles_.clear();
    noteLanding();
}

void CharacterService::loadPlacements(int chapter, std::optional<Cell> startMap, const std::string& characterId)
{
    const auto file = projectDirectory() / "maps" / "world" / ("chapter" + std::to_string(chapter)) / "character_placements.json";
    std::ifstream in(file);
    if (!in) maptool::fail("failed to open " + file.generic_string());
    std::ostringstream buffer;
    buffer << in.rdbuf();
    try
    {
        auto chapters = parseText(buffer.str(), chapter);
        validate(chapters, chapter, startMap, characterId);
        chapters_ = std::move(chapters);
    }
    catch (const std::exception& error)
    {
        maptool::fail(file.generic_string() + ": " + error.what());
    }
}

void CharacterService::spawnPlayer(const std::string& characterId, int chapter, Cell map, Cell tile, const std::string& direction)
{
    ActorSpawn spawn;
    spawn.player = true;
    spawn.chapter = chapter;
    spawn.mapX = map.x;
    spawn.mapY = map.y;
    spawn.state = "idle";
    spawn.direction = direction;
    player_ = characters_.appear(characterId, tile.x, tile.y, spawn);
    Log::info("player start " + characterId + " at " + std::to_string(tile.x) + "," + std::to_string(tile.y)
        + " facing " + direction + " on map " + std::to_string(map.x) + "," + std::to_string(map.y));
    enterMap();
}

void CharacterService::restorePlayer(const SaveRecord& record)
{
    const int chapter = record.summary.chapter;
    loadPlacements(chapter, std::nullopt, record.characterId);
    maps_.setCurrentMap(record.worldMap.x, record.worldMap.y);
    if (!maps_.walkable(record.tile)) maptool::fail("saved player tile is blocked or out of bounds");

    auto unmatched = record.defeatedOnMap;
    for (const auto& map : chapters_.at(chapter).maps)
    {
        for (const auto& actor : map.actors)
        {
            if (record.defeated.contains(actor.instanceId))
            {
                const auto& definition = characters_.character(actor.characterId);
                if (!definition.isEnemy || definition.respawnOnMapReentry)
                    maptool::fail("invalid permanently defeated enemy " + actor.instanceId);
            }
            if (map.x != record.worldMap.x || map.y != record.worldMap.y || !unmatched.contains(actor.instanceId))
                continue;
            const auto& definition = characters_.character(actor.characterId);
            if (!actor.enabled || !definition.isEnemy || !definition.respawnOnMapReentry)
                maptool::fail("invalid defeated enemy on saved map " + actor.instanceId);
            unmatched.erase(actor.instanceId);
        }
    }
    if (!unmatched.empty()) maptool::fail("unknown defeated enemy on saved map");
    defeatedHostiles_ = record.defeated;
    defeatedOnMap_ = record.defeatedOnMap;
    visitedWorldMaps_ = record.visitedWorldMaps;
    // Old slots know the current map and both ends of completed crossings.
    for (const auto& [from, to] : record.visitedPaths)
    {
        visitedWorldMaps_.insert({chapter, from.x, from.y});
        visitedWorldMaps_.insert({chapter, to.x, to.y});
    }
    visitedPaths_ = record.visitedPaths;
    visitedTiles_ = record.visitedTiles;
    spawnPlayer(record.characterId, chapter, record.worldMap, record.tile, record.direction);

    const auto unoccupied = [&](Cell tile) {
        return std::none_of(characters_.actors().begin(), characters_.actors().end(), [&](const auto& actor) {
            return !actor.player && (actor.collision || actor.body.movement || actor.body.aggro)
                && actor.x == tile.x && actor.y == tile.y;
        });
    };
    if (unoccupied(record.tile))
    {
        noteLanding();
        return;
    }
    for (const Cell step : { Cell{0, -1}, Cell{1, 0}, Cell{0, 1}, Cell{-1, 0} })
    {
        const Cell next = record.tile + step;
        if (maps_.canStep(record.tile, next) && unoccupied(next))
        {
            relocate(player_, next);
            return;
        }
    }
    maptool::fail("saved player tile is occupied and has no free adjacent tile");
}

void CharacterService::adoptRestoredState(CharacterService&& prepared) noexcept
{
    chapters_.swap(prepared.chapters_);
    motions_.swap(prepared.motions_);
    followers_.swap(prepared.followers_);
    defeatedHostiles_.swap(prepared.defeatedHostiles_);
    defeatedOnMap_.swap(prepared.defeatedOnMap_);
    visitedWorldMaps_.swap(prepared.visitedWorldMaps_);
    visitedPaths_.swap(prepared.visitedPaths_);
    visitedTiles_.swap(prepared.visitedTiles_);
    pendingContact_.reset();
    contactGraceInstanceIds_.clear();
    glide_ = {};
    clearPlayerInput();
    player_ = prepared.player_;
    random_ = std::move(prepared.random_);
}

void CharacterService::enterMap()
{
    for (auto& [instanceId, state] : motions_)
    {
        if (!state.aggro && state.alertRemaining <= 0.f) continue;
        state.aggro = false;
        state.alertRemaining = 0.f;
        Log::info("clear aggro on map change " + instanceId);
    }
    pendingContact_.reset();
    contactGraceInstanceIds_.clear();
    const int chapter = maps_.currentChapter();
    const int mapX = maps_.currentMapX();
    const int mapY = maps_.currentMapY();
    if (player_ >= 0)
    {
        characters_.placeOnMap(player_, chapter, mapX, mapY);
        visitedWorldMaps_.insert({chapter, mapX, mapY});
    }
    characters_.dismissOthers();
    followers_.clear();
    const auto found = chapters_.find(chapter);
    if (found == chapters_.end())
    {
        Log::warning("no placement for chapter " + std::to_string(chapter));
        return;
    }
    int spawned = 0;
    for (const auto& map : found->second.maps)
    {
        if (map.x != mapX || map.y != mapY) continue;
        for (const auto& actor : map.actors)
        {
            if (!actor.enabled)
            {
                Log::info("skip disabled npc " + actor.instanceId);
                continue;
            }
            if (defeatedHostiles_.contains(actor.instanceId) || defeatedOnMap_.contains(actor.instanceId))
            {
                Log::info("skip defeated hostile " + actor.instanceId);
                continue;
            }
            if (characters_.hasInstanceId(actor.instanceId))
            {
                Log::warning("npc already present " + actor.instanceId);
                continue;
            }
            ActorSpawn spawn;
            spawn.instanceId = actor.instanceId;
            spawn.collision = actor.collision;
            spawn.interactionId = actor.interactionId;
            spawn.dialogueSetId = actor.dialogueSetId;
            spawn.party = actor.party;
            spawn.chapter = chapter;
            spawn.mapX = mapX;
            spawn.mapY = mapY;
            spawn.state = actor.state;
            spawn.direction = actor.direction;
            spawnNpc(actor.characterId, actor.position, actor.position, spawn);
            ++spawned;
        }
    }
    Log::info("enter map " + std::to_string(chapter) + " " + std::to_string(mapX) + "," + std::to_string(mapY)
        + " npcs " + std::to_string(spawned));
}

int CharacterService::spawnNpc(const std::string& id, Cell origin, Cell position, const ActorSpawn& spawn)
{
    const int instance = characters_.appear(id, position.x, position.y, spawn);
    if (const auto* move = characters_.movement(id))
    {
        NpcMovementState state;
        state.origin = origin;
        state.position = state.departed = position;
        state.direction = spawn.direction;
        state.pause = standing(*move);
        motions_.insert_or_assign(spawn.instanceId, std::move(state));
    }
    else motions_.erase(spawn.instanceId);
    return instance;
}

void CharacterService::syncStoryNpc(const std::string& id, Cell origin, ActorSpawn spawn, bool visible, bool allowAdjacent)
{
    if (!visible)
    {
        motions_.erase(spawn.instanceId);
        characters_.dismissByInstanceId(spawn.instanceId);
        return;
    }
    // A conversation refreshes the story, but the same resident keeps walking from here.
    if (characters_.hasInstanceId(spawn.instanceId)) return;
    spawn.chapter = maps_.currentChapter();
    spawn.mapX = maps_.currentMapX();
    spawn.mapY = maps_.currentMapY();
    spawn.state = "idle";
    if (spawn.direction.empty()) spawn.direction = characters_.character(id).defaultDirection;
    Cell position = origin;
    if (const auto* move = characters_.movement(id))
    {
        spawn.collision = true;
        allowAdjacent = allowAdjacent || (move->radius && *move->radius > 0);
    }
    // A saved player can be standing on a newly added resident's home tile.
    if (allowAdjacent && occupied(origin, -1))
    {
        for (const Cell step : { Cell{0, -1}, Cell{1, 0}, Cell{0, 1}, Cell{-1, 0} })
        {
            const Cell next = origin + step;
            if (!standable(next, -1) || !maps_.canStep(origin, next)) continue;
            position = next;
            break;
        }
    }
    // A story encounter owns its trigger and rewards even when its actor also appears in the wild.
    const int instance = spawnNpc(id, origin, position, spawn);
    characters_.at(instance).isEnemy = false;
}

void CharacterService::syncFollowers(const std::vector<std::string>& ids)
{
    if (std::equal(followers_.begin(), followers_.end(), ids.begin(), ids.end(),
        [&](const Follower& f, const std::string& id) { return characters_.actor(f.instance).body.id == id; }))
        return; // Keep the trail and idle timers when an unrelated dialogue ends.

    for (const auto& follower : followers_)
        characters_.dismissByInstanceId("follower:" + characters_.actor(follower.instance).body.id);
    followers_.clear();
    const auto here = playerCell();
    for (const auto& id : ids)
    {
        ActorSpawn spawn;
        spawn.instanceId = "follower:" + id;
        spawn.chapter = maps_.currentChapter();
        spawn.mapX = maps_.currentMapX();
        spawn.mapY = maps_.currentMapY();
        // No collision, independent movement or interaction target.
        const int instance = characters_.appear(id, here.x, here.y, spawn);
        followers_.push_back({instance, here});
    }
    placeFollowers();
}

bool CharacterService::isFollower(int instance) const noexcept
{
    return std::any_of(followers_.begin(), followers_.end(),
        [instance](const Follower& follower) { return follower.instance == instance; });
}

void CharacterService::placeFollowers()
{
    if (followers_.empty()) return;
    Cell ahead = playerCell();
    Cell facing = directionStep(characters_.actor(player_).body.direction);
    std::vector<Cell> taken{ahead};
    for (auto& follower : followers_)
    {
        // A doorway or map edge can leave no space directly behind the leader.
        Cell tile = ahead;
        for (Cell step : {Cell{-facing.x, -facing.y}, Cell{-facing.y, facing.x},
                          Cell{facing.y, -facing.x}, facing})
        {
            const auto candidate = ahead + step;
            if (!maps_.canStep(ahead, candidate) || !standable(candidate, follower.instance)
                || std::find(taken.begin(), taken.end(), candidate) != taken.end()) continue;
            // Scenery can be walkable. Avoid placing a follower on a prop when loading a save.
            if (std::any_of(characters_.actors().begin(), characters_.actors().end(), [&](const auto& actor) {
                return actor.instanceId.starts_with("scene:") && actor.chapter == maps_.currentChapter()
                    && actor.mapX == maps_.currentMapX() && actor.mapY == maps_.currentMapY()
                    && candidate == Cell{actor.x, actor.y};
            })) continue;
            tile = candidate;
            break;
        }
        if (tile != ahead) facing = ahead - tile;
        characters_.move(follower.instance, tile.x, tile.y);
        characters_.at(follower.instance).idle(directionName(facing));
        follower.from = tile;
        taken.push_back(tile);
        ahead = tile;
    }
}

void CharacterService::stepFollowers(Cell previous)
{
    // Each destination is the tile just vacated by the preceding party member.
    for (auto& follower : followers_)
    {
        const auto& actor = characters_.actor(follower.instance);
        follower.from = {actor.x, actor.y};
        if (previous != follower.from)
        {
            characters_.move(follower.instance, previous.x, previous.y);
            auto& body = characters_.at(follower.instance);
            const auto facing = directionName(previous - follower.from);
            if (glide_.active) body.walk(facing);
            else body.idle(facing);
        }
        previous = follower.from;
    }
}

void CharacterService::stopFollowers()
{
    for (const auto& follower : followers_)
    {
        auto& body = characters_.at(follower.instance);
        body.idle(body.direction);
    }
}

void CharacterService::setPlayerSpeed(float tilesPerSecond)
{
    speed_ = tilesPerSecond > 0.f ? tilesPerSecond : 0.f;
}

bool CharacterService::canChase(const CharacterManager::Actor& actor) noexcept
{
    return !actor.player && actor.body.aggro.has_value();
}

bool CharacterService::isEnemy(const CharacterManager::Actor& actor) noexcept
{
    return !actor.player && actor.body.isEnemy;
}

float CharacterService::alertMarkRemaining(const std::string& instanceId) const noexcept
{
    const auto found = motions_.find(instanceId);
    if (found == motions_.end()) return 0.f;
    return found->second.alertRemaining;
}

int CharacterService::manhattan(Cell a, Cell b) noexcept
{
    const int dx = a.x < b.x ? b.x - a.x : a.x - b.x;
    const int dy = a.y < b.y ? b.y - a.y : a.y - b.y;
    return dx + dy;
}

void CharacterService::noteBattleContact(int enemyInstance, Cell contact, Cell ally, Cell enemy)
{
    if (enemyInstance < 0) return;
    if (!pendingContact_)
        Log::info("battle contact with instance " + std::to_string(enemyInstance)
            + " at " + std::to_string(contact.x) + "," + std::to_string(contact.y));
    pendingContact_ = FieldBattleContact{ enemyInstance, contact, ally, enemy };
}

void CharacterService::relocate(int instance, Cell cell)
{
    if (instance < 0) return;
    characters_.move(instance, cell.x, cell.y);
    const auto& actor = characters_.actor(instance);
    const auto motion = motions_.find(actor.instanceId);
    if (motion != motions_.end())
    {
        motion->second.position = cell;
        motion->second.departed = cell;
        motion->second.walkRemaining = 0.f;
        motion->second.elapsed = 0.f;
    }
    if (instance == player_)
    {
        glide_.active = false;
        noteLanding();
        pendingSet_ = false;
        rejectedSet_ = false;
        placeFollowers();
    }
    Log::info("relocate " + actor.instanceId + " to " + std::to_string(cell.x) + "," + std::to_string(cell.y));
}

void CharacterService::scanHostileContact()
{
    if (player_ < 0 || maps_.loading()) return;
    const Cell player = playerCell();
    const int chapter = maps_.currentChapter();
    const int mapX = maps_.currentMapX();
    const int mapY = maps_.currentMapY();
    if (!contactGraceInstanceIds_.empty())
    {
        std::vector<std::string> drop;
        for (const auto& id : contactGraceInstanceIds_)
        {
            bool stillNear = false;
            for (const auto& actor : characters_.actors())
            {
                if (actor.instanceId != id) continue;
                if (actor.chapter == chapter && actor.mapX == mapX && actor.mapY == mapY
                    && manhattan(player, { actor.x, actor.y }) <= 1)
                    stillNear = true;
                break;
            }
            if (!stillNear) drop.push_back(id);
        }
        for (const auto& id : drop) contactGraceInstanceIds_.erase(id);
    }
    // Battle starts only on a bump (player/enemy stepping into the other), not mere adjacency.
}

void CharacterService::grantContactGrace(const std::string& instanceId)
{
    if (instanceId.empty()) return;
    contactGraceInstanceIds_.insert(instanceId);
    pendingContact_.reset();
}

void CharacterService::grantContactGrace(const std::vector<std::string>& instanceIds)
{
    for (const auto& id : instanceIds) grantContactGrace(id);
}

std::optional<CharacterService::FieldBattleContact> CharacterService::pollBattleContact()
{
    scanHostileContact();
    const auto value = pendingContact_;
    pendingContact_.reset();
    return value;
}

void CharacterService::defeatHostile(const std::string& instanceId)
{
    if (instanceId.empty()) return;
    for (const auto& actor : characters_.actors())
    {
        if (actor.instanceId != instanceId) continue;
        if (actor.body.respawnOnMapReentry) defeatedOnMap_.insert(instanceId);
        else defeatedHostiles_.insert(instanceId);
        break;
    }
    motions_.erase(instanceId);
    if (pendingContact_)
    {
        bool clear = true;
        for (const auto& actor : characters_.actors())
        {
            if (actor.instance != pendingContact_->enemyInstance) continue;
            clear = actor.instanceId == instanceId;
            break;
        }
        if (clear) pendingContact_.reset();
    }
    characters_.dismissByInstanceId(instanceId);
    Log::info("hostile defeated on field " + instanceId);
}

Cell CharacterService::chaseStep(Cell from, Cell target, int ignoredInstance) const
{
    if (from == target || manhattan(from, target) == 1) return {};
    const auto& map = maps_.current();
    const int width = map.width;
    const int height = map.height;
    const auto inside = [&](Cell cell)
    {
        return cell.x >= 0 && cell.y >= 0 && cell.x < width && cell.y < height;
    };
    if (!inside(from) || !inside(target) || width <= 0 || height <= 0) return {};

    const Cell delta = target - from;
    const Cell towardX = delta.x == 0 ? Cell{} : Cell{ delta.x > 0 ? 1 : -1, 0 };
    const Cell towardY = delta.y == 0 ? Cell{} : Cell{ 0, delta.y > 0 ? 1 : -1 };
    Cell directions[4]{};
    int directionCount = 0;
    const auto addDirection = [&](Cell step)
    {
        if (step == Cell{}) return;
        for (int index = 0; index < directionCount; ++index)
            if (directions[index] == step) return;
        directions[directionCount++] = step;
    };
    if (std::abs(delta.x) >= std::abs(delta.y))
    {
        addDirection(towardX);
        addDirection(towardY);
    }
    else
    {
        addDirection(towardY);
        addDirection(towardX);
    }
    addDirection({ 0, -1 });
    addDirection({ 0, 1 });
    addDirection({ -1, 0 });
    addDirection({ 1, 0 });

    const auto indexOf = [width](Cell cell) { return cell.y * width + cell.x; };
    std::vector<int> parent(static_cast<std::size_t>(width * height), -2);
    std::queue<Cell> frontier;
    parent[static_cast<std::size_t>(indexOf(from))] = -1;
    frontier.push(from);

    int goal = -1;
    while (!frontier.empty() && goal < 0)
    {
        const Cell current = frontier.front();
        frontier.pop();
        for (int index = 0; index < directionCount; ++index)
        {
            const Cell next = current + directions[index];
            if (!inside(next)) continue;
            const int nextIndex = indexOf(next);
            if (parent[static_cast<std::size_t>(nextIndex)] != -2) continue;
            if (!maps_.canStep(current, next) || !standable(next, ignoredInstance)) continue;
            parent[static_cast<std::size_t>(nextIndex)] = indexOf(current);
            if (manhattan(next, target) == 1)
            {
                goal = nextIndex;
                break;
            }
            frontier.push(next);
        }
    }
    if (goal < 0) return {};

    int cursor = goal;
    int previous = parent[static_cast<std::size_t>(cursor)];
    const int start = indexOf(from);
    while (previous != start && previous >= 0)
    {
        cursor = previous;
        previous = parent[static_cast<std::size_t>(cursor)];
    }
    if (previous != start) return {};
    const Cell nextCell{ cursor % width, cursor / width };
    return nextCell - from;
}

bool CharacterService::spotsPlayer(Cell from, Cell player, const AggroDefinition* aggro, const std::string& facing) const
{
    if (from == player) return true;
    if (aggro && aggro->sight)
    {
        const Cell step = directionStep(facing);
        if (step == Cell{}) return false;
        const int width = maps_.current().width;
        const int height = maps_.current().height;
        const int limit = *aggro->sight;
        Cell previous = from;
        Cell cursor = from + step;
        for (int distance = 1; distance <= limit; ++distance)
        {
            if (cursor.x < 0 || cursor.y < 0 || cursor.x >= width || cursor.y >= height) return false;
            if (!maps_.canStep(previous, cursor)) return false;
            if (cursor == player) return true;
            if (!maps_.walkable(cursor)) return false;
            previous = cursor;
            cursor = cursor + step;
        }
        return false;
    }
    const int vision = (aggro && aggro->radius) ? *aggro->radius : defaultHostileVision;
    return manhattan(from, player) <= vision;
}

bool CharacterService::outwardBoundary(Cell cell, Cell step) const noexcept
{
    const auto& map = maps_.current();
    if (step == Cell{-1, 0}) return cell.x == 0;
    if (step == Cell{1, 0}) return cell.x == map.width - 1;
    if (step == Cell{0, -1}) return cell.y == 0;
    if (step == Cell{0, 1}) return cell.y == map.height - 1;
    return false;
}

bool CharacterService::stepInStory(Cell step, float seconds)
{
    const auto here = playerCell();
    if (manhattan({}, step) != 1 || !maps_.canStep(here, here + step) || !standable(here + step, player_))
        return false;
    return beginPlayerStep(step, BoundaryMove::StayOnMap, seconds);
}

bool CharacterService::beginPlayerStep(Cell step, BoundaryMove boundary, float duration)
{
    if (step == Cell{} || maps_.loading() || player_ < 0 || glide_.active) return false;
    const Cell before = playerCell();
    const Cell next = before + step;
    const auto facing = directionName(step);
    if (maps_.canStep(before, next) && !occupied(next, player_))
        characters_.move(player_, next.x, next.y);
    else if (maps_.canStep(before, next))
    {
        for (const auto& actor : characters_.actors())
        {
            if (actor.instance == player_ || !actor.collision) continue;
            if (actor.chapter != maps_.currentChapter() || actor.mapX != maps_.currentMapX() || actor.mapY != maps_.currentMapY())
                continue;
            if (actor.x == next.x && actor.y == next.y && isEnemy(actor))
            {
                if (!contactGraceInstanceIds_.contains(actor.instanceId))
                    noteBattleContact(actor.instance, next, before, next);
                characters_.at(player_).idle(facing);
                return false;
            }
        }
        Log::warning("player blocked by character at " + std::to_string(next.x) + "," + std::to_string(next.y) + " facing " + facing);
    }
    else if (boundary != BoundaryMove::StayOnMap)
        maps_.beginNeighbor(next);
    const bool moved = playerCell() != before;
    auto& body = characters_.at(player_);
    if (!moved)
    {
        body.idle(facing);
        return false;
    }
    body.walk(facing);
    if (duration > 0.f || speed_ > 0.f)
    {
        glide_.from = before;
        glide_.to = playerCell();
        glide_.elapsed = 0.f;
        glide_.duration = duration > 0.f ? duration : 1.f / speed_;
        glide_.active = true;
        glide_.stopOnLanding = false;
    }
    if (!glide_.active) noteLanding();
    stepFollowers(before);
    const Cell arrived = playerCell();
    Log::info("player moved to " + std::to_string(arrived.x) + "," + std::to_string(arrived.y) + " facing " + facing);
    // A click can reach the requested edge from the side, for example behind a tree.
    // Never leave the map on an intermediate path tile or while approaching an NPC.
    if (boundary == BoundaryMove::StayOnMap) return true;
    Cell outward = step;
    if (boundary == BoundaryMove::ClickDestination && !maps_.boundaryExit(arrived, step))
        if (const auto* exit = maps_.boundaryExit(arrived)) outward = exit->outward;
    if (outwardBoundary(arrived, outward) && maps_.beginNeighbor(arrived + outward))
    {
        if (outward != step) body.idle(directionName(outward));
        Log::info("boundary exit from " + std::to_string(arrived.x) + "," + std::to_string(arrived.y)
            + " facing " + directionName(outward));
    }
    return true;
}

void CharacterService::advancePlayer(float seconds, Cell desired, BoundaryMove boundary)
{
    if (maps_.loading() || player_ < 0 || !(seconds >= 0.f)) return;
    if (glide_.active)
    {
        const Cell glideStep = glide_.to - glide_.from;
        if (desired != Cell{})
        {
            if (desired == glideStep) pendingSet_ = false;
            else
            {
                pending_ = desired;
                pendingSet_ = true;
            }
        }
        glide_.elapsed += seconds;
        if (glide_.elapsed < glide_.duration) return;
        glide_.active = false;
        noteLanding();
        Cell next{};
        if (glide_.stopOnLanding) clearPlayerInput();
        else if (pendingSet_)
        {
            next = pending_;
            pendingSet_ = false;
        }
        else if (desired != Cell{}) next = desired;
        if (next == Cell{})
        {
            auto& body = characters_.at(player_);
            body.idle(body.direction);
        }
        else beginPlayerStep(next, boundary);
        if (!glide_.active) stopFollowers();
        return;
    }
    if (desired == Cell{})
    {
        rejectedSet_ = false;
        return;
    }
    if (rejectedSet_ && desired == rejected_) return;
    rejectedSet_ = false;
    if (!beginPlayerStep(desired, boundary))
    {
        rejected_ = desired;
        rejectedSet_ = true;
        return;
    }
    if (!glide_.active)
    {
        scanHostileContact();
        return;
    }
    glide_.elapsed = seconds < glide_.duration ? seconds : glide_.duration;
    if (glide_.elapsed >= glide_.duration)
    {
        glide_.active = false;
        noteLanding();
        stopFollowers();
    }
    scanHostileContact();
}

void CharacterService::clearPlayerInput()
{
    pendingSet_ = false;
    rejectedSet_ = false;
}

void CharacterService::arrive(Cell cell)
{
    glide_.active = false;
    clearPlayerInput();
    Log::info("player arrives at " + std::to_string(cell.x) + "," + std::to_string(cell.y)
        + " on map " + std::to_string(maps_.currentMapX()) + "," + std::to_string(maps_.currentMapY()));
    const auto& player = characters_.actor(player_);
    const Cell from{ player.mapX, player.mapY };
    const Cell to{ maps_.currentMapX(), maps_.currentMapY() };
    characters_.move(player_, cell.x, cell.y);
    auto& body = characters_.at(player_);
    body.idle(body.direction);
    defeatedOnMap_.clear();
    enterMap();
    noteLanding();
    // Only a completed crossing counts. Loading neighbors and checking exits never call arrive.
    if (from != to && std::none_of(visitedPaths_.begin(), visitedPaths_.end(), [&](const auto& path) {
        return (path.first == from && path.second == to) || (path.first == to && path.second == from);
    })) visitedPaths_.emplace_back(from, to);
}

void CharacterService::noteLanding()
{
    const auto chapter = chapters_.find(maps_.currentChapter());
    if (chapter == chapters_.end() || !chapter->second.traceFootsteps) return;
    const auto tile = lastLandedCell();
    visitedTiles_.insert({maps_.currentMapX(), maps_.currentMapY(), tile.x, tile.y});
}

Cell CharacterService::playerCell() const
{
    const auto& actor = characters_.actor(player_);
    return {actor.x, actor.y};
}

int CharacterService::talkTarget() const
{
    if (player_ < 0 || maps_.loading() || glide_.active) return -1;
    const auto& body = characters_.actor(player_).body;
    Cell step{};
    if (body.direction == "up") step = {0, -1};
    else if (body.direction == "down") step = {0, 1};
    else if (body.direction == "left") step = {-1, 0};
    else if (body.direction == "right") step = {1, 0};
    else return -1;
    const Cell target = playerCell() + step;
    for (const auto& actor : characters_.actors())
    {
        if (actor.player || actor.dialogueSetId.empty()) continue;
        if (actor.chapter != maps_.currentChapter() || actor.mapX != maps_.currentMapX() || actor.mapY != maps_.currentMapY()) continue;
        if (actor.x != target.x || actor.y != target.y) continue;
        float x = 0.f;
        float y = 0.f;
        float along = 0.f;
        if (slide(actor.instance, x, y, along)) continue;
        return actor.instance;
    }
    return -1;
}

void CharacterService::faceTowardPlayer(int npc)
{
    if (player_ < 0 || npc < 0 || npc == player_) return;
    const auto& actor = characters_.actor(npc);
    if (actor.body.dialogueFacing == DialogueFacing::Fixed) return;
    const Cell step = playerCell() - Cell{actor.x, actor.y};
    if (step == Cell{}) return;
    const auto facing = directionName(step);
    auto& body = characters_.at(npc);
    if (!body.findAnimation("idle", facing))
    {
        Log::warning("npc " + actor.instanceId + " has no idle/" + facing + " to face the player");
        return;
    }
    body.idle(facing);
    if (body.dialogueFacing == DialogueFacing::Temporary) return;
    // Keeps later idle() calls in advanceNpcs from turning the NPC back.
    if (const auto found = motions_.find(actor.instanceId); found != motions_.end())
    {
        found->second.direction = facing;
        found->second.elapsed = 0.f;
    }
    Log::info("npc " + actor.instanceId + " faces the player " + facing);
}

void CharacterService::facePlayerToward(Cell target)
{
    if (player_ < 0) return;
    const Cell step = target - playerCell();
    const int distance = (step.x < 0 ? -step.x : step.x) + (step.y < 0 ? -step.y : step.y);
    if (distance != 1) return;
    characters_.at(player_).idle(directionName(step));
}

std::vector<std::string> CharacterService::dialogueSetIds() const
{
    std::vector<std::string> ids;
    for (const auto& [number, chapter] : chapters_)
        for (const auto& map : chapter.maps)
            for (const auto& actor : map.actors)
            {
                if (actor.dialogueSetId.empty()) continue;
                if (std::find(ids.begin(), ids.end(), actor.dialogueSetId) == ids.end()) ids.push_back(actor.dialogueSetId);
            }
    return ids;
}

std::map<int, CharacterService::PlacedChapter> CharacterService::parseText(const std::string& text, int chapter)
{
    const auto root = nlohmann::json::parse(text);
    if (!root.is_object()) maptool::fail("needs an object");
    const auto where = "chapter" + std::to_string(chapter);
    requireFields(root, {"playerStart", "maps"}, {"traceFootsteps"}, where);
    PlacedChapter placed;
    placed.traceFootsteps = root.value("traceFootsteps", false);
    const auto& start = requireObject(root, "playerStart", where);
    requireFields(start, {"position", "direction"}, where + ".playerStart");
    placed.player = requireCell(requireObject(start, "position", where + ".playerStart"), where + ".playerStart.position");
    placed.direction = requireText(start, "direction", where + ".playerStart");
    if (!root["maps"].is_array()) maptool::fail(where + ".maps must be an array");
    std::map<std::string, std::string> instances;
    std::size_t mapIndex = 0;
    for (const auto& mapValue : root["maps"])
    {
        const auto mapWhere = where + ".maps[" + std::to_string(mapIndex++) + "]";
        requireFields(mapValue, {"map", "actors"}, mapWhere);
        const auto& coordinates = requireObject(mapValue, "map", mapWhere);
        requireFields(coordinates, {"x", "y"}, mapWhere + ".map");
        PlacedMap map;
        map.x = requireInt(coordinates, "x", mapWhere + ".map");
        map.y = requireInt(coordinates, "y", mapWhere + ".map");
        if (map.x < 0 || map.y < 0) maptool::fail(mapWhere + ".map is outside the map");
        if (!mapValue["actors"].is_array()) maptool::fail(mapWhere + ".actors must be an array");
        std::size_t actorIndex = 0;
        for (const auto& actorValue : mapValue["actors"])
        {
            const auto actorWhere = mapWhere + ".actors[" + std::to_string(actorIndex++) + "]";
            requireFields(actorValue, {"instanceId", "characterId", "position", "direction", "state", "collision", "enabled", "interactionId"},
                {"dialogueSetId", "party"}, actorWhere);
            PlacedActor actor;
            actor.instanceId = requireText(actorValue, "instanceId", actorWhere);
            if (instances.contains(actor.instanceId))
                maptool::fail(actorWhere + ".instanceId repeats " + actor.instanceId);
            instances.emplace(actor.instanceId, actorWhere);
            actor.characterId = requireText(actorValue, "characterId", actorWhere);
            actor.position = requireCell(requireObject(actorValue, "position", actorWhere), actorWhere + ".position");
            actor.direction = requireText(actorValue, "direction", actorWhere);
            actor.state = requireText(actorValue, "state", actorWhere);
            actor.collision = requireBool(actorValue, "collision", actorWhere);
            actor.enabled = requireBool(actorValue, "enabled", actorWhere);
            actor.interactionId = requireText(actorValue, "interactionId", actorWhere);
            if (actorValue.contains("dialogueSetId")) actor.dialogueSetId = requireText(actorValue, "dialogueSetId", actorWhere);
            if (const auto party = actorValue.find("party"); party != actorValue.end())
            {
                if (!party->is_array() || party->empty())
                    maptool::fail(actorWhere + ".party must be a non-empty array");
                int total = 0;
                std::unordered_set<std::string> memberIds;
                for (const auto& member : *party)
                {
                    const auto memberWhere = actorWhere + ".party[" + std::to_string(actor.party.size()) + "]";
                    requireFields(member, {"characterId", "count"}, memberWhere);
                    const auto id = requireText(member, "characterId", memberWhere);
                    const auto& count = member.at("count");
                    if (!count.is_number_integer() || (count.is_number_unsigned()
                        ? count.get<std::uint64_t>() == 0 : count.get<std::int64_t>() <= 0))
                        maptool::fail(memberWhere + ".count must be a positive integer");
                    const auto amount = count.get<std::uint64_t>();
                    if (amount > static_cast<std::uint64_t>((std::numeric_limits<int>::max)() - total))
                        maptool::fail(memberWhere + ".count makes the party too large");
                    if (!memberIds.insert(id).second)
                        maptool::fail(memberWhere + ".characterId repeats " + id + "; use count instead");
                    if (actor.party.empty() && id != actor.characterId)
                        maptool::fail(memberWhere + ".characterId must match the field actor");
                    total += static_cast<int>(amount);
                    actor.party.push_back({id, static_cast<int>(amount)});
                }
            }
            map.actors.push_back(std::move(actor));
        }
        placed.maps.push_back(std::move(map));
    }
    std::map<int, PlacedChapter> chapters;
    chapters.emplace(chapter, std::move(placed));
    return chapters;
}

void CharacterService::validate(const std::map<int, PlacedChapter>& chapters, int chapter, std::optional<Cell> startMap, const std::string& characterId)
{
    const auto selected = chapters.find(chapter);
    if (selected == chapters.end()) maptool::fail("chapter" + std::to_string(chapter) + " is required");
    for (const auto& [number, placed] : chapters)
    {
        const auto chapterWhere = "chapter" + std::to_string(number);
        if (!isDirection(placed.direction))
            maptool::fail(chapterWhere + ".playerStart.direction is not a direction");
        try
        {
            characters_.character(characterId).animation("idle", placed.direction);
        }
        catch (const std::exception& error)
        {
            maptool::fail(chapterWhere + ".playerStart.direction " + error.what());
        }
        for (std::size_t i = 0; i < placed.maps.size(); ++i)
        {
            const auto& map = placed.maps[i];
            for (std::size_t j = 0; j < map.actors.size(); ++j)
            {
                const auto& actor = map.actors[j];
                const auto where = chapterWhere + ".maps[" + std::to_string(i) + "].actors[" + std::to_string(j) + "]";
                if (!characters_.contains(actor.characterId))
                    maptool::fail(where + ".characterId is unknown");
                for (std::size_t member = 0; member < actor.party.size(); ++member)
                    if (!characters_.contains(actor.party[member].characterId))
                        maptool::fail(where + ".party[" + std::to_string(member) + "].characterId is unknown");
                if (!isDirection(actor.direction))
                    maptool::fail(where + ".direction is not a direction");
                try
                {
                    characters_.character(actor.characterId).animation(actor.state, actor.direction);
                }
                catch (const std::exception& error)
                {
                    maptool::fail(where + " " + error.what());
                }
            }
        }
    }

    const int backX = maps_.currentMapX();
    const int backY = maps_.currentMapY();
    try
    {
        std::map<std::string, std::string> occupied;
        const auto& placed = selected->second;
        const auto chapterWhere = "chapter" + std::to_string(chapter);
        for (std::size_t i = 0; i < placed.maps.size(); ++i)
        {
            const auto& map = placed.maps[i];
            const auto mapWhere = chapterWhere + ".maps[" + std::to_string(i) + "]";
            try
            {
                maps_.setCurrentMap(map.x, map.y);
            }
            catch (const std::exception& error)
            {
                maptool::fail(mapWhere + ".map " + error.what());
            }
            for (std::size_t j = 0; j < map.actors.size(); ++j)
            {
                const auto& actor = map.actors[j];
                const auto where = mapWhere + ".actors[" + std::to_string(j) + "].position";
                const auto width = maps_.current().width;
                const auto height = maps_.current().height;
                if (actor.position.x < 0 || actor.position.y < 0 || actor.position.x >= width || actor.position.y >= height)
                    maptool::fail(where + " is outside the map");
                if (!maps_.walkable(actor.position))
                    maptool::fail(where + " is blocked");
                if (!actor.enabled || !actor.collision) continue;
                const auto key = placementKey(map.x, map.y, actor.position.x, actor.position.y);
                if (occupied.contains(key))
                    maptool::fail(where + " overlaps another character");
                occupied.emplace(key, where);
            }
        }
        if (startMap)
        {
            try
            {
                maps_.setCurrentMap(startMap->x, startMap->y);
            }
            catch (const std::exception& error)
            {
                maptool::fail(chapterWhere + ".playerStart " + error.what());
            }
            const auto width = maps_.current().width;
            const auto height = maps_.current().height;
            if (placed.player.x < 0 || placed.player.y < 0 || placed.player.x >= width || placed.player.y >= height)
                maptool::fail(chapterWhere + ".playerStart.position is outside the map");
            if (!maps_.walkable(placed.player))
                maptool::fail(chapterWhere + ".playerStart.position is blocked");
            if (occupied.contains(placementKey(startMap->x, startMap->y, placed.player.x, placed.player.y)))
                maptool::fail(chapterWhere + ".playerStart.position overlaps another character");
        }
        maps_.setCurrentMap(backX, backY);
    }
    catch (...)
    {
        try { maps_.setCurrentMap(backX, backY); }
        catch (...) {}
        throw;
    }
}

void CharacterService::advanceNpcs(float seconds, int waitingForPlayer)
{
    if (seconds <= 0.f || maps_.loading()) return;
    const int chapter = maps_.currentChapter();
    const int mapX = maps_.currentMapX();
    const int mapY = maps_.currentMapY();
    struct PendingStep
    {
        int instance = 0;
        std::string instanceId;
        Cell destination;
        std::string direction;
        float cycle = 0.f;
        std::size_t routeIndex = 0;
        bool followRoute = false;
    };
    std::vector<PendingStep> steps;
    std::vector<Cell> reserved;
    for (const auto& actor : characters_.actors())
    {
        if (actor.player || actor.chapter != chapter || actor.mapX != mapX || actor.mapY != mapY) continue;
        const auto found = motions_.find(actor.instanceId);
        if (found == motions_.end()) continue;
        auto& state = found->second;
        if (state.alertRemaining > 0.f)
        {
            state.alertRemaining -= seconds;
            if (state.alertRemaining < 0.f) state.alertRemaining = 0.f;
        }
        const MovementDefinition* move = characters_.movement(actor.body.id);
        if (!move) continue;
        const MovementDefinition definition = *move;
        if (state.walkRemaining > 0.f)
        {
            state.walkRemaining -= seconds;
            if (state.walkRemaining > 0.f) continue;
            const float overshoot = -state.walkRemaining;
            state.walkRemaining = 0.f;
            characters_.at(actor.instance).idle(state.direction);
            const AggroDefinition* aggroAfterWalk = characters_.aggro(actor.body.id);
            state.pause = state.aggro ? aggroStepPause(aggroAfterWalk) : standing(definition);
            state.elapsed = overshoot;
        }
        else
        {
            state.elapsed += seconds;
        }

        // Finish a step already in progress, then wait for the approaching player.
        if (actor.instance == waitingForPlayer)
        {
            state.elapsed = 0.f;
            continue;
        }
        const bool chaser = canChase(actor);
        if (chaser && player_ >= 0)
        {
            const Cell player = playerCell();
            const Cell here{ actor.x, actor.y };
            const AggroDefinition* aggro = characters_.aggro(actor.body.id);
            if (!state.aggro && spotsPlayer(here, player, aggro, state.direction))
            {
                Log::info("npc " + actor.instanceId + " spotted player at distance "
                    + std::to_string(manhattan(here, player))
                    + " facing " + state.direction);
                state.aggro = true;
                state.alertRemaining = (aggro && aggro->wait) ? *aggro->wait : 0.f;
                state.walkRemaining = 0.f;
                state.pause = 0.f;
                state.elapsed = 0.f;
                const Cell face = player - here;
                if (face != Cell{})
                {
                    state.direction = directionName(face);
                    characters_.at(actor.instance).idle(state.direction);
                }
                else
                    characters_.at(actor.instance).idle(state.direction);
                continue;
            }
            if (state.aggro && state.alertRemaining > 0.f)
            {
                state.walkRemaining = 0.f;
                state.pause = 0.f;
                state.elapsed = 0.f;
                const Cell face = player - here;
                if (face != Cell{})
                {
                    state.direction = directionName(face);
                    characters_.at(actor.instance).idle(state.direction);
                }
                else
                    characters_.at(actor.instance).idle(state.direction);
                continue;
            }
        }
        if (state.finished || state.elapsed < state.pause) continue;

        Cell destination{};
        std::size_t routeIndex = state.routeIndex;
        bool followRoute = false;
        const AggroDefinition* aggro = characters_.aggro(actor.body.id);
        if (chaser && player_ >= 0 && state.aggro)
        {
            const Cell player = playerCell();
            const Cell here{ actor.x, actor.y };
            const int dist = manhattan(here, player);
            if (dist == 0)
            {
                if (isEnemy(actor) && !contactGraceInstanceIds_.contains(actor.instanceId))
                    noteBattleContact(actor.instance, player, player, here);
                state.walkRemaining = 0.f;
                state.pause = aggroStepPause(aggro);
                state.elapsed = 0.f;
                characters_.at(actor.instance).idle(state.direction);
                continue;
            }
            const Cell step = chaseStep(here, player, actor.instance);
            if (step == Cell{})
            {
                // Ortho-adjacent: treat the blocked bump into the player as contact.
                const Cell delta = player - here;
                if (isEnemy(actor) && !contactGraceInstanceIds_.contains(actor.instanceId)
                    && manhattan(here, player) == 1
                    && std::abs(delta.x) + std::abs(delta.y) == 1)
                    noteBattleContact(actor.instance, player, player, here);
                state.walkRemaining = 0.f;
                state.pause = aggroStepPause(aggro);
                state.elapsed = 0.f;
                state.direction = directionName(delta);
                characters_.at(actor.instance).idle(state.direction);
                continue;
            }
            destination = here + step;
            if (destination == player)
            {
                if (isEnemy(actor) && !contactGraceInstanceIds_.contains(actor.instanceId))
                    noteBattleContact(actor.instance, player, player, here);
                state.walkRemaining = 0.f;
                state.pause = aggroStepPause(aggro);
                state.elapsed = 0.f;
                state.direction = directionName(step);
                characters_.at(actor.instance).idle(state.direction);
                continue;
            }
        }
        if (!state.aggro || destination == Cell{})
        {
            if (definition.radius)
            {
                const Cell here{actor.x, actor.y};
                Cell candidates[4];
                int count = 0;
                for (const Cell step : { Cell{0, -1}, Cell{0, 1}, Cell{-1, 0}, Cell{1, 0} })
                {
                    const Cell next = here + step;
                    if (manhattan(next, state.origin) > *definition.radius
                        || !standable(next, actor.instance) || !maps_.canStep(here, next)
                        || std::find(reserved.begin(), reserved.end(), next) != reserved.end()) continue;
                    candidates[count++] = next;
                }
                if (!count)
                {
                    state.walkRemaining = 0.f;
                    state.pause = state.aggro ? aggroStepPause(aggro) : standing(definition);
                    state.elapsed = 0.f;
                    characters_.at(actor.instance).idle(state.direction);
                    continue;
                }
                destination = candidates[std::uniform_int_distribution<int>(0, count - 1)(random_)];
            }
            else
            {
                std::size_t next = state.routeIndex + 1;
                if (next >= definition.route.size())
                {
                    if (!definition.loop)
                    {
                        Log::info("npc " + actor.instanceId + " finished route at " + std::to_string(actor.x) + "," + std::to_string(actor.y));
                        state.finished = true;
                        state.walkRemaining = 0.f;
                        characters_.at(actor.instance).idle(state.direction);
                        continue;
                    }
                    next = 0;
                }
                const MovementStep relative = definition.route[next];
                destination = state.origin + Cell{relative.x, relative.y};
                routeIndex = next;
                followRoute = true;
            }
        }
        const Cell from{actor.x, actor.y};
        const Cell step = destination - from;
        const bool held = std::find(reserved.begin(), reserved.end(), destination) != reserved.end();
        const bool passage = standable(destination, actor.instance) && maps_.canStep(from, destination);
        if (step == Cell{} || held || !passage)
        {
            const int distance = std::abs(step.x) + std::abs(step.y);
            const char* reason = "blocked";
            if (step == Cell{}) reason = "already there";
            else if (held) reason = "reserved by another npc";
            else if (destination.x < 0 || destination.y < 0 || destination.x >= maps_.current().width || destination.y >= maps_.current().height)
                reason = "outside the map";
            else if (!maps_.walkable(destination)) reason = "tile is blocked";
            else if (distance == 1 && !maps_.canStep(from, destination)) reason = "slope blocks the step";
            else if (distance != 1) reason = "step is blocked";
            else reason = "occupied";
            Log::warning("npc " + actor.instanceId + " stays at " + std::to_string(actor.x) + "," + std::to_string(actor.y)
                + " and does not enter " + std::to_string(destination.x) + "," + std::to_string(destination.y)
                + " because it is " + reason);
            state.walkRemaining = 0.f;
            state.pause = state.aggro ? aggroStepPause(aggro) : standing(definition);
            state.elapsed = 0.f;
            characters_.at(actor.instance).idle(state.direction);
            continue;
        }
        const auto facing = directionName(step);
        const Animation& animation = characters_.character(actor.body.id).animation("walk", facing);
        if (!(animation.fps > 0.f))
            maptool::fail(actor.body.id + " walk/" + facing + " fps must be positive");
        reserved.push_back(destination);
        PendingStep pending;
        pending.instance = actor.instance;
        pending.instanceId = actor.instanceId;
        pending.destination = destination;
        pending.direction = facing;
        const float moveSpeed = (state.aggro && aggro && aggro->speed)
            ? *aggro->speed
            : definition.speed;
        pending.cycle = 1.f / moveSpeed;
        pending.routeIndex = routeIndex;
        pending.followRoute = followRoute;
        steps.push_back(std::move(pending));
    }
    for (const PendingStep& step : steps)
    {
        characters_.at(step.instance).walk(step.direction);
        characters_.move(step.instance, step.destination.x, step.destination.y);
        const bool chasing = motions_.at(step.instanceId).aggro;
        Log::info("npc " + step.instanceId + " moved to " + std::to_string(step.destination.x) + "," + std::to_string(step.destination.y)
            + " facing " + step.direction
            + (chasing ? " chase" : (step.followRoute ? " route " + std::to_string(step.routeIndex) : " random")));
        auto& state = motions_.at(step.instanceId);
        state.departed = state.position;
        state.position = step.destination;
        state.direction = step.direction;
        state.walkDuration = step.cycle;
        state.walkRemaining = step.cycle;
        state.elapsed = 0.f;
        if (state.aggro)
        {
            state.pause = aggroStepPause(characters_.aggro(characters_.actor(step.instance).body.id));
            const auto& chased = characters_.actor(step.instance);
            if (isEnemy(chased) && player_ >= 0 && state.position == playerCell())
                noteBattleContact(step.instance, playerCell(), playerCell(), state.departed);
            continue;
        }
        if (!step.followRoute) continue;
        state.routeIndex = step.routeIndex;
        const MovementDefinition& definition = *characters_.movement(characters_.actor(step.instance).body.id);
        if (!definition.loop && step.routeIndex + 1 == definition.route.size()) state.finished = true;
    }
    scanHostileContact();
}

float CharacterService::standing(const MovementDefinition& definition)
{
    if (definition.wait) return *definition.wait;
    return std::uniform_real_distribution<float>(randomWaitMin, randomWaitMax)(random_);
}

bool CharacterService::slide(int instance, float& x, float& y, float& along) const
{
    if (instance < 0) return false;
    const auto& actor = characters_.actor(instance);
    if (glide_.active && glide_.duration > 0.f)
    {
        const Cell* from = instance == player_ ? &glide_.from : nullptr;
        for (const auto& follower : followers_)
            if (follower.instance == instance) from = &follower.from;
        if (from && *from != Cell{actor.x, actor.y})
        {
            along = std::clamp(glide_.elapsed / glide_.duration, 0.f, 1.f);
            x = from->x + (actor.x - from->x) * along;
            y = from->y + (actor.y - from->y) * along;
            return true;
        }
    }
    return slide(actor.instanceId, x, y, along);
}

bool CharacterService::slide(const std::string& instanceId, float& x, float& y, float& along) const
{
    const auto found = motions_.find(instanceId);
    if (found == motions_.end()) return false;
    const auto& state = found->second;
    if (!(state.walkRemaining > 0.f) || !(state.walkDuration > 0.f)) return false;
    along = 1.f - state.walkRemaining / state.walkDuration;
    if (along < 0.f) along = 0.f;
    if (along > 1.f) along = 1.f;
    x = state.departed.x + (state.position.x - state.departed.x) * along;
    y = state.departed.y + (state.position.y - state.departed.y) * along;
    return true;
}

bool CharacterService::standable(Cell cell, int ignoredInstance) const
{
    const auto& map = maps_.current();
    if (cell.x < 0 || cell.y < 0 || cell.x >= map.width || cell.y >= map.height) return false;
    if (!maps_.walkable(cell)) return false;
    return !occupied(cell, ignoredInstance);
}

bool CharacterService::occupied(Cell cell, int ignoredInstance) const
{
    for (const auto& actor : characters_.actors())
    {
        if (actor.instance == ignoredInstance || actor.x != cell.x || actor.y != cell.y) continue;
        if (actor.chapter != maps_.currentChapter() || actor.mapX != maps_.currentMapX() || actor.mapY != maps_.currentMapY())
            continue;
        if (actor.player || actor.collision) return true;
    }
    return false;
}
}
