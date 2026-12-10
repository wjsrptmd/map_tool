#include "FieldView.hpp"
#include "../util/Log.hpp"
#include <algorithm>
#include <cmath>

namespace maptool
{
FieldViewTransform::FieldViewTransform(FieldViewConfig config, IsometricMetrics metrics)
	: config_(config)
	, projection_(metrics)
{
	if (!(config_.designWidth > 0.f) || !(config_.designHeight > 0.f))
		maptool::failArgument("field design size must be positive");
	if (!(config_.cameraZoom > 0.f))
		maptool::failArgument("cameraZoom must be positive");
}

void FieldViewTransform::setCameraZoom(float zoom)
{
	if (!(zoom > 0.f)) maptool::failArgument("cameraZoom must be positive");
	config_.cameraZoom = zoom;
}

sf::Vector2f FieldViewTransform::tileDrawScale() const noexcept
{
	const auto& metrics = projection_.metrics();
	const float zoom = config_.cameraZoom;
	const float overlap = std::max(0.f, config_.tileSeamOverlapPx);
	const float scaleX = zoom + (metrics.tileWidth > 0.f ? overlap / metrics.tileWidth : 0.f);
	const float scaleY = zoom + (metrics.tileHeight > 0.f ? overlap / metrics.tileHeight : 0.f);
	return { scaleX, scaleY };
}

sf::FloatRect FieldViewTransform::playArea() const noexcept
{
	return {
		{ config_.marginX, config_.marginY },
		{
			config_.designWidth - config_.marginX * 2.f,
			config_.designHeight - config_.marginY * 2.f - config_.uiBottom
		}
	};
}

sf::FloatRect FieldViewTransform::fitViewport(sf::Vector2u target, sf::Vector2f design)
{
	if (target.x == 0 || target.y == 0 || !(design.x > 0.f) || !(design.y > 0.f))
		return { { 0.f, 0.f }, { 1.f, 1.f } };
	const float scale = std::min(static_cast<float>(target.x) / design.x, static_cast<float>(target.y) / design.y);
	const float width = design.x * scale / static_cast<float>(target.x);
	const float height = design.y * scale / static_cast<float>(target.y);
	return { { (1.f - width) * 0.5f, (1.f - height) * 0.5f }, { width, height } };
}

FieldCameraState FieldViewTransform::clampCamera(const FieldCameraState& desired, const IsoRect& worldBounds) const
{
	const auto play = playArea();
	const float zoom = config_.cameraZoom;
	const float visibleW = play.size.x / zoom;
	const float visibleH = play.size.y / zoom;
	FieldCameraState camera = desired;
	if (worldBounds.width <= visibleW)
		camera.centerX = worldBounds.left + worldBounds.width * 0.5f;
	else
	{
		const float half = visibleW * 0.5f;
		camera.centerX = std::clamp(desired.centerX, worldBounds.left + half, worldBounds.left + worldBounds.width - half);
	}
	if (worldBounds.height <= visibleH)
		camera.centerY = worldBounds.top + worldBounds.height * 0.5f;
	else
	{
		const float half = visibleH * 0.5f;
		camera.centerY = std::clamp(desired.centerY, worldBounds.top + half, worldBounds.top + worldBounds.height - half);
	}
	return camera;
}

IsoPoint FieldViewTransform::worldFromDesign(sf::Vector2f design, const FieldCameraState& camera) const
{
	const auto play = playArea();
	const float zoom = config_.cameraZoom;
	return {
		camera.centerX + (design.x - (play.position.x + play.size.x * 0.5f)) / zoom,
		camera.centerY + (design.y - (play.position.y + play.size.y * 0.5f)) / zoom
	};
}

sf::Vector2f FieldViewTransform::designFromWorld(IsoPoint world, const FieldCameraState& camera) const
{
	const auto play = playArea();
	const float zoom = config_.cameraZoom;
	return {
		(play.position.x + play.size.x * 0.5f) + (world.x - camera.centerX) * zoom,
		(play.position.y + play.size.y * 0.5f) + (world.y - camera.centerY) * zoom
	};
}

std::optional<sf::Vector2f> FieldViewTransform::windowToDesign(sf::Vector2i pixel, sf::Vector2u windowSize) const
{
	if (windowSize.x == 0 || windowSize.y == 0) return std::nullopt;
	const auto design = designSize();
	const auto viewport = fitViewport(windowSize, design);
	const float nx = static_cast<float>(pixel.x) / static_cast<float>(windowSize.x);
	const float ny = static_cast<float>(pixel.y) / static_cast<float>(windowSize.y);
	if (nx < viewport.position.x || ny < viewport.position.y
		|| nx >= viewport.position.x + viewport.size.x || ny >= viewport.position.y + viewport.size.y)
		return std::nullopt;
	return sf::Vector2f{
		(nx - viewport.position.x) / viewport.size.x * design.x,
		(ny - viewport.position.y) / viewport.size.y * design.y
	};
}
}
