#include "Game.hpp"
#include "util/Log.hpp"
#include "model/MapFile.hpp"
#include <nlohmann/json.hpp>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <initializer_list>
#include <iostream>
#include <stdexcept>
#include <string>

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
		const auto configFile = configDir / "game_config.json";
		const auto root = loadJson(configFile);
		requireKeys(root, { "debugMode", "project", "speed", "cameraZoom", "viewShift", "startMap", "character", "occlusion", "battleRadius" });
		requireKeys(root["occlusion"], { "alpha", "fadeSpeed" });
		requireKeys(root["viewShift"], { "x", "y" });
		requireKeys(root["startMap"], { "chapter", "x", "y" });
		requireKeys(root["character"], { "id", "speed" });
		maptool::GameSettings settings;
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

		const auto partyFile = configDir / "party.json";
		const auto partyRoot = loadJson(partyFile);
		requireKeys(partyRoot, { "members" });
		if (!partyRoot["members"].is_array() || partyRoot["members"].empty())
			maptool::fail(partyFile.generic_string() + " members must be a non-empty array");
		for (std::size_t i = 0; i < partyRoot["members"].size(); ++i)
		{
			if (!partyRoot["members"][i].is_string() || partyRoot["members"][i].get<std::string>().empty())
				maptool::fail(partyFile.generic_string() + " members[" + std::to_string(i) + "] must be a non-empty string");
			settings.party.push_back(partyRoot["members"][i].get<std::string>());
		}
		if (settings.party.front() != settings.characterId)
			maptool::fail("party members[0] must match character.id");
		return settings;
	}
}

int main()
{
	try
	{
		maptool::Log::open(startupLogDirectory());
		const auto settings = readSettings();
		if (!settings.debugMode) maptool::Log::close();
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
		return game.run(settings);
	}
	catch (const std::exception& error)
	{
		try { maptool::Log::error(std::string("uncaught exception: ") + error.what()); }
		catch (...) {}
		std::cerr << error.what() << '\n';
		return 1;
	}
}
