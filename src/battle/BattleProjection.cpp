#include "BattleProjection.hpp"
#include "../util/Log.hpp"
#include <algorithm>
#include <limits>

namespace maptool
{
namespace
{
float elevationAt(const std::vector<std::vector<int>>* elevations, int x, int y, int width, int height)
{
	if (!elevations) return 0.f;
	if (y < 0 || x < 0 || y >= height || x >= width) return 0.f;
	if (static_cast<int>(elevations->size()) != height) return 0.f;
	const auto& row = (*elevations)[static_cast<std::size_t>(y)];
	if (static_cast<int>(row.size()) != width) return 0.f;
	return static_cast<float>(row[static_cast<std::size_t>(x)]);
}

IsometricMetrics toIso(const BattleViewMetrics& metrics)
{
	return { metrics.tileWidth, metrics.tileHeight, metrics.elevationStep };
}
}

BattleProjection::BattleProjection(BattleViewMetrics metrics)
	: metrics_(metrics)
	, projection_(toIso(metrics))
{
}

ProjectedPoint BattleProjection::project(float cellX, float cellY, float elevation) const
{
	return projection_.project(cellX, cellY, elevation);
}

std::pair<float, float> BattleProjection::unproject(float screenX, float screenY, float elevation) const
{
	const IsoPoint cell = projection_.unproject(screenX, screenY, elevation);
	return { cell.x, cell.y };
}

bool BattleProjection::hitTestCell(float screenX, float screenY, float cellX, float cellY, float elevation) const
{
	return projection_.containsDiamond(screenX, screenY, cellX, cellY, elevation);
}

BattleViewRect BattleProjection::boardBounds(const BattleMapDefinition& map) const
{
	return boardBounds(map.width, map.height, &map.elevations);
}

BattleViewRect BattleProjection::boardBounds(int width, int height,
	const std::vector<std::vector<int>>* elevations) const
{
	if (width <= 0 || height <= 0)
		maptool::failArgument("boardBounds needs a positive map size");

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
			const float elev = elevationAt(elevations, x, y, width, height);
			const ProjectedPoint top = project(static_cast<float>(x), static_cast<float>(y), elev);
			minX = std::min(minX, top.x - halfW);
			maxX = std::max(maxX, top.x + halfW);
			minY = std::min(minY, top.y - halfH);
			maxY = std::max(maxY, top.y + halfH);
			const float drop = elev * metrics_.elevationStep;
			if (drop > 0.f)
				maxY = std::max(maxY, top.y + halfH + drop);
		}
	}

	minY -= metrics_.characterHeight;
	maxY += metrics_.statusUiHeight;

	BattleViewRect rect;
	rect.left = minX;
	rect.top = minY;
	rect.width = maxX - minX;
	rect.height = maxY - minY;
	return rect;
}
}
