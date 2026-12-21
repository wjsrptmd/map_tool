#include "Story.hpp"
#include "../battle/BattleMapPool.hpp"
#include "../battle/BattleSkills.hpp"
#include "../manager/CharacterManager.hpp"
#include "../util/Log.hpp"
#include <nlohmann/json.hpp>
#include <algorithm>
#include <fstream>
#include <limits>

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

StoryPoint readPoint(const json& row, const MapManger& maps, bool edgeAnchor = false)
{
	const StoryPoint point{ cell(row.at("map")), cell(row.at("at")) };
	// A whole-edge anchor establishes alignment, even if an object occupies that tile.
	if (edgeAnchor) return point;
	for (const auto step : { Cell{1,0}, Cell{-1,0}, Cell{0,1}, Cell{0,-1} })
		if (maps.canStepOnMap(point.map.x, point.map.y, point.tile + step, point.tile))
			return point;
	fail("unreachable story point " + row.at("map").dump() + " " + row.at("at").dump());
}

std::vector<StoryLine> lines(const json& rows)
{
	if (!rows.is_array()) fail("dialogue lines must be an array");
	std::vector<StoryLine> result;
	for (const auto& row : rows)
		result.push_back({ row.value("speaker", ""), row.at("text").get<std::string>(),
			row.value("when", ""), row.value("unless", ""), row.value("effect", ""),
			row.value("illustration", "") });
	return result;
}
}

