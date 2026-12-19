#include "Game.hpp"
#include "battle/BattleResolver.hpp"
#include "battle/BattleSkills.hpp"
#include "util/Log.hpp"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <fstream>
#include <process.h>

namespace maptool
{
// Drive the real selection, movement, animation, AI, result and exit paths.
void BattleScene::playTestEncounter(bool expectDefeat, const std::function<void(OpeningCue)>& show)
{
	auto& session = controller_.session();
	KeyManager keys;
	if (expectDefeat)
		for (const auto& unit : session.units())
			if (unit.team == Team::Player) session.unit(unit.id)->hp = 1;
	const auto opening = controller_.opening();
	if (!opening.skill.empty())
	{
		const auto id = session.activeId();
		const auto actor = *session.unit(id);
		const auto targets = session.skillTargets(id, opening.skill);
		if (targets.empty() || !controller_.moveTiles().reachable.empty()
			|| controller_.actionAvailable(BattleMenuAction::Defend) || controller_.actionAvailable(BattleMenuAction::Attack))
			fail("invalid guided turn");
		const auto target = *session.unit(targets.front());
		const auto slot = std::find(actor.skills.begin(), actor.skills.end(), opening.skill) - actor.skills.begin();
		const auto choose = [&] {
			controller_.selectCommand(BattleMenuAction::Skill);
			controller_.selectSkill(static_cast<std::size_t>(slot));
			if (controller_.inputState() != BattleInputState::ChoosingTarget) fail("cannot select opening skill");
		};
		choose();
		clickCell(std::nullopt, false);
		if (session.unit(id)->skills != actor.skills || session.unit(id)->mp != actor.mp)
			fail("cancel changed opening skill");
		choose();
		clickCell(target.cell, true);
		const auto& skill = *findSkillDefinition(opening.replacement.empty() ? opening.skill : opening.replacement);
		if (takeOpeningCue() != OpeningCue::Cast || session.unit(id)->skills.at(slot) != skill.id)
			fail("wrong opening skill at cast");
		show(OpeningCue::Cast);
		controller_.update(.50f, keys);
		if (skill.projectile != Projectile::None)
		{
			const auto& shot = controller_.presentation().projectile();
			if (!shot || shot->kind != skill.projectile || shot->target != target.id) fail("missing opening projectile");
			show(OpeningCue::None);
		}
		controller_.update(10.f, keys);
		if (takeOpeningCue() != OpeningCue::AfterCast || session.unit(id)->mp != actor.mp - skill.cost
			|| session.unit(target.id)->hp != std::max(0, target.hp - BattleResolver::skillDamage(actor, target, skill)))
			fail("opening spell damage or cost mismatch");
		show(OpeningCue::AfterCast);
	}
	bool healed = false;
	for (int i = 0; i < 600 && active(); ++i)
	{
		const auto state = controller_.inputState();
		if (state == BattleInputState::BattleEnded)
		{
			clickCell(std::nullopt, true);
			break;
		}
		if (state == BattleInputState::Animating || state == BattleInputState::EnemyThinking)
		{
			controller_.update(10.f, keys);
			continue;
		}
		const auto id = session.activeId();
		const auto& actor = *session.unit(id);
		if (state == BattleInputState::FreeCursor || state == BattleInputState::UnitSelected)
			clickCell(actor.cell, true);
		else if (expectDefeat) controller_.selectCommand(BattleMenuAction::Defend);
		else if (!healed && !actor.skills.empty() && findSkillDefinition(actor.skills.front())->effect == SkillEffect::Heal
			&& !session.skillTargets(id, actor.skills.front()).empty())
		{
			const auto ally = *session.unit(session.skillTargets(id, actor.skills.front()).front());
			const auto& skill = *findSkillDefinition(actor.skills.front());
			const auto previousMp = actor.mp;
			controller_.selectCommand(BattleMenuAction::Skill);
			controller_.selectSkill(0);
			clickCell(ally.cell, true);
			controller_.update(10.f, keys);
			if (session.unit(ally.id)->hp != std::min(ally.base.maxHp, ally.hp + skill.power) || session.unit(id)->mp != previousMp - skill.cost)
				fail("healing skill did not restore HP");
			healed = true;
		}
		else if (auto targets = session.attackTargets(id); !targets.empty())
		{
			controller_.selectCommand(BattleMenuAction::Attack);
			clickCell(session.unit(targets.front())->cell, true);
		}
		else
		{
			int best = INT_MAX;
			Cell destination = actor.cell;
			for (const auto& foe : session.units())
				if (foe.team == Team::Enemy && foe.hp > 0) best = std::min(best, manhattan(actor.cell, foe.cell));
			for (const auto cell : controller_.moveTiles().reachable)
				for (const auto& foe : session.units())
					if (foe.team == Team::Enemy && foe.hp > 0 && manhattan(cell, foe.cell) < best)
					{
						best = manhattan(cell, foe.cell);
						destination = cell;
					}
			if (destination == actor.cell) controller_.selectCommand(BattleMenuAction::Defend);
			else clickCell(destination, true);
		}
	}
	const auto expected = expectDefeat ? BattleController::Outcome::Defeat : BattleController::Outcome::Victory;
	if (active() || outcome() != expected) fail("unexpected story battle outcome on " + session.mapId());
}

void FieldController::testInteriorView()
{
	if (!interior_) return;
	const auto backdrop = interior_->backdrop;
	const auto outdoorZoom = interior_->outdoorZoom;
	const float fit = cameraZoom();
	const auto size = sf::Vector2u(view_.designSize());
	const auto camera = currentCamera();
	const auto& map = maps_.current();
	for (int y = 0; y < map.height; ++y)
		for (int x = 0; x < map.width; ++x)
		{
			const Cell cell{ x, y };
			const auto world = standingPoint(float(x), float(y));
			const auto center = view_.designFromWorld(world, camera);
			onMouseMove(sf::Vector2i(center), size);
			if (!pointer_) fail("missed room pointer " + backdrop);
			if (storyAt(*pointer_, cell)) continue;
			const auto hover = hoverTarget(camera);
			if (maps_.walkable(cell))
			{
				if (hover.tile != cell || hover.focus != HoverFocus::Walkable || hover.center != center)
					fail("wrong room floor focus " + backdrop);
			}
			else if (hover.tile || hover.outline)
			{
				// A raised tread can be in front of a blocked cell on the back wall.
				if (!hover.tile || map.elevationAt(hover.tile->x, hover.tile->y) <= map.elevationAt(x, y))
					fail("focus on blocked room tile " + backdrop);
			}
		}
	onMouseMove({ 60, 60 }, size);
	const auto outside = hoverTarget(camera);
	if (outside.tile || outside.outline) fail("focus outside room");
	clearHover();

	onMouseWheel(1.f);
	setInterior(backdrop);
	if (std::abs(cameraZoom() - fit - .2f) > .001f) fail("room zoom lost on story refresh");
	onMouseWheel(-1.f);
	if (std::abs(cameraZoom() - fit) > .001f) fail("room zoom did not return to fit");

	adjustCameraZoomBySteps(20);
	const auto tile = service_.playerCell();
	const auto foot = standingPoint(float(tile.x), float(tile.y));
	const auto point = view_.designFromWorld(foot, currentCamera());
	onMouseMove(sf::Vector2i(point), size);
	if (cameraZoom() != 4.f || !view_.playArea().contains(point)
		|| !pointer_ || designToCell(*pointer_, currentCamera()) != tile)
		fail("player not visible or selectable after room zoom");
	clearHover();
	adjustCameraZoomBySteps(-20);
	if (cameraZoom() != .2f) fail("room zoom below minimum");
	setInterior({});
	if (cameraZoom() != outdoorZoom) fail("outdoor zoom changed inside room");
	setInterior(backdrop);
	if (cameraZoom() != fit) fail("room did not fit on re-entry");
}

void FieldController::testClickFloor(Cell target)
{
	const auto camera = currentCamera();
	const auto size = sf::Vector2u(view_.designSize());
	const auto center = view_.designFromWorld(standingPoint(float(target.x), float(target.y)), camera);
	const auto pixel = sf::Vector2i(center);
	onMouseMove(pixel, size);
	const auto hover = hoverTarget(camera);
	if (hover.tile != target || hover.focus != HoverFocus::Walkable || hover.center != center)
		fail("wrong walkable stair focus");
	onMousePress(sf::Mouse::Button::Left, pixel, size);
	clearHover();
	if (approaching_ || clickPath_.empty() || clickPath_.back() != target)
		fail("stair click did not select a floor path");
}

// Click visible characters and ground points without relying on a text label.
// Distant events still exercise pathfinding when the test camera cannot see them.
bool FieldController::testObjectFocus(const StoryEvent& event)
{
	if (!event.focus) return false;
	const auto box = storyBounds(event);
	const auto center = box.position + box.size * .5f;
	if (!view_.playArea().contains(center)) return false;
	onMouseMove(sf::Vector2i(center), sf::Vector2u(view_.designSize()));
	const auto hover = hoverTarget(currentCamera());
	if (hover.outline != &event || hover.tile) fail("wrong object focus " + event.id);
	return true;
}

bool FieldController::testApproachStory(const StoryEvent& event)
{
	if (event.stairs)
	{
		testClickFloor(event.point.tile);
		return true;
	}
	auto point = storyFoot(event);
	if (event.hit)
	{
		const auto box = storyBounds(event);
		point = box.position + box.size * .5f;
		if (!event.hitPolygon.empty())
		{
			sf::Vector2f center{};
			for (const auto vertex : event.hitPolygon)
				center += sf::Vector2f(float(vertex.x), float(vertex.y));
			center /= float(event.hitPolygon.size());
			point = storyFoot(event) + center * view_.worldDrawScale();
			if (!event.insideHitPolygon(center.x, center.y)) fail("invalid door center " + event.id);
			// The corners of a sloping flight can be walkable floor inside its bounding box.
			for (const auto dx : { 1.f, box.size.x - 1.f })
				for (const auto dy : { 1.f, box.size.y - 1.f })
				{
					const auto corner = box.position + sf::Vector2f(dx, dy);
					const auto local = (corner - storyFoot(event)) / view_.worldDrawScale();
					if (!event.insideHitPolygon(local.x, local.y) && hotspotAt(corner) == &event)
						fail("door hit outside polygon " + event.id);
				}
		}
	}
	else if (!event.actor.empty()) point.y -= 52.f * view_.worldDrawScale();
	if (!view_.playArea().contains(point))
	{
		if (!event.boundary()) return approachStory(event);
		clearClickMove();
		clickPath_ = findClickPath(service_.playerCell(), event.point.tile);
		return !clickPath_.empty();
	}
	const auto size = sf::Vector2u(view_.designSize());
	if (interior_)
	{
		onMouseMove(sf::Vector2i(point), size);
		const auto hover = hoverTarget(currentCamera());
		if (event.door() || (!event.actor.empty() && !event.disguise))
		{
			if (hover.tile != storyTile(event) || hover.center != storyFoot(event)
				|| hover.focus != HoverFocus::Interactable || hover.outline) fail("wrong interaction focus " + event.id);
		}
		else if (event.hit && (hover.outline != &event || hover.tile)) fail("wrong furniture focus " + event.id);
	}
	onMousePress(sf::Mouse::Button::Left, sf::Vector2i(point), size);
	clearHover();
	if (event.boundary())
		return maps_.loading() || (!clickPath_.empty() && clickPath_.back() == event.point.tile);
	return approaching_ == &event;
}

void Game::testStory(sf::RenderWindow& window)
{
	namespace fs = std::filesystem;
	const auto file = projectDirectory() / "maps" / "world" / ("chapter" + std::to_string(settings_.chapter)) / "story_test.json";
	if (!fs::exists(file)) return;
	std::ifstream input(file);
	const auto script = nlohmann::json::parse(input);
	const auto folder = fs::temp_directory_path() / ("story-test-" + std::to_string(_getpid())
		+ "-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
	if (!fs::create_directory(folder)) fail("cannot isolate story saves");
	struct Cleanup { fs::path dir; ~Cleanup() { std::error_code ec; fs::remove_all(dir, ec); } } cleanup{ folder };
	menu_.runSettingsSelfTest(window, folder / "resources");
	SaveService slots(folder / "resources");
	bool testLoadMenu = menu_.available() && fs::exists(projectDirectory() / "ui" / "title.png");
	const auto roundTrip = [&] {
		const auto before = state_.flags;
		const auto previous = captureSave();
		slots.save(1, captureSave(), true);
		if (testLoadMenu)
		{
			// Drive the title's read-only slot list with an isolated on-disk story save.
			auto userSaves = std::move(saves_);
			saves_.emplace(folder / "resources");
			menu_.openLoadOnly();
			const auto refresh = menu_.takeSaveRequest();
			if (!refresh || refresh->action != SaveAction::Refresh) fail("missing title slot refresh");
			handleSaveRequest(*refresh);
			keys_.reset();
			keys_.handle(sf::Event::KeyPressed{ keys_.binding(KeyAction::Interact) });
			menu_.updateOpen(keys_, 0.f);
			const auto load = menu_.takeSaveRequest();
			if (!load || load->action != SaveAction::Load || load->slot != 1 || !handleSaveRequest(*load) || menu_.isOpen())
				fail("could not resume story from the title");
			saves_ = std::move(userSaves);
			menu_.tickSaveNotice(3.f);
			testLoadMenu = false;
			Log::info("title story resume passed");
		}
		else restoreSave(SaveService(folder / "resources").load(1, false));
		if (before != state_.flags || state_.progress.objective != previous.story->objective
			|| storyMap_ != previous.worldMap || service_.playerCell() != previous.tile
			|| !std::equal(settings_.party.begin(), settings_.party.end(), previous.party.begin(), previous.party.end(),
				[](const auto& actual, const auto& saved) {
					return actual.id == saved.id && actual.hp == saved.hp && actual.mp == saved.mp;
				})) fail("story save did not round-trip");
	};
	const auto checkSpeaker = [&](const StoryEvent& e) {
		const auto* npc = characters_.findByInstanceId(e.actorInstanceId());
		const auto tile = field_.storyTile(e);
		const auto d = service_.playerCell() - tile;
		const auto facing = d.x > 0 ? "right" : d.x < 0 ? "left" : d.y > 0 ? "down" : "up";
		if (!npc || npc->body.state != "idle" || manhattan(service_.playerCell(), tile) != 1
			|| npc->body.direction != facing) fail("speaker did not stop and face player " + e.id);
	};
	const auto fieldPixels = [&] {
		sf::Texture picture(window.getSize());
		picture.update(window);
		return picture.copyToImage();
	};
	const auto fieldPreview = [&](const std::string& name) {
		const auto dir = projectDirectory().parent_path() / "tmp" / "story-preview";
		fs::create_directories(dir);
		auto image = fieldPixels();
		if (!image.saveToFile(dir / (name + ".png"))) fail("cannot save story preview");
		return image;
	};
	bool clickedWalker = false;
	const auto play = [&](const nlohmann::json& steps) {
		for (const auto& step : steps)
		{
			const auto id = step.at("id").get<std::string>();
			const auto found = std::find_if(story_.events.begin(), story_.events.end(), [&](const auto& e) { return e.id == id; });
			if (found == story_.events.end() || !state_.available(*found) || found->point.map != storyMap_)
				fail("unavailable story event " + id);
			const auto* it = &*found;
			std::optional<StoryEvent> crossing;
			if (step.contains("edgeOffset"))
			{
				if (!it->wholeEdge) fail("expected whole edge " + id);
				crossing = *it;
				it = &*crossing;
				const int offset = step.at("edgeOffset");
				for (auto* tile : { &crossing->point.tile, &crossing->destination->tile })
				{
					if (it->boundaryStep.x == 0) tile->x = offset;
					else tile->y = offset;
				}
				if (!maps_.walkable(it->point.tile)) fail("blocked test source " + id);
				if (step.value("blocked", false))
				{
					if (maps_.boundaryExit(it->point.tile, it->boundaryStep)
						|| maps_.beginNeighbor(it->point.tile + it->boundaryStep))
						fail("blocked landing accepted " + id);
					Log::info("blocked landing rejected " + id + " offset " + std::to_string(offset));
					continue;
				}
			}
			const auto* npc = characters_.findByInstanceId(it->actorInstanceId());
			const bool walkingTest = !clickedWalker && it->repeat && npc && npc->body.movement;
			if (walkingTest)
			{
				// The actor already occupies its next tile but is still drawn near the old one.
				float x, y, along;
				for (int tick = 0; tick < 120; ++tick)
				{
					service_.advanceNpcs(.05f);
					if (service_.slide(npc->instance, x, y, along) && along >= .15f && along <= .4f)
					{
						clickedWalker = true;
						break;
					}
				}
				if (!clickedWalker) fail("could not click walking resident " + id);
				window.clear();
				field_.draw(window, menu_.uiResources().fieldStyle);
				fieldPreview("resident_walk");
			}
			const bool walkDoor = step.contains("walkDoor");
			const bool hold = walkDoor && step.value("hold", false);
			const bool keyboard = walkDoor || step.value("keyboard", false);
			KeyAction key = KeyAction::Interact;
			if (walkDoor || (keyboard && it->boundary()))
			{
				if (walkDoor && !it->door()) fail("expected door " + id);
				const Cell out = walkDoor ? CharacterService::directionStep(step.at("walkDoor").get<std::string>()) : it->boundaryStep;
				const auto keyFor = [](Cell d) {
					return d.x < 0 ? KeyAction::MoveLeft : d.x > 0 ? KeyAction::MoveRight
						: d.y < 0 ? KeyAction::MoveUp : KeyAction::MoveDown;
				};
				const bool sideways = step.value("sideways", false);
				const Cell approach = sideways ? Cell{out.y, -out.x} : out;
				const auto inside = it->point.tile - approach;
				if (out == Cell{} || !service_.standable(inside, service_.player())) fail("blocked exit approach " + id);
				if (step.value("fromLanding", false))
				{
					if (service_.playerCell() != inside || field_.storyInteraction(false))
						fail("expected a safe landing one step from " + id);
				}
				else service_.relocate(service_.player(), inside);
				const auto singleStep = [&](Cell d, Cell goal) {
					keys_.reset();
					keys_.handle(sf::Event::KeyPressed{ keys_.binding(keyFor(d)) });
					for (int tick = 0; tick < 60; ++tick)
					{
						updateField(.05f);
						updateStory();
						if (running_ || field_.transitioning() || maps_.loading()) fail("early door transfer " + id);
						keys_.reset();
						if (!service_.playerGliding()) break;
					}
					if (service_.playerGliding() || service_.playerCell() != goal) fail("missed door approach " + id);
				};
				if (step.contains("captureClimb"))
				{
					if (!it->stairs || out != Cell{0, -1}) fail("missing climb " + id);
					const Cell base = it->stairs->base;
					const auto& sound = it->stairs->stepSound;
					if (!sound.empty() && (field_.stairSound(base, inside) != sound
						|| field_.stairSound(inside, base) != sound || !field_.stairSound(inside, it->point.tile).empty()
						|| !field_.stairSound(inside, inside).empty() || !field_.stairSound(base - out, base).empty()))
						fail("wrong stair footstep cue " + id);
					const auto& map = maps_.current();
					if (base + out != inside || map.elevationAt(base.x, base.y) != 0
						|| map.elevationAt(inside.x, inside.y) != 1 || map.elevationAt(it->point.tile.x, it->point.tile.y) != 2)
						fail("wrong stair heights " + id);
					service_.relocate(service_.player(), base);
					singleStep(out, inside);
					window.clear();
					field_.draw(window, menu_.uiResources().fieldStyle);
					fieldPreview(step.at("captureClimb").get<std::string>());
					singleStep({0, 1}, base);
				}
				// A boundary can be approached sideways without leaving the map.
				if (sideways) singleStep(approach, it->point.tile);
				key = keyFor(out);
			}
			if (step.value("clickStairs", false))
			{
				if (!it->stairs) fail("expected staircase " + id);
				const auto base = it->stairs->base;
				const auto middle = base + Cell{0, -1};
				for (const Cell target : {base, middle, base, middle})
				{
					field_.testClickFloor(target);
					keys_.reset();
					for (int tick = 0; tick < 60; ++tick)
					{
						updateField(.05f);
						updateStory();
						if (running_ || field_.transitioning()) fail("stair click skipped a step " + id);
						if (service_.playerCell() == target && !service_.playerGliding()) break;
					}
					if (service_.playerCell() != target || service_.playerGliding()) fail("missed clicked step " + id);
				}
				Log::info("individual stair clicks passed " + id);
			}
			if (field_.testObjectFocus(*it))
			{
				window.clear();
				field_.draw(window, menu_.uiResources().fieldStyle);
				const auto focused = fieldPreview("focus_" + id);
				field_.clearHover();
				// A valid hit can still be invisible if the backdrop is painted over the border.
				window.clear();
				field_.draw(window, menu_.uiResources().fieldStyle);
				const auto plain = fieldPixels();
				const auto bytes = focused.getSize().x * focused.getSize().y * 4;
				if (std::equal(focused.getPixelsPtr(), focused.getPixelsPtr() + bytes, plain.getPixelsPtr()))
					fail("invisible object outline " + id);
			}
			if (!keyboard && !it->automatic && !field_.testApproachStory(*it)) fail("no route to " + id);
			const auto before = state_.flags;
			bool lose = step.value("lose", false);
			bool ended = false;
			bool entryCaptured = false;
			bool spoke = false;
			std::size_t dialogueTick = 0;
			for (int tick = 0; tick < 600; ++tick)
			{
				if (hold && tick > 0) keys_.beginFrame();
				else keys_.reset();
				if (keyboard && tick == 0) keys_.handle(sf::Event::KeyPressed{ keys_.binding(key) });
				if (mode_ == GameMode::Battle)
				{
					const BattleViewMetrics metrics;
					const auto previousView = window.getView();
					auto view = previousView;
					view.zoom(1.f / battleZoom());
					window.setView(view);
					window.clear();
					battle_.draw(window, battle_.frameOrigin(window.getView().getCenter(), metrics), metrics, menu_.uiResources());
					battle_.drawHud(window, menu_.uiResources(), dialogueFont_, keys_);
					const auto snapshot = [&](const std::string& name) {
						if (lose || !step.value("preview", false)) return;
						const auto dir = projectDirectory().parent_path() / "tmp" / "story-preview";
						fs::create_directories(dir);
						sf::Texture frame(window.getSize());
						frame.update(window);
						if (!frame.copyToImage().saveToFile(dir / (name + ".png"))) fail("battle preview failed");
					};
					snapshot(id + "_opening");
					window.display();
					battle_.playTestEncounter(lose, [&](OpeningCue cue) {
						showBattleCue(cue);
						do
						{
							window.clear();
							battle_.draw(window, battle_.frameOrigin(window.getView().getCenter(), metrics), metrics, menu_.uiResources());
							field_.drawDialogue(window, menu_.uiResources().fieldStyle);
							if (cue == OpeningCue::None) snapshot(id);
							if (field_.dialogueOpen())
							{
								keys_.reset();
								keys_.handle(sf::Event::KeyPressed{ keys_.binding(KeyAction::Interact) });
								updateField(.05f);
							}
						} while (field_.dialogueOpen());
					});
					window.setView(previousView);
					returnFromBattle();
					if (lose)
					{
						field_.closeDialogue();
						if (state_.flags != before || !field_.testApproachStory(*it)) fail("cannot retry " + id);
						lose = false;
						continue;
					}
				}
				else
				{
					if (field_.dialogueOpen())
					{
						window.clear();
						field_.draw(window, menu_.uiResources().fieldStyle);
						if (!it->invite.empty() && step.value("option", 0) == 1)
							keys_.handle(sf::Event::KeyPressed{ keys_.binding(KeyAction::MoveRight) });
						keys_.handle(sf::Event::KeyPressed{ keys_.binding(KeyAction::Interact) });
					}
					updateField(.05f);
					mode_ = field_.dialogueOpen() ? GameMode::Dialogue : GameMode::Field;
					updateStory();
				}
				if (running_ && running_ != &*it) fail("unexpected event " + running_->id + " on route to " + id);
				if (running_ && it->stepOn)
				{
					if (service_.playerGliding() || service_.playerCell() != it->point.tile)
						fail("floor exit activated before arrival " + id);
					if (step.contains("captureEntry") && !entryCaptured)
					{
						window.clear();
						field_.draw(window, menu_.uiResources().fieldStyle);
						fieldPreview(step.at("captureEntry").get<std::string>());
						entryCaptured = true;
					}
				}
				if (running_ == &*it && field_.dialogueOpen() && !it->actor.empty() && !it->onEnter)
				{
					checkSpeaker(*it);
					if (walkingTest && !spoke)
					{
						window.clear();
						field_.draw(window, menu_.uiResources().fieldStyle);
						fieldPreview("resident_talk");
					}
					spoke = true;
				}
				if (running_ == &*it && field_.dialogueOpen() && it->actor.empty()) spoke = true;
				if (it->disguise.has_value() && field_.dialogueOpen() && ++dialogueTick == 3)
				{
					window.clear();
					field_.draw(window, menu_.uiResources().fieldStyle);
					fieldPreview("mapmaker_naru");
				}
				const bool repeated = it->repeat && !field_.dialogueOpen() && !service_.playerGliding() && !field_.transitioning()
					&& (it->destination ? storyMap_ == it->destination->map && service_.playerCell() == it->destination->tile
						: (it->lines.empty() || spoke)
							&& manhattan(service_.playerCell(), field_.storyTile(*it)) <= 1);
				if (!running_ && (state_.flags.contains(id) || repeated))
				{
					ended = true;
					break;
				}
			}
			if (!ended || lose || (it->repeat && before != state_.flags)) fail("story step did not finish " + id);
			if (it->boundary())
			{
				const auto d = it->boundaryStep;
				const auto facing = d.x > 0 ? "right" : d.x < 0 ? "left" : d.y > 0 ? "down" : "up";
				if (characters_.actor(service_.player()).body.direction != facing)
					fail("wrong facing across boundary " + id);
			}
			if (it->door() && characters_.actor(service_.player()).body.direction != it->doorFacing)
				fail("wrong facing after door " + id);
			if (hold)
			{
				// An OS key repeat must not move the player past the landing.
				if (!keys_.held(key)) fail("door lost held direction " + id);
				keys_.beginFrame();
				keys_.handle(sf::Event::KeyPressed{ keys_.binding(key) });
				updateField(.05f);
				updateStory();
				if (running_ || service_.playerGliding() || service_.playerCell() != it->destination->tile)
					fail("held direction moved after door " + id);
				keys_.handle(sf::Event::KeyReleased{ keys_.binding(key) });
				updateField(0.f);
			}
			if (walkDoor) Log::info("directional door test passed " + id);
			if (it->door()) field_.testInteriorView();
			if (step.value("save", false)) roundTrip();
			if (it->boundary() && step.contains("capture"))
			{
				// Capture after any foliage in front of the landing has faded.
				keys_.reset();
				updateField(.25f);
			}
			window.clear();
			field_.draw(window, menu_.uiResources().fieldStyle);
			menu_.drawHud(window, maps_, {});
			if (step.contains("capture")) fieldPreview(step.at("capture").get<std::string>());
			if (step.value("preview", false)) fieldPreview(std::to_string(state_.progress.history.size()));
			window.display();
		}
	};
	field_.testInteriorView();
	play(script.at("common"));
	const auto branch = captureSave();
	// Exercise keyboard interaction from each accessible side before the residents move.
	for (const auto& e : story_.events)
	{
		const auto* npc = characters_.findByInstanceId(e.actorInstanceId());
		if (!npc || !npc->body.movement || !e.repeat) continue;
		for (const Cell step : { Cell{0, -1}, Cell{1, 0}, Cell{0, 1}, Cell{-1, 0} })
		{
			const auto here = field_.storyTile(e) + step;
			if (!service_.standable(here, service_.player())) continue;
			service_.relocate(service_.player(), here);
			if (field_.storyInteraction(true) != &e) fail("keyboard interaction missed " + e.id);
			checkSpeaker(e);
		}
	}
	service_.relocate(service_.player(), branch.tile);
	std::map<int, Cell> origins;
	for (const auto& a : characters_.actors())
		if ((a.instanceId.starts_with("story:") || a.instanceId.starts_with("scene:"))
			&& a.body.movement && a.body.movement->radius && *a.body.movement->radius > 0)
			origins.emplace(a.instance, Cell{a.x, a.y});
	std::set<int> moved;
	for (int tick = 0; tick < 240 && !origins.empty(); ++tick)
	{
		service_.advanceNpcs(.05f);
		for (const auto& [instance, origin] : origins)
		{
			const auto& npc = characters_.actor(instance);
			const int range = manhattan(origin, {npc.x, npc.y});
			if (range > *npc.body.movement->radius) fail("resident outside range " + npc.instanceId);
			if (range > 0) moved.insert(instance);
		}
	}
	if (moved.size() != origins.size()) fail("resident never walked");
	Log::info("resident range and facing self-tests passed for " + std::to_string(moved.size()) + " residents");
	for (const auto& test : script.at("branches"))
	{
		restoreSave(branch);
		play(test.at("steps"));
		roundTrip();
		if (test.contains("items") && state_.items != test.at("items").get<std::vector<std::string>>())
			fail("wrong story items after reload");
		if (test.contains("skills"))
			for (std::size_t i = 0; i < settings_.party.size(); ++i)
				if (settings_.party[i].skills != test.at("skills").at(i).get<std::vector<std::string>>())
					fail("wrong skills after reload");
		const auto expected = test.at("party").get<std::vector<std::string>>();
		if (!std::equal(expected.begin(), expected.end(), settings_.party.begin(), settings_.party.end(),
			[](const auto& id, const auto& member) { return id == member.id; })) fail("wrong departure roster");
	}
	const auto reject = [&](const SaveRecord& bad) {
		const auto before = state_.flags;
		bool rejected = false;
		try { SuppressFailLog suppress; restoreSave(bad); }
		catch (const std::exception&) { rejected = true; }
		if (!rejected || state_.flags != before || settings_.party.front().hp == INT_MAX)
			fail("accepted corrupt story save");
	};
	auto bad = captureSave();
	bad.party.front().hp = INT_MAX;
	reject(bad);
	bad = captureSave();
	bad.party.back().id = "unknown-member";
	reject(bad);
	bad = captureSave();
	bad.story->history.push_back(bad.story->history.front());
	reject(bad);
	Log::info("story route, combat, retry, choices and save self-tests passed");
}
}
