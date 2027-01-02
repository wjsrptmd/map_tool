#include "Story.hpp"
#include "../battle/BattleRules.hpp"
#include "CharacterService.hpp"
#include "../battle/BattleMapPool.hpp"
#include "../battle/BattleSkills.hpp"
#include "../manager/CharacterManager.hpp"
#include "../manager/ObjectManager.hpp"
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

void checkProperties(const json& row, std::initializer_list<std::string_view> names)
{
	if (!row.is_object()) fail("expected object");
	for (const auto& entry : row.items())
		if (std::find(names.begin(), names.end(), entry.key()) == names.end())
			fail("unknown property " + entry.key());
}

// A chest occupies its own blocked cell. Approach it from any accessible side.
void readChest(StoryEvent& event, const json& row, const MapManger& maps, const ObjectManager& objects)
{
	checkProperties(row, {"id", "map", "after", "until", "trigger", "label", "hit", "sound", "lines", "chest"});
	if (row.contains("lines") && !row.at("lines").empty()) fail("chest cannot have dialogue");
	const auto& spec = row.at("chest");
	auto& chest = event.chest.emplace();
	const bool gold = spec.contains("gold");
	if (gold) checkProperties(spec, {"instance", "gold"});
	else checkProperties(spec, {"instance", "item", "count"});
	chest.instance = spec.at("instance").get<std::string>();
	auto& reward = chest.reward;
	if (!gold)
	{
		reward.item = spec.at("item").get<std::string>();
		if (reward.item.empty()) fail("chest item cannot be empty");
	}
	const auto& amount = spec.at(gold ? "gold" : "count");
	if (!amount.is_number_integer() || amount < 1 || amount > (gold ? std::numeric_limits<int>::max() : Inventory::stackLimit))
		fail("invalid chest amount for " + chest.instance);
	reward.amount = amount.get<int>();

	const auto map = event.point.map;
	const auto& placed = objects.objects(map.x, map.y);
	const auto it = std::find_if(placed.begin(), placed.end(), [&](const auto& prop) { return prop.instanceId == chest.instance; });
	if (it == placed.end()) fail("missing chest placement " + chest.instance);
	const auto& info = objects.object(it->objectId);
	if (info.openImage.empty() || info.size != Cell{1, 1} || info.collision.front() != "1")
		fail("chest requires a solid single-cell object with openImage: " + it->objectId);
	event.focus.emplace().object = it->objectId;
	event.point.tile = it->position;
	for (const auto delta : {Cell{1,0}, Cell{-1,0}, Cell{0,1}, Cell{0,-1}})
		if (maps.canStepOnMap(map.x, map.y, it->position, it->position + delta)) return;
	fail("no walkable approach to chest " + chest.instance);
}

StoryColor rgba(const json& value)
{
	if (!value.is_array() || value.size() != 4) fail("expected RGBA");
	StoryColor out{};
	for (std::size_t i = 0; i < out.size(); ++i)
	{
		if (!value[i].is_number_integer() || value[i] < 0 || value[i] > 255) fail("invalid RGBA channel");
		out[i] = value[i].get<std::uint8_t>();
	}
	return out;
}

