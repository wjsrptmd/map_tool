#include "Localization.hpp"
#include "../util/Log.hpp"
#include <nlohmann/json.hpp>
#include <algorithm>
#include <fstream>
#include <optional>
#include <process.h>
#include <unordered_map>
#include <unordered_set>

namespace maptool
{
namespace
{
using json = nlohmann::json;
struct Catalog
{
	std::unordered_map<std::string, std::string> strings;
	std::filesystem::path font;
};

Catalog korean;
Catalog translated;
std::filesystem::path preferences;
std::size_t active = 0;
std::unordered_set<std::string> missingKeys;

std::optional<Catalog> readCatalog(const std::filesystem::path& resources, std::string_view code)
{
	const auto file = resources / "locales" / (std::string(code) + ".json");
	std::ifstream in(file, std::ios::binary);
	if (!in)
	{
		Log::warning("language catalog unavailable: " + file.generic_string());
		return {};
	}
	try
	{
		const auto root = json::parse(in);
		if (!root.at("version").is_number_integer() || root.at("version") != 1 || !root.at("strings").is_object())
			throw std::runtime_error("expected version 1 and a strings object");
		Catalog catalog;
		for (const auto& [key, value] : root.at("strings").items())
		{
			if (value.is_string() && !value.get_ref<const std::string&>().empty())
				catalog.strings.emplace(key, value.get<std::string>());
			else
				Log::warning("invalid translation " + file.generic_string() + ": " + key);
		}
		if (root.contains("font"))
		{
			const std::filesystem::path name(root.at("font").get<std::string>());
			if (name.empty() || name != name.filename() || (name.extension() != ".ttf" && name.extension() != ".otf"))
				throw std::runtime_error("font must be a .ttf or .otf filename");
			catalog.font = resources / "fonts" / name;
		}
		return catalog;
	}
	catch (const std::exception& error)
	{
		Log::warning("language catalog rejected: " + file.generic_string() + ": " + error.what());
		return {};
	}
}
}

void loadLocalization(const std::filesystem::path& resources)
{
	preferences = resources / "config" / "user_settings.json";
	active = 0;
	missingKeys.clear();
	std::ifstream in(preferences, std::ios::binary);
	if (in)
	{
		try
		{
			const auto settings = json::parse(in);
			const auto code = settings.at("language").get<std::string>();
			const auto found = std::find_if(languages.begin(), languages.end(),
				[&](const Language& language) { return language.code == code; });
			if (!settings.at("version").is_number_integer() || settings.at("version") != 1 || found == languages.end())
				throw std::runtime_error("unsupported language preferences");
			active = static_cast<std::size_t>(found - languages.begin());
		}
		catch (const std::exception& error)
		{
			Log::warning(std::string("using Korean language: ") + error.what());
		}
	}
	korean = readCatalog(resources, languages.front().code).value_or(Catalog{});
	translated = active == 0 ? Catalog{} : readCatalog(resources, activeLanguage().code).value_or(Catalog{});
	Log::info("active language " + std::string(activeLanguage().code));
}

const Language& activeLanguage() { return languages[active]; }
bool switchLanguage(std::string_view code)
{
	const auto found = std::find_if(languages.begin(), languages.end(),
		[&](const Language& language) { return language.code == code; });
	if (found == languages.end() || preferences.empty()) return false;
	const auto index = static_cast<std::size_t>(found - languages.begin());
	const auto resources = preferences.parent_path().parent_path();
	auto nextKorean = readCatalog(resources, languages.front().code);
	auto nextTranslation = index == 0 ? std::optional<Catalog>{} : readCatalog(resources, code);
	if (index != 0 && (!nextTranslation || nextTranslation->strings.empty())) return false;
	const auto temporary = preferences.parent_path() / ("user_settings.json." + std::to_string(_getpid()) + ".tmp");
	try
	{
		std::ofstream out(temporary, std::ios::binary | std::ios::trunc);
		out.exceptions(std::ios::badbit | std::ios::failbit);
		out << json{ { "version", 1 }, { "language", std::string(code) } }.dump(2) << '\n';
		out.close();
		std::filesystem::rename(temporary, preferences);
	}
	catch (const std::exception& error)
	{
		std::error_code ignored;
		std::filesystem::remove(temporary, ignored);
		Log::warning(std::string("failed to save language: ") + error.what());
		return false;
	}
	korean = std::move(nextKorean).value_or(Catalog{});
	translated = std::move(nextTranslation).value_or(Catalog{});
	active = index;
	missingKeys.clear();
	Log::info("active language " + std::string(activeLanguage().code));
	return true;
}

std::string localizedText(const std::string& key, std::string_view fallback)
{
	const auto selected = translated.strings.find(key);
	if (selected != translated.strings.end()) return selected->second;
	if (active != 0 && missingKeys.insert(key).second)
		Log::warning("missing translation " + std::string(activeLanguage().code) + ": " + key);
	const auto base = korean.strings.find(key);
	if (base != korean.strings.end()) return base->second;
	return std::string(fallback.empty() ? std::string_view(key) : fallback);
}

const std::filesystem::path& localizedFont()
{
	return translated.font.empty() ? korean.font : translated.font;
}
}
