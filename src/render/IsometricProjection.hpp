#pragma once
#include <utility>

namespace maptool
{
struct IsometricMetrics
{
	float tileWidth = 128.f;
	float tileHeight = 64.f;
	float elevationStep = 32.f;
};

struct IsoPoint
{
	float x = 0.f;
	float y = 0.f;
};

struct IsoRect
{
	float left = 0.f;
	float top = 0.f;
	float width = 0.f;
	float height = 0.f;
};

// Shared diamond projection. No SFML / game-rule dependencies.
class IsometricProjection
{
public:
	explicit IsometricProjection(IsometricMetrics metrics = {});

	const IsometricMetrics& metrics() const noexcept { return metrics_; }

	IsoPoint project(float cellX, float cellY, float elevation = 0.f) const;
	IsoPoint unproject(float screenX, float screenY, float elevation = 0.f) const;
	bool containsDiamond(IsoPoint localOrWorldPoint, float cellX, float cellY, float elevation = 0.f) const;
	bool containsDiamond(float screenX, float screenY, float cellX, float cellY, float elevation = 0.f) const;

	IsoRect mapBounds(int width, int height, float characterHeight = 128.f, float bottomPad = 0.f) const;

	static void runSelfTests();

private:
	IsometricMetrics metrics_;
};
}
