#pragma once
#include "IsometricProjection.hpp"
#include "../model/UserSettings.hpp"
#include <SFML/Graphics.hpp>
#include <algorithm>

namespace maptool
{
class MapManger;
class ObjectManager;
struct ObjectInfo;
struct BattleMapDefinition;

inline float blobShadowRadius(float collisionRadius) { return std::clamp(collisionRadius * 1.18f, 21.f, 44.f); }
void drawBlobShadow(sf::RenderTarget& target, sf::Vector2f foot, float radius, float opacity = 1.f);

// A tight contact line and a wider gradient that deepens at inside corners.
template<class Emit>
void shadeBank(sf::Vector2f back, sf::Vector2f end, int rise, ShadowSettings settings, Emit emit)
{
	if (rise <= 0) return;
	const auto band = [&](float width, sf::Color dark) {
		const sf::Vector2f inset{ (back.x - end.x) * width, (end.y - back.y) * width };
		const sf::Color clear{ dark.r, dark.g, dark.b, 0 };
		const sf::Vertex vertices[] = { {back, dark}, {end, dark}, {back + inset, clear}, {end + inset, clear} };
		emit(vertices);
	};
	if (settings.ambient) band(.55f + .09f * std::min(3, rise), { 42, 31, 62, 53 });
	if (settings.contact) band(.16f + .05f * std::min(3, rise), { 42, 51, 24, 78 });
}

// A single ground mask for the current map, shared with contact battles.
class ObjectShadows
{
public:
	ObjectShadows(const MapManger& maps, const ObjectManager& objects, const IsometricProjection& projection,
		ShadowSettings settings, int backdrop);
	ObjectShadows(const BattleMapDefinition& arena, unsigned density, ShadowSettings settings);
	bool matches(const MapManger& maps, ShadowSettings settings, int backdrop) const;
	bool matches(ShadowSettings settings) const { return settings_.sameGround(settings); }
	const sf::Texture& texture() const { return texture_; }
	sf::Vector2f sample(float x, float y, float elevation) const
	{
		return (lightSpace(x, y, elevation) - origin_) * scale_;
	}
	void tile(sf::Vertex (&vertices)[4], int x, int y, float elevation,
		sf::Vector2f screen, sf::Vector2f halfSize, float coverage = 1.f) const;

private:
	sf::Image makeMask(int width, int height, int maxElevation);
	void cast(sf::Image& mask, const ObjectInfo& info, float x, float y, float elevation) const;
	sf::Vector2f lightSpace(float x, float y, float elevation) const;
	int chapter_ = -1, mapX_ = -1, mapY_ = -1;
	int backdrop_ = -1;
	ShadowSettings settings_;
	IsometricProjection projection_;
	sf::Vector2f origin_;
	float scale_ = 1.f;
	sf::Texture texture_;
};
}