StoryAction readAction(const json& row, const std::string& path, bool onBattlefield)
{
	using Kind = StoryAction::Kind;
	StoryAction a;
	a.source = path;
	const auto name = row.at("action").get<std::string>();
	std::set<std::string> fields{ "action", "when", "unless" };
	const auto text = [&](const std::string& key) {
		fields.insert(key);
		const auto value = row.at(key).get<std::string>();
		if (value.empty()) fail("empty " + key);
		return value;
	};
	const auto duration = [&] {
		fields.insert("seconds");
		if (!row.at("seconds").is_number()) fail("seconds must be numeric");
		a.seconds = row.at("seconds").get<float>();
		if (a.kind == Kind::Camera && a.seconds == 0.f) return; // An instant cut consumes no frame.
		if (!(a.seconds > 0.f && a.seconds <= 60.f)) fail("seconds must be in (0,60]");
	};
	if (name == "wait")
	{
		fields.insert("illustration");
		duration();
	}
	else if (name == "screen")
	{
		fields.insert({"color", "from", "illustration"});
		a.kind = Kind::Screen;
		a.color = rgba(row.at("color"));
		if (row.contains("from")) a.from = rgba(row.at("from"));
		duration();
	}
	else if (name == "light")
	{
		if (onBattlefield) fail("light requires a field actor");
		a.kind = Kind::Light;
		a.actor = text("actor");
		fields.insert({"color", "offset", "height"});
		a.color = rgba(row.at("color"));
		a.offset = cell(row.at("offset"));
		a.height = row.at("height").get<float>();
		if (!(a.height > 0.f && a.height <= 256.f)) fail("invalid light height");
		if (row.contains("target"))
		{
			a.target = text("target");
			fields.insert({"targetOffset", "absorb"});
			a.targetOffset = cell(row.at("targetOffset"));
			a.absorb = row.value("absorb", false);
		}
		duration();
	}
	else if (name == "fracture")
	{
		if (onBattlefield) fail("fracture requires a field illustration");
		a.kind = Kind::Fracture;
		text("illustration");
		fields.insert({"color", "at", "strokes"});
		a.color = rgba(row.at("color"));
		a.offset = cell(row.at("at"));
		const auto& strokes = row.at("strokes");
		if (!strokes.is_array() || strokes.empty()) fail("fracture requires strokes");
		for (const auto& data : strokes)
		{
			checkProperties(data, {"path","color","incoming"});
			auto& stroke = a.strokes.emplace_back();
			stroke.ink = rgba(data.at("color"));
			stroke.incoming = data.value("incoming", false);
			const auto& path = data.at("path");
			if (!path.is_array() || path.size() < 2) fail("stroke needs at least two points");
			for (const auto& p : path) stroke.path.push_back(cell(p));
		}
		duration();
	}
	else if (name == "camera")
	{
		if (onBattlefield) fail("field camera unavailable during battle");
		a.kind = Kind::Camera;
		duration();
		if (row.contains("reset"))
		{
			fields.insert("reset");
			if (!row.at("reset").get<bool>()) fail("expected reset: true");
		}
		else
		{
			if (row.contains("actor")) a.actor = text("actor");
			else
			{
				fields.insert("at");
				a.to = cell(row.at("at"));
			}
			fields.insert({"zoom", "offset"});
			a.zoom = row.value("zoom", 1.f);
			if (!(a.zoom >= .5f && a.zoom <= 3.f)) fail("camera zoom must be in [0.5,3]");
			if (row.contains("offset")) a.offset = cell(row.at("offset"));
		}
	}
	else if (name == "audio")
	{
		fields.insert("mix");
		a.kind = Kind::Audio;
		if (!row.at("mix").is_null()) a.cue = text("mix");
	}
	else if (name == "approach")
	{
		if (onBattlefield) fail("approach requires a field battle event");
		fields.insert({"routes", "travel", "height"});
		a.kind = Kind::Approach;
		duration();
		a.travel = row.at("travel").get<float>();
		a.height = row.value("height", 0.f);
		if (!(a.travel > 0.f && a.travel <= a.seconds && a.height >= 0.f && a.height <= 256.f))
			fail("invalid approach timing or height");
		const auto& routes = row.at("routes");
		if (!routes.is_array() || routes.empty()) fail("approach needs routes");
		for (const auto& route : routes)
		{
			StoryAction::Entrance entry{cell(route.at("from")), cell(route.at("to")), route.value("delay", 0.f)};
			if (entry.start == entry.stop || entry.stop == Cell{} || entry.delay < 0.f || entry.delay + a.travel > a.seconds)
				fail("invalid approach route");
			a.entrances.push_back(entry);
		}
	}
	else if (name == "sound")
	{
		a.kind = Kind::Sound;
		a.cue = text("cue");
	}
	else
	{
		if (name == "face") a.kind = Kind::Face;
		else if (name == "move") a.kind = Kind::Move;
		else if (name == "pose") a.kind = Kind::Pose;
		else if (name == "hop") a.kind = Kind::Hop;
		else fail("unknown action " + name);
		if (onBattlefield) fail("field actor action unavailable during battle");
		a.actor = text("actor");
		if (a.kind != Kind::Face) duration();
		if (a.kind == Kind::Face || a.kind == Kind::Move)
		{
			if (row.contains("direction"))
			{
				a.direction = text("direction");
				if (CharacterService::directionStep(a.direction) == Cell{}) fail("invalid direction " + a.direction);
			}
			else if (a.kind == Kind::Face) a.target = text("target");
			else
			{
				fields.insert("to");
				const auto& to = row.at("to");
				if (to == "origin") a.returnToOrigin = true;
				else
				{
					a.to = cell(to);
					for (const auto& n : to)
						if (n < 0 || n > std::numeric_limits<int>::max()) fail("invalid move destination");
				}
			}
		}
		if (a.kind == Kind::Pose)
		{
			a.state = text("state");
			if (row.contains("helper"))
			{
				a.target = text("helper");
				if (a.target == a.actor) fail("a pose helper must be a different actor");
			}
		}
		if (a.kind == Kind::Hop)
		{
			fields.insert("height");
			if (!row.at("height").is_number()) fail("height must be numeric");
			a.height = row.at("height").get<float>();
			if (!(a.height > 0.f && a.height <= 256.f)) fail("height must be in (0,256]");
		}
	}
	for (const auto& [key, value] : row.items())
		if (!fields.contains(key)) fail("unexpected field " + key + " for action " + name);
	return a;
}

