#include "Localization.hpp"
#include "../util/Log.hpp"
#include <nlohmann/json.hpp>
#include <algorithm>
#include <fstream>
#include <optional>
#include <set>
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

std::multiset<std::string> tokens(const std::string& text)
{
	std::multiset<std::string> result;
	for (auto start = text.find('{'); start != std::string::npos; start = text.find('{', start + 1))
	{
		const auto end = text.find('}', start);
		if (end == std::string::npos) break;
		result.insert(text.substr(start, end - start + 1));
	}
	return result;
}

void mergeFile(Catalog& catalog, const std::filesystem::path& resources, const std::filesystem::path& file)
{
	std::ifstream in(file, std::ios::binary);
	if (!in) throw std::runtime_error("cannot open catalog");
	// JSON objects normally discard earlier duplicate keys during parsing.
	std::unordered_set<std::string> seen;
	const auto root = json::parse(in, [&](int depth, json::parse_event_t event, json& value) {
		if (event == json::parse_event_t::key && depth == 2 && !seen.insert(value.get<std::string>()).second)
			throw std::runtime_error("duplicate key " + value.get<std::string>());
		return true;
	});
	if (!root.at("version").is_number_integer() || root.at("version") != 1 || !root.at("strings").is_object())
		throw std::runtime_error("expected version 1 and a strings object");
	for (const auto& [key, value] : root.at("strings").items())
	{
		if (key.empty() || !value.is_string() || value.get_ref<const std::string&>().find_first_not_of(" \t\r\n") == std::string::npos)
		{
			Log::warning("invalid translation " + file.generic_string() + ": " + key);
			continue;
		}
		if (!catalog.strings.emplace(key, value.get<std::string>()).second)
			throw std::runtime_error("duplicate translation " + key);
	}
	if (root.contains("font"))
	{
		const std::filesystem::path name(root.at("font").get<std::string>());
		if (name.empty() || name != name.filename() || (name.extension() != ".ttf" && name.extension() != ".otf"))
			throw std::runtime_error("font must be a .ttf or .otf filename");
		const auto path = resources / "fonts" / name;
		if (!catalog.font.empty() && catalog.font != path) throw std::runtime_error("conflicting fonts");
		catalog.font = path;
	}
}

std::optional<Catalog> readCatalog(const std::filesystem::path& resources, std::string_view code)
{
	namespace fs = std::filesystem;
	auto file = resources / "locales" / std::string(code);
	try
	{
		std::vector<fs::path> files;
		if (fs::is_directory(file))
		{
			for (const auto& entry : fs::directory_iterator(file))
				if (entry.is_regular_file() && entry.path().extension() == ".json") files.push_back(entry.path());
			std::sort(files.begin(), files.end());
		}
		else files.push_back(file.concat(".json"));
		Catalog catalog;
		for (const auto& path : files)
		{
			file = path;
			mergeFile(catalog, resources, path);
		}
		if (catalog.strings.empty()) throw std::runtime_error("empty catalog");
		if (code != defaultLanguage().code)
		{
			for (const auto& [key, text] : baseCatalog.strings)
			{
				const auto it = catalog.strings.find(key);
				if (it == catalog.strings.end())
					Log::warning("missing translation " + std::string(code) + ": " + key);
				else if (tokens(it->second) != tokens(text))
				{
					Log::warning("translation token mismatch " + std::string(code) + ": " + key);
					catalog.strings.erase(it);
				}
			}
			for (const auto& [key, text] : catalog.strings)
				if (!baseCatalog.strings.contains(key)) Log::warning("missing default translation: " + key);
		}
		Log::info("catalog " + std::string(code) + " loaded " + std::to_string(catalog.strings.size()) + " keys");
		return catalog;
	}
	catch (const std::exception& error)
	{
		Log::warning("language catalog rejected: " + file.generic_string() + ": " + error.what());
		return {};
	}
}

void checkContentNames(const std::filesystem::path& resources)
{
	const auto check = [&](const std::string& path, const char* group, const char* prefix) {
		try
		{
			std::ifstream input(resources / path);
			if (!input) return;
			const auto root = json::parse(input);
			for (const auto& entry : root.at(group).items())
			{
				const auto id = root.at(group).is_array() ? entry.value().at("id").get<std::string>() : entry.key();
				const auto key = std::string(prefix) + id + ".name";
				if (!baseCatalog.strings.contains(key)) Log::warning("missing default translation: " + key);
			}
		}
		catch (const std::exception& e) { Log::warning(std::string(path) + ": " + e.what()); }
	};
	check("config/combat.json", "skills", "skill.");
	check("characters/character_info.json", "characters", "character.");
	try
	{
		std::ifstream input(resources / "ui" / "ui_config.json");
		if (!input) return;
		const auto ui = json::parse(input);
		const auto preview = ui.at("preview").value("file", "");
		const std::filesystem::path path(preview);
		if (!preview.empty() && !path.has_root_path() && std::find(path.begin(), path.end(), "..") == path.end())
			check("ui/" + preview, "items", "item.");
	}
	catch (const std::exception& error) { Log::warning(std::string("preview translations: ") + error.what()); }
}
}

void loadLocalization(const std::filesystem::path& resources)
{
	preferences = resources / "config" / "user_settings.json";
	readLanguages(resources / "locales" / "languages.json");
	active = defaultLanguageIndex;
	auto base = readCatalog(resources, defaultLanguage().code);
	if (!base) fail("cannot load default language " + defaultLanguage().code);
	baseCatalog = std::move(*base);
	checkContentNames(resources);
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
	for (const auto& language : languages)
		if (language.code != defaultLanguage().code && language.code != activeLanguage().code)
			readCatalog(resources, language.code);
	Log::info("active language " + std::string(activeLanguage().code));
}

const std::vector<Language>& availableLanguages() { return languages; }
const Language& activeLanguage() { return languages[active]; }
const Language& defaultLanguage() { return languages[defaultLanguageIndex]; }
bool switchLanguage(std::string_view code, bool persist)
{
	const auto found = findLanguage(code);
	if (found == languages.cend() || preferences.empty()) return false;
	const auto index = static_cast<std::size_t>(found - languages.cbegin());
	const auto resources = preferences.parent_path().parent_path();
	auto nextTranslation = readCatalog(resources, code);
	if (!nextTranslation) return false;
	const auto temporary = preferences.parent_path() / ("user_settings.json." + std::to_string(_getpid()) + ".tmp");
	if (persist)
	{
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
	}
	if (index == defaultLanguageIndex)
	{
		baseCatalog = std::move(*nextTranslation);
		translated = {};
	}
	else translated = std::move(*nextTranslation);
	active = index;
	missingKeys.clear();
	Log::info("active language " + std::string(activeLanguage().code));
	return true;
}

std::string localizedText(const std::string& key, std::string_view fallback)
{
	const auto selected = translated.strings.find(key);
	if (selected != translated.strings.end()) return selected->second;
	const auto base = baseCatalog.strings.find(key);
	if (base != baseCatalog.strings.end()) return base->second;
	if (missingKeys.insert(key).second) Log::warning("unresolved translation: " + key);
	return std::string(fallback.empty() ? std::string_view(key) : fallback);
}

std::string mapNameKey(int chapter, int x, int y)
{
	return "map." + std::to_string(chapter) + "." + std::to_string(y) + "_" + std::to_string(x);
}

const std::filesystem::path& localizedFont()
{
	return translated.font.empty() ? baseCatalog.font : translated.font;
}
}
