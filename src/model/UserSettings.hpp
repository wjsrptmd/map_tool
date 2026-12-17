#pragma once
#include <filesystem>
#include <string>

namespace maptool
{
struct UserSettings
{
	explicit UserSettings(const std::filesystem::path& resources);
	bool save() const;
	std::string language;
	std::string shade;
	bool fullscreen = false;

private:
	std::filesystem::path file_;
};
}
