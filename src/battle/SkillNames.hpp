#pragma once
#include <string>

namespace maptool
{
std::string skillDisplayName(const std::string& id);
struct StatusEffect;
std::string modifierText(const StatusEffect& effect);
}
