#include "Game.hpp"
#include "util/Log.hpp"
#include <algorithm>
#include <chrono>
#include <fstream>
#include <process.h>

namespace maptool
{
// Drive the real selection, movement, animation, AI, result and exit paths.
void BattleScene::playTestEncounter(bool expectDefeat)
{
	auto& session = controller_.session();
	KeyManager keys;
	if (expectDefeat)
		for (const auto& unit : session.units())
			if (unit.team == Team::Player) session.unit(unit.id)->hp = 1;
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
	SaveService slots(folder / "resources");
	const auto roundTrip = [&] {
		const auto before = state_.flags;
		const auto previous = captureSave();
		slots.save(1, captureSave(), true);
		restoreSave(SaveService(folder / "resources").load(1, false));
		if (before != state_.flags || state_.progress.objective != previous.story->objective
			|| storyMap_ != previous.worldMap || service_.playerCell() != previous.tile
			|| !std::equal(settings_.party.begin(), settings_.party.end(), previous.party.begin(), previous.party.end(),
				[](const auto& actual, const auto& saved) {
					return actual.id == saved.id && actual.hp == saved.hp && actual.mp == saved.mp;
				})) fail("story save did not round-trip");
	};
	const auto play = [&](const nlohmann::json& steps) {
		for (const auto& step : steps)
		{
			const auto id = step.at("id").get<std::string>();
			const auto it = std::find_if(story_.events.begin(), story_.events.end(), [&](const auto& e) { return e.id == id; });
			if (it == story_.events.end() || !state_.available(*it) || it->point.map != storyMap_)
				fail("unavailable story event " + id);
			if (!it->automatic && !field_.approachStory(*it)) fail("no route to " + id);
			const auto before = state_.flags;
			bool lose = step.value("lose", false);
			bool ended = false;
			for (int tick = 0; tick < 600; ++tick)
			{
				keys_.reset();
				if (mode_ == GameMode::Battle)
				{
					const BattleViewMetrics metrics;
					window.clear();
					battle_.draw(window, battle_.frameOrigin(window.getView().getCenter(), metrics), metrics, menu_.uiResources());
					battle_.drawHud(window, menu_.uiResources(), dialogueFont_, keys_);
					window.display();
					battle_.playTestEncounter(lose);
					returnFromBattle();
					if (lose)
					{
						field_.closeDialogue();
						if (state_.flags != before || !field_.approachStory(*it)) fail("cannot retry " + id);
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
					field_.update(.05f, keys_);
					mode_ = field_.dialogueOpen() ? GameMode::Dialogue : GameMode::Field;
					updateStory();
				}
				if (running_ && running_ != &*it) fail("unexpected event " + running_->id + " on route to " + id);
				const bool repeated = it->repeat && !field_.dialogueOpen() && !service_.playerGliding()
					&& (it->destination ? storyMap_ == it->destination->map && service_.playerCell() == it->destination->tile
						: manhattan(service_.playerCell(), it->point.tile) <= 1);
				if (!running_ && (state_.flags.contains(id) || repeated))
				{
					ended = true;
					break;
				}
			}
			if (!ended || lose || (it->repeat && before != state_.flags)) fail("story step did not finish " + id);
			if (step.value("save", false)) roundTrip();
			window.clear();
			field_.draw(window, menu_.uiResources().fieldStyle);
			menu_.drawHud(window, maps_, {});
			if (step.value("preview", false))
			{
				const auto directory = projectDirectory().parent_path() / "tmp" / "story-preview";
				fs::create_directories(directory);
				sf::Texture picture(window.getSize());
				picture.update(window);
				if (!picture.copyToImage().saveToFile(directory / (std::to_string(state_.progress.history.size()) + ".png")))
					fail("cannot save story preview");
			}
			window.display();
		}
	};
	play(script.at("common"));
	const auto branch = captureSave();
	for (const auto& test : script.at("branches"))
	{
		restoreSave(branch);
		play(test.at("steps"));
		roundTrip();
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
