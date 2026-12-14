#pragma once
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

namespace maptool
{
struct Language
{
	std::string code;
	std::string name;
	std::string dialogueFolder;
};

void loadLocalization(const std::filesystem::path& resources);
const std::vector<Language>& availableLanguages();
const Language& activeLanguage();
const Language& defaultLanguage();
bool switchLanguage(std::string_view code);
std::string localizedText(const std::string& key, std::string_view fallback = {});
const std::filesystem::path& localizedFont();
}