bool StoryEvent::insideHitPolygon(float x, float y) const
{
	// With screen Y increasing downwards, the interior lies to the right of every edge.
	for (std::size_t i = 0; i < hitPolygon.size(); ++i)
	{
		const auto a = hitPolygon[i];
		const auto b = hitPolygon[(i + 1) % hitPolygon.size()];
		if ((double(b.x) - a.x) * (double(y) - a.y) < (double(b.y) - a.y) * (double(x) - a.x)) return false;
	}
	return true;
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

bool StoryState::allocate(const std::string& member, const std::string& stat)
{
	const auto it = std::find_if(party.begin(), party.end(), [&](const auto& m) { return m.id == member; });
	if (it == party.end() || !it->profile || it->points <= 0) return false;
	int* value = nullptr;
	if (stat == "str") value = &it->strength;
	else if (stat == "agi") value = &it->agility;
	else if (stat == "vit") value = &it->vitality;
	else if (stat == "end") value = &it->endurance;
	else if (stat == "int") value = &it->intelligence;
	else if (stat == "wil") value = &it->willpower;
	else if (stat == "heart" && it->heartUnlocked) value = &it->heart;
	if (!value || *value == (std::numeric_limits<int>::max)()) return false;
	progress.allocations.emplace_back(member, stat);
	++*value;
	--it->points;
	return true;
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
		partyFollows = data.value("partyFollows", false);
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
				b.zoom = row.value("zoom", 1.f);
				if (b.zoom < .5f || b.zoom > 3.f) fail("invalid story battle zoom");
				b.allies = row.at("allies").get<Ids>();
				b.enemies = row.at("enemies").get<Ids>();
				const auto& arena = pool.map(b.arena);
				if (b.allies.empty() || b.enemies.empty() || b.allies.size() > arena.playerSpawns.size()
					|| b.enemies.size() > arena.enemySpawns.size()) fail("invalid spawn count");
				for (const auto& ally : b.allies) profile(ally);
				for (const auto& enemy : b.enemies) characters.character(enemy);
				if (row.contains("opening"))
				{
					const auto& opening = row.at("opening");
					auto& o = b.opening;
					o.actor = opening.at("actor").get<std::string>();
					o.skill = opening.at("skill").get<std::string>();
					o.replacement = opening.value("replacement", "");
					o.hint = opening.at("hint").get<std::string>();
					const auto* skill = findSkillDefinition(o.skill);
					if (!skill || std::count(b.allies.begin(), b.allies.end(), o.actor) != 1)
						fail("invalid opening actor or skill");
					if (!o.replacement.empty())
					{
						const auto* next = findSkillDefinition(o.replacement);
						if (!next || next->target != skill->target || next->range < skill->range
							|| next->cost > skill->cost || next->id == skill->id)
							fail("incompatible opening replacement");
					}
					b.cast = lines(opening.value("cast", json::array()));
					b.afterCast = lines(opening.value("afterCast", json::array()));
				}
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
			e.wholeEdge = row.value("wholeEdge", false);
			if (e.wholeEdge && trigger != "boundary") fail("wholeEdge requires a boundary");
			e.stepOn = row.value("stepOn", false);
			if (e.stepOn && trigger != "door") fail("stepOn requires a door");
			e.automatic = trigger == "auto";
			e.onEnter = trigger == "area";
			if (!e.automatic && !e.onEnter && trigger != "interact" && trigger != "door" && trigger != "boundary") fail("unknown trigger");
			e.point.map = cell(row.at("map"));
			if (!e.automatic)
			{
				e.point = readPoint(row, maps, e.wholeEdge);
				if (trigger != "boundary") e.label = row.at("label").get<std::string>();
				e.actor = row.value("actor", "");
				if (!e.actor.empty()) characters.character(e.actor);
			}
			e.lines = lines(row.value("lines", json::array()));
			if (row.contains("to")) e.destination = readPoint(row.at("to"), maps, e.wholeEdge);
			if (row.contains("hit"))
			{
				const auto& hit = row.at("hit");
				if (!hit.is_array() || hit.size() != 4 || e.automatic || e.onEnter) fail("invalid interaction rectangle");
				const auto rect = hit.get<std::array<int, 4>>();
				if (rect[2] <= 0 || rect[3] <= 0) fail("empty interaction rectangle");
				e.hit = rect;
			}
			if (row.contains("focus"))
			{
				const auto& data = row.at("focus");
				auto& focus = e.focus.emplace();
				focus.object = data.at("object").get<std::string>();
				focus.part = data.value("part", "");
				if (!e.hit || focus.object.empty()) fail("focus requires an object and hit rectangle");
				if (data.contains("path"))
				{
					const auto& path = data.at("path");
					if (!path.is_array() || path.size() < 3) fail("focus path needs at least three points");
					for (const auto& vertex : path) focus.path.push_back(cell(vertex));
				}
			}
			if (row.contains("hitPolygon"))
			{
				const auto& outline = row.at("hitPolygon");
				if (trigger != "door" || !e.hit || !outline.is_array() || outline.size() < 3)
					fail("hitPolygon needs a door, hit rectangle and at least three points");
				const auto [left, top, width, height] = *e.hit;
				for (const auto& vertex : outline)
				{
					const auto p = cell(vertex);
					if (p.x < left || p.y < top || p.x > double(left) + width || p.y > double(top) + height)
						fail("hitPolygon vertex outside hit rectangle");
					e.hitPolygon.push_back(p);
				}
				double area = 0;
				auto previous = e.hitPolygon.back();
				for (const auto p : e.hitPolygon)
				{
					if (previous == p || !e.insideHitPolygon(float(p.x), float(p.y)))
						fail("hitPolygon must be convex and clockwise");
					area += double(previous.x) * p.y - double(previous.y) * p.x;
					previous = p;
				}
				if (area <= 0) fail("empty hitPolygon");
			}
			if (trigger == "door")
			{
				e.doorFacing = row.at("facing").get<std::string>();
				if (e.doorFacing != "up" && e.doorFacing != "down" && e.doorFacing != "left" && e.doorFacing != "right")
					fail("invalid arrival direction");
				if (!e.repeat || !e.destination || !e.hit || !e.lines.empty() || !e.actor.empty() || row.contains("battle"))
					fail("a door needs a repeatable, unoccupied threshold and destination");
			}
			if (row.contains("thresholdOffset"))
			{
				if (!e.door() || e.stepOn || e.hitPolygon.empty())
					fail("thresholdOffset requires a door with a step outline");
				e.thresholdOffset = cell(row.at("thresholdOffset"));
			}
			if (row.contains("stairs"))
			{
				if (!e.stepOn || e.hitPolygon.empty()) fail("stairs require a step-on door with a footprint");
				const auto& stairs = row.at("stairs");
				const auto base = cell(stairs.at("base"));
				const auto top = e.point.tile;
				if (base.x != top.x || base.y <= top.y) fail("invalid staircase below door");
				for (int y = base.y; y > top.y; --y)
					if (!maps.canStepOnMap(e.point.map.x, e.point.map.y, {base.x, y}, {base.x, y - 1}))
						fail("blocked staircase");
				e.stairs = StoryEvent::Stairs{base, stairs.value("stepSound", ""), cell(stairs.at("topOffset"))};
			}
			if (row.contains("disguise"))
			{
				const auto& data = row.at("disguise");
				const std::filesystem::path sprite(data.at("image").get<std::string>());
				auto& pose = e.disguise.emplace();
				pose.image = projectDirectory() / "maps" / "interiors" / sprite;
				pose.frames = data.value("frames", 1);
				pose.fps = data.value("fps", 1.f);
				pose.loop = true;
				if (e.actor.empty() || sprite.has_root_path() || sprite.generic_string().find("..") != std::string::npos
					|| !std::filesystem::is_regular_file(pose.image) || pose.frames < 1 || pose.fps <= 0.f)
					fail("invalid character disguise");
			}
			e.sound = row.value("sound", "");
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
			if (row.contains("growth"))
			{
				const auto& growth = row.at("growth");
				e.growthMember = growth.at("member").get<std::string>();
				e.points = growth.value("points", 0);
				e.unlockHeart = growth.value("unlockHeart", false);
				if (e.repeat || e.points < 0 || !profile(e.growthMember).profile)
					fail("invalid story growth reward");
			}
			if (!e.invite.empty()) profile(e.invite);
			if (row.contains("itemOption"))
			{
				e.itemOption = row.at("itemOption").get<int>();
				if (e.item.empty() || e.itemOption < 0 || e.itemOption > 1 || !e.invite.empty())
					fail("invalid item choice");
			}
			if (!e.invite.empty() || e.itemOption >= 0)
			{
				if (row.at("options").size() != 2 || e.lines.empty()) fail("choice needs dialogue and two options");
				e.options = row.at("options").get<std::array<std::string, 2>>();
				if (!e.hasChoice() || e.options[1].empty()) fail("empty choice");
				if (!flags.insert(e.id + ".yes").second || !flags.insert(e.id + ".no").second)
					fail("duplicate choice flag");
			}
			if (trigger == "boundary")
			{
				if (!explicitExits || !e.repeat || !e.destination || e.hit || !e.actor.empty()
					|| !e.lines.empty() || !e.battle.empty() || !e.sound.empty() || e.rest)
					fail("a boundary requires explicit exits and repeatable travel without interaction");
				e.boundaryStep = maps.boundaryStep(e.point.map, e.point.tile, e.destination->map, e.destination->tile);
			}
			if (e.repeat && (e.automatic || e.onEnter || !e.join.empty() || !e.invite.empty() || e.depart
				|| !e.item.empty() || !e.objective.empty() || (!e.battle.empty() && !e.replay)))
				fail("repeatable interactions cannot advance the story");
		}
		// A line can refer to a later event, including either side of a choice.
		const auto validateLines = [&](const std::string& path, std::vector<StoryLine>& dialogue) {
			for (std::size_t i = 0; i < dialogue.size(); ++i)
			{
				auto& line = dialogue[i];
				context = path + "[" + std::to_string(i) + "]";
				if (line.text.empty()) fail("text must be a non-empty key");
				if (!line.when.empty() && !flags.contains(line.when)) fail("unknown when " + line.when);
				if (!line.unless.empty() && !flags.contains(line.unless)) fail("unknown unless " + line.unless);
				if (!line.illustration.empty())
				{
					auto& image = line.illustration;
					if (image.has_root_path() || std::find(image.begin(), image.end(), "..") != image.end())
						fail("expected a chapter-relative illustration path");
					image = file.parent_path() / image;
				}
				const auto& effect = line.effect;
				if (!effect.empty() && effect != "pickup" && effect != "stars" && effect != "threads"
					&& effect != "healing" && effect != "blackout") fail("unknown effect " + effect);
			}
		};
		for (auto& [id, battle] : battles)
		{
			const auto path = "battles." + id;
			validateLines(path + ".opening.cast", battle.cast);
			validateLines(path + ".opening.afterCast", battle.afterCast);
			validateLines(path + ".victory", battle.victory);
		}
		for (auto& e : events)
		{
			context = "event " + e.id;
			for (const auto& id : e.after) if (!flags.contains(id)) fail("unknown prerequisite " + id);
			for (const auto& id : e.until) if (!flags.contains(id)) fail("unknown exclusion " + id);
			validateLines("event " + e.id + ".lines", e.lines);
		}
		for (const auto& row : data.value("scenes", json::array()))
		{
			context = "scene " + std::to_string(scenes.size());
			auto& scene = scenes.emplace_back();
			scene.map = cell(row.at("map"));
			scene.backdrop = row.value("backdrop", "");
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
	if (!state.available(e) || (e.hasChoice() ? option != 0 && option != 1 : option != -1))
		fail("invalid story step " + e.id);
	if (e.repeat) return;
	auto& party = state.party;
	if (!e.battle.empty() && !e.replay)
	{
		const auto& allies = battles.at(e.battle).allies;
		if (!std::equal(allies.begin(), allies.end(), party.begin(), party.end(),
			[](const auto& id, const auto& member) { return id == member.id; }))
			fail("incorrect participants for " + e.id);
		// Replaying the history must rebuild the same skill slots as a victory.
		const auto& opening = battles.at(e.battle).opening;
		if (!opening.replacement.empty())
		{
			auto& skills = std::find_if(party.begin(), party.end(),
				[&](const auto& m) { return m.id == opening.actor; })->skills;
			const auto slot = std::find(skills.begin(), skills.end(), opening.skill);
			if (slot == skills.end() || std::find(skills.begin(), skills.end(), opening.replacement) != skills.end())
				fail("invalid story skill change for " + e.id);
			*slot = opening.replacement;
		}
	}
	if (!e.growthMember.empty())
	{
		auto it = std::find_if(party.begin(), party.end(), [&](const auto& m) { return m.id == e.growthMember; });
		if (it == party.end() || it->points > (std::numeric_limits<int>::max)() - e.points)
			fail("invalid growth recipient for " + e.id);
		it->heartUnlocked |= e.unlockHeart;
		it->points += e.points;
	}
	state.progress.history.push_back({ e.id, option });
	state.flags.insert(e.id);
	if (!e.objective.empty()) state.progress.objective = e.objective;
	if (!e.item.empty() && (e.itemOption < 0 || e.itemOption == option)) state.items.push_back(e.item);
	if (!e.join.empty() && std::none_of(party.begin(), party.end(), [&](const auto& m) { return m.id == e.join; }))
	{
		party.push_back(profile(e.join));
		state.temporary.push_back(e.join);
	}
	if (e.hasChoice())
	{
		state.flags.insert(e.id + (option == 0 ? ".yes" : ".no"));
		if (!e.invite.empty() && option == 0) state.invited.push_back(e.invite);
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
	for (const auto& [member, stat] : progress.allocations)
		if (!result.allocate(member, stat)) fail("invalid saved attribute allocation");
	if (result.progress.objective != progress.objective) fail("inconsistent saved story objective");
	return result;
}
}
