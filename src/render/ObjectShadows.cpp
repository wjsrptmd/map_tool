#include "ObjectShadows.hpp"
#include "../manager/ObjectManager.hpp"
#include "../battle/BattleMapDefinition.hpp"
#include "../util/Log.hpp"
#include <algorithm>
#include <cmath>
#include <numbers>
#include <vector>

namespace maptool
{
namespace
{
// Screen displacement per pixel of height under sunlight from the upper left.
constexpr sf::Vector2f direction{ .62f, .32f };

// Rasterize only the bottom of each solid sprite. An integral image measures
// the occupied fraction of the ground around a point, including nearby props.
class GroundCoverage
{
public:
	GroundCoverage(sf::Vector2u size, float scale, ShadowSettings settings)
		: width_(int(size.x)), height_(int(size.y)), stride_(width_ + 1), scale_(scale), settings_(settings)
	{
		if (settings.contact || settings.ambient) sums_.resize(std::size_t(stride_) * (height_ + 1));
	}

	void add(const ObjectInfo& info, sf::Vector2f foot)
	{
		if (sums_.empty() || info.opaque.empty()) return;
		constexpr int step = ObjectInfo::coverCellSize;
		const int columns = (info.imageWidth + step - 1) / step;
		const int rows = (info.imageHeight + step - 1) / step;
		// Canopies extend far beyond the trunk. Walls and furniture recede along the tile axes.
		const bool trunk = info.isOcclusion && (info.collision.empty() || std::any_of(info.collision.begin(),
			info.collision.end(), [](const auto& row) { return row.find('0') != std::string::npos; }));
		const float depth = trunk ? std::clamp(info.visualAnchor.pixelY * .09f, 12.f, 32.f)
			: std::clamp(info.imageWidth * .22f, 14.f, 100.f);
		const float minimum = info.visualAnchor.pixelY - depth;
		for (int col = 0; col < columns; ++col)
		{
			const int x = int((foot.x + (col + .5f) * step - info.visualAnchor.pixelX) * scale_);
			if (x < 0 || x >= width_) continue;
			int row = rows - 1;
			while (row >= 0 && !info.opaque[row * columns + col]) --row;
			const float bottom = float((row + 1) * step);
			if (row < 0 || bottom < minimum) continue;
			// Stop at gaps above the base, e.g. between a flower bed and a roof overhang.
			int top = row;
			while (top > 0 && (row + 1 - top) * step < depth && info.opaque[(top - 1) * columns + col]) --top;
			const float y = foot.y + bottom - info.visualAnchor.pixelY;
			const int back = std::max(0, int((y - (row + 1 - top) * step) * scale_));
			const int front = std::min(height_, int((y + 2.f) * scale_));
			for (int v = back; v < front; ++v) sums_[(v + 1) * stride_ + x + 1] = 1;
		}
	}

