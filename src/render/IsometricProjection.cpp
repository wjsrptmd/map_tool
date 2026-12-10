#include "IsometricProjection.hpp"
#include "../util/Log.hpp"
#include <algorithm>
#include <cmath>
#include <limits>

namespace maptool
{
IsometricProjection::IsometricProjection(IsometricMetrics metrics)
	: metrics_(metrics)
{
	if (!(metrics_.tileWidth > 0.f) || !(metrics_.tileHeight > 0.f) || !(metrics_.elevationStep > 0.f))
		maptool::failArgument("isometric metrics must be positive");
}

IsoPoint IsometricProjection::project(float cellX, float cellY, float elevation) const
{
	IsoPoint point;
	point.x = (cellX - cellY) * metrics_.tileWidth * 0.5f;
	point.y = (cellX + cellY) * metrics_.tileHeight * 0.5f - elevation * metrics_.elevationStep;
	return point;
}

IsoPoint IsometricProjection::unproject(float screenX, float screenY, float elevation) const
{
	const float adjustedY = screenY + elevation * metrics_.elevationStep;
	IsoPoint cell;
	cell.x = (screenX / (metrics_.tileWidth * 0.5f) + adjustedY / (metrics_.tileHeight * 0.5f)) * 0.5f;
	cell.y = (adjustedY / (metrics_.tileHeight * 0.5f) - screenX / (metrics_.tileWidth * 0.5f)) * 0.5f;
	return cell;
}

bool IsometricProjection::containsDiamond(float screenX, float screenY, float cellX, float cellY, float elevation) const
{
	const IsoPoint center = project(cellX, cellY, elevation);
	const float localX = screenX - center.x;
	const float localY = screenY - center.y;
	const float halfW = metrics_.tileWidth * 0.5f;
	const float halfH = metrics_.tileHeight * 0.5f;
	if (halfW <= 0.f || halfH <= 0.f) return false;
	return (std::fabs(localX) / halfW + std::fabs(localY) / halfH) <= 1.f;
}

bool IsometricProjection::containsDiamond(IsoPoint point, float cellX, float cellY, float elevation) const
{
	return containsDiamond(point.x, point.y, cellX, cellY, elevation);
}

IsoRect IsometricProjection::mapBounds(int width, int height, float characterHeight, float bottomPad) const
{
	if (width <= 0 || height <= 0) maptool::failArgument("mapBounds needs a positive size");
	float minX = std::numeric_limits<float>::infinity();
	float minY = std::numeric_limits<float>::infinity();
	float maxX = -std::numeric_limits<float>::infinity();
	float maxY = -std::numeric_limits<float>::infinity();
	const float halfW = metrics_.tileWidth * 0.5f;
	const float halfH = metrics_.tileHeight * 0.5f;
	for (int y = 0; y < height; ++y)
	{
		for (int x = 0; x < width; ++x)
		{
			const IsoPoint top = project(static_cast<float>(x), static_cast<float>(y), 0.f);
			minX = std::min(minX, top.x - halfW);
			maxX = std::max(maxX, top.x + halfW);
			minY = std::min(minY, top.y - halfH);
			maxY = std::max(maxY, top.y + halfH);
		}
	}
	minY -= characterHeight;
	maxY += bottomPad;
	return { minX, minY, maxX - minX, maxY - minY };
}

void IsometricProjection::runSelfTests()
{
	IsometricProjection projection;
	const IsoPoint origin = projection.project(0.f, 0.f);
	if (origin.x != 0.f || origin.y != 0.f) maptool::fail("iso project origin");
	const IsoPoint right = projection.project(1.f, 0.f);
	if (right.x != 32.f || right.y != 16.f) maptool::fail("iso project +x");
	const IsoPoint down = projection.project(0.f, 1.f);
	if (down.x != -32.f || down.y != 16.f) maptool::fail("iso project +y");
	const IsoPoint raised = projection.project(0.f, 0.f, 1.f);
	if (raised.y != -16.f) maptool::fail("iso elevation");
	const IsoPoint back = projection.unproject(right.x, right.y);
	if (std::abs(back.x - 1.f) > 0.001f || std::abs(back.y - 0.f) > 0.001f) maptool::fail("iso unproject");
	if (!projection.containsDiamond(right.x, right.y, 1.f, 0.f)) maptool::fail("iso contains center");
	if (projection.containsDiamond(right.x + 40.f, right.y, 1.f, 0.f)) maptool::fail("iso contains outside");
	const IsoRect bounds = projection.mapBounds(3, 2);
	if (!(bounds.width > 0.f) || !(bounds.height > 0.f)) maptool::fail("iso bounds");
	Log::info("isometric projection self-tests passed");
}
}
