#pragma once
#include "../manager/CharacterManager.hpp"
#include "../manager/MapManger.hpp"
#include <filesystem>
#include <map>
#include <random>
#include <string>
#include <vector>

namespace maptool
{
// Places characters. The map module does not know who stands on it.
class CharacterService
{
public:
    CharacterService(MapManger& maps, CharacterManager& characters);

    void placePlayer(const std::string& characterId, int chapter, Cell startMap);
    void enterMap();
    void setPlayerSpeed(float tilesPerSecond);
    void movePlayer(Cell step);
    void advancePlayer(float seconds, Cell desired);
    void clearPlayerInput();
    void stopPlayer();
    void arrive(Cell cell);
    void advanceNpcs(float seconds);
    bool slide(int instance, float& x, float& y, float& along) const;
    bool slide(const std::string& instanceId, float& x, float& y, float& along) const;
    Cell playerCell() const;
    // The still NPC with a dialogue set that the player is standing next to and facing, or -1.
    int talkTarget() const;
    // Every dialogueSetId used by the placements, without repeats.
    std::vector<std::string> dialogueSetIds() const;
    void validatePlacement(const std::string& text, const std::string& label, int chapter, Cell startMap, const std::string& characterId);
    bool standable(Cell cell, int ignoredInstance) const;

    struct NpcCourse
    {
        Cell origin;
        Cell position;
        std::size_t routeIndex = 0;
        bool finished = false;
    };
    bool npcCourse(const std::string& instanceId, NpcCourse& course) const;

    int player() const noexcept { return player_; }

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
    };
    struct PlacedMap
    {
        int x = 0;
        int y = 0;
        std::vector<PlacedActor> actors;
    };
    struct PlacedChapter
    {
        Cell player;
        std::string direction;
        std::vector<PlacedMap> maps;
    };

    std::map<int, PlacedChapter> readPlacements(const std::string& text, const std::filesystem::path& file, int chapter, Cell startMap, const std::string& characterId);
    static std::map<int, PlacedChapter> parseText(const std::string& text);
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
        std::string direction;
    };

    void validate(const std::map<int, PlacedChapter>& chapters, int chapter, Cell startMap, const std::string& characterId);
    float standing(const MovementDefinition& definition);
    bool occupied(Cell cell, int ignoredInstance) const;
    bool beginPlayerStep(Cell step);

    struct PlayerGlide
    {
        Cell from;
        Cell to;
        float elapsed = 0.f;
        float duration = 0.f;
        bool active = false;
    };

    MapManger& maps_;
    CharacterManager& characters_;
    std::map<int, PlacedChapter> chapters_;
    std::map<std::string, NpcMovementState> motions_;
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
