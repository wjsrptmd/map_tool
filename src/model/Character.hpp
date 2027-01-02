#pragma once
#include <filesystem>
#include <map>
#include <optional>
#include <string>
#include <vector>

namespace maptool
{
struct CharacterAnchor
{
    float x = 0.f;
    float y = 0.f;
};

struct IdlePlayback
{
    struct Range
    {
        int first, last;
        int size() const { return last - first + 1; }
    };

    float waitSeconds = 0.f;
    Range waitFrames{};
    std::vector<Range> motion;
    int motionFrames = 0;

    int frame(float elapsed, float fps) const;
};

struct IdleBlink
{
    int x = 0, y = 0, width = 0, height = 0;
    int open = 0, half = 0, closed = 0;
    float periodSeconds = 0.f;
    float duration = 0.f;
    std::vector<float> starts;

    int frame(float elapsed) const;
};

struct EquipmentLayer
{
    std::string item;
    std::filesystem::path image;
    bool tint = false;
    bool operator==(const EquipmentLayer&) const = default;
};

struct EquipmentPortrait
{
    std::string item;
    std::filesystem::path inventory, dialogue;
    // Keep this many rows of the expression frame, starting from the top.
    int expressionHeight = 0;
};

struct Animation
{
    std::filesystem::path image;
    int frames = 0;
    float fps = 0.f;
    bool loop = false;
    std::vector<CharacterAnchor> frameAnchors;
    std::optional<IdlePlayback> idlePlayback;
    std::optional<IdleBlink> blink;
    int releaseFrame = -1; // Optional authored spell release, counted from zero.

    // The same source sheet can be shared by different actors and poses.
    std::string equipmentKey;
    std::vector<EquipmentLayer> equipment;

    CharacterAnchor anchorForFrame(int frame, CharacterAnchor fallback) const
    {
        return frameAnchors.empty() ? fallback : frameAnchors.at(frame);
    }
};

int animationFrame(const Animation& animation, float elapsed);

struct MovementStep
{
    int x = 0;
    int y = 0;
};

// Shared automatic-movement rule loaded from character.json. Timers stay on each NPC.
struct MovementDefinition
{
    float speed = 0.f;
    std::optional<float> wait;
    std::vector<MovementStep> route;
    std::optional<int> radius;
    bool loop = false;
};

// Presence enables chase. radius and sight are mutually exclusive spotting modes.
struct AggroDefinition
{
    std::optional<float> speed;
    std::optional<float> wait;
    std::optional<float> stepWait;
    std::optional<int> radius;
    std::optional<int> sight;
};

enum class DialogueFacing { Player, Fixed, Temporary };

// A character definition plus the pose of one character on the map.
class Character
{
public:
    std::string id;
    std::string name;
    CharacterAnchor anchor;
    float collisionRadius = 0.f;
    std::string defaultState;
    std::string defaultDirection;
    DialogueFacing dialogueFacing = DialogueFacing::Player;
    std::map<std::string, std::map<std::string, Animation>> animations;
    std::vector<EquipmentPortrait> equipmentPortraits;
    std::optional<MovementDefinition> movement;
    std::optional<AggroDefinition> aggro;
    bool isEnemy = false;
    bool respawnOnMapReentry = true;
    std::optional<int> battleRadius;
    std::string state;
    std::string direction;
    float elapsed = 0.f;

    const Animation& animation(const std::string& state, const std::string& direction) const;
    const Animation* findAnimation(const std::string& state, const std::string& direction) const noexcept;
    void pose(const std::string& state, const std::string& direction);
    void walk(const std::string& direction);
    void idle(const std::string& direction);
    void advance(float seconds);
    int frame() const;
};
}
