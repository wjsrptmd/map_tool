#pragma once
#include "../render/IsometricProjection.hpp"
#include <SFML/Graphics.hpp>
#include <optional>

namespace maptool
{
struct FieldViewConfig
{
	// Migrated from prior orthogonal window: 27*48+40 x 15*48+40
	float designWidth = 1336.f;
	float designHeight = 760.f;
	float marginX = 20.f;
	float marginY = 20.f;
	float uiBottom = 0.f;
	float cameraZoom = 1.f; // >1 zooms in, <1 zooms out
	// Extra screen-space pixels added to tile draw size at any zoom (visual seam cover only).
	float tileSeamOverlapPx = 1.f;
};

struct FieldCameraState
{
	float centerX = 0.f;
	float centerY = 0.f;
};

class FieldViewTransform
{
public:
	explicit FieldViewTransform(FieldViewConfig config = {}, IsometricMetrics metrics = {});

	const FieldViewConfig& config() const noexcept { return config_; }
	const IsometricProjection& projection() const noexcept { return projection_; }
	sf::Vector2f designSize() const noexcept { return { config_.designWidth, config_.designHeight }; }
	sf::FloatRect playArea() const noexcept;
	// A room fits inside the play area at 1x, independently of the user's zoom level.
	void setFitScale(float scale) noexcept { fitScale_ = scale; }
	void setCameraZoom(float zoom);
	float cameraZoom() const noexcept { return config_.cameraZoom; }
	void setShotZoom(float zoom) noexcept { shotZoom_ = zoom; }
	float effectiveZoom() const noexcept { return shotZoom_ > 0.f ? shotZoom_ : cameraZoom(); }

	// Uniform scale for world drawables (characters, objects, hover). Matches designFromWorld zoom.
	float worldDrawScale() const noexcept { return fitScale_ * effectiveZoom(); }
	// Tile sprite scale: world zoom plus a constant screen-pixel seam overlap.
	sf::Vector2f tileDrawScale() const noexcept;

	static sf::FloatRect fitViewport(sf::Vector2u target, sf::Vector2f design);

	FieldCameraState clampCamera(const FieldCameraState& desired, const IsoRect& worldBounds) const;
	IsoPoint worldFromDesign(sf::Vector2f design, const FieldCameraState& camera) const;
	sf::Vector2f designFromWorld(IsoPoint world, const FieldCameraState& camera) const;

	// Window pixel → design coordinate. Empty when outside letterbox.
	std::optional<sf::Vector2f> windowToDesign(sf::Vector2i pixel, sf::Vector2u windowSize) const;

private:
	FieldViewConfig config_;
	float fitScale_ = 1.f;
	float shotZoom_ = 0.f;
	IsometricProjection projection_;
};
}
