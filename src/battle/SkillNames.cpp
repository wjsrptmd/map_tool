#include "SkillNames.hpp"
#include "BattleTypes.hpp"
#include "../model/Localization.hpp"

namespace maptool
{
std::string skillDisplayName(const std::string& id)
{
	return localizedText("skill." + id + ".name");
}

std::string modifierText(const StatusEffect& effect)
{
	std::string result;
	const auto amount = [&](int value) {
		return std::string(value > 0 ? " +" : " ") + std::to_string(value * effect.stacks);
	};
	for (const auto& [key, change] : effect.modifiers)
	{
		if (!result.empty()) result += "   ";
		const auto* name = battleStatKeys[static_cast<std::size_t>(key)];
		result += localizedText(std::string("battle.modifier.") + name,name);
		if (change.flat) result += amount(change.flat) + (key >= BattleStat::Accuracy ? localizedText("battle.roll.statAgiUnit") : "");
		if (change.percent) result += amount(change.percent) + "%";
	}
	return result;
}
}
