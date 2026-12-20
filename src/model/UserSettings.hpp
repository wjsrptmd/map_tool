#pragma once
#include <filesystem>
#include <string>

namespace maptool
{
struct UserSettings
{
	explicit UserSettings(const std::filesystem::path& resources);
	bool save() const;
	static bool saveCameraZoom(const std::filesystem::path& resources, float zoom);
	std::string language;
	std::string shade;
	bool fullscreen = false;
	bool showFollowers = true;

private:
	std::filesystem::path file_;
};
}
