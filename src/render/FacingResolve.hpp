#pragma once
#include <string>
#include "../util/Log.hpp"

namespace maptool
{
// Shared logical-direction → front/back + horizontal mirror mapping for field and battle.
struct ResolvedFacing
{
	const char* key = "front";
	bool mirrored = false;
};

inline ResolvedFacing resolveLogicalFacing(const std::string& logicalDirection)
{
	// Projection: +y left-down, +x right-down, -x left-up, -y right-up.
	if (logicalDirection == "down") return { "front", false };
	if (logicalDirection == "right") return { "front", true };
	if (logicalDirection == "left") return { "back", false };
	if (logicalDirection == "up") return { "back", true };
	maptool::fail("unknown logical direction " + logicalDirection);
}
}
