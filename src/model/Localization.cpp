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

const std::vector<Language> legacyLanguages{
	{ "ko", "한국어", "korean" },
	{ "en", "English", "english" }
};
std::vector<Language> languages = legacyLanguages;
Catalog baseCatalog;
Catalog translated;
std::filesystem::path preferences;
std::size_t defaultLanguageIndex = 0;
std::size_t active = 0;
std::unordered_set<std::string> missingKeys;

auto findLanguage(std::string_view code)
{
	return std::find_if(languages.cbegin(), languages.cend(), [code](const Language& language) { return language.code == code; });
}

bool resourceId(const std::string& id)
{
	return !id.empty() && id.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-") == std::string::npos;
}

void readLanguages(const std::filesystem::path& file)
{
	if (!std::filesystem::exists(file))
	{
		languages = legacyLanguages;
		defaultLanguageIndex = 0;
		return;
	}
	try
	{
		std::ifstream input(file, std::ios::binary);
		if (!input) throw std::runtime_error("cannot open language list");
		const auto root = json::parse(input);
		const auto& entries = root.at("languages");
		if (!root.at("version").is_number_integer() || root.at("version") != 1 || !entries.is_array() || entries.empty())
			throw std::runtime_error("expected version 1 and a non-empty languages array");
		const auto defaultCode = root.at("default").get<std::string>();
		std::vector<Language> configured;
		std::unordered_set<std::string> codes;
		std::optional<std::size_t> selected;
		for (const auto& entry : entries)
		{
			Language language{ entry.at("code").get<std::string>(), entry.at("name").get<std::string>(),
				entry.at("dialogueFolder").get<std::string>() };
			if (!resourceId(language.code) || language.name.empty() || !resourceId(language.dialogueFolder))
				throw std::runtime_error("invalid language code, name or dialogue folder");
			auto normalized = language.code;
			for (char& c : normalized)
				if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
			if (!codes.insert(normalized).second) throw std::runtime_error("duplicate language code " + language.code);
			if (language.code == defaultCode) selected = configured.size();
			configured.push_back(std::move(language));
		}
		if (!selected) throw std::runtime_error("default language is missing");
		languages = std::move(configured);
		defaultLanguageIndex = *selected;
	}
	catch (const std::exception& error)
	{
		fail(file.generic_string() + ": " + error.what());
	}
}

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
	readLanguages(resources / "locales" / "languages.json");
	active = defaultLanguageIndex;
	baseCatalog = readCatalog(resources, defaultLanguage().code).value_or(Catalog{});
	translated = {};
	missingKeys.clear();
	std::ifstream in(preferences, std::ios::binary);
	if (in)
	{
		try
		{
			const auto settings = json::parse(in);
			const auto code = settings.at("language").get<std::string>();
			const auto found = findLanguage(code);
			if (!settings.at("version").is_number_integer() || settings.at("version") != 1 || found == languages.cend())
				throw std::runtime_error("unsupported language preferences");
			const auto index = static_cast<std::size_t>(found - languages.cbegin());
			if (index != defaultLanguageIndex)
			{
				auto catalog = readCatalog(resources, found->code);
				if (!catalog) throw std::runtime_error("preferred language catalog unavailable");
				translated = std::move(*catalog);
				active = index;
			}
		}
		catch (const std::exception& error)
		{
			Log::warning("using default language " + defaultLanguage().code + ": " + error.what());
		}
	}
	Log::info("active language " + std::string(activeLanguage().code));
}

const std::vector<Language>& availableLanguages() { return languages; }
const Language& activeLanguage() { return languages[active]; }
const Language& defaultLanguage() { return languages[defaultLanguageIndex]; }
bool switchLanguage(std::string_view code)
{
	const auto found = findLanguage(code);
	if (found == languages.cend() || preferences.empty()) return false;
	const auto index = static_cast<std::size_t>(found - languages.cbegin());
	const auto resources = preferences.parent_path().parent_path();
	auto nextTranslation = index == defaultLanguageIndex ? std::optional<Catalog>{} : readCatalog(resources, code);
	if (index != defaultLanguageIndex && !nextTranslation) return false;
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
	if (active != defaultLanguageIndex && missingKeys.insert(key).second)
		Log::warning("missing translation " + std::string(activeLanguage().code) + ": " + key);
	const auto base = baseCatalog.strings.find(key);
	if (base != baseCatalog.strings.end()) return base->second;
	return std::string(fallback.empty() ? std::string_view(key) : fallback);
}

const std::filesystem::path& localizedFont()
{
	return translated.font.empty() ? baseCatalog.font : translated.font;
}
}
