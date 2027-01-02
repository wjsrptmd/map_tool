#pragma once
#include "../model/PartyMember.hpp"
#include "../model/Inventory.hpp"
#include "../model/Character.hpp"
#include "../battle/BattleTypes.hpp"
#include "../manager/MapManger.hpp"
#include <array>
#include <filesystem>
#include <optional>
#include <set>
#include <string>
#include <utility>
#include <vector>

namespace maptool
{
class CharacterManager;
class ObjectManager;

struct StoryStep
{
	std::string id;
	int option = -1;
};

struct StoryProgress
{
	std::vector<StoryStep> history;
	std::vector<std::pair<std::string, std::string>> allocations;
	std::string objective;
};

using StoryColor = std::array<std::uint8_t, 4>;

struct Atmosphere
{
	StoryColor top{}, bottom{}, color{};
	StoryColor artTint{}, battleTint{};
	bool afterBlack = false;
	int count = 0;
	float dx = 0.f, dy = 0.f, sway = 0.f, size = 2.f;
	bool glint = false;
};

struct StoryCard
{
	std::string heading, title, footer;
	Atmosphere backdrop;
	StoryColor accent{255, 212, 125, 255}, ink{255, 246, 213, 255};
	float fade = .6f;
};

struct StoryAction
{
	enum class Kind { Wait, Face, Move, Pose, Hop, Sound, Audio, Camera, Screen, Approach, Light, Fracture };
	// One route per battle enemy. Both endpoints are relative to the player's feet.
	struct Entrance
	{
		Cell start, stop;
		float delay = 0.f;
		std::string character;
	};
	std::vector<Entrance> entrances;
	float travel = 0.f;
	Kind kind = Kind::Wait;
	std::string actor;
	std::string direction;
	std::string target;
	std::optional<Cell> to;
	bool returnToOrigin = false;
	std::string state;
	std::string cue;
	float seconds = 0.f;
	float height = 0.f;
	float zoom = 1.f;
	Cell offset{};
	StoryColor color{};
	std::optional<StoryColor> from;
	// Offsets use unscaled sprite pixels. Illustration strokes use original image pixels.
	Cell targetOffset{};
	bool absorb = false;
	struct Stroke
	{
		std::vector<Cell> path;
		StoryColor ink;
		bool incoming = false;
	};
	std::vector<Stroke> strokes;
	std::string source;
};

struct StoryLine
{
	std::string speaker;
	std::string text;
	std::string when;
	std::string unless;
	std::string effect;
	std::filesystem::path illustration;
	std::optional<StoryAction> action;
	std::optional<StoryCard> card;
};

struct StoryPoint
{
	Cell map;
	Cell tile;
};

struct StoryShop
{
	std::string title, greeting, merchant;
	std::vector<ShopOffer> stock;
};

struct StoryChest
{
	std::string instance;
	Pickup reward;
};

struct StoryEvent
{
	std::optional<StoryShop> shop;
	std::optional<Cell> interactFrom; // Fixed approach tile, e.g. the public side of a counter.
	std::vector<Cell> displacedTiles; // Old floor positions covered by a new fixture.
	std::optional<StoryChest> chest;
	std::optional<Cell> signOffset; // World pixels from the interaction point to its label.
	std::optional<Atmosphere> atmosphere;
	std::string id;
	std::vector<std::string> after;
	std::vector<std::string> until;
	bool repeat = false;
	bool automatic = false;
	bool historyOnly = false; // Retired steps can still appear in an older save.
	bool immediate = false; // Start on the same frame a prerequisite finishes.
	bool onEnter = false;
	// Ground-only areas use inclusive tile bounds and have no interaction marker.
	struct EntryArea
	{
		Cell first, last;
		bool contains(Cell tile) const
		{
			return first.x <= tile.x && tile.x <= last.x && first.y <= tile.y && tile.y <= last.y;
		}
	};
	std::optional<EntryArea> enterArea;
	bool waitHere = false;
	Cell boundaryStep{};
	bool wholeEdge = false;
	std::string requiresFollower; // Boundary lines play only when this companion is absent.
	bool boundary() const { return boundaryStep != Cell{}; }
	// Clickable area in sprite pixels relative to the interaction tile.
	std::optional<std::array<int, 4>> hit;
	std::optional<std::array<int, 4>> signHit; // Physical sign relative to the door's foot.
	// Optional clockwise outline in the same local pixel coordinates as hit.
	std::vector<Cell> hitPolygon;
	// Optional visual selection, independent of the approach tile and click area.
	struct Focus
	{
		std::string object;
		std::string part;
		std::vector<Cell> path;
	};
	std::optional<Focus> focus;
	bool insideHitPolygon(float x, float y) const;
	std::string doorFacing;
	// Native pixel offset from the projected floor cell to the painted doorway.
	std::optional<Cell> thresholdOffset;
	struct Stairs
	{
		Cell base;
		std::string stepSound;
		Cell topOffset; // Sprite pixels from the elevated tile center to the landing.
		Cell baseOffset{}; // From the floor tile center to the foot of the stairs.
	};
	std::optional<Stairs> stairs;
	bool stepOn = false; // Floor exits accept arrival from any direction.
	std::optional<Animation> disguise;
	bool door() const { return !doorFacing.empty(); }
	StoryPoint point;
	std::string label;
	std::string sound;
	std::string actor;
	std::vector<StoryLine> lines;
	std::array<std::string, 2> options;
	std::string battle;
	bool replay = false;
	std::optional<StoryPoint> destination;
	std::string objective;
	std::string item;
	int itemOption = -1;
	std::string grantedItem(int option) const { return itemOption < 0 || itemOption == option ? item : std::string{}; }
	bool hasChoice() const { return !options[0].empty(); }
	std::string growthMember;
	std::string learnSkill;
	std::string growthUnless;
	int points = 0;
	bool unlockHeart = false;
	std::string join;
	std::string invite;
	bool depart = false;
	bool rest = false;

