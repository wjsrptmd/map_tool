#pragma once
#include "BattleMapDefinition.hpp"
#include "../render/IsometricProjection.hpp"
#include <utility>
#include <vector>

namespace maptool
{
struct BattleViewMetrics
{
	float tileWidth = IsometricMetrics{}.tileWidth;
	float tileHeight = IsometricMetrics{}.tileHeight;
	float elevationStep = IsometricMetrics{}.elevationStep;
	float characterHeight = 128.f;
	float statusUiHeight = 112.f;
	bool drawOuterCliffs = true;
};

using ProjectedPoint = IsoPoint;

struct BattleViewRect
{
	float left = 0.f;
	float top = 0.f;
	float width = 0.f;
	float height = 0.f;
};

// Thin adapter over shared IsometricProjection for battle-specific bounds padding.
class BattleProjection
{
public:
	explicit BattleProjection(BattleViewMetrics metrics = {});

	const BattleViewMetrics& metrics() const noexcept { return metrics_; }
	const IsometricProjection& projection() const noexcept { return projection_; }

	ProjectedPoint project(float cellX, float cellY, float elevation = 0.f) const;
	std::pair<float, float> unproject(float screenX, float screenY, float elevation = 0.f) const;
	bool hitTestCell(float screenX, float screenY, float cellX, float cellY, float elevation = 0.f) const;

	BattleViewRect boardBounds(const BattleMapDefinition& map) const;
	BattleViewRect boardBounds(int width, int height,
		const std::vector<std::vector<int>>* elevations = nullptr) const;

private:
	BattleViewMetrics metrics_;
	IsometricProjection projection_;
};
}