std::vector<StoryLine> lines(const json& rows, std::string& context, const std::string path, bool onBattlefield = false)
{
	if (!rows.is_array()) fail("dialogue lines must be an array");
	std::vector<StoryLine> result;
	const auto saved = context;
	for (const auto& row : rows)
	{
		context = path + "[" + std::to_string(result.size()) + "]";
		auto& line = result.emplace_back();
		line.when = row.value("when", "");
		line.unless = row.value("unless", "");
		line.illustration = row.value("illustration", "");
		if (row.contains("action"))
			line.action = readAction(row, context, onBattlefield);
		else
		{
			line.speaker = row.value("speaker", "");
			line.text = row.at("text").get<std::string>();
			line.effect = row.value("effect", "");
		}
	}
	context = saved;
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
	if (e.historyOnly) return false;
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
	if (it == party.end() || !it->profile || it->availablePoints() <= 0) return false;
	int* value = nullptr;
	if (stat == "str") value = &it->strength;
	else if (stat == "agi") value = &it->agility;
	else if (stat == "vit") value = &it->vitality;
	else if (stat == "end") value = &it->endurance;
	else if (stat == "int") value = &it->intelligence;
	else if (stat == "ward") value = &it->ward;
	else if (stat == "wil") value = &it->willpower;
	else if (stat == "heart" && it->heartUnlocked) value = &it->heart;
	if (!value || *value == (std::numeric_limits<int>::max)()) return false;
	progress.allocations.emplace_back(member, stat);
	++*value;
	if (stat == "agi") ++it->investedAgility;
	++it->allocatedPoints;
	refreshPartyLimits(*it);
	return true;
}

const PartyMember& Story::profile(const std::string& id) const
{
	const auto it = profiles_.find(id);
	if (it == profiles_.end()) fail("unknown story member " + id);
	return it->second;
}

