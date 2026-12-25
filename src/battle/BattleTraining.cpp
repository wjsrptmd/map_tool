#include "BattleTraining.hpp"
#include "BattleResolver.hpp"
#include "BattleRules.hpp"
#include "BattleSkills.hpp"
#include "../field/FieldView.hpp"
#include "../model/Localization.hpp"
#include "../model/MapFile.hpp"
#include "../util/Log.hpp"
#include "../ui/UiResources.hpp"
#include <nlohmann/json.hpp>
#include <algorithm>
#include <array>
#include <fstream>
#include <cstdint>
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
		"mpRegen", "passive", "infiniteHp", "defending", "traits", "flags", "element", "statusModifiers"}, at);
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
	keys(attributes, {"str", "agi", "vit", "end", "int", "wil", "heart"}, at + ".attributes");
	auto& a = unit.attributes;
	if (rules && rules->profile(unit.actorDefinitionId).attributes)
		a = *rules->profile(unit.actorDefinitionId).attributes;
	else a.agility = unit.base.agility;
	a = {number(attributes, "str", a.strength), number(attributes, "agi", a.agility),
		number(attributes, "vit", a.vitality), number(attributes, "end", a.endurance),
		number(attributes, "int", a.intelligence), number(attributes, "wil", a.willpower),
		number(attributes, "heart", a.heart)};
	const bool derived = rules && rules->profile(unit.actorDefinitionId).base;
	if (rules) rules->apply(unit);
	if (row.contains("statusModifiers") && rules && !rules->statuses.empty())
		rules->readStatusModifiers(unit.statusModifiers, row.at("statusModifiers"), at);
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
	if (hit.bonusPercent || hit.attackElement.empty())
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
	const auto detail = notice_.empty() ? breakdown(scene.controller_) : notice_;
	if (!detail.empty()) panel(detail_, detail, true, false);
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
	for (std::size_t i = 0; i < presets_.size(); ++i)
	{
		current_ = i;
		start(scene);
		settle();
		capture(std::to_string(current_ + 1));
	}

	// Reference cases run through the same controls and animation commits as interactive play.
	const auto checks = trainingFile("checks.json");
	if (number(checks, "version", 0) != 1 || !checks.at("actions").is_array()) fail("invalid training checks");
	int index = 0, executed = 0;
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
		if (test.contains("statusOdds") && (!scene.session().tactics().rules || scene.session().tactics().rules->statuses.empty())) continue;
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
		if (test.contains("statusOdds"))
		{
			const auto& session = scene.session();
			Json actual = Json::array();
			for (const auto recipient : battle.statusTargets())
			{
				const auto status = BattleResolver::status(session.tactics(), *session.unit(actor),
					*session.unit(recipient), *battle.targetingSkill());
				actual.push_back({recipient, status.percent, status.effect.turns});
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
					*session.unit(recipient), *battle.targetingSkill());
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
			const Json actual = {hit.hitPercent, hit.criticalPercent, hit.damage, hit.criticalDamage, hit.killBp, hit.counterBp};
			if (actual != test.at("forecast")) fail(at + " forecast=" + actual.dump());
			const auto odds = battle.oddsText();
			if (odds.empty() || odds != battle.oddsText()) fail(at + " unstable preview");
			Log::info(at + " " + odds);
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
		scene.clickCell(aim, true);
		Json firstStatuses;
		for (int pass = 0; pass < 2; ++pass)
		{
			if (pass) press(sf::Keyboard::Key::F6);
			if (battle.inputState() != BattleInputState::Animating || !notice_.empty()) fail(at + " action failed");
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
					const bool matches = indicator == "tick" ? visual->statusResult == BattleEvent::StatusResult::Tick :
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
			Json statuses = Json::array();
			for (const auto& u : scene.session().units())
				for (const auto& [tag, effect] : u.statuses) statuses.push_back({u.id, tag, effect.turns});
			if (!pass) firstStatuses = statuses;
			if (statuses != firstStatuses || (test.contains("statuses") && statuses != test.at("statuses")))
				fail(at + " status result " + statuses.dump());
			if (test.contains("skipped") && scene.session().unit(target)->skipsTurn() != test.at("skipped").get<bool>())
				fail(at + " incorrect status result");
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
