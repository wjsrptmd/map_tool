#include "SkillNames.hpp"
#include "../model/Localization.hpp"

namespace maptool
{
std::string skillDisplayName(const std::string& id)
{
	return localizedText("skill." + id + ".name");
}
}
