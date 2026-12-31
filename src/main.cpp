#include "Game.hpp"
#include "battle/BattleSkills.hpp"
#include "util/Log.hpp"
#include "model/MapFile.hpp"
#include "model/Localization.hpp"
#include "model/PartyMember.hpp"
#include <nlohmann/json.hpp>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <initializer_list>
#include <iostream>
#include <stdexcept>
#include <string>
#include <string_view>

namespace
{
	int jsonInt(const nlohmann::json& object, const char* key)
	{
		if (!object.contains(key) || !object[key].is_number_integer())
			maptool::fail(std::string(key) + " must be an integer");
		return object[key].get<int>();
	}

	float jsonFloat(const nlohmann::json& object, const char* key)
	{
		if (!object.contains(key) || !object[key].is_number())
			maptool::fail(std::string(key) + " must be a positive number");
		return object[key].get<float>();
	}

	std::string jsonText(const nlohmann::json& object, const char* key)
	{
		if (!object.contains(key) || !object[key].is_string() || object[key].get<std::string>().empty())
			maptool::fail(std::string(key) + " must be text");
		return object[key].get<std::string>();
	}

	void requireKeys(const nlohmann::json& object, std::initializer_list<const char*> keys)
	{
		if (!object.is_object()) maptool::fail("needs an object");
		for (const auto& item : object.items())
		{
			bool known = false;
			for (const char* key : keys)
				if (item.key() == key) known = true;
			if (!known) maptool::fail("unknown key " + item.key());
		}
		for (const char* key : keys)
			if (!object.contains(key)) maptool::fail(std::string(key) + " is required");
	}

	std::filesystem::path startupLogDirectory()
	{
		auto dir = std::filesystem::current_path();
		const auto start = dir;
		std::filesystem::path fallback;
		for (;;)
		{
			const auto config = dir / "resources" / "config";
			if (std::filesystem::is_directory(config))
			{
				if (std::filesystem::is_regular_file(config / "game_config.json"))
					return dir / "logs";
				if (fallback.empty()) fallback = dir / "logs";
			}
			const auto parent = dir.parent_path();
			if (parent == dir) break;
			dir = parent;
		}
		if (!fallback.empty()) return fallback;
		return start / "logs";
	}

	std::filesystem::path configDirectory()
	{
		const auto dir = maptool::projectDirectory() / "config";
		if (!std::filesystem::is_directory(dir))
			maptool::fail("config directory not found: " + dir.generic_string());
		return dir;
	}

	nlohmann::json loadJson(const std::filesystem::path& file)
	{
		std::ifstream in(file);
		if (!in) maptool::fail("failed to open " + file.generic_string());
		return nlohmann::json::parse(in);
	}

