#pragma once
#include "manager/MapManger.hpp"
#include "render/IsometricProjection.hpp"
#include "field/FieldView.hpp"

namespace maptool
{
// Tracks the projected world-pixel center of the play area.
class Camera
{
public:
	Cell focus(const MapManger& maps, Cell character) const;

	IsoPoint focusPoint(const IsometricProjection& projection, float tileX, float tileY, float elevation = 0.f) const;

	FieldCameraState viewCamera(
		const FieldViewTransform& view,
		const MapManger& maps,
		float tileX,
		float tileY,
		float elevation = 0.f) const;
};
}
