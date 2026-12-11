#include "Game.hpp"
#include "battle/BattleCharacterAssets.hpp"
#include "battle/BattleMapPool.hpp"
#include "battle/BattleProjection.hpp"
#include "battle/BattleSession.hpp"
#include "field/FieldView.hpp"
#include "render/IsometricProjection.hpp"
#include "model/MapFile.hpp"
#include "util/Log.hpp"
#include <algorithm>
#include <filesystem>
#include <iostream>
#include <stdexcept>
#include <string>

namespace maptool
{
Game::Game()
	: objects_(maps_.config().tileSize)
	, service_(maps_, characters_)
	, field_(maps_, objects_, characters_, service_, dialogues_, camera_, dialogueFont_)
	, battle_(characters_)
{
	maps_.bind(objects_);
}

sf::Color Game::toSf(Color color)
{
	return { color.r, color.g, color.b };
}

void Game::loadDialogueFont()
{
	// Avoid malgun.ttf (Regular): its ClearType-only TrueType hints collapse thin vertical vowel stems
	// to zero width under SFML's grayscale FreeType rasterizer.
	const std::filesystem::path candidates[] = {
		projectDirectory() / "fonts" / "dialogue.ttf",
		projectDirectory() / "fonts" / "dialogue.otf",
		std::filesystem::path("C:/Windows/Fonts/malgunbd.ttf"),
		std::filesystem::path("C:/Windows/Fonts/gulim.ttc") };
	for (const auto& file : candidates)
	{
		if (!std::filesystem::is_regular_file(file)) continue;
		if (!dialogueFont_.openFromFile(file)) continue;
		Log::info("dialogue font " + file.generic_string());
		return;
	}
	maptool::fail("no dialogue font found: put a Korean font at " + candidates[0].generic_string());
}

void Game::openChapter(const GameSettings& settings)
{
	Log::info("open chapter " + std::to_string(settings.chapter)
		+ " map " + std::to_string(settings.startMap.x) + "," + std::to_string(settings.startMap.y)
		+ " character " + settings.characterId);
	maps_.loadChapter(settings.chapter);
	objects_.loadChapter(settings.chapter, maps_.chapterMaps());
	maps_.setCurrentMap(settings.startMap.x, settings.startMap.y);
	service_.placePlayer(settings.characterId, settings.chapter, settings.startMap);
	for (const auto& id : service_.dialogueSetIds()) dialogues_.load(id);
	field_.onChapterOpened();
}

void Game::startContactBattle(int enemyInstance)
{
	field_.closeDialogue();
	keys_.reset();
	field_.clearPlayerInput();

	std::vector<BattleParticipant> allies;
	allies.reserve(settings_.party.size());
	for (const auto& id : settings_.party)
		allies.push_back({ id, id == settings_.characterId ? characters_.actor(service_.player()).instanceId : std::string{} });

	// Contact battles currently include only the enemy that touched the player.
	const auto& enemy = characters_.actor(enemyInstance);
	std::vector<BattleParticipant> enemies{ { enemy.body.id, enemy.instanceId } };

	battle_.startEncounter(allies, enemies);
	mode_ = GameMode::Battle;
	Log::info("contact battle allies " + std::to_string(allies.size())
		+ " enemies " + std::to_string(enemies.size())
		+ " lead " + enemy.instanceId);
}

void Game::returnFromBattle()
{
	const auto& enemyIds = battle_.encounterEnemyInstanceIds();
	if (battle_.outcome() == BattleController::Outcome::Victory)
	{
		for (const auto& enemyId : enemyIds)
			field_.defeatHostile(enemyId);
	}
	else if (!enemyIds.empty())
		field_.grantContactGrace(enemyIds);
	mode_ = GameMode::Field;
	keys_.reset();
	field_.clearPlayerInput();
	Log::info("returned to field from battle");
}

int Game::play(const GameSettings& settings)
{
	settings_ = settings;
	battle_.setSpeed(settings.speed);
	field_.setCameraZoom(settings.cameraZoom);
	field_.setOcclusionFade(settings.occlusionAlpha, settings.occlusionFadeSpeed);
	Log::info("field cameraZoom " + std::to_string(settings.cameraZoom));
	openChapter(settings);
	service_.setPlayerSpeed(settings.characterSpeed);
	maps_.follow(camera_.focus(maps_, service_.playerCell()));
	const auto& config = maps_.config();
	const FieldViewConfig fieldView{
		maps_.viewColumns() * config.tileSize + config.margin.x * 2.f,
		maps_.viewRows() * config.tileSize + config.margin.y * 2.f,
		config.margin.x,
		config.margin.y,
		0.f
	};
	const auto width = static_cast<unsigned>(fieldView.designWidth);
	const auto height = static_cast<unsigned>(fieldView.designHeight);
	const std::string title = config.windowTitle + " - " + maps_.projectName();
	Log::info("window " + std::to_string(width) + "x" + std::to_string(height) + " " + title);
	sf::RenderWindow window(sf::VideoMode({ width, height }), sf::String::fromUtf8(title.begin(), title.end()));
	window.setFramerateLimit(static_cast<unsigned>(config.framerate));
	loadDialogueFont();
	keys_.load(KeyManager::defaultFile());
	keys_.reset();
	field_.closeDialogue();
	field_.setDebugTools(settings.debugMode);
	mode_ = GameMode::Field;
	if (settings.debugMode)
	{
		ObjectManager::runSelfTests();
		objects_.runFieldMovementTests(maps_, service_);
		maps_.runSlopeTests();
		const auto blockedBefore = objects_.blockedGrid(maps_.currentMapX(), maps_.currentMapY());
		IsometricProjection::runSelfTests();
		BattleSession::runSelfTests();
		Log::info("battle self-tests passed");
		BattleMapPool::runSelfTests();
		BattleCharacterAssets::runSelfTests();
		battle_.startEncounterWithSeed(
			{ BattleParticipant{ "00000001", {} } },
			{ BattleParticipant{ "00000005", {} } },
			1);
		if (!battle_.active()) maptool::fail("battle scene smoke start failed");
		battle_.leave();
		Log::info("battle scene smoke start passed");
		if (objects_.blockedGrid(maps_.currentMapX(), maps_.currentMapY()) != blockedBefore)
			maptool::fail("blocked grid changed during battle");
		Log::info("blocked grid held across battle");
	}
	sf::Clock animation;
	while (window.isOpen())
	{
		keys_.beginFrame();
		while (const auto event = window.pollEvent())
		{
			if (event->is<sf::Event::Closed>())
			{
				Log::info("window closed");
				window.close();
			}
			else if (const auto* resized = event->getIf<sf::Event::Resized>())
			{
				if (resized->size.x == 0 || resized->size.y == 0) continue;
				Log::info("window resized " + std::to_string(resized->size.x) + "x" + std::to_string(resized->size.y));
			}
			else if (event->is<sf::Event::FocusLost>())
			{
				Log::info("focus lost");
				keys_.handle(*event);
				field_.clearPlayerInput();
				field_.clearHover();
			}
			else if (event->is<sf::Event::MouseLeft>())
			{
				field_.clearHover();
			}
			else if (const auto* mouse = event->getIf<sf::Event::MouseButtonPressed>())
			{
				if (mode_ != GameMode::Battle)
					field_.onMousePress(mouse->button, mouse->position, window.getSize());
			}
			else if (const auto* moved = event->getIf<sf::Event::MouseMoved>())
			{
				if (mode_ != GameMode::Battle)
					field_.onMouseMove(moved->position, window.getSize());
			}
			else if (const auto* wheel = event->getIf<sf::Event::MouseWheelScrolled>())
			{
				if (mode_ != GameMode::Battle && wheel->wheel == sf::Mouse::Wheel::Vertical)
					field_.onMouseWheel(wheel->delta);
			}
			else
			{
				keys_.handle(*event);
			}
		}

		float deltaSeconds = animation.restart().asSeconds();
		if (deltaSeconds > 0.05f) deltaSeconds = 0.05f;

		window.clear(toSf(config.background));

		if (mode_ == GameMode::Battle)
		{
			battle_.update(deltaSeconds, keys_);
			if (!battle_.active()) returnFromBattle();
		}

		if (mode_ == GameMode::Battle)
		{
			const BattleViewMetrics metrics;
			const BattleViewRect bounds = battle_.viewBounds(metrics);
			const float fieldW = fieldView.designWidth - fieldView.marginX * 2.f;
			const float fieldH = fieldView.designHeight - fieldView.marginY * 2.f;
			const float originX = fieldView.marginX + (fieldW - bounds.width) * 0.5f - bounds.left;
			const float originY = fieldView.marginY + (fieldH - bounds.height) * 0.5f - bounds.top;
			battle_.draw(window, &dialogueFont_, { originX, originY }, metrics);
		}
		else
		{
			field_.update(deltaSeconds, keys_);
			mode_ = field_.dialogueOpen() ? GameMode::Dialogue : GameMode::Field;
			if (mode_ == GameMode::Field)
			{
				if (const auto enemy = field_.pollBattleContact())
					startContactBattle(*enemy);
			}
			if (mode_ != GameMode::Battle)
				field_.draw(window);
		}

		window.display();
	}
	return 0;
}

int Game::run(const GameSettings& settings)
{
	try
	{
		return play(settings);
	}
	catch (const std::exception& error)
	{
		try { Log::error(std::string("game stopped: ") + error.what()); }
		catch (...) {}
		std::cerr << error.what() << '\n';
		return 1;
	}
}
}
