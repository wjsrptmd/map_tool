#include "Camera.hpp"
#include <algorithm>

namespace maptool
{
namespace
{
int axisFocus(int character, int mapSize, int viewSize)
{
	const int origin = mapSize >= viewSize
		? std::max(0, std::min(character - viewSize / 2, mapSize - viewSize))
		: (mapSize - viewSize) / 2;
	return origin + viewSize / 2;
}
}

Cell Camera::focus(const MapManger& maps, Cell character) const
{
	return { axisFocus(character.x, maps.current().width, maps.viewColumns()),
		axisFocus(character.y, maps.current().height, maps.viewRows()) };
}

IsoPoint Camera::focusPoint(const IsometricProjection& projection, float tileX, float tileY, float elevation) const
{
	return projection.project(tileX, tileY, elevation);
}

FieldCameraState Camera::viewCamera(
	const FieldViewTransform& view,
	const MapManger& maps,
	float tileX,
	float tileY,
	float elevation) const
{
	const IsoPoint focus = focusPoint(view.projection(), tileX, tileY, elevation);
	FieldCameraState desired{ focus.x, focus.y };
	const float topMargin = 128.f + maps.current().maxElevation * view.projection().metrics().elevationStep;
	const float base = maps.current().minElevation * view.projection().metrics().elevationStep;
	const IsoRect world = view.projection().mapBounds(maps.current().width, maps.current().height, topMargin, -base);
	return view.clampCamera(desired, world);
}
}
