#pragma once
#include "../manager/CharacterManager.hpp"
#include "../manager/MapManger.hpp"
#include <array>
#include <set>
#include <filesystem>
#include <map>
#include <optional>
#include <random>
#include <string>
#include <unordered_set>
#include <utility>
#include <vector>

namespace maptool
{
struct SaveRecord;

// Places characters. The map module does not know who stands on it.
class CharacterService
{
public:
    CharacterService(MapManger& maps, CharacterManager& characters);

    void placePlayer(const std::string& characterId, int chapter, Cell startMap);
    void restorePlayer(const SaveRecord& record);
    void adoptRestoredState(CharacterService&& prepared) noexcept;
    void enterMap();
    void setPlayerSpeed(float tilesPerSecond);
    enum class BoundaryMove { Walk, StayOnMap, ClickDestination };
    void advancePlayer(float seconds, Cell desired, BoundaryMove boundary = BoundaryMove::Walk);
    bool stepInStory(Cell step, float seconds);
    void clearPlayerInput();
    void arrive(Cell cell);
    void advanceNpcs(float seconds, int waitingForPlayer = -1);
    void syncStoryNpc(const std::string& id, Cell origin, ActorSpawn spawn, bool visible, bool allowAdjacent = false);
    void syncFollowers(const std::vector<std::string>& ids);
    bool isFollower(int instance) const noexcept;
    bool slide(int instance, float& x, float& y, float& along) const;
    bool slide(const std::string& instanceId, float& x, float& y, float& along) const;
    Cell playerCell() const;
    // While gliding, playerCell() already points to the next reserved tile.
    Cell lastLandedCell() const { return glide_.active ? glide_.from : playerCell(); }
    static Cell directionStep(const std::string& direction) noexcept;
    // The still NPC with a dialogue set that the player is standing next to and facing, or -1.
    int talkTarget() const;
    // Turns the NPC to face the player. Does nothing if they share a cell or the NPC has no idle pose for that direction.
    void faceTowardPlayer(int npc);
    // Turns the player to face an adjacent cell. No-op when not ortho-adjacent.
    void facePlayerToward(Cell target);
    bool playerGliding() const noexcept { return glide_.active; }
    void stopOnLanding() noexcept { glide_.stopOnLanding = true; }
    // Every dialogueSetId used by the placements, without repeats.
    std::vector<std::string> dialogueSetIds() const;
    bool standable(Cell cell, int ignoredInstance) const;
    // First step of a same-map path to a cell beside target. Uses MapManger::canStep, so objects and slope edges block NPCs.
    Cell chaseStep(Cell from, Cell target, int ignoredInstance) const;

    // Chase when character.json has aggro. Battle contact when isEnemy is true.
    static bool canChase(const CharacterManager::Actor& actor) noexcept;
    static bool isEnemy(const CharacterManager::Actor& actor) noexcept;
    // Seconds left for the discovery "!" above an NPC, or 0.
    float alertMarkRemaining(const std::string& instanceId) const noexcept;
    // After field movement: adjacent hostile, if any. Clears the pending trigger.
    struct FieldBattleContact
    {
        int enemyInstance = -1;
        Cell contact{};
        Cell ally{};
        Cell enemy{};
    };

    std::optional<FieldBattleContact> pollBattleContact();
    // Remove immediately. Only enemies with respawn disabled stay gone on map re-entry.
    void defeatHostile(const std::string& instanceId);
    const auto& defeatedHostiles() const noexcept { return defeatedHostiles_; }
    const auto& visitedTiles() const noexcept { return visitedTiles_; }
    const auto& visitedWorldMaps() const noexcept { return visitedWorldMaps_; }
    const auto& visitedPaths() const noexcept { return visitedPaths_; }
    const auto& defeatedOnMap() const noexcept { return defeatedOnMap_; }
    // Prevents immediate re-trigger against these enemies until the player separates.
    void grantContactGrace(const std::string& instanceId);
    void grantContactGrace(const std::vector<std::string>& instanceIds);

    int player() const noexcept { return player_; }
    void relocate(int instance, Cell cell);

private:
    struct PlacedActor
    {
        std::string instanceId;
        std::string characterId;
        Cell position;
        std::string direction;
        std::string state;
        bool collision = false;
        bool enabled = false;
        std::string interactionId;
        std::string dialogueSetId;
        std::vector<ActorPartyMember> party;
    };
    struct PlacedMap
    {
        int x = 0;
        int y = 0;
        std::vector<PlacedActor> actors;
    };
    struct PlacedChapter
    {
        bool traceFootsteps = false;
        Cell player;
        std::string direction;
        std::vector<PlacedMap> maps;
    };

    void noteLanding();
    void loadPlacements(int chapter, std::optional<Cell> startMap, const std::string& characterId);
    void spawnPlayer(const std::string& characterId, int chapter, Cell map, Cell tile, const std::string& direction);
    static std::map<int, PlacedChapter> parseText(const std::string& text, int chapter);
    struct NpcMovementState
    {
        Cell origin;
        Cell position;
        Cell departed;
        float elapsed = 0.f;
        float pause = 0.f;
        float walkRemaining = 0.f;
        float walkDuration = 0.f;
        std::size_t routeIndex = 0;
        bool finished = false;
        bool aggro = false;
        float alertRemaining = 0.f;
        std::string direction;
    };

    void validate(const std::map<int, PlacedChapter>& chapters, int chapter, std::optional<Cell> startMap, const std::string& characterId);
    int spawnNpc(const std::string& id, Cell origin, Cell position, const ActorSpawn& spawn);
    float standing(const MovementDefinition& definition);
    bool occupied(Cell cell, int ignoredInstance) const;
    bool beginPlayerStep(Cell step, BoundaryMove boundary, float duration = 0.f);
    void noteBattleContact(int enemyInstance, Cell contact, Cell ally, Cell enemy);
    void scanHostileContact();
    static int manhattan(Cell a, Cell b) noexcept;
    // radius: omnidirectional range. sight: facing line within distance. Default radius if neither.
    bool spotsPlayer(Cell from, Cell player, const AggroDefinition* aggro, const std::string& facing) const;
    // True when standing on the map edge that the step is facing out of.
    bool outwardBoundary(Cell cell, Cell step) const noexcept;

    struct Follower
    {
        int instance;
        Cell from;
    };
    void placeFollowers();
    void stepFollowers(Cell previous);
    void stopFollowers();
    std::vector<Follower> followers_;

    struct PlayerGlide
    {
        Cell from;
        Cell to;
        float elapsed = 0.f;
        float duration = 0.f;
        bool active = false;
        bool stopOnLanding = false;
    };

    MapManger& maps_;
    CharacterManager& characters_;
    std::map<int, PlacedChapter> chapters_;
    std::map<std::string, NpcMovementState> motions_;
    std::unordered_set<std::string> defeatedHostiles_;
    std::unordered_set<std::string> defeatedOnMap_;
    std::set<std::array<int, 3>> visitedWorldMaps_; // chapter, map X, map Y
    std::set<std::array<int, 4>> visitedTiles_; // World x,y then tile x,y within this chapter.
    std::vector<std::pair<Cell, Cell>> visitedPaths_;
    std::optional<FieldBattleContact> pendingContact_;
    // After leaving a contact battle, ignore these enemies until the player separates (manhattan > 1).
    std::unordered_set<std::string> contactGraceInstanceIds_;
    PlayerGlide glide_;
    Cell pending_{};
    Cell rejected_{};
    bool pendingSet_ = false;
    bool rejectedSet_ = false;
    float speed_ = 0.f;
    std::mt19937 random_;
    int player_ = -1;
};
}
