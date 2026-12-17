#include "UserSettings.hpp"
#include "../util/Log.hpp"
#include <nlohmann/json.hpp>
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
	}
	catch (const std::exception& error)
	{
		Log::warning(std::string("cannot read user settings: ") + error.what());
	}
}

bool UserSettings::save() const
{
	auto temporary = file_;
	temporary += "." + std::to_string(_getpid()) + ".tmp";
	try
	{
		nlohmann::json data{ { "version", 1 }, { "language", language }, { "fullscreen", fullscreen } };
		if (!shade.empty()) data["shade"] = shade;
		std::ofstream out(temporary, std::ios::binary | std::ios::trunc);
		out.exceptions(std::ios::badbit | std::ios::failbit);
		out << data.dump(2) << '\n';
		out.close();
		std::filesystem::rename(temporary, file_);
		return true;
	}
	catch (const std::exception& error)
	{
		std::error_code ignored;
		std::filesystem::remove(temporary, ignored);
		Log::warning(std::string("cannot save user settings: ") + error.what());
		return false;
	}
}
}