void Story::load(const MapManger& maps, const ObjectManager& objects, CharacterManager& characters, const std::vector<PartyMember>& starting)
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
				if (row.contains("fieldRadius"))
				{
					const auto& radius = row.at("fieldRadius");
					if (!radius.is_number_integer() || radius < 1 || radius > std::numeric_limits<int>::max())
						fail("invalid story battle fieldRadius");
					b.fieldRadius = radius.get<int>();
				}
				b.zoom = row.value("zoom", 1.f);
				if (b.zoom < .5f || b.zoom > 3.f) fail("invalid story battle zoom");
				b.allies = row.at("allies").get<Ids>();
				b.enemies = row.at("enemies").get<Ids>();
				const auto& arena = pool.map(b.arena);
				if (b.allies.empty() || b.enemies.empty() || b.allies.size() > arena.playerSpawns.size()
					|| b.enemies.size() > arena.enemySpawns.size()) fail("invalid spawn count");
				for (const auto& ally : b.allies) profile(ally);
				for (const auto& enemy : b.enemies) characters.character(enemy);
				if (row.contains("enemyCombat"))
				{
					const auto& overrides = row.at("enemyCombat");
					if (!overrides.is_object()) fail("enemyCombat requires an object keyed by enemy ID");
					for (const auto& [enemy, stats] : overrides.items())
					{
						if (std::find(b.enemies.begin(), b.enemies.end(), enemy) == b.enemies.end())
							fail("enemyCombat references a missing enemy " + enemy);
						auto base = battleStatsFor(Team::Enemy, enemy);
						overrideBattleStats(base, stats, context + ".enemyCombat." + enemy);
						b.enemyCombat.emplace(enemy, base);
					}
				}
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
							|| next->minimumRange() > skill->minimumRange()
							|| next->cost > skill->cost || next->id == skill->id)
							fail("incompatible opening replacement");
					}
					b.cast = lines(opening.value("cast", json::array()), context, context + ".opening.cast", true);
					b.afterCast = lines(opening.value("afterCast", json::array()), context, context + ".opening.afterCast", true);
				}
				b.victory = lines(row.value("victory", json::array()), context, context + ".victory");
				if (row.contains("retry")) b.retry = lines(row.at("retry"), context, context + ".retry");
			}
		}
		std::set<std::string> flags;
		std::set<std::string> chestInstances;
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
			if (row.contains("requiresFollower"))
			{
				e.requiresFollower = row.at("requiresFollower").get<std::string>();
				if (trigger != "boundary" || !partyFollows || !profiles_.contains(e.requiresFollower))
					fail("requiresFollower needs a boundary and a known party member with partyFollows enabled");
			}
			e.stepOn = row.value("stepOn", false);
			if (e.stepOn && trigger != "door") fail("stepOn requires a door");
			e.historyOnly = trigger == "history";
			e.automatic = trigger == "auto" || e.historyOnly;
			if (e.historyOnly) checkProperties(row, {"id","map","after","until","trigger","objective","lines","growth"});
			e.onEnter = trigger == "area";
			if (!e.automatic && !e.onEnter && trigger != "interact" && trigger != "door" && trigger != "boundary") fail("unknown trigger");
			e.point.map = cell(row.at("map"));
			if (row.contains("chest"))
			{
				if (trigger != "interact" || !row.contains("hit")) fail("chest requires an interaction and hit rectangle");
				readChest(e, row, maps, objects);
				if (!chestInstances.insert(e.chest->instance).second) fail("duplicate chest " + e.chest->instance);
				e.label = row.at("label").get<std::string>();
			}
			else if (!e.automatic)
			{
				e.point = readPoint(row, maps, e.wholeEdge);
				if (trigger != "boundary") e.label = row.at("label").get<std::string>();
				e.actor = row.value("actor", "");
				if (!e.actor.empty()) characters.character(e.actor);
			}
			if (row.contains("signOffset"))
			{
				if (e.label.empty()) fail("signOffset requires an interaction label");
				e.signOffset = cell(row.at("signOffset"));
			}
			if (row.contains("enterArea"))
			{
				const auto& rect = row.at("enterArea");
				if (!e.onEnter || !e.actor.empty() || !rect.is_array() || rect.size() != 2)
					fail("enterArea requires an area trigger without an actor and two tile coordinates");
				const StoryEvent::EntryArea area{cell(rect[0]), cell(rect[1])};
				const auto& bounds = maps.chapterMaps();
				const auto map = std::find_if(bounds.begin(), bounds.end(), [&](const MapBounds& m) {
					return m.x == e.point.map.x && m.y == e.point.map.y;
				});
				if (map == bounds.end() || area.first.x < 0 || area.first.y < 0 || area.last.x >= map->width
					|| area.last.y >= map->height || !area.contains(e.point.tile))
					fail("enterArea must lie inside the map and include the event tile");
				e.enterArea = area;
			}
			e.lines = lines(row.value("lines", json::array()), context, context + ".lines");
			e.immediate = row.value("immediate", false);
			if (e.immediate && (!e.automatic || e.after.empty() || e.lines.empty()))
				fail("immediate requires an automatic scene with prerequisites and lines");
			if (row.contains("to")) e.destination = readPoint(row.at("to"), maps, e.wholeEdge);
			const auto interactionRect = [&](const char* key) {
				const auto& hit = row.at(key);
				if (!hit.is_array() || hit.size() != 4 || e.automatic || e.onEnter) fail("invalid interaction rectangle");
				const auto rect = hit.get<std::array<int, 4>>();
				if (rect[2] <= 0 || rect[3] <= 0) fail("empty interaction rectangle");
				return rect;
			};
			if (row.contains("hit")) e.hit = interactionRect("hit");
			if (row.contains("signHit"))
			{
				if (trigger != "door" || !e.hit) fail("signHit requires a door with a hit rectangle");
				e.signHit = interactionRect("signHit");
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
				if ((trigger != "door" && !row.contains("shop")) || !e.hit || !outline.is_array() || outline.size() < 3)
					fail("hitPolygon needs a door or shop, hit rectangle and at least three points");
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
				if (stairs.contains("baseOffset")) e.stairs->baseOffset = cell(stairs.at("baseOffset"));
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
			e.waitHere = row.value("waitHere", false);
			if (e.waitHere && (e.actor.empty() || e.automatic)) fail("waitHere requires a placed actor");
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
				e.learnSkill = growth.value("skill", "");
				e.growthUnless = growth.value("unless", "");
				if (growth.contains("skill") && !findSkillDefinition(e.learnSkill))
					fail("unknown growth skill " + e.learnSkill);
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
					|| !e.battle.empty() || !e.sound.empty() || e.rest)
					fail("a boundary requires explicit exits and repeatable travel");
				if (!e.lines.empty() && e.requiresFollower.empty())
					fail("boundary dialogue requires a follower condition");
				e.boundaryStep = maps.boundaryStep(e.point.map, e.point.tile, e.destination->map, e.destination->tile);
			}
			// Older resource packs keep both properties inside the shop definition.
			const auto& service = row.contains("shop") ? row.at("shop") : row;
			if (row.contains("interactFrom") || service.contains("customerAt"))
			{
				if (trigger != "interact" || (row.contains("interactFrom") && service.contains("customerAt")))
					fail("expected one fixed interaction position");
				const auto& at = row.contains("interactFrom") ? row.at("interactFrom") : service.at("customerAt");
				e.interactFrom = readPoint(json{{"map",row.at("map")}, {"at",at}}, maps).tile;
				if (*e.interactFrom == e.point.tile) fail("interaction and approach share a tile");
			}
			if (row.contains("displacedTiles") || service.contains("displacedTiles"))
			{
				const auto& tiles = (row.contains("displacedTiles") ? row : service).at("displacedTiles");
				if (trigger != "interact" || !e.repeat || !e.hit || !tiles.is_array()
					|| (!e.interactFrom && !e.actor.empty()))
					fail("displacedTiles requires a repeatable fixture with a safe arrival tile");
				const auto& bounds = maps.chapterMaps();
				const auto map = std::find_if(bounds.begin(), bounds.end(), [&](const MapBounds& m) {
					return m.x == e.point.map.x && m.y == e.point.map.y;
				});
				for (const auto& tile : tiles)
				{
					const Cell former = cell(tile);
					if (map == bounds.end() || former.x < 0 || former.y < 0
						|| former.x >= map->width || former.y >= map->height || former == e.interactFrom.value_or(e.point.tile))
						fail("invalid displaced tile");
					e.displacedTiles.push_back(former);
				}
			}
			if (row.contains("shop"))
			{
				if (trigger != "interact" || !e.repeat || e.destination || !e.battle.empty() || e.hasChoice()
					|| (e.actor.empty() && (!e.hit || !e.focus || !e.interactFrom)))
					fail("shop requires a repeatable merchant interaction without travel, combat or choices");
				const auto& data = row.at("shop");
				checkProperties(data, {"title", "greeting", "stock", "customerAt", "displacedTiles", "merchant"});
				auto& shop = e.shop.emplace();
				shop.merchant = data.value("merchant", e.actor);
				if (shop.merchant.empty()) fail("a shop counter requires a merchant");
				characters.character(shop.merchant);
				shop.title = data.at("title").get<std::string>();
				shop.greeting = data.at("greeting").get<std::string>();
				const auto& stock = data.at("stock");
				if (shop.title.empty() || shop.greeting.empty() || !stock.is_array() || stock.empty())
					fail("shop requires a title, greeting and nonempty stock");
				std::set<std::string> items;
				for (const auto& entry : stock)
				{
					checkProperties(entry, {"item", "buy", "sell"});
					auto& offer = shop.stock.emplace_back();
					offer.item = entry.at("item").get<std::string>();
					if (offer.item.empty() || !items.insert(offer.item).second) fail("duplicate or empty shop item " + offer.item);
					const auto price = [&](const char* key) {
						const auto& v = entry.at(key);
						if (!v.is_number_integer() || v < 1 || v > std::numeric_limits<int>::max())
							fail("invalid shop price " + offer.item + "." + key);
						return v.get<int>();
					};
					offer.buy = price("buy");
					offer.sell = price("sell");
					if (offer.sell > offer.buy) fail("shop sell price exceeds purchase price for " + offer.item);
				}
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
				if (!line.action && line.text.empty()) fail("text must be a non-empty key");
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
			validateLines(path + ".retry", battle.retry);
		}
		for (auto& e : events)
		{
			context = "event " + e.id;
			for (const auto& id : e.after) if (!flags.contains(id)) fail("unknown prerequisite " + id);
			for (const auto& id : e.until) if (!flags.contains(id)) fail("unknown exclusion " + id);
			if (!e.growthUnless.empty() && !flags.contains(e.growthUnless))
				fail("unknown growth exclusion " + e.growthUnless);
			validateLines("event " + e.id + ".lines", e.lines);
			for (auto& line : e.lines)
			{
				if (!line.action || line.action->kind != StoryAction::Kind::Approach) continue;
				if (e.battle.empty() || &line != &e.lines.back())
					fail("approach must be the last command before a battle");
				auto& routes = line.action->entrances;
				const auto& enemies = battles.at(e.battle).enemies;
				if (routes.size() != enemies.size()) fail("expected one approach route per enemy");
				for (std::size_t i = 0; i < routes.size(); ++i) routes[i].character = enemies[i];
			}
			const auto checkFieldActions = [&](const std::vector<StoryLine>& sequence) {
				for (const auto& line : sequence)
				{
					if (!line.action) continue;
					const auto& a = *line.action;
					if (e.actor.empty() && (a.actor == "event" || a.target == "event"))
						fail(a.source + " requires an event actor");
					if (a.kind == StoryAction::Kind::Camera && a.to)
					{
						const auto& bounds = maps.chapterMaps();
						const auto map = std::find_if(bounds.begin(), bounds.end(), [&](const MapBounds& m) {
							return m.x == e.point.map.x && m.y == e.point.map.y;
						});
						if (map == bounds.end() || a.to->x < 0 || a.to->y < 0 || a.to->x >= map->width || a.to->y >= map->height)
							fail(a.source + " camera tile outside event map");
					}
				}
			};
			checkFieldActions(e.lines);
			if (!e.battle.empty())
			{
				const auto& battle = battles.at(e.battle);
				if (battle.fieldRadius && (e.lines.empty() || !e.lines.back().action
					|| e.lines.back().action->kind != StoryAction::Kind::Approach
					|| !e.lines.back().when.empty() || !e.lines.back().unless.empty()))
					fail("fieldRadius needs an unconditional approach before the battle");
				checkFieldActions(battle.victory);
				checkFieldActions(battle.retry);
			}
			if (e.hasChoice() && std::none_of(e.lines.begin(), e.lines.end(), [](const auto& line) { return !line.action; }))
				fail("choice requires a dialogue line");
		}
		for (const auto& row : data.value("scenes", json::array()))
		{
			context = "scene " + std::to_string(scenes.size());
			auto& scene = scenes.emplace_back();
			scene.map = cell(row.at("map"));
			scene.backdrop = row.value("backdrop", "");
			if (row.contains("tiles"))
			{
				scene.tiles = row.at("tiles").get<std::map<std::string, std::string>>();
				for (const auto& [from, to] : scene.tiles)
				{
					maps.tile(from);
					maps.tile(to);
				}
			}
			scene.when = row.value("when", "");
			scene.unless = row.value("unless", "");
			for (const auto& flag : { scene.when, scene.unless })
				if (!flag.empty() && !flags.contains(flag)) fail("unknown condition " + flag);
			if (row.contains("journal"))
			{
				scene.journal = row.at("journal").get<std::string>();
				if (scene.journal.empty()) fail("empty journal key");
				if (std::none_of(maps.chapterMaps().begin(), maps.chapterMaps().end(), [&](const MapBounds& m) {
					return m.x == scene.map.x && m.y == scene.map.y;
				})) fail("unknown journal map");
			}
			if (row.contains("tint")) scene.tint = rgba(row.at("tint"));
			for (const auto& extra : row.value("actors", json::array()))
			{
				auto& person = scene.extras.emplace_back();
				person.actor = extra.at("actor").get<std::string>();
				person.direction = extra.value("direction", "down");
				person.tile = cell(extra.at("at"));
				characters.character(person.actor).animation("idle", person.direction);
			}
		}
		context = "visuals.json";
		if (const auto rules = battleTactics().rules)
			for (const auto& [actor, slots] : rules->traits.characters)
				for (const auto& [flag, trait] : slots.story)
					if (!flags.contains(flag)) fail("traits.json unknown story flag " + flag + " for " + actor);
		loadVisuals(file.parent_path() / "visuals.json", maps, flags);
		Log::info("story loaded " + std::to_string(events.size()) + " events");
	}
	catch (const std::exception& ex) { fail(file.generic_string() + " " + context + ": " + ex.what()); }
}

