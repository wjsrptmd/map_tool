#pragma once
#include <filesystem>
#include <string>

namespace maptool
{
struct AudioSettings
{
	bool musicEnabled = true;
	int musicVolume = 100;
	bool effectsEnabled = true;
	int effectsVolume = 100;
	bool ambienceEnabled = true;
	int ambienceVolume = 100;
	bool masterEnabled = true;
	int masterVolume = 100;

	bool operator==(const AudioSettings&) const = default;
};

struct ShadowSettings
{
	bool cast = true;
	bool blob = true;
	bool contact = true;
	bool ambient = true;

	void setEnabled(bool enabled) { cast = blob = contact = ambient = enabled; }
	bool allEnabled() const { return cast && blob && contact && ambient; }
	bool hasGroundShadows() const { return cast || contact || ambient; }
	bool sameGround(const ShadowSettings& other) const
	{
		return cast == other.cast && contact == other.contact && ambient == other.ambient;
	}
	bool operator==(const ShadowSettings&) const = default;
};

struct UserSettings
{
	explicit UserSettings(const std::filesystem::path& resources);
	bool save() const;
	static bool saveCameraZoom(const std::filesystem::path& resources, float zoom);
	std::string language;
	std::string shade;
	bool fullscreen = false;
	bool showFollowers = true;
	bool shadowsEnabled = true;
	AudioSettings audio;

private:
	std::filesystem::path file_;
};
}