	maptool::GameSettings readSettings()
	{
		const auto configDir = configDirectory();
		const auto profile = maptool::profileDirectory(configDir);
		const auto configFile = profile / "game_config.json";
		auto root = loadJson(configFile);
		maptool::GameSettings settings;
		if (root.is_object() && !root.contains("cameraZoom"))
			root["cameraZoom"] = settings.cameraZoom;
		requireKeys(root, { "debugMode", "project", "speed", "cameraZoom", "viewShift", "startMap", "character", "occlusion", "battleRadius" });
		requireKeys(root["occlusion"], { "alpha", "fadeSpeed" });
		requireKeys(root["viewShift"], { "x", "y" });
		requireKeys(root["startMap"], { "chapter", "x", "y" });
		requireKeys(root["character"], { "id", "speed" });
		if (!root["debugMode"].is_boolean()) maptool::fail("debugMode must be a boolean");
		settings.debugMode = root["debugMode"].get<bool>();
		settings.project = jsonText(root, "project");
		settings.speed = jsonFloat(root, "speed");
		if (!(settings.speed > 0.f)) maptool::fail("speed must be a positive number");
		settings.cameraZoom = jsonFloat(root, "cameraZoom");
		if (!(settings.cameraZoom > 0.f)) maptool::fail("cameraZoom must be a positive number");
		if (!root["occlusion"]["alpha"].is_number_integer()) maptool::fail("occlusion.alpha must be an integer");
		const int occlusionAlpha = root["occlusion"]["alpha"].get<int>();
		if (occlusionAlpha < 1 || occlusionAlpha > 254) maptool::fail("occlusion.alpha must be from 1 to 254");
		settings.occlusionAlpha = static_cast<std::uint8_t>(occlusionAlpha);
		settings.occlusionFadeSpeed = jsonFloat(root["occlusion"], "fadeSpeed");
		if (!(settings.occlusionFadeSpeed > 0.f)) maptool::fail("occlusion.fadeSpeed must be a positive number");
		settings.viewShift = { jsonInt(root["viewShift"], "x"), jsonInt(root["viewShift"], "y") };
		settings.chapter = jsonInt(root["startMap"], "chapter");
		settings.startMap = { jsonInt(root["startMap"], "x"), jsonInt(root["startMap"], "y") };
		settings.characterId = jsonText(root["character"], "id");
		settings.characterSpeed = jsonFloat(root["character"], "speed");
		if (!(settings.characterSpeed > 0.f)) maptool::fail("character.speed must be a positive number");
		settings.battleRadius = jsonInt(root, "battleRadius");
		if (settings.battleRadius < 1) maptool::fail("battleRadius must be a positive integer");

		maptool::loadCombatConfig(configDir / "combat.json");
		settings.party = maptool::loadInitialParty(profile);
		if (settings.party.front().id != settings.characterId)
			maptool::fail("party members[0] must match character.id");
		return settings;
	}
}

int main(int argc, char* argv[])
{
	try
	{
		maptool::Log::open(startupLogDirectory());
		if (argc > 1 && std::string_view(argv[1]) == "--profile")
		{
			if (argc < 3 || argc > 4 || (argc == 4 && std::string_view(argv[3]) != "--demo-self-test"))
				maptool::fail("usage: --profile name [--demo-self-test]");
			maptool::selectProfile(argv[2]);
			argc -= 2;
			argv += 2;
		}
		const bool demoSelfTest = argc == 2 && std::string_view(argv[1]) == "--demo-self-test";
		maptool::loadLocalization(maptool::projectDirectory());
		auto settings = readSettings();
		if (argc > 1 && (std::string_view(argv[1]) == "--battle-test" || std::string_view(argv[1]) == "--battle-test-check"))
		{
			settings.checkTraining = std::string_view(argv[1]) == "--battle-test-check";
			if (argc > 3 || (settings.checkTraining && argc != 2))
				maptool::fail("usage: --battle-test [preset] or --battle-test-check");
			settings.trainingPreset = argc == 3 ? argv[2] : "";
		}
		maptool::Log::setInfoEnabled(settings.debugMode || demoSelfTest || settings.trainingPreset.has_value());
		maptool::Log::info("---------- program start ----------");
		maptool::Log::info("settings project " + settings.project
			+ " chapter " + std::to_string(settings.chapter)
			+ " map " + std::to_string(settings.startMap.x) + "," + std::to_string(settings.startMap.y)
			+ " character " + settings.characterId
			+ " speed " + std::to_string(settings.speed)
			+ " character.speed " + std::to_string(settings.characterSpeed)
			+ " cameraZoom " + std::to_string(settings.cameraZoom)
			+ " occlusion.alpha " + std::to_string(settings.occlusionAlpha)
			+ " occlusion.fadeSpeed " + std::to_string(settings.occlusionFadeSpeed)
			+ " battleRadius " + std::to_string(settings.battleRadius)
			+ (settings.debugMode ? " debugMode on" : " debugMode off"));
		maptool::Game game;
		maptool::Log::info("run play");
		return game.run(settings, demoSelfTest);
	}
	catch (const std::exception& error)
	{
		try { maptool::Log::error(std::string("uncaught exception: ") + error.what()); }
		catch (...) {}
		std::cerr << error.what() << '\n';
		return 1;
	}
}
