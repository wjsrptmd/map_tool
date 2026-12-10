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

	static sf::FloatRect fitViewport(sf::Vector2u target, sf::Vector2f design);

	FieldCameraState clampCamera(const FieldCameraState& desired, const IsoRect& worldBounds) const;
	IsoPoint worldFromDesign(sf::Vector2f design, const FieldCameraState& camera) const;
	sf::Vector2f designFromWorld(IsoPoint world, const FieldCameraState& camera) const;

	// Window pixel → design coordinate. Empty when outside letterbox.
	std::optional<sf::Vector2f> windowToDesign(sf::Vector2i pixel, sf::Vector2u windowSize) const;

private:
	FieldViewConfig config_;
	IsometricProjection projection_;
};
}