	std::string actorInstanceId() const { return "story:" + id; }
};

struct StoryBattle
{
	std::string arena;
	int fieldRadius = 0;
	float zoom = 1.f;
	std::vector<std::string> enemies;
	std::map<std::string, BattleStats> enemyCombat;
	std::vector<std::string> allies;
	BattleOpening opening;
	std::vector<StoryLine> cast;
	std::vector<StoryLine> afterCast;
	std::vector<StoryLine> victory;
	std::vector<StoryLine> retry{ StoryLine{ .text = "story.retry" } }; // An explicit empty list skips the prompt.
};

struct StoryScene
{
	struct Extra
	{
		std::string actor;
		Cell tile;
		std::string direction;
	};
	Cell map;
	std::string when;
	std::string unless;
	std::array<std::uint8_t, 4> tint{};
	std::optional<Atmosphere> atmosphere;
	std::vector<Extra> extras;
	std::map<std::string, std::string> tiles;
	std::string journal;
	std::string backdrop;
};

// Only committed decisions are persisted. Derive inventory, flags and roster by replaying them.
struct StoryState
{
	StoryProgress progress;
	std::set<std::string> flags;
	std::vector<std::string> items;
	std::vector<std::string> temporary;
	std::vector<std::string> invited;
	std::vector<PartyMember> party;

	bool available(const StoryEvent& event) const;
	bool visible(const StoryLine& line) const;
	bool allocate(const std::string& member, const std::string& stat);
};

class Story
{
public:
	void load(const MapManger& maps, const ObjectManager& objects, CharacterManager& characters, const std::vector<PartyMember>& starting);
	bool enabled() const { return !events.empty(); }
	void commit(StoryState& state, const StoryEvent& event, int option = -1) const;
	StoryState restoreHistory(const StoryProgress& progress, Cell savedMap) const;
	const PartyMember& profile(const std::string& id) const;
	std::vector<StoryEvent> events;
	std::vector<StoryScene> scenes;
	std::map<std::string, StoryBattle> battles;
	StoryState initial;
	bool explicitExits = false;
	bool partyFollows = false;
	bool worldFallback = false;
private:
	Cell startMap_;
	void loadVisuals(const std::filesystem::path& path, const MapManger& maps, const std::set<std::string>& flags);
	std::map<std::string, PartyMember> profiles_;
};
}
