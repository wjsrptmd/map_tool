#pragma once
#include <array>
#include <filesystem>
#include <string>
#include <string_view>

namespace maptool
{
struct Language
{
	std::string_view code;
	std::string_view name;
	std::string_view dialogueFolder;
};

inline constexpr std::array languages{
	Language{ "ko", "한국어", "korean" },
	Language{ "en", "English", "english" }
};

void loadLocalization(const std::filesystem::path& resources);
const Language& activeLanguage();
const Language& pendingLanguage();
bool saveLanguage(std::string_view code);
std::string localizedText(const std::string& key, std::string_view fallback = {});
const std::filesystem::path& localizedFont();
}
