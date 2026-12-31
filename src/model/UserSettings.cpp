#include "UserSettings.hpp"
#include "MapFile.hpp"
#include "../util/Log.hpp"
#include <nlohmann/json.hpp>
#include <algorithm>
#include <cmath>
#include <fstream>
#include <process.h>

namespace maptool
{
UserSettings::UserSettings(const std::filesystem::path& resources)
	: file_(resources / "config" / "user_settings.json")
{
	std::ifstream in(file_, std::ios::binary);
	if (!in) return;
	try
	{
		const auto data = nlohmann::json::parse(in);
		if (!data.at("version").is_number_integer() || data.at("version") != 1)
			throw std::runtime_error("unsupported user settings version");
		if (data.contains("language") && data.at("language").is_string()) language = data.at("language");
		if (data.contains("shade") && data.at("shade").is_string()) shade = data.at("shade");
		if (data.contains("fullscreen") && data.at("fullscreen").is_boolean()) fullscreen = data.at("fullscreen");
		if (data.contains("showFollowers") && data.at("showFollowers").is_boolean()) showFollowers = data.at("showFollowers");
		const auto readToggle = [&](const char* key, bool& value) {
			const auto it = data.find(key);
			if (it != data.end() && it->is_boolean()) value = it->get<bool>();
		};
		// Keep any opt-out in older files unless the unified setting overrides it.
		for (const char* key : { "castShadows", "blobShadows", "contactShadows", "ambientOcclusion" })
		{
			const auto it = data.find(key);
			if (it != data.end() && it->is_boolean() && !it->get<bool>()) shadowsEnabled = false;
		}
		readToggle("shadowsEnabled", shadowsEnabled);
		readToggle("masterEnabled", audio.masterEnabled);
		readToggle("musicEnabled", audio.musicEnabled);
		readToggle("effectsEnabled", audio.effectsEnabled);
		const auto readVolume = [&](const char* key, int& percent) {
			const auto it = data.find(key);
			if (it != data.end() && it->is_number())
				percent = static_cast<int>(std::round(std::clamp(it->get<double>(), 0., 100.)));
		};
		readVolume("masterVolume", audio.masterVolume);
		readVolume("musicVolume", audio.musicVolume);
		readVolume("effectsVolume", audio.effectsVolume);
		// Older preferences used the effects controls for ambience as well.
		if (!data.contains("ambienceEnabled") && !data.contains("ambienceVolume"))
		{
			audio.ambienceEnabled = audio.effectsEnabled;
			audio.ambienceVolume = audio.effectsVolume;
		}
		readToggle("ambienceEnabled", audio.ambienceEnabled);
		readVolume("ambienceVolume", audio.ambienceVolume);
	}
	catch (const std::exception& error)
	{
		Log::warning(std::string("cannot read user settings: ") + error.what());
	}
}

namespace
{
bool writeConfig(const std::filesystem::path& file, const nlohmann::json& data)
{
	auto temporary = file;
	temporary += "." + std::to_string(_getpid()) + ".tmp";
	try
	{
		std::ofstream out(temporary, std::ios::binary | std::ios::trunc);
		out.exceptions(std::ios::badbit | std::ios::failbit);
		out << data.dump(2) << '\n';
		out.close();
		std::filesystem::rename(temporary, file);
		return true;
	}
	catch (const std::exception& error)
	{
		std::error_code ignored;
		std::filesystem::remove(temporary, ignored);
		Log::warning("cannot save " + file.generic_string() + ": " + error.what());
		return false;
	}
}
}

bool UserSettings::save() const
{
	nlohmann::json data{ { "version", 1 }, { "language", language }, { "fullscreen", fullscreen },
		{ "showFollowers", showFollowers }, { "shadowsEnabled", shadowsEnabled },
		{ "masterEnabled", audio.masterEnabled }, { "masterVolume", audio.masterVolume },
		{ "musicEnabled", audio.musicEnabled }, { "musicVolume", audio.musicVolume },
		{ "effectsEnabled", audio.effectsEnabled }, { "effectsVolume", audio.effectsVolume },
		{ "ambienceEnabled", audio.ambienceEnabled }, { "ambienceVolume", audio.ambienceVolume } };
	if (!shade.empty()) data["shade"] = shade;
	return writeConfig(file_, data);
}

// Wheel and menu share the same camera zoom indoors and outdoors.
bool UserSettings::saveCameraZoom(const std::filesystem::path& resources, float zoom)
{
	const auto file = profileDirectory(resources / "config") / "game_config.json";
	try
	{
		std::ifstream in(file, std::ios::binary);
		auto data = nlohmann::json::parse(in);
		in.close();
		if (!data.is_object()) throw std::runtime_error("expected an object");
		const double rounded = std::round(static_cast<double>(zoom) * 10.0) / 10.0;
		if (rounded == std::round(rounded)) data["cameraZoom"] = static_cast<int>(rounded);
		else data["cameraZoom"] = rounded;
		return writeConfig(file, data);
	}
	catch (const std::exception& error)
	{
		Log::warning("cannot update " + file.generic_string() + ": " + error.what());
		return false;
	}
}
}
