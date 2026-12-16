#pragma once
#include "../model/PartyMember.hpp"
#include "../manager/MapManger.hpp"
#include <array>
#include <set>
#include <string>
#include <vector>

namespace maptool
{
class CharacterManager;

struct StoryStep
{
	std::string id;
	int option = -1;
};

struct StoryProgress
{
	std::vector<StoryStep> history;
	std::string objective;
};

struct StoryLine
{
	std::string speaker;
	std::string text;
	std::string when;
	std::string unless;
};

struct StoryPoint
{
	Cell map;
	Cell tile;
};

struct StoryEvent
{
	std::string id;
	std::vector<std::string> after;
	std::vector<std::string> until;
	bool repeat = false;
	bool automatic = false;
	bool onEnter = false;
	StoryPoint point;
	std::string label;
	std::string actor;
	std::vector<StoryLine> lines;
	std::array<std::string, 2> options;
	std::string battle;
	bool replay = false;
	std::optional<StoryPoint> destination;
	std::string objective;
	std::string item;
	std::string join;
	std::string invite;
	bool depart = false;
	bool rest = false;
};

struct StoryBattle
{
	std::string arena;
	std::vector<std::string> enemies;
	std::vector<std::string> allies;
	std::vector<StoryLine> victory;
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
	std::vector<Extra> extras;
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
};

class Story
{
public:
	void load(const MapManger& maps, CharacterManager& characters, const std::vector<PartyMember>& starting);
	bool enabled() const { return !events.empty(); }
	void commit(StoryState& state, const StoryEvent& event, int option = -1) const;
	StoryState restore(const StoryProgress& progress, Cell savedMap) const;
	const PartyMember& profile(const std::string& id) const;
	std::vector<StoryEvent> events;
	std::vector<StoryScene> scenes;
	std::map<std::string, StoryBattle> battles;
	StoryState initial;
	bool explicitExits = false;
private:
	Cell startMap_;
	std::map<std::string, PartyMember> profiles_;
};
}
