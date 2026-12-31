#include "BattleTraining.hpp"
#include "BattleResolver.hpp"
#include "BattleRules.hpp"
#include "BattleSkills.hpp"
#include "../field/FieldView.hpp"
#include "../model/Localization.hpp"
#include "../model/MapFile.hpp"
#include "../model/PartyMember.hpp"
#include "../util/Log.hpp"
#include "../ui/UiResources.hpp"
#include <nlohmann/json.hpp>
#include <algorithm>
#include <array>
#include <cmath>
#include <fstream>
#include <cstdint>
#include <cstdlib>
#include <set>

namespace maptool
{
namespace
{
using Json = nlohmann::json;

Json trainingFile(const std::string& name)
{
	const auto file = projectDirectory() / "battles" / "tests" / name;
	std::ifstream input(file);
	if (!input) fail("cannot open " + file.generic_string());
	return Json::parse(input);
}

void keys(const Json& row, std::initializer_list<std::string_view> allowed, const std::string& at)
{
	if (!row.is_object()) fail(at + " must be an object");
	for (const auto& item : row.items())
		if (std::find(allowed.begin(), allowed.end(), item.key()) == allowed.end())
			fail(at + " unknown key " + item.key());
}

int number(const Json& row, const char* key, int fallback, int minimum = 0, int maximum = INT32_MAX)
{
	if (!row.contains(key)) return fallback;
	const auto& value = row.at(key);
	if (!value.is_number_integer() || (value.is_number_unsigned() && value.get<std::uint64_t>() > INT32_MAX)
		|| value < minimum || value > maximum)
		fail(std::string(key) + " must be an integer in " + std::to_string(minimum) + ".." + std::to_string(maximum));
	return value.get<int>();
}

void configure(BattleUnit& unit, const Json& row, const std::string& at, const BattleRules* rules)
{
	keys(row, {"actor", "at", "facing", "classId", "attributes", "combat", "skills", "learnedSkills", "equippedSkills", "hp", "mp",
		"skillLevels", "mpRegen", "passive", "infiniteHp", "defending", "traits", "flags", "element", "statusModifiers","initialStatuses"}, at);
	unit.direction = row.value("facing", unit.direction);
	if (unit.direction != "left" && unit.direction != "right" && unit.direction != "up" && unit.direction != "down")
		fail(at + " invalid facing " + unit.direction);
	unit.passive = row.value("passive", false);
	if (unit.passive && unit.team != Team::Enemy) fail(at + " passive requires an enemy");
	unit.infiniteHp = row.value("infiniteHp", false);
	unit.defending = row.value("defending", false);
	unit.classId = row.value("classId", std::string{});
	if (row.contains("combat")) overrideBattleStats(unit.base, row.at("combat"), at + ".combat");
	unit.mpRegen = number(row, "mpRegen", 0);
	const auto attributes = row.value("attributes", Json::object());
	keys(attributes, {"str", "agi", "vit", "end", "int", "wil", "heart", "ward", "investedAgility"}, at + ".attributes");
	auto& a = unit.attributes;
	if (rules && rules->profile(unit.actorDefinitionId).attributes)
		a = *rules->profile(unit.actorDefinitionId).attributes;
	else a.agility = unit.base.agility;
	a = {number(attributes, "str", a.strength), number(attributes, "agi", a.agility),
		number(attributes, "vit", a.vitality), number(attributes, "end", a.endurance),
		number(attributes, "int", a.intelligence), number(attributes, "wil", a.willpower),
		number(attributes, "heart", a.heart), number(attributes, "ward", a.ward),
		number(attributes, "investedAgility", 0, 0, a.agility)};
	const bool derived = rules && rules->profile(unit.actorDefinitionId).base;
	if (rules) rules->apply(unit);
	if (row.contains("statusModifiers") && rules && !rules->statuses.empty())
		rules->readStatusModifiers(unit.statusModifiers, row.at("statusModifiers"), at);
	if (row.contains("initialStatuses") && rules && !rules->statuses.empty())
	{
		const auto& initial = row.at("initialStatuses");
		if (!initial.is_object()) fail(at + ".initialStatuses expected an object");
		for (const auto& [tag, settings] : initial.items())
		{
			const auto path = at + ".initialStatuses." + tag;
			keys(settings,{"turns","stacks"},path);
			const auto it = rules->statuses.find(tag);
			if (it == rules->statuses.end()) fail(path + " unknown status");
			auto& effect = unit.statuses[tag];
			effect = it->second.effect;
			effect.turns = number(settings,"turns",effect.turns,1,99);
			effect.stacks = number(settings,"stacks",1,1,effect.maxStacks);
		}
	}
	if (row.contains("element") && rules && rules->elements.enabled)
	{
		unit.element = row.at("element").get<std::string>();
		if (!rules->elements.chart.contains(unit.element)) fail(at + " unknown element " + unit.element);
	}
	if (rules) rules->traits.equip(unit, row.value("flags", std::set<std::string>{}),
		row.contains("traits") ? &row.at("traits") : nullptr);
	unit.hp = std::min(unit.base.maxHp, number(row, "hp", unit.base.maxHp, 1, derived ? INT32_MAX : unit.base.maxHp));
	unit.mp = std::min(unit.base.maxMp, number(row, "mp", unit.base.maxMp, 0, derived ? INT32_MAX : unit.base.maxMp));
	if (row.contains("skills") || row.contains("learnedSkills") || row.contains("equippedSkills"))
		unit.skills = readSkillLoadout(row, at).equipped;
	if (row.contains("skillLevels"))
	{
		const auto& levels = row.at("skillLevels");
		if (!levels.is_object()) fail(at + " skillLevels must be an object");
		for (const auto& [id, value] : levels.items())
		{
			if (std::find(unit.skills.begin(), unit.skills.end(), id) == unit.skills.end())
				fail(at + " cannot set the level of an unequipped skill " + id);
			const int base = skillLevelFor(unit.actorDefinitionId, id).current;
			const int level = number(levels, id.c_str(), base, base, skillGrowthLimit(id));
			if (level > base) unit.growth.skills[id] = level - base;
		}
	}
}

std::string label(const std::string& key)
{
	return localizedText("battle.training." + key);
}

sf::View controlView(sf::Vector2u size, sf::Vector2f canvas)
{
	sf::View view(canvas * .5f, canvas);
	view.setViewport(FieldViewTransform::fitViewport(size, canvas));
	return view;
}

std::string breakdown(const BattleController& battle)
{
	const auto* skill = battle.targetingSkill();
	const auto* target = battle.targetUnit();
	const auto* actor = battle.selectedUnit();
	if (!skill || !target || !actor || (skill->effect != SkillEffect::Strike && skill->effect != SkillEffect::Spell))
		return {};
	const auto& targets = battle.attackTargetIds();
	if (std::find(targets.begin(), targets.end(), target->id) == targets.end()) return {};
	const auto& session = battle.session();
	const auto affected = session.recipients(*actor, *target, *skill);
	const auto& recipient = *session.unit(affected.front());
	const auto hit = BattleResolver::forecast(session.board(), session.tactics(), *actor, recipient, *skill);
	std::string text = label("base") + " " + std::to_string(hit.beforeBonuses);
	if (hit.traitDamagePercent) text += " × " + std::to_string(100LL + hit.traitDamagePercent) + "%";
	if (hit.bonusPercent || (hit.attackElement.empty() && !hit.traitDamagePercent))
		text += "  ·  " + label("position") + " +" + std::to_string(hit.bonusPercent) + "%";
	for (int percent : {hit.matchPercent, hit.typePercent, hit.dealtPercent, hit.receivedPercent})
		if (percent != 100) text += " × " + std::to_string(percent) + "%";
	if (recipient.defending) text += "  ·  " + label("guard");
	if (affected.size() > 1) text += "  ·  " + label("targets") + " " + std::to_string(affected.size());
	return text + "  →  " + std::to_string(hit.shownDamage());
}
}

BattleTraining::BattleTraining(const CharacterManager& characters, const UiResources& ui, const std::string& preset)
	: characters_(&characters), ui_(&ui)
{
	try { load(characters, preset); }
	catch (const std::exception& error) { fail(std::string("battles/tests/training.json: ") + error.what()); }
}

void BattleTraining::load(const CharacterManager& characters, const std::string& preset)
{
	const auto root = trainingFile("training.json");
	ItemCatalog catalog;
	catalog.load(projectDirectory() / "config" / "inventory.json");
	keys(root, {"version", "default", "seed", "criticalPercent", "hud", "units", "presets", "useElements"}, "training");
	if (number(root, "version", 0) != 1) fail("training version must be 1");
	criticalPercent_ = number(root, "criticalPercent", 150, 101, 1000);
	const auto seed = number(root, "seed", 1, 1);
	const auto& hud = root.at("hud");
	keys(hud, {"title", "detail", "prev", "next", "mode", "reload", "replay"}, "hud");
	const auto box = [&](const char* key) {
		const auto& values = hud.at(key);
		if (!values.is_array() || values.size() != 4) fail(std::string("expected hud rectangle for ") + key);
		const auto [x, y, w, h] = values.get<std::array<float, 4>>();
		if (!(x >= 0 && y >= 0 && w > 24 && h > 0 && x+w <= ui_->canvas.x && y+h <= ui_->canvas.y))
			fail(std::string("invalid hud rectangle for ") + key);
		return sf::FloatRect{{x, y}, {w, h}};
	};
	title_ = box("title");
	detail_ = box("detail");
	buttons_ = {box("prev"), box("next"), box("mode"), box("reload"), box("replay")};
	const auto& templates = root.at("units");
	const auto& rows = root.at("presets");
	if (!templates.is_object() || !rows.is_array() || rows.empty()) fail("expected units and nonempty presets");
	const BattleMapPool pool("tests/map_pool.json");
	const auto rules = loadBattleRules(projectDirectory() / "config", true);
	if (rules)
	{
		for (const auto& [id, slots] : rules->traits.characters)
			if (!characters.contains(id)) fail("traits.json unknown actor " + id);
		for (const auto& [id, profile] : rules->characters)
			if (!characters.contains(id)) fail("battle_rules.json unknown actor " + id);
		for (const auto& [id, element] : rules->elements.characters)
			if (!characters.contains(id)) fail("elements.json unknown actor " + id);
		for (const auto& [id, modifiers] : rules->statusProfiles)
			if (!characters.contains(id)) fail("status_effects.json unknown actor " + id);
	}
	std::set<std::string> ids;
	for (const auto& row : rows)
	{
		const auto id = row.at("id").get<std::string>();
		if (id.empty() || !ids.insert(id).second) fail("invalid or duplicate preset " + id);
		keys(row, {"id", "label", "map", "seed", "allies", "enemies", "useRules", "useElements"}, id);
		auto map = std::make_shared<BattleMapDefinition>(pool.map(row.at("map").get<std::string>()));
		std::vector<Json> profiles;
		std::set<std::pair<int, int>> occupied;
		const auto participants = [&](const char* key, std::vector<Cell>& spawns) {
			const auto& side = row.at(key);
			const auto prefix = id + "." + key;
			if (!side.is_array() || side.empty()) fail(prefix + " requires at least one unit");
			std::vector<BattleParticipant> result;
			std::vector<Cell> placed;
			for (const auto& item : side)
			{
				const auto i = result.size();
				const auto where = prefix + "[" + std::to_string(i) + "]";
				const auto unit = item.at("unit").get<std::string>();
				if (!templates.contains(unit)) fail(where + " unknown unit " + unit);
				Json data = templates.at(unit);
				auto change = item;
				change.erase("unit");
				if (change.contains("learnedSkills")) data.erase("skills");
				if (change.contains("skills")) data.erase("learnedSkills");
				if (change.contains("learnedSkills") || change.contains("skills")) data.erase("equippedSkills");
				data.merge_patch(change);
				const auto actor = data.at("actor").get<std::string>();
				if (!characters.contains(actor)) fail(where + " unknown actor " + actor);
				Cell cell{};
				if (data.contains("at"))
				{
					const auto& xy = data.at("at");
					if (!xy.is_array() || xy.size()!=2 || !xy[0].is_number_integer() || !xy[1].is_number_integer()
						|| xy[0] < 0 || xy[1] < 0 || xy[0] >= map->width || xy[1] >= map->height)
						fail(where + " invalid coordinates");
					cell = {xy[0].get<int>(), xy[1].get<int>()};
				}
				else if (i < spawns.size()) cell = spawns[i];
				else fail(where + " needs at or an available spawn");
				if (std::find(map->blocked.begin(), map->blocked.end(), cell) != map->blocked.end())
					fail(where + " blocked spawn");
				if (!occupied.emplace(cell.x, cell.y).second) fail(where + " overlapping spawn");
				placed.push_back(cell);
				result.push_back({actor, {}});
				profiles.push_back(std::move(data));
			}
			spawns = std::move(placed);
			return result;
		};
		const auto allies = participants("allies", map->playerSpawns);
		const auto enemies = participants("enemies", map->enemySpawns);
		auto initial = BattleSession::makeEncounter(allies, enemies, *map, number(row, "seed", seed, 1), true);
		// Every reset restores the preset's initial supplies independently of the campaign.
		Inventory practiceBag;
		std::vector<PartyMember> roster;
		for (const auto& ally : allies) roster.emplace_back().id = ally.actorDefinitionId;
		catalog.sync(practiceBag,roster);
		initial.setSupplies(catalog,practiceBag);
		initial.setTrainingRules(row.value("useRules", true) ? rules : nullptr, criticalPercent_,
			row.value("useElements", root.value("useElements", false)));
		for (std::size_t i = 0; i < profiles.size(); ++i)
		{
			auto& actor = *initial.unit(static_cast<BattleUnitId>(i+1));
			const auto at = id + " unit " + std::to_string(i+1);
			try { configure(actor, profiles[i], at, initial.tactics().rules.get()); }
			catch (const std::exception& e) { fail(at + ": " + e.what()); }
			if (initial.tactics().useElements && actor.element.empty()) fail(at + " missing element");
			if (map->requireSpawnConnectivity && !initial.board().cellsConnected(map->playerSpawns.front(), actor.cell))
				fail(at + " disconnected spawn");
		}
		presets_.push_back({id, localizedText(row.value("label", id), id), std::move(map), std::move(initial)});
	}
	const auto key = preset.empty() ? root.at("default").get<std::string>() : preset;
	const auto match = std::find_if(presets_.begin(), presets_.end(), [&](const auto& p){return p.id == key;});
	if (match == presets_.end()) fail("unknown preset " + key);
	current_ = static_cast<std::size_t>(match - presets_.begin());
}

void BattleTraining::start(BattleScene& scene) const
{
	const auto& p = presets_[current_];
	scene.startTraining(p.map, p.initial);
	float bottom = detail_.position.y + detail_.size.y;
	for (const auto& button : buttons_) bottom = std::max(bottom, button.position.y + button.size.y);
	scene.renderer_.setHintTop(bottom + ui_->battleHud.gap);
	Log::info("training " + p.id + " map=" + p.map->id + " seed=" + std::to_string(p.initial.battleRandomSeed()));
}

void BattleTraining::command(int index, BattleScene& scene)
{
	notice_.clear();
	if (index == 2)
	{
		const auto& tactics = scene.session().tactics();
		const auto mode = *tactics.training;
		scene.setTrainingRoll(mode == TrainingRoll::Natural ? TrainingRoll::Hit :
			mode == TrainingRoll::Hit ? TrainingRoll::Miss : mode == TrainingRoll::Miss ? TrainingRoll::Critical :
			tactics.rules ? TrainingRoll::Natural : TrainingRoll::Hit);
		return;
	}
	if (index == 4)
	{
		if (!scene.replayTrainingAction()) notice_ = label("unavailable");
		return;
	}
	if (index == 3)
	{
		// Validate a new pack in isolation. An incomplete edit leaves the current battle playable.
		try
		{
			BattleTraining next(*characters_, *ui_, presets_[current_].id);
			*this = std::move(next);
		}
		catch (const std::exception& ex)
		{
			Log::error(ex.what());
			notice_ = label("invalid");
			return;
		}
	}
	else current_ = (current_ + (index == 0 ? presets_.size()-1 : 1)) % presets_.size();
	start(scene);
}

bool BattleTraining::handleEvent(const sf::Event& event, const sf::RenderWindow& window, BattleScene& scene)
{
	using Key = sf::Keyboard::Key;
	constexpr std::array keys{Key::F2, Key::F3, Key::F4, Key::F5, Key::F6};
	if (const auto* press = event.getIf<sf::Event::KeyPressed>())
	{
		const auto it = std::find(keys.begin(), keys.end(), press->code);
		if (it == keys.end()) return false;
		command(static_cast<int>(it - keys.begin()), scene);
		return true;
	}
	const auto hit = [&](sf::Vector2i pos) {
		const auto point = window.mapPixelToCoords(pos, controlView(window.getSize(), ui_->canvas));
		for (int i = 0; i < static_cast<int>(buttons_.size()); ++i)
			if (buttons_[i].contains(point)) return i;
		return -1;
	};
	if (event.is<sf::Event::FocusLost>() || event.is<sf::Event::MouseLeft>()) pressed_ = hovered_ = -1;
	if (const auto* move = event.getIf<sf::Event::MouseMoved>())
	{
		hovered_ = hit(move->position);
		return pressed_ >= 0 || (hovered_ >= 0 && !scene.panning());
	}
	if (const auto* down = event.getIf<sf::Event::MouseButtonPressed>(); down && down->button == sf::Mouse::Button::Left)
	{
		pressed_ = hit(down->position);
		if (pressed_ < 0) notice_.clear();
		return pressed_ >= 0;
	}
	if (const auto* up = event.getIf<sf::Event::MouseButtonReleased>(); up && up->button == sf::Mouse::Button::Left && pressed_>=0)
	{
		const auto index = pressed_;
		pressed_ = -1;
		if (hit(up->position) == index) command(index, scene);
		return true;
	}
	return false;
}

void BattleTraining::draw(sf::RenderTarget& target, const sf::Font& fallback, const BattleScene& scene) const
{
	const auto previous = target.getView();
	target.setView(controlView(target.getSize(), ui_->canvas));
	const auto& style = ui_->battleHud.style;
	const auto& cmd = style.command;
	const auto& font = ui_->available() ? ui_->font() : fallback;
	const auto ink = ui_->available() && ui_->colors.contains("text") ? ui_->color("text").sf() : cmd.hoverEdge;
	const auto panel = [&](sf::FloatRect box, const std::string& value, bool emphasis, bool hover) {
		const auto edge = hover ? cmd.hoverEdge : emphasis ? cmd.selected : cmd.edge;
		drawUiFrame(target, style.frame, box, cmd.cut, edge, hover || emphasis ? cmd.selectedStroke : cmd.stroke);
		sf::Text text(font, sf::String::fromUtf8(value.begin(), value.end()), ui_->fontHint);
		const auto bounds = text.getLocalBounds();
		text.setFillColor(emphasis || hover ? cmd.selected : ink);
		text.setOrigin(bounds.getCenter());
		text.setPosition(box.getCenter());
		if (bounds.size.x > box.size.x - 18.f)
		{
			const float ratio = (box.size.x - 18.f) / bounds.size.x;
			text.setScale({ratio,ratio});
		}
		target.draw(text);
	};
	const auto& p = presets_[current_];
	const auto roll = *scene.session().tactics().training;
	const auto mode = label(roll == TrainingRoll::Natural ? "natural" : roll == TrainingRoll::Hit ? "hit" :
		roll == TrainingRoll::Miss ? "miss" : "crit");
	const std::array options{label("prev"),label("next"),mode,label("reload"),label("replay")};
	panel(title_, label("title") + "   " + std::to_string(current_+1) + " / "
		+ std::to_string(presets_.size()) + "     " + p.label, true, false);
	for (int i = 0; i < static_cast<int>(buttons_.size()); ++i)
		panel(buttons_[i], "F"+std::to_string(i+2)+"  "+options[i], i == 2 && roll != TrainingRoll::Natural, hovered_==i);
	if (!notice_.empty()) panel(detail_, notice_, true, false);
	target.setView(previous);
}

void BattleTraining::check(BattleScene& scene, const sf::RenderWindow& window, const std::function<void(const std::string&)>& capture)
{
	KeyManager input;
	auto& battle = scene.controller_;
	const auto settle = [&]() {
		for (int tick = 0; tick < 600 && battle.inputState() == BattleInputState::Animating; ++tick)
			scene.update(.05f, input);
		if (!scene.active() || battle.inputState() == BattleInputState::Animating)
			fail(presets_[current_].id + " training animation did not finish");
	};
	const auto first = current_;
	const auto press = [&](sf::Keyboard::Key key) {
		if (!handleEvent(sf::Event::KeyPressed{key}, window, scene)) fail("unhandled training key");
	};
	press(sf::Keyboard::Key::F2);
	if (current_ != (first + presets_.size() - 1) % presets_.size()) fail("previous preset failed");
	const auto point = window.mapCoordsToPixel(buttons_[1].getCenter(), controlView(window.getSize(), ui_->canvas));
	if (!handleEvent(sf::Event::MouseButtonPressed{sf::Mouse::Button::Left, point}, window, scene)
		|| !handleEvent(sf::Event::MouseButtonReleased{sf::Mouse::Button::Left, point}, window, scene)
		|| current_ != first) fail("next preset click failed");
	press(sf::Keyboard::Key::F3);
	press(sf::Keyboard::Key::F2);
	press(sf::Keyboard::Key::F5);
	if (current_ != first || !notice_.empty()) fail("training preset navigation or reload failed");

	// Exercise real, viewport-scaled HUD events on a suitable preset without depending on actor IDs.
	const auto hud = [&] { return scene.renderer_.hudLayout(battle, *ui_); };
	const auto pixel = [&](sf::FloatRect rect) {
		return window.mapCoordsToPixel(rect.getCenter(), controlView(window.getSize(), ui_->canvas));
	};
	const auto send = [&](const sf::Event& event) {
		if (!scene.handleHudEvent(event, window, *ui_)) fail("HUD event reached battlefield");
	};
	const auto click = [&](sf::FloatRect rect) {
		const auto p = pixel(rect);
		send(sf::Event::MouseMoved{p});
		send(sf::Event::MouseButtonPressed{sf::Mouse::Button::Left, p});
		send(sf::Event::MouseButtonReleased{sf::Mouse::Button::Left, p});
	};
	bool checkedRoster = false;
	for (std::size_t i = 0; i < presets_.size(); ++i)
	{
		current_ = i;
		start(scene);
		settle();
		capture(std::to_string(current_ + 1));
		const auto initial = hud();
		if (battle.inputState() == BattleInputState::BattleEnded || !ui_->battleHud.style.roster.visible) continue;
		std::size_t row = 0;
		for (const auto& unit : scene.session().units())
		{
			if (unit.team != Team::Player) continue;
			if (row >= initial.allies.size() || initial.allies[row++].unit != &unit) fail("missing or reordered ally");
		}
		if (row != initial.allies.size()) fail("enemy on ally roster");
		if (checkedRoster || battle.inputState() != BattleInputState::FreeCursor || !scene.session().tactics().teamTurns)
			continue;
		const auto ally = std::find_if(initial.allies.begin(), initial.allies.end(), [&](const auto& entry) {
			return entry.unit->id != scene.session().activeId() && entry.unit->turnState == UnitTurnState::Ready;
		});
		if (ally == initial.allies.end()) continue;
		const auto verifySelection = [&] {
			const auto layout = hud();
			if (battle.selectedUnit() != ally->unit || battle.inputState() != BattleInputState::UnitCommand)
				fail("ally selection failed");
			if (layout.allies.size() != initial.allies.size()) fail("roster size changed");
			for (std::size_t j = 0; j < layout.allies.size(); ++j)
				if (layout.allies[j].unit != initial.allies[j].unit || layout.allies[j].panel != initial.allies[j].panel)
					fail("selection moved ally row");
		};
		const auto verifyCommands = [&] {
			const auto layout = hud();
			constexpr std::array expected{BattleMenuAction::Move, BattleMenuAction::Attack,
				BattleMenuAction::Skill, BattleMenuAction::Item, BattleMenuAction::Defend};
			if (layout.commands.size() != expected.size()) fail("unexpected action menu size");
			const std::size_t firstRow = battle.actionAvailable(BattleMenuAction::Move) ? 0 : 1;
			if (firstRow && layout.commands.front().size.x) fail("unavailable move button blocks input");
			for (std::size_t j = firstRow; j < layout.commands.size(); ++j)
			{
				const auto& rect = layout.commands[j];
				const auto hit = layout.hit(rect.getCenter(), battle.inputState());
				if (!hit || hit->control != BattleHudControl::Command || hit->commandFocus != expected[j])
					fail("unexpected action button");
				if (rect.position.x < 0 || rect.position.y < 0 || rect.position.x + rect.size.x > ui_->canvas.x
					|| rect.position.y + rect.size.y > ui_->canvas.y) fail("command outside viewport");
				if (j == firstRow) continue;
				const auto& prev = layout.commands[j - 1];
				const float spacing = rect.position.y - prev.position.y - prev.size.y;
				if (rect.position.x != prev.position.x || rect.size != prev.size
					|| std::abs(spacing - ui_->battleHud.gap * .5f) > .01f) fail("action buttons not in a fixed column");
				if (spacing <= .01f) continue;
				for (float part : {.25f, .75f})
				{
					const sf::Vector2f p{rect.getCenter().x, rect.position.y - spacing*part};
					const auto hitGap = layout.hit(p, battle.inputState());
					if (!hitGap || hitGap->control != BattleHudControl::Surface
						|| hitGap->commandFocus != expected[part < .5f ? j : j-1]) fail("command gap hit test");
				}
			}
			const auto& sprites = scene.renderer_.unitSprites_;
			const auto actor = std::find_if(sprites.begin(), sprites.end(), [&](const auto& entry) {
				return battle.selected() == entry.id;
			});
			if (actor == sprites.end()) fail("no actor for command column");
			const auto& middle = layout.commands[static_cast<std::size_t>(BattleMenuAction::Skill)];
			const auto& config = ui_->battleHud;
			const auto offset = config.style.layout.commandOffset;
			const float left = actor->hudBounds.position.x + actor->hudBounds.size.x + config.gap + offset.x;
			if (std::abs(middle.position.x - left) > .01f
				|| std::abs(middle.getCenter().y - actor->hudBounds.getCenter().y - offset.y) > .01f)
				fail("command column shifted away from the selected actor");
			return middle.getCenter() - actor->hudBounds.getCenter();
		};
		const auto active = std::find_if(initial.allies.begin(), initial.allies.end(), [&](const auto& entry) {
			return entry.unit->id == scene.session().activeId();
		});
		if (active == initial.allies.end()) fail("active ally missing from roster");
		click(active->panel);
		send(sf::Event::MouseMoved{pixel(hud().commands[static_cast<std::size_t>(BattleMenuAction::Defend)])});
		if (battle.menuAction() != BattleMenuAction::Defend) fail("defend did not receive focus");
		click(ally->panel);
		verifySelection();
		if (battle.menuAction() != BattleMenuAction::Attack) fail("command focus carried over to another ally");
		capture("commands");
		const auto beforeMove = verifyCommands();
		const auto id = ally->unit->id;
		const auto origin = ally->unit->cell;
		const auto direction = ally->unit->direction;
		const auto mp = ally->unit->mp;
		const auto rollback = hud().rollback;
		click(rollback);
		if (battle.selected() || battle.inputState() != BattleInputState::FreeCursor || hud().rollback.size.x)
			fail("rollback did not cancel ally selection");
		const auto& sprites = scene.renderer_.unitSprites_;
		const auto sprite = std::find_if(sprites.begin(), sprites.end(), [&](const auto& entry) {
			return entry.id == ally->unit->id;
		});
		if (sprite == sprites.end()) fail("selected ally missing on map");
		const auto bounds = sprite->sprite.getGlobalBounds();
		const auto point = bounds.getCenter();
		const auto cell = scene.cellAt(point, {});
		if (cell != ally->unit->cell) fail("map sprite hit test failed");
		scene.pressPrimary(point, cell);
		scene.releasePrimary();
		verifySelection();
		checkedRoster = true;
		if (!battle.actionAvailable(BattleMenuAction::Skill)) continue;
		const auto skillButton = hud().commands[static_cast<std::size_t>(BattleMenuAction::Skill)];
		click(skillButton);
		const auto skills = hud();
		if (battle.inputState() != BattleInputState::ChoosingSkill || skills.skillRows.empty()
			|| skills.commands.front().size.x) fail("skill list failed");
		if (std::abs(skills.skills.position.x - skillButton.position.x) > .01f
			|| std::abs(skills.skills.getCenter().y - skillButton.getCenter().y) > .01f)
			fail("nearby units displaced the skill list");
		const auto p = pixel(skills.skillRows.back());
		send(sf::Event::MouseMoved{p});
		if (battle.choiceIndex() != skills.skillRows.size() - 1) fail("skill hover did not focus its row");
		send(sf::Event::MouseWheelScrolled{sf::Mouse::Wheel::Vertical, 1.f, p});
		if (battle.choiceIndex() != (skills.skillRows.size() > 1 ? skills.skillRows.size() - 2 : 0)) fail("skill wheel focus");
		capture("skills");
		click(skills.allies.front().panel);
		if (battle.inputState() != BattleInputState::ChoosingSkill) fail("roster click cast a skill");

		// A skill with no target should still enter range preview and wait for an explicit cancel.
		for (std::size_t j = 0; j < skills.skillRows.size(); ++j)
		{
			const auto& skill = ally->unit->skills[skills.firstSkill + j];
			if (!scene.session().usableSkill(id, skill) || !scene.session().skillTargets(id, skill).empty()) continue;
			click(skills.skillRows[j]);
			if (battle.inputState() != BattleInputState::ChoosingTarget || !battle.targetingSkill()
				|| !battle.attackTargetIds().empty() || battle.targetUnit() || hud().rollback != rollback)
				fail("no-target skill preview unavailable");
			capture("range");
			scene.clickCell(origin, true);
			scene.update(.25f, input);
			if (battle.inputState() != BattleInputState::ChoosingTarget || scene.session().unit(id)->mp != mp
				|| scene.session().unit(id)->turnState != UnitTurnState::Ready) fail("empty cast consumed action or MP");
			click(rollback);
			if (battle.inputState() != BattleInputState::UnitCommand) fail("rollback did not exit targeting");
			click(hud().commands[static_cast<std::size_t>(BattleMenuAction::Skill)]);
			break;
		}
		click(rollback);
		if (battle.inputState() != BattleInputState::UnitCommand) fail("rollback did not close skill list");

		// Picking a visible tile directly remains a shortcut, even with a dedicated Move button.
		const auto& reachable = battle.moveTiles().reachable;
		const auto dest = std::find_if(reachable.begin(), reachable.end(), [&](Cell at) {
			return !scene.session().board().occupant(at);
		});
		if (dest == reachable.end()) continue;
		const Cell destination = *dest;
		scene.clickCell(destination, true);
		settle();
		if (!battle.selectedUnit() || battle.selectedUnit()->cell != destination
			|| battle.inputState() != BattleInputState::UnitCommand) fail("direct movement failed");
		if (battle.actionAvailable(BattleMenuAction::Move)) fail("second move available after moving");
		capture("move");
		const auto afterMove = verifyCommands();
		// Projecting world coordinates through the window may round by one pixel.
		if (std::abs(beforeMove.x - afterMove.x) > 1.5f || std::abs(beforeMove.y - afterMove.y) > 1.5f)
			fail("command column changed position relative to actor after move");
		click(hud().commands[static_cast<std::size_t>(BattleMenuAction::Defend)]);
		if (battle.inputState() != BattleInputState::ChoosingFacing) fail("wait did not request a direction");
		click(rollback);
		if (battle.inputState() != BattleInputState::UnitCommand || battle.selectedUnit()->cell != destination)
			fail("rollback skipped facing cancellation");
		click(rollback);
		if (battle.selected() != id || battle.inputState() != BattleInputState::UnitCommand
			|| battle.selectedUnit()->cell != origin || battle.selectedUnit()->direction != direction
			|| battle.selectedUnit()->turnState != UnitTurnState::Ready || scene.session().board().occupant(origin) != id
			|| scene.session().board().occupant(destination)) fail("rollback did not restore the original position");
		capture("rollback");
		verifyCommands();

		// The same pixel that hit a command should pick the tile underneath once Move is pressed.
		const auto commands = hud().commands;
		const auto& move = commands[static_cast<std::size_t>(BattleMenuAction::Move)];
		click(move);
		if (battle.inputState() != BattleInputState::ChoosingMove || hud().rollback != rollback)
			fail("move did not enter destination selection");
		click(rollback);
		if (battle.inputState() != BattleInputState::UnitCommand || battle.selected() != id
			|| hud().commands != commands) fail("cancel move did not restore commands");
		click(move);
		capture("destination");
		for (const auto& rect : hud().commands)
			if (rect.size.x > 0.f) fail("command still covers the map in move mode");
		const auto& view = window.getView();
		const auto mapOrigin = scene.frameOrigin(view.getCenter(), {}, 2.f * view.getCenter().x / view.getSize().x);
		const auto& destinations = battle.moveTiles().reachable;
		for (const auto& rect : commands)
		{
			const auto at = pixel(rect);
			const auto world = window.mapPixelToCoords(at);
			const auto tile = scene.cellAt(world, mapOrigin);
			if (!tile || *tile == origin || std::find(destinations.begin(), destinations.end(), *tile) == destinations.end())
				continue;
			if (scene.handleHudEvent(sf::Event::MouseButtonPressed{sf::Mouse::Button::Left, at}, window, *ui_))
				fail("hidden command intercepted a reachable tile");
			scene.pressPrimary(world, tile);
			scene.releasePrimary();
			settle();
			if (battle.inputState() != BattleInputState::UnitCommand || battle.selected() != id
				|| battle.selectedUnit()->cell != *tile) fail("could not move to previously covered tile");
			capture("uncovered");
			break;
		}
	}

	// Use a fresh preset. Check disabled rows, cancellation after moving, a real HUD click and MP feedback.
	for (std::size_t i=0; i<presets_.size(); ++i)
	{
		current_ = i;
		start(scene);
		settle();
		auto& session = battle.session();
		const auto& stock = session.supplies();
		const auto water = std::find_if(stock.begin(),stock.end(),[](const auto& s) { return s.item.stat=="mp"; });
		const auto hpItem = std::find_if(stock.begin(),stock.end(),[](const auto& s) { return s.item.stat=="hp"; });
		if (water==stock.end() || hpItem==stock.end() || !session.tactics().teamTurns
			|| battle.inputState()!=BattleInputState::FreeCursor || std::count_if(session.units().begin(),session.units().end(),
				[](const auto& u){return u.team==Team::Player && u.turnState==UnitTurnState::Ready;}) < 2) continue;
		const auto id = session.activeId();
		auto* actor = session.unit(id);
		if (!actor || actor->team!=Team::Player || !actor->base.maxMp) continue;
		scene.clickCell(actor->cell,true);
		const auto& reach = battle.moveTiles().reachable;
		const auto dest = std::find_if(reach.begin(),reach.end(),[&](Cell at){return !session.board().occupant(at);});
		if (dest==reach.end()) continue;
		const auto cell = *dest;
		const auto partner = std::find_if(session.units().begin(),session.units().end(),[&](const auto& u){
			return u.id!=id && u.team==Team::Player && u.base.maxMp>0 && u.turnState==UnitTurnState::Ready
				&& water->inRange(cell,u.cell);
		});
		if (partner==session.units().end()) continue;
		const auto allyId = partner->id;
		const auto mpRow = static_cast<std::size_t>(water-stock.begin());
		const auto hpRow = static_cast<std::size_t>(hpItem-stock.begin());
		const auto qty = water->count;
		scene.clickCell(cell,true);
		settle();
		actor = session.unit(id);
		actor->hp = actor->base.maxHp;
		actor->mp = actor->base.maxMp;
		auto* receiver = session.unit(allyId);
		receiver->hp = receiver->base.maxHp;
		receiver->mp = 0;
		scene.update(.01f,input);
		const int gain = session.supplies()[mpRow].recovery(*actor,*receiver);
		const auto useKey = [&](KeyAction key) {
			input.reset();
			input.handle(sf::Event::KeyPressed{input.binding(key)});
			scene.update(.01f,input);
			input.reset();
		};
		capture("items_moved");
		// Sweep every screen pixel in both directions. The gap must never restore Attack or reach the map.
		{
			const auto layout = hud();
			const auto& skill = layout.commands[static_cast<std::size_t>(BattleMenuAction::Skill)];
			const auto& item = layout.commands[static_cast<std::size_t>(BattleMenuAction::Item)];
			const auto a = pixel(skill), b = pixel(item);
			if (a.y >= b.y) fail("skill and item buttons not visible");
			const auto cursor = battle.cursor();
			const auto view = controlView(window.getSize(), ui_->canvas);
			const float middle = (skill.getCenter().y + item.getCenter().y) * .5f;
			for (int dir : {1, -1})
			{
				const int start = dir > 0 ? a.y : b.y, finish = dir > 0 ? b.y : a.y;
				for (int y = start; y != finish + dir; y += dir)
				{
					const sf::Vector2i p{a.x, y};
					send(sf::Event::MouseMoved{p});
					const auto pos = window.mapPixelToCoords(p, view);
					const auto expected = pos.y < middle ? BattleMenuAction::Skill : BattleMenuAction::Item;
					if (battle.menuAction() != expected) fail("command focus lost between skill and item");
					if (dir > 0 && (y == a.y || y == b.y || y == (a.y+b.y)/2))
						capture(y == a.y ? "hover_skill" : y == b.y ? "hover_item" : "hover_gap");
				}
			}
			const auto previous = battle.menuAction();
			const sf::Vector2i mid{a.x, (a.y+b.y)/2};
			const auto pos = window.mapPixelToCoords(mid, view);
			if (!skill.contains(pos) && !item.contains(pos))
			{
				send(sf::Event::MouseButtonPressed{sf::Mouse::Button::Left, mid});
				send(sf::Event::MouseButtonReleased{sf::Mouse::Button::Left, mid});
			}
			if (battle.inputState() != BattleInputState::UnitCommand || battle.menuAction() != previous
				|| battle.cursor() != cursor) fail("command hover or gap click changed battle state");
			for (const auto action : {BattleMenuAction::Skill, BattleMenuAction::Item})
			{
				const auto& rect = layout.commands[static_cast<std::size_t>(action)];
				send(sf::Event::MouseMoved{pixel(rect)});
				const auto outside = window.mapCoordsToPixel({rect.position.x - 12.f, rect.getCenter().y}, view);
				if (scene.handleHudEvent(sf::Event::MouseMoved{outside}, window, *ui_))
					fail("command focus blocked the battlefield");
				scene.hoverCell(receiver->cell);
				scene.update(.01f, input);
				if (battle.inputState() != BattleInputState::UnitCommand || battle.menuAction() != action
					|| battle.cursor() != receiver->cell) fail("command focus lost outside menu");
				capture(action == BattleMenuAction::Skill ? "focus_skill_outside" : "focus_item_outside");
			}
			useKey(KeyAction::BattleCommandNext);
			if (scene.hudPointer_ || battle.menuAction() != BattleMenuAction::Defend)
				fail("keyboard did not continue from item focus");
			Log::info("command hover, focus retention and keyboard passed: " + std::to_string(2*(b.y-a.y+1)) + " pointer positions");
		}
		useKey(KeyAction::Inventory);
		if (battle.inputState()!=BattleInputState::ChoosingItem || battle.choiceIndex()!=mpRow)
			fail("inventory shortcut after moving");
		const auto selectRow = [&](std::size_t index) {
			const auto layout = hud();
			if (index<layout.firstSkill || index>=layout.firstSkill+layout.skillRows.size())
				fail("item not on expected page");
			click(layout.skillRows.at(index-layout.firstSkill));
		};
		selectRow(hpRow);
		if (battle.inputState()!=BattleInputState::ChoosingItem || actor->turnState!=UnitTurnState::Moved)
			fail("full item consumed turn");
		click(hud().rollback);
		if (battle.inputState()!=BattleInputState::UnitCommand || actor->cell!=cell
			|| session.supplies()[mpRow].count!=qty) fail("item cancel changed move or stock");
		click(hud().commands[static_cast<std::size_t>(BattleMenuAction::Item)]);
		capture("items");
		selectRow(mpRow);
		if (!battle.targetingItem() || battle.targetingSkill() || battle.targetUnit()!=receiver)
			fail("expected another ally when user MP full");
		scene.clickCell(actor->cell,true);
		if (!battle.targetingItem()) fail("full actor received item");
		click(hud().rollback);
		if (!battle.choosingList() || session.supplies()[mpRow].count!=qty || actor->cell!=cell)
			fail("item targeting rollback changed quantity or movement");
		selectRow(mpRow);
		capture("item_target");
		const auto targetHud = hud();
		const auto panel = std::find_if(targetHud.allies.begin(),targetHud.allies.end(),[&](const auto& u){return u.unit==receiver;});
		if (panel==targetHud.allies.end() || panel->mpChange!=gain) fail("missing MP prediction");
		click(panel->portrait);
		if (battle.inputState()!=BattleInputState::Animating) fail("item click did not begin recovery");
		scene.update(.2f,input);
		const auto* shown = battle.presentation().visual(allyId);
		if (!shown || shown->hitLabel!=HitLabel::ItemMp || shown->mp!=gain || shown->popup!=gain
			|| shown->hp!=receiver->hp || receiver->mp!=0 || session.supplies()[mpRow].count!=qty)
			fail("MP item visual or premature inventory commit");
		capture("item_recovery");
		settle();
		if (session.unit(allyId)->mp!=gain || session.unit(allyId)->turnState!=UnitTurnState::Ready
			|| session.unit(id)->mp!=session.unit(id)->base.maxMp || session.unit(id)->cell!=cell || session.unit(id)->turnState!=UnitTurnState::Acted
			|| session.supplies()[mpRow].count!=qty-1 || battle.selected() || session.activeId()==id
			|| session.phase()!=BattlePhase::PlayerPhase || session.undoMove()) fail("post-move item did not end just one action");
		capture("item_next");
		if (!scene.replayTrainingAction()) fail("cannot replay training item");
		settle();
		if (session.supplies()[mpRow].count!=qty-1 || session.unit(allyId)->mp!=gain
			|| session.unit(id)->cell!=cell || session.unit(id)->turnState!=UnitTurnState::Acted)
			fail("item replay accumulated usage or lost position");
		Log::info("training item targeting, post-move ally recovery, action end and replay passed");
		break;
	}

	// Reference cases run through the same controls and animation commits as interactive play.
	const auto checks = trainingFile("checks.json");
	if (number(checks, "version", 0) != 1 || !checks.at("actions").is_array()) fail("invalid training checks");
	int index = 0, executed = 0;
	std::size_t recordSpells = 0;
	getenv_s(&recordSpells, nullptr, 0, "MAP_TOOL_CAPTURE_SPELLS");
	const auto cell = [](const Json& xy) { return Cell{xy.at(0).get<int>(), xy.at(1).get<int>()}; };
	for (const auto& test : checks.at("actions"))
	{
		const auto id = test.at("preset").get<std::string>();
		const auto at = "training check " + std::to_string(++index) + " " + id;
		const auto it = std::find_if(presets_.begin(), presets_.end(), [&](const auto& p){return p.id == id;});
		if (it == presets_.end()) fail(at + " missing preset");
		current_ = static_cast<std::size_t>(it - presets_.begin());
		start(scene);
		settle();
		const auto mode = test.value("mode", "hit");
		if (mode == "natural" && !scene.session().tactics().rules) continue;
		if (test.contains("traits") && (!scene.session().tactics().rules || !scene.session().tactics().rules->traits.enabled)) continue;
		if (test.contains("elements") && !scene.session().tactics().useElements) continue;
		if ((test.contains("statusOdds") || test.contains("removals")) &&
			(!scene.session().tactics().rules || scene.session().tactics().rules->statuses.empty())) continue;
		++executed;
		const auto wanted = mode == "natural" ? TrainingRoll::Natural : mode == "hit" ? TrainingRoll::Hit :
			mode == "miss" ? TrainingRoll::Miss : TrainingRoll::Critical;
		if (mode != "natural" && mode != "hit" && mode != "miss" && mode != "critical") fail(at + " invalid mode");
		for (int i = 0; i < 4 && *scene.session().tactics().training != wanted; ++i) press(sf::Keyboard::Key::F4);
		if (*scene.session().tactics().training != wanted) fail(at + " unavailable mode");
		const auto actor = test.at("actor").get<BattleUnitId>();
		const auto target = test.at("target").get<BattleUnitId>();
		if (!scene.session().unit(actor) || !scene.session().unit(target)) fail(at + " missing unit");
		scene.clickCell(scene.session().unit(actor)->cell, true);
		if (battle.selected() != actor) fail(at + " cannot select ally");
		const auto& tiles = battle.moveTiles().reachable;
		for (const auto& xy : test.value("blocked", Json::array()))
			if (std::find(tiles.begin(), tiles.end(), cell(xy)) != tiles.end()) fail(at + " illegal destination");
		if (test.contains("move"))
		{
			const auto destination = cell(test.at("move"));
			scene.clickCell(destination, true);
			settle();
			if (scene.session().unit(actor)->cell != destination) fail(at + " movement failed");
		}
		const auto aim = scene.session().unit(target)->cell;
		if (test.contains("skill"))
		{
			const auto& skills = scene.session().unit(actor)->skills;
			const auto skill = std::find(skills.begin(), skills.end(), test.at("skill").get<std::string>());
			if (skill == skills.end()) fail(at + " missing skill");
			battle.selectCommand(BattleMenuAction::Skill);
			battle.selectSkill(static_cast<std::size_t>(skill - skills.begin()));
			scene.hoverCell(aim);
		}
		else scene.clickCell(aim, true);
		if (!battle.targetingSkill() || battle.targetUnit() != scene.session().unit(target))
			fail(at + " targeting failed");
		const auto preview = hud();
		if (preview.target.unit)
		{
			click(preview.target.panel);
			if (battle.inputState() != BattleInputState::ChoosingTarget) fail(at + " target panel cast a skill");
		}
		if (test.contains("targets") && test.at("targets") != battle.attackTargetIds())
			fail(at + " incorrect target options " + Json(battle.attackTargetIds()).dump());
		if (test.contains("removals"))
		{
			Json actual = Json::array();
			for (auto id : battle.statusTargets())
				for (const auto& entry : BattleResolver::removals(*scene.session().unit(id),*battle.targetingSkill()))
					actual.push_back({id,entry.tag,entry.stacks,entry.remaining});
			if (actual != test.at("removals")) fail(at + " removal preview " + actual.dump());
		}
		if (test.contains("statusOdds"))
		{
			const auto& session = scene.session();
			Json actual = Json::array();
			for (const auto recipient : battle.statusTargets())
			{
				const auto status = BattleResolver::status(session.tactics(), *session.unit(actor),
					*session.unit(recipient), *battle.targetingSkill(), manhattan(aim,session.unit(recipient)->cell));
				actual.push_back({recipient, status.chanceBp / 100.0, status.effect.turns});
			}
			if (actual != test.at("statusOdds")) fail(at + " status preview " + actual.dump());
		}
		if (test.contains("elements"))
		{
			const auto& session = scene.session();
			Json actual = Json::array();
			for (const auto recipient : battle.elementTargets())
			{
				const auto hit = BattleResolver::forecast(session.board(), session.tactics(), *session.unit(actor),
					*session.unit(recipient), *battle.targetingSkill(), false, manhattan(aim,session.unit(recipient)->cell));
				actual.push_back({recipient, hit.typePercent, hit.matchPercent, hit.shownDamage()});
			}
			if (actual != test.at("elements")) fail(at + " elemental preview " + actual.dump());
		}
		if (test.contains("forecast"))
		{
			const auto& session = scene.session();
			const auto& from = *session.unit(actor);
			const auto& skill = *battle.targetingSkill();
			const auto& to = *session.unit(session.recipients(from, *session.unit(target), skill).front());
			const auto hit = BattleResolver::forecast(session.board(), session.tactics(), from, to, skill);
			const Json actual = {hit.hitBp / 100.0, hit.criticalRateBp / 100.0, hit.damage, hit.criticalDamage, hit.killBp, hit.counterBp};
			if (actual != test.at("forecast")) fail(at + " forecast=" + actual.dump());
			const auto odds = battle.oddsText();
			if (odds.empty() || odds != battle.oddsText()) fail(at + " unstable preview");
			Log::info(at + " " + odds + " " + breakdown(battle));
		}
		if (test.contains("traits"))
		{
			const auto expected = test.at("traits").get<std::set<std::pair<BattleUnitId, std::string>>>();
			if (battle.previewTraits() != expected || battle.previewTraits() != expected) fail(at + " trait forecast changed");
			for (const auto& u : scene.session().units())
				for (const auto& slot : u.traits)
					if (slot.used) fail(at + " preview consumed a trait");
		}
		capture("aim-" + std::to_string(index));
		const auto* skill = battle.targetingSkill();
		const int priorHp = scene.session().unit(target)->hp;
		scene.clickCell(aim, true);
		Json firstStatuses, firstStacks;
		for (int pass = 0; pass < 2; ++pass)
		{
			if (pass) press(sf::Keyboard::Key::F6);
			if (battle.inputState() != BattleInputState::Animating || !notice_.empty()) fail(at + " action failed");
			if (!pass && recordSpells && test.value("recordCast",false) && skill->motion.visual)
			{
				const auto& view = battle.presentation();
				const int frames = static_cast<int>(std::ceil((view.castLead() + skill->motion.cast +
					skill->motion.travel + skill->motion.visual->duration) * 25.f));
				for (int frame = 0; frame <= frames; ++frame)
				{
					if (frame) battle.update(.04f, input);
					capture("cast-" + std::to_string(index) + "-" + std::to_string(1000+frame));
				}
			}
			if (skill->effect == SkillEffect::Heal && skill->motion.visual && skill->motion.cast >= 0.f)
			{
				const auto& motion = skill->motion;
				const float lead = battle.presentation().castLead();
				if (lead > 0.f)
				{
					battle.update(lead * .5f, input);
					const auto& view = battle.presentation();
					const auto& caster = *view.visual(actor);
					if (caster.pose != "battle_cast" || caster.dashing || caster.offsetX || caster.offsetY ||
						view.effect() || view.visual(target)->hp != priorHp)
						fail(at + " healing preparation must stay in place before impact");
					if (!pass) capture("heal-prepare-" + std::to_string(index));
				}
				battle.update(lead * .5f + motion.cast + motion.travel + motion.visual->duration * .4f, input);
				const auto& shown = *battle.presentation().visual(target);
				const auto& effect = battle.presentation().effect();
				if (!effect || effect->phase != EffectPhase::Impact || effect->target != target ||
					shown.hitLabel != HitLabel::Heal || shown.popup != shown.hp - priorHp)
					fail(at + " healing effect and HP indicator");
				if (!pass) capture("heal-" + std::to_string(index));
			}
			if (!pass && (mode == "critical" || mode == "miss" || test.contains("indicator")))
			{
				const auto indicator = test.value("indicator", "");
				const auto expected = indicator == "survive" ? HitLabel::Survived : indicator == "resist" ? HitLabel::Resisted :
					indicator == "skip" || indicator == "status" ? HitLabel::Status :
					indicator == "immune" ? HitLabel::Immune : mode == "critical" ? HitLabel::Critical : HitLabel::Miss;
				bool seen = false;
				for (int tick = 0; tick < 600 && battle.inputState() == BattleInputState::Animating; ++tick)
				{
					scene.update(.025f, input);
					const auto* visual = battle.presentation().visual(target);
					if (!visual) continue;
					const bool matches = indicator == "cleanse" ? visual->statusResult == BattleEvent::StatusResult::Cleansed :
						indicator == "dispel" ? visual->statusResult == BattleEvent::StatusResult::Dispelled :
						indicator == "tick" ? visual->statusResult == BattleEvent::StatusResult::Tick :
						indicator == "resistedHit" ? visual->statusResult == BattleEvent::StatusResult::Resisted && visual->popup < 0 :
						visual->hitLabel == expected;
					if (matches)
					{
						capture("result-" + std::to_string(index));
						seen = true;
						break;
					}
				}
				if (!seen) fail(at + " no hit indicator");
			}
			settle();
			std::vector<int> hp;
			for (const auto& u : scene.session().units()) hp.push_back(u.hp);
			Json statuses = Json::array(), stacks = Json::array();
			for (const auto& u : scene.session().units())
				for (const auto& [tag, effect] : u.statuses)
				{
					statuses.push_back({u.id, tag, effect.turns});
					stacks.push_back({u.id, tag, effect.stacks});
				}
			if (!pass) firstStacks = stacks;
			if (stacks != firstStacks || (test.contains("stacks") && stacks != test.at("stacks")))
				fail(at + " status stacks " + stacks.dump());
			if (test.contains("active") && scene.session().activeId() != test.at("active"))
				fail(at + " wrong active unit " + std::to_string(scene.session().activeId()));
			if (!pass) firstStatuses = statuses;
			if (statuses != firstStatuses || (test.contains("statuses") && statuses != test.at("statuses")))
				fail(at + " status result " + statuses.dump());
			if (test.contains("stats"))
			{
				for (const auto& entry : test.at("stats"))
				{
					const auto* owner = scene.session().unit(entry.at(0).get<BattleUnitId>());
					const auto name = entry.at(1).get<std::string>();
					const auto key = std::find(battleStatKeys.begin(),battleStatKeys.end(),name);
					if (!owner || key == battleStatKeys.end()) fail(at + " invalid stat check " + entry.dump());
					const auto actual = owner->stat(static_cast<BattleStat>(key - battleStatKeys.begin()));
					if (actual != entry.at(2)) fail(at + " expected " + entry.dump() + " got " + std::to_string(actual));
				}
				if (!pass)
				{
					scene.hoverCell(aim);
					capture("stats-" + std::to_string(index));
				}
			}
			if (test.contains("skipped") && scene.session().unit(target)->skipsTurn() != test.at("skipped").get<bool>())
				fail(at + " incorrect status result");
			if (test.contains("shields"))
			{
				Json shields = Json::array();
				for (const auto& unit : scene.session().units())
					if (unit.shield > 0) shields.push_back({unit.id, unit.shield, unit.shieldTurns});
				if (shields != test.at("shields")) fail(at + " shield amounts and durations " + shields.dump());
			}
			if (test.contains("spent"))
			{
				std::map<std::string,int> spent;
				for (const auto& slot : scene.session().unit(target)->traits) spent[slot.id] = slot.used;
				if (test.at("spent") != Json(spent)) fail(at + " incorrect trait count");
			}
			const int mp = scene.session().unit(actor)->mp;
			if (test.at("hp") != hp || test.at("mp") != mp)
				fail(at + " pass=" + std::to_string(pass) + " HP=" + Json(hp).dump() + " MP=" + std::to_string(mp));
		}
	}
	Log::info("training checks passed: " + std::to_string(presets_.size()) + " presets, "
		+ std::to_string(executed) + " actions and replays");
}
}
