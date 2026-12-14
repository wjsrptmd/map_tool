#pragma once
#include <filesystem>
#include <string>

namespace maptool
{
// Reads skill_names.json once. A missing file or name is logged here and is not logged again.
void loadSkillNames(const std::filesystem::path& file);

// Loaded display name, or the skill ID when that name was not loaded.
std::string skillDisplayName(const std::string& id);
}
