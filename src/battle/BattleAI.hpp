#pragma once
#include "BattleTypes.hpp"
#include <optional>

namespace maptool
{
class BattleSession;

class BattleAI
{
public:
	// Picks one Move then Attack/Wait for a Ready enemy unit. Deterministic tie-break: unitId, y, x.
	static std::optional<BattleCommand> nextCommand(BattleSession& session);
};
}
