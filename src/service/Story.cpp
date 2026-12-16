#include "Story.hpp"
#include "../battle/BattleMapPool.hpp"
#include "../manager/CharacterManager.hpp"
#include "../util/Log.hpp"
#include <nlohmann/json.hpp>
#include <algorithm>
#include <fstream>

namespace maptool
{
namespace
{
using nlohmann::json;
using Ids = std::vector<std::string>;

Cell cell(const json& pair)
{
	if (!pair.is_array() || pair.size() != 2 || !pair[0].is_number_integer() || !pair[1].is_number_integer())
		fail("expected [x,y]");
	return { pair[0].get<int>(), pair[1].get<int>() };
}

StoryPoint readPoint(const json& row, const MapManger& maps)
{
	const StoryPoint point{ cell(row.at("map")), cell(row.at("at")) };
	for (const auto step : { Cell{1,0}, Cell{-1,0}, Cell{0,1}, Cell{0,-1} })
		if (maps.canStepOnMap(point.map.x, point.map.y, point.tile + step, point.tile))
			return point;
	fail("unreachable story point " + row.at("map").dump() + " " + row.at("at").dump());
}

std::vector<StoryLine> lines(const json& rows)
{
	std::vector<StoryLine> result;
	for (const auto& row : rows)
		result.push_back({ row.value("speaker", ""), row.at("text").get<std::string>(),
			row.value("when", ""), row.value("unless", "") });
	return result;
}
}

bool StoryState::available(const StoryEvent& e) const
{
	const auto done = [&](const auto& id) { return flags.contains(id); };
	return (e.repeat || !done(e.id)) && std::all_of(e.after.begin(), e.after.end(), done)
		&& std::none_of(e.until.begin(), e.until.end(), done);
}

bool StoryState::visible(const StoryLine& line) const
{
	return (line.when.empty() || flags.contains(line.when))
		&& (line.unless.empty() || !flags.contains(line.unless));
}

const PartyMember& Story::profile(const std::string& id) const
{
	const auto it = profiles_.find(id);
	if (it == profiles_.end()) fail("unknown story member " + id);
	return it->second;
}

void Story::load(const MapManger& maps, CharacterManager& characters, const std::vector<PartyMember>& starting)
{
	*this = Story{};
	initial.party = starting;
	startMap_ = { maps.currentMapX(), maps.currentMapY() };
	const auto file = projectDirectory() / "maps" / "world" /
		("chapter" + std::to_string(maps.currentChapter())) / "story.json";
	if (!std::filesystem::exists(file)) return;
	std::string context;
	try
	{
		std::ifstream input(file);
		const auto data = json::parse(input);
		if (data.at("version") != 1) fail("unsupported story version");
		explicitExits = data.value("explicitExits", false);
		const auto add = [&](const PartyMember& member) {
			characters.character(member.id);
			if (!profiles_.emplace(member.id, member).second) fail("duplicate member " + member.id);
		};
		for (const auto& member : starting) add(member);
		if (data.contains("companions"))
			for (const auto& member : readPartyMembers(data.at("companions"), "companions")) add(member);
		if (data.contains("battles"))
		{
			BattleMapPool pool;
			for (const auto& [id, row] : data.at("battles").items())
			{
				context = "battle " + id;
				auto& b = battles[id];
				b.arena = row.at("arena").get<std::string>();
				b.allies = row.at("allies").get<Ids>();
				b.enemies = row.at("enemies").get<Ids>();
				const auto& arena = pool.map(b.arena);
				if (b.allies.empty() || b.enemies.empty() || b.allies.size() > arena.playerSpawns.size()
					|| b.enemies.size() > arena.enemySpawns.size()) fail("invalid spawn count");
				for (const auto& ally : b.allies) profile(ally);
				for (const auto& enemy : b.enemies) characters.character(enemy);
				b.victory = lines(row.value("victory", json::array()));
			}
		}
		std::set<std::string> flags;
		for (const auto& row : data.at("events"))
		{
			auto& e = events.emplace_back();
			e.id = row.at("id").get<std::string>();
			context = "event " + e.id;
			if (e.id.empty() || !flags.insert(e.id).second) fail("empty or duplicate id");
			e.after = row.value("after", Ids{});
			e.until = row.value("until", Ids{});
			e.repeat = row.value("repeat", false);
			const auto trigger = row.value("trigger", "interact");
			e.automatic = trigger == "auto";
			e.onEnter = trigger == "area";
			if (!e.automatic && !e.onEnter && trigger != "interact") fail("unknown trigger");
			e.point.map = cell(row.at("map"));
			if (!e.automatic)
			{
				e.point = readPoint(row, maps);
				e.label = row.at("label").get<std::string>();
				e.actor = row.value("actor", "");
				if (!e.actor.empty()) characters.character(e.actor);
			}
			e.lines = lines(row.value("lines", json::array()));
			if (row.contains("to")) e.destination = readPoint(row.at("to"), maps);
			e.battle = row.value("battle", "");
			e.replay = row.value("replay", false);
			if (!e.battle.empty() && !battles.contains(e.battle)) fail("unknown battle " + e.battle);
			e.objective = row.value("objective", "");
			e.item = row.value("item", "");
			e.join = row.value("join", "");
			e.invite = row.value("invite", "");
			e.depart = row.value("depart", false);
			e.rest = row.value("rest", false);
			if (!e.join.empty()) profile(e.join);
			if (!e.invite.empty())
			{
				profile(e.invite);
				if (row.at("options").size() != 2 || e.lines.empty()) fail("invitation needs dialogue and two options");
				e.options = row.at("options").get<std::array<std::string, 2>>();
				if (!flags.insert(e.id + ".yes").second || !flags.insert(e.id + ".no").second)
					fail("duplicate invitation flag");
			}
			if (e.repeat && (e.automatic || e.onEnter || !e.join.empty() || !e.invite.empty() || e.depart
				|| !e.item.empty() || !e.objective.empty() || (!e.battle.empty() && !e.replay)))
				fail("repeatable interactions cannot advance the story");
		}
		for (const auto& e : events)
		{
			context = "event " + e.id;
			for (const auto& id : e.after) if (!flags.contains(id)) fail("unknown prerequisite " + id);
			for (const auto& id : e.until) if (!flags.contains(id)) fail("unknown exclusion " + id);
		}
		for (const auto& row : data.value("scenes", json::array()))
		{
			context = "scene " + std::to_string(scenes.size());
			auto& scene = scenes.emplace_back();
			scene.map = cell(row.at("map"));
			scene.when = row.value("when", "");
			scene.unless = row.value("unless", "");
			for (const auto& flag : { scene.when, scene.unless })
				if (!flag.empty() && !flags.contains(flag)) fail("unknown condition " + flag);
			if (row.contains("tint"))
			{
				const auto& tint = row.at("tint");
				if (!tint.is_array() || tint.size() != 4) fail("expected RGBA");
				for (int i = 0; i < 4; ++i)
				{
					if (!tint[i].is_number_integer() || tint[i] < 0 || tint[i] > 255) fail("invalid tint");
					scene.tint[i] = tint[i].get<std::uint8_t>();
				}
			}
			for (const auto& extra : row.value("actors", json::array()))
			{
				auto& person = scene.extras.emplace_back();
				person.actor = extra.at("actor").get<std::string>();
				person.direction = extra.value("direction", "down");
				person.tile = cell(extra.at("at"));
				characters.character(person.actor).animation("idle", person.direction);
			}
		}
		Log::info("story loaded " + std::to_string(events.size()) + " events");
	}
	catch (const std::exception& ex) { fail(file.generic_string() + " " + context + ": " + ex.what()); }
}

void Story::commit(StoryState& state, const StoryEvent& e, int option) const
{
	if (!state.available(e) || (e.invite.empty() ? option != -1 : option != 0 && option != 1))
		fail("invalid story step " + e.id);
	if (e.repeat) return;
	auto& party = state.party;
	if (!e.battle.empty() && !e.replay)
	{
		const auto& allies = battles.at(e.battle).allies;
		if (!std::equal(allies.begin(), allies.end(), party.begin(), party.end(),
			[](const auto& id, const auto& member) { return id == member.id; }))
			fail("incorrect participants for " + e.id);
	}
	state.progress.history.push_back({ e.id, option });
	state.flags.insert(e.id);
	if (!e.objective.empty()) state.progress.objective = e.objective;
	if (!e.item.empty()) state.items.push_back(e.item);
	if (!e.join.empty() && std::none_of(party.begin(), party.end(), [&](const auto& m) { return m.id == e.join; }))
	{
		party.push_back(profile(e.join));
		state.temporary.push_back(e.join);
	}
	if (!e.invite.empty())
	{
		state.flags.insert(e.id + (option == 0 ? ".yes" : ".no"));
		if (option == 0) state.invited.push_back(e.invite);
	}
	if (e.depart)
	{
		std::erase_if(party, [&](const PartyMember& m) {
			return std::find(state.temporary.begin(), state.temporary.end(), m.id) != state.temporary.end()
				&& std::find(state.invited.begin(), state.invited.end(), m.id) == state.invited.end();
		});
		state.temporary.clear();
	}
	if (e.rest)
		for (auto& m : party) { m.hp = m.maxHp; m.mp = m.maxMp; }
}

StoryState Story::restore(const StoryProgress& progress, Cell savedMap) const
{
	auto result = initial;
	Cell current = startMap_;
	// Repeatable travel does not add history entries. Follow its open links between recorded events.
	const auto checkRoute = [&](Cell target) {
		if (!explicitExits || target == current) return;
		std::vector<Cell> reached{ current };
		for (std::size_t i = 0; i < reached.size(); ++i)
			for (const auto& e : events)
			{
				if (!e.repeat || !e.destination || e.point.map != reached[i] || !result.available(e)) continue;
				const auto next = e.destination->map;
				if (next == target) return;
				if (std::find(reached.begin(), reached.end(), next) == reached.end()) reached.push_back(next);
			}
		fail("saved map is not reachable at this story step");
	};
	for (const auto& step : progress.history)
	{
		const auto it = std::find_if(events.begin(), events.end(), [&](const auto& e) { return e.id == step.id; });
		if (it == events.end() || it->repeat) fail("unknown saved story event " + step.id);
		checkRoute(it->point.map);
		commit(result, *it, step.option);
		current = it->destination ? it->destination->map : it->point.map;
	}
	checkRoute(savedMap);
	if (result.progress.objective != progress.objective) fail("inconsistent saved story objective");
	return result;
}
}