	void shade(sf::Image& mask)
	{
		if (sums_.empty()) return;
		for (int y = 1; y <= height_; ++y)
		{
			unsigned sum = 0;
			for (int x = 1; x <= width_; ++x)
			{
				const auto i = y * stride_ + x;
				sum += sums_[i];
				sums_[i] = sum + sums_[i - stride_];
			}
		}
		// Projected footprints are twice as wide as they are deep. Contact uses a narrow
		// kernel. AO samples a larger neighborhood at two distances for a soft falloff.
		const int nearRadius = std::max(1, int(std::round(6.f * scale_)));
		const int farRadius = std::max(2, int(std::round(26.f * scale_)));
		for (int y = 0; y < height_; ++y)
			for (int x = 0; x < width_; ++x)
			{
				const float far = coverage(x, y, settings_.ambient ? farRadius : nearRadius);
				if (!far) continue;
				const float contact = settings_.contact ? .55f * coverage(x, y, nearRadius) : 0.f;
				const float ao = settings_.ambient ? .34f * (far + coverage(x, y, farRadius / 2)) : 0.f;
				const sf::Vector2u pixel{ unsigned(x), unsigned(y) };
				const float light = (255 - mask.getPixel(pixel).a) * (1.f - contact) * (1.f - ao);
				mask.setPixel(pixel, { 37, 31, 68, std::uint8_t(std::min(166.f, 255.f - light)) });
			}
	}

private:
	float coverage(int x, int y, int r) const
	{
		const int left = std::max(0, x - 2 * r), right = std::min(width_, x + 2 * r + 1);
		const int top = std::max(0, y - r) * stride_, bottom = std::min(height_, y + r + 1) * stride_;
		const auto count = sums_[bottom + right] - sums_[bottom + left] - (sums_[top + right] - sums_[top + left]);
		return float(count) / ((4 * r + 1) * (2 * r + 1));
	}
	int width_, height_, stride_;
	float scale_;
	ShadowSettings settings_;
	std::vector<unsigned> sums_;
};
}

void drawBlobShadow(sf::RenderTarget& target, sf::Vector2f foot, float radius, float opacity)
{
	if (opacity <= 0.f) return;
	constexpr int steps = 28;
	sf::Vertex fan[steps + 2];
	fan[0] = { foot, { 30, 24, 55, std::uint8_t(140.f * std::clamp(opacity, 0.f, 1.f)) } };
	for (int i = 0; i <= steps; ++i)
	{
		const float angle = i * (2.f * std::numbers::pi_v<float> / steps);
		fan[i + 1] = { foot + sf::Vector2f{ std::cos(angle), .36f * std::sin(angle) } * radius, { 30, 24, 55, 0 } };
	}
	target.draw(fan, steps + 2, sf::PrimitiveType::TriangleFan);
}

sf::Vector2f ObjectShadows::lightSpace(float x, float y, float elevation) const
{
	const auto p = projection_.project(x, y);
	return sf::Vector2f{ p.x, p.y } + direction * (elevation * projection_.metrics().elevationStep);
}

bool ObjectShadows::matches(const MapManger& maps, ShadowSettings settings, int backdrop) const
{
	return chapter_ == maps.currentChapter() && mapX_ == maps.currentMapX() && mapY_ == maps.currentMapY()
		&& backdrop_ == backdrop && matches(settings);
}

ObjectShadows::ObjectShadows(const MapManger& maps, const ObjectManager& objects, const IsometricProjection& projection,
	ShadowSettings settings, int backdrop)
	: chapter_(maps.currentChapter()), mapX_(maps.currentMapX()), mapY_(maps.currentMapY()),
	  backdrop_(backdrop), settings_(settings), projection_(projection)
{
	const auto& map = maps.current();
	auto mask = makeMask(map.width, map.height, map.maxElevation);
	GroundCoverage ground(mask.getSize(), scale_, settings);
	const auto& instances = objects.objects(mapX_, mapY_);
	for (int i = 0; i < int(instances.size()); ++i)
	{
		if (i == backdrop) continue;
		const auto& instance = instances[i];
		// Use the whole sprite's coverage once, even for buildings painted in several parts.
		const auto& info = objects.object(instance.objectId);
		if (info.opaque.empty()) continue;
		const float x = instance.position.x + info.sortAnchor.x;
		const float y = instance.position.y + info.sortAnchor.y;
		const auto elevation = map.surfaceHeight(x, y);
		if (settings.cast && info.isOcclusion) cast(mask, info, x, y, elevation);
		ground.add(info, lightSpace(x, y, elevation) - origin_);
	}
	ground.shade(mask);
	texture_ = sf::Texture(mask);
	texture_.setSmooth(true);
}

ObjectShadows::ObjectShadows(const BattleMapDefinition& arena, unsigned density, ShadowSettings settings)
	: settings_(settings)
{
	int highest = 0;
	for (const auto& row : arena.elevations)
		for (int level : row) highest = std::max(highest, level);
	auto mask = makeMask(arena.width, arena.height, highest);
	GroundCoverage ground(mask.getSize(), scale_, settings);
	std::map<std::filesystem::path, ObjectInfo> scenery;
	for (const auto& prop : arena.props)
	{
		const Cell cell{ int(prop.footX), int(prop.footY) };
		const bool solid = std::find(arena.blocked.begin(), arena.blocked.end(), cell) != arena.blocked.end();
		if (!prop.castShadow && !solid) continue;
		auto [entry, first] = scenery.try_emplace(prop.image);
		auto& info = entry->second;
		if (first)
		{
			const sf::Image pixels(prop.image);
			if (pixels.getSize().x % density || pixels.getSize().y % density)
				fail("invalid shadow sprite scale: " + prop.image.generic_string());
			info.isOcclusion = prop.castShadow;
			if (!prop.castShadow) info.collision = { "1" };
			info.readCoverage(pixels, density);
		}
		info.visualAnchor = { prop.originX, prop.originY };
		if (settings.cast && prop.castShadow) cast(mask, info, prop.footX, prop.footY, prop.elevation);
		ground.add(info, lightSpace(prop.footX, prop.footY, prop.elevation) - origin_);
	}
	ground.shade(mask);
	texture_ = sf::Texture(mask);
	texture_.setSmooth(true);
}

sf::Image ObjectShadows::makeMask(int width, int height, int maxElevation)
{
	const auto bounds = projection_.mapBounds(width, height, 0.f);
	origin_ = { bounds.left, bounds.top };
	const sf::Vector2f extent = sf::Vector2f{ bounds.width, bounds.height }
		+ direction * (maxElevation * projection_.metrics().elevationStep);
	constexpr unsigned step = ObjectInfo::coverCellSize;
	const float limit = float(std::min(3072u, sf::Texture::getMaximumSize()));
	scale_ = std::min(1.f / step, limit / std::max(extent.x, extent.y));
	const sf::Vector2u size{ unsigned(std::ceil(extent.x * scale_)), unsigned(std::ceil(extent.y * scale_)) };
	return sf::Image(size, { 37, 31, 68, 0 });
}

void ObjectShadows::cast(sf::Image& mask, const ObjectInfo& info, float x, float y, float elevation) const
{
	const auto size = mask.getSize();
	constexpr unsigned step = ObjectInfo::coverCellSize;
	const auto foot = lightSpace(x, y, elevation) - origin_;
	const unsigned columns = (info.imageWidth + step - 1) / step;
	// Solid footprints have two receding walls. A canopy can overhang a narrow trunk.
	const bool solid = info.size.x > 1 && info.size.y > 1 && std::all_of(info.collision.begin(),
		info.collision.end(), [](const auto& row) { return row.find('0') == std::string::npos; });
	// Start under the roots, including clustered trees whose trunks end at different heights.
	const float rootInset = std::min(12.f, info.visualAnchor.pixelY * .05f);
	const float fade = 42.f / std::max(1.f, info.visualAnchor.pixelY);
	for (unsigned row = 0; row * step < info.imageHeight; ++row)
	{
		const float rise = info.visualAnchor.pixelY - (row + .5f) * step;
		for (unsigned col = 0; col < columns; ++col)
		{
			if (!info.opaque[row * columns + col]) continue;
			const float dx = (col + .5f) * step - info.visualAnchor.pixelX;
			const float base = solid ? -std::abs(dx) * .42f : -rootInset;
			const float height = std::max(0.f, rise + base);
			const auto p = (foot + sf::Vector2f{ dx, base } + direction * height) * scale_;
			if (p.x < 0.f || p.y < 0.f || p.x >= size.x || p.y >= size.y) continue;
			const auto alpha = std::uint8_t(100.f - height * fade);
			// Keep the strongest coverage where silhouettes overlap, including adjacent trees.
			const sf::Vector2u pixel{ unsigned(p.x), unsigned(p.y) };
			if (mask.getPixel(pixel).a < alpha) mask.setPixel(pixel, { 37, 31, 68, alpha });
		}
	}
}

void ObjectShadows::tile(sf::Vertex (&vertices)[4], int x, int y, float elevation,
	sf::Vector2f screen, sf::Vector2f halfSize, float coverage) const
{
	// The same ray intersects a higher terrace sooner. Only the diamond receives light.
	const auto center = lightSpace(float(x), float(y), elevation) - origin_;
	const auto& m = projection_.metrics();
	const sf::Vector2f halfTile{ m.tileWidth * .5f, m.tileHeight * .5f };
	constexpr sf::Vector2f corners[] = { {0,-1}, {-1,0}, {1,0}, {0,1} };
	for (int i = 0; i < 4; ++i)
		vertices[i] = { screen + corners[i].componentWiseMul(halfSize) * coverage, sf::Color::White,
			(center + corners[i].componentWiseMul(halfTile) * coverage) * scale_ };
}
}