void Story::loadVisuals(const std::filesystem::path& path, const MapManger& maps, const std::set<std::string>& flags)
{
	if (!std::filesystem::exists(path)) return;
	std::string context;
	try
	{
		const auto data = json::parse(std::ifstream(path));
		checkProperties(data, {"version", "missingIllustration", "presets", "maps", "events", "cards"});
		if (data.at("version") != 1) fail("unsupported version");
		const auto fallback = data.value("missingIllustration", "placeholder");
		if (fallback != "placeholder" && fallback != "world") fail("invalid missingIllustration");
		worldFallback = fallback == "world";
		std::map<std::string, Atmosphere> presets;
		const auto definitions = data.value("presets", json::object());
		if (!definitions.is_object()) fail("expected presets object");
		for (const auto& [name, row] : definitions.items())
		{
			context = "presets." + name;
			if (name.empty()) fail("empty preset name");
			checkProperties(row, {"top", "bottom", "particles", "artTint", "battleTint", "afterBlack"});
			auto& preset = presets[name];
			if (row.contains("artTint")) preset.artTint = rgba(row.at("artTint"));
			if (row.contains("battleTint")) preset.battleTint = rgba(row.at("battleTint"));
			preset.afterBlack = row.value("afterBlack",false);
			if (row.contains("top")) preset.top = rgba(row.at("top"));
			if (row.contains("bottom")) preset.bottom = rgba(row.at("bottom"));
			if (!row.contains("particles")) continue;
			const auto& p = row.at("particles");
			checkProperties(p, {"color", "count", "velocity", "size", "sway", "glint"});
			preset.color = rgba(p.at("color"));
			if (!p.at("count").is_number_integer() || p.at("count") < 0 || p.at("count") > 256)
				fail("particle count must be in [0,256]");
			preset.count = p.at("count").get<int>();
			const auto velocity = p.value("velocity", json::array({0, -8}));
			if (!velocity.is_array() || velocity.size() != 2) fail("expected velocity [x,y]");
			preset.dx = velocity.at(0).get<float>();
			preset.dy = velocity.at(1).get<float>();
			preset.sway = p.value("sway", 0.f);
			preset.size = p.value("size", 2.f);
			preset.glint = p.value("glint", false);
			if (std::abs(preset.dx) > 1024 || std::abs(preset.dy) > 1024 || preset.sway < 0 || preset.sway > 256
				|| preset.size < 1 || preset.size > 16) fail("invalid particle motion or size");
		}
		const auto lookup = [&](const json& value) {
			const auto key = value.get<std::string>();
			if (!presets.contains(key)) fail("unknown preset " + key);
			return presets.at(key);
		};
		context = "maps";
		const auto rules = data.value("maps", json::array());
		if (!rules.is_array()) fail("expected array");
		for (const auto& [index, row] : rules.items())
		{
			context = "maps[" + index + "]";
			checkProperties(row, {"map", "when", "unless", "preset"});
			auto& scene = scenes.emplace_back();
			scene.map = cell(row.at("map"));
			if (std::none_of(maps.chapterMaps().begin(), maps.chapterMaps().end(), [&](const MapBounds& m) {
				return m.x == scene.map.x && m.y == scene.map.y;
			})) fail("unknown map");
			scene.when = row.value("when", "");
			scene.unless = row.value("unless", "");
			for (const auto& flag : {scene.when, scene.unless})
				if (!flag.empty() && !flags.contains(flag)) fail("unknown condition " + flag);
			scene.atmosphere = lookup(row.at("preset"));
		}
		context = "events";
		const auto overrides = data.value("events", json::object());
		if (!overrides.is_object()) fail("expected object");
		for (const auto& [id, value] : overrides.items())
		{
			context = "events." + id;
			auto it = std::find_if(events.begin(), events.end(), [&](const auto& e) { return e.id == id; });
			if (it == events.end()) fail("unknown event");
			it->atmosphere = lookup(value);
		}
		context = "cards";
		const auto cards = data.value("cards", json::object());
		if (!cards.is_object()) fail("expected object");
		for (const auto& [key, row] : cards.items())
		{
			context = "cards." + key;
			checkProperties(row, {"heading", "title", "footer", "preset", "accent", "ink", "fade"});
			StoryCard card;
			card.heading = row.value("heading", "");
			card.title = row.value("title", key);
			card.footer = row.value("footer", "");
			if (key.empty() || card.title.empty()) fail("empty card text");
			if (row.contains("preset")) card.backdrop = lookup(row.at("preset"));
			if (row.contains("accent")) card.accent = rgba(row.at("accent"));
			if (row.contains("ink")) card.ink = rgba(row.at("ink"));
			card.fade = row.value("fade", .6f);
			if (card.fade < 0.f || card.fade > 30.f) fail("card fade must be in [0,30]");
			bool found = false;
			const auto bind = [&](auto& sequence) {
				for (auto& line : sequence)
					if (line.text == key)
					{
						line.card = card;
						found = true;
					}
			};
			for (auto& e : events) bind(e.lines);
			for (auto& [id, b] : battles) { bind(b.cast); bind(b.afterCast); bind(b.victory); bind(b.retry); }
			if (!found) fail("unknown dialogue key");
		}
	}
	catch (const std::exception& ex) { fail(context + " " + ex.what()); }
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
			auto& owner = *std::find_if(party.begin(), party.end(),
				[&](const auto& m) { return m.id == opening.actor; });
			auto& skills = owner.skills;
			const auto slot = std::find(skills.begin(), skills.end(), opening.skill);
			if (slot == skills.end() || std::find(skills.begin(), skills.end(), opening.replacement) != skills.end())
				fail("invalid story skill change for " + e.id);
			*slot = opening.replacement;
			std::replace(owner.skillOrder.begin(), owner.skillOrder.end(), opening.skill, opening.replacement);
			owner.growth.replaceSkill(owner.id, opening.skill, opening.replacement);
			auto& equipped = owner.equippedSkills;
			const auto active = std::find(equipped.begin(), equipped.end(), opening.skill);
			if (active != equipped.end()) *active = opening.replacement;
			else if (equipped.size() < maxEquippedSkills()) equipped.push_back(opening.replacement);
		}
		// Victory requires eliminating the whole encounter. Keep duplicate monster IDs for each spawn.
		awardVictoryExperience(party, battles.at(e.battle).enemies);
	}
	if (!e.growthMember.empty() && !state.flags.contains(e.growthUnless))
	{
		auto it = std::find_if(party.begin(), party.end(), [&](const auto& m) { return m.id == e.growthMember; });
		if (it == party.end() || it->storyPoints > (std::numeric_limits<int>::max)() - e.points)
			fail("invalid growth recipient for " + e.id);
		it->heartUnlocked |= e.unlockHeart;
		it->storyPoints += e.points;
		// History rebuilds learned skills in order. Leave existing slots and duplicate grants alone.
		if (!e.learnSkill.empty() && std::find(it->skills.begin(), it->skills.end(), e.learnSkill) == it->skills.end())
		{
			it->skills.push_back(e.learnSkill);
			if (it->equippedSkills.size() < maxEquippedSkills()) it->equippedSkills.push_back(e.learnSkill);
		}
	}
	state.progress.history.push_back({ e.id, option });
	state.flags.insert(e.id);
	if (!e.objective.empty()) state.progress.objective = e.objective;
	if (const auto item = e.grantedItem(option); !item.empty()) state.items.push_back(item);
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
		// An uninvited temporary member can now spend points before departing.
		std::erase_if(state.progress.allocations, [&](const auto& entry) {
			return std::none_of(party.begin(), party.end(), [&](const auto& m) { return m.id == entry.first; });
		});
		state.temporary.clear();
	}
	if (e.rest)
		for (auto& m : party) { m.hp = m.maxHp; m.mp = m.maxMp; }
}

StoryState Story::restoreHistory(const StoryProgress& progress, Cell savedMap) const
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
		if (it->historyOnly)
		{
			// Validate original prerequisites and objective without exposing the event in play.
			auto legacy = *it;
			legacy.historyOnly = false;
			commit(result, legacy, step.option);
		}
		else commit(result, *it, step.option);
		current = it->destination ? it->destination->map : it->point.map;
	}
	checkRoute(savedMap);
	if (result.progress.objective != progress.objective) fail("inconsistent saved story objective");
	return result;
}
}
