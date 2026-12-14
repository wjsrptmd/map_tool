#pragma once
#include <filesystem>
#include <string>

namespace maptool
{
// Reads default skill names at startup or language changes. Lookups only use the loaded data.
void loadSkillNames(const std::filesystem::path& file);

// Loaded display name, or the skill ID when that name was not loaded.
std::string skillDisplayName(const std::string& id);
}
