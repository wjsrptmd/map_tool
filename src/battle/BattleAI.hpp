#pragma once
#include "BattleTypes.hpp"
#include <optional>

namespace maptool
{
class BattleSession;

class BattleAI
{
public:
	// Prefer an immediate attack on equal scores, then use reach order and target ID.
	static std::optional<BattleCommand> nextCommand(BattleSession& session);
};
}
