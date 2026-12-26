#include "BattleRenderer.hpp"
#include "BattleSkills.hpp"
#include <algorithm>
#include <cmath>
#include <numbers>

namespace maptool
{
namespace
{
using Point = sf::Vector2f;
using Batch = std::vector<sf::Vertex>;
constexpr float pi = std::numbers::pi_v<float>;

float clamp01(float x) { return std::clamp(x, 0.f, 1.f); }
float smooth(float x) { x = clamp01(x); return x * x * (3.f - 2.f * x); }
float easeOut(float x) { x = 1.f - clamp01(x); return 1.f - x * x * x; }

// Stable across frames and independent of the combat RNG.
float noise(unsigned key)
{
	key ^= key >> 16;
	key *= 0x7feb352du;
	key ^= key >> 15;
	key *= 0x846ca68bu;
	key ^= key >> 16;
	return float(key & 65535u) / 65536.f;
}

sf::Color opacity(sf::Color color, float alpha)
{
	color.a = static_cast<std::uint8_t>(color.a * clamp01(alpha));
	return color;
}

sf::Color mix(sf::Color a, sf::Color b, float t)
{
	const auto channel = [t](float x, float y) { return static_cast<std::uint8_t>(std::lerp(x, y, t)); };
	return { channel(a.r, b.r), channel(a.g, b.g), channel(a.b, b.b), a.a };
}

void box(Batch& batch, Point p, Point size, sf::Color color)
{
	const sf::Vertex a{p, color}, b{{p.x + size.x, p.y}, color},
		c{p + size, color}, d{{p.x, p.y + size.y}, color};
	batch.insert(batch.end(), { a, b, c, a, c, d });
}

void glow(Batch& batch, Point p, Point radius, sf::Color color, float strength)
{
	if (strength < .005f) return;
	const sf::Vertex center{p, opacity(color, strength)};
	const auto clear = opacity(color, 0.f);
	Point prev{radius.x, 0.f};
	for (int i = 1; i <= 32; ++i)
	{
		const float angle = 2.f * pi * i / 32.f;
		const Point next{radius.x * std::cos(angle), radius.y * std::sin(angle)};
		batch.insert(batch.end(), { center, {p + prev, clear}, {p + next, clear} });
		prev = next;
	}
}

void ring(Batch& batch, Point p, float radius, float width, sf::Color color)
{
	if (!color.a || radius < 1.f) return;
	const int samples = static_cast<int>(std::ceil(4.8f * radius));
	for (int i = 0; i < samples; ++i)
	{
		const float angle = 2.f * pi * i / samples;
		box(batch, p + Point{std::round(radius * std::cos(angle)), std::round(.30f * radius * std::sin(angle))},
			{width, width}, color);
	}
}

void sparkle(Batch& batch, Point p, float size, sf::Color outer, sf::Color core)
{
	const int n = static_cast<int>(std::round(size));
	p = {std::round(p.x), std::round(p.y)};
	for (int y = -n; y <= n; ++y)
	{
		const float q = float(std::abs(y)) / n;
		const float w = std::round(n * .79f * std::pow(1.f - std::pow(q, .56f), 1.8f));
		box(batch, p + Point{-w, float(y)}, {2.f * w + 1.f, 1.f}, outer);
		if (n <= 3 || q >= .74f) continue;
		const float inner = std::max(0.f, std::round(w * .76f - .55f));
		box(batch, p + Point{-inner, float(y)}, {2.f * inner + 1.f, 1.f}, core);
	}
}

struct Grain { Point offset; float release; };

// Group the actual frame into two-logical-pixel cells, including mirrored and high-resolution sheets.
// Keep the source texels intact until the light reaches their cell.
void dissolve(const sf::Sprite& sprite, const sf::Image& pixels, float height, float t,
	sf::Color color, sf::Color highlight, Batch& body, std::vector<Grain>& grains)
{
	const auto frame = sprite.getTextureRect();
	const auto scale = sprite.getScale();
	const int step = static_cast<int>(std::round(2.f / scale.y));
	const auto origin = sprite.getOrigin();
	for (int y = 0; y < frame.size.y; y += step)
		for (int x = 0; x < frame.size.x; x += step)
		{
			const Point offset{(x - origin.x) * scale.x, (y - origin.y) * scale.y};
			const unsigned key = unsigned(y) * frame.size.x + x;
			const float release = std::clamp(-offset.y / height * .35f + noise(key) * .09f
				+ .022f * std::sin(.25f * x * scale.y), 0.f, .43f);
			const float age = t - release;
			// Keep the emission list unchanged as the silhouette disappears.
			if (pixels.getPixel(sf::Vector2u(frame.position + sf::Vector2i{x, y})).a >= 90)
				grains.push_back({offset, release});
			if (age > .03f) continue;
			const auto tint = mix(color, highlight, clamp01(1.f + (age + .024f) / .064f));
			const float light = clamp01(1.f + age / .142f);
			for (int j = y; j < std::min(y + step, frame.size.y); ++j)
				for (int i = x; i < std::min(x + step, frame.size.x); ++i)
				{
					const auto src = pixels.getPixel(sf::Vector2u(frame.position + sf::Vector2i{i, j}));
					if (!src.a) continue;
					const auto c = opacity(mix(src, tint, light), 1.f - age / .03f);
					box(body, {float(i), float(j)}, {1.f, 1.f}, c);
				}
		}
}
}

void BattleRenderer::drawDefeatEffect(sf::RenderTarget& out, const sf::Sprite& sprite, float height, float t)
{
	const auto& effect = *enemyDefeatEffect();
	const auto rgb = [](DefeatVisual::Color c) { return sf::Color(c[0], c[1], c[2]); };
	const auto color = rgb(effect.color), light = rgb(effect.highlight);
	const auto foot = sprite.getPosition();
	height = std::max(height, 1.f);
	const float wave = clamp01((t - .012f) / .398f);
	const float flash = std::sin(pi * wave) * effect.glow;
	const auto front = foot - Point{0.f, wave * height};
	Batch pixels, lights;
	std::vector<Grain> grains;
	glow(lights, front, {83.f, 53.f}, color, flash * .5f);
	if (!lights.empty()) out.draw(lights.data(), lights.size(), sf::PrimitiveType::Triangles, sf::BlendAdd);
	lights.clear();

	dissolve(sprite, spritePixels(sprite.getTexture()), height, t, color, light, pixels, grains);
	if (!pixels.empty()) out.draw(pixels.data(), pixels.size(), sf::PrimitiveType::Triangles, sprite.getTransform());
	pixels.clear();

	glow(lights, front, {51.f, 9.f}, mix(color, light, .45f), flash * .73f);
	const float radius = effect.ringRadius * (.275f + .725f * easeOut(t / .66f));
	ring(pixels, foot, radius, 2.f, opacity(light, 1.f - smooth(t / .675f)));
	ring(pixels, foot + Point{0.f, 1.f}, radius * .76f, 1.f, opacity(color, .72f * (1.f - smooth(t / .48f))));

	// Stratified samples follow the shape of the body, regardless of its size.
	for (int i = 0; !grains.empty() && i < effect.particleCount; ++i)
	{
		const unsigned key = i * 31u + 37u;
		const auto index = static_cast<std::size_t>((i + double(noise(key))) * grains.size() / effect.particleCount);
		const auto& grain = grains[index];
		const float u = (t - grain.release) / (.275f + .295f * noise(key + 1));
		if (u < 0.f || u >= 1.f) continue;
		const float dx = grain.offset.x * .34f * easeOut(u) + u * ((noise(key + 2) - .5f) * effect.spread
			+ std::sin(4.f * u + key) * 5.f);
		const float dy = -effect.rise * (.34f + .66f * noise(key + 3)) * u * (.48f + .52f * u);
		const auto pos = foot + grain.offset + Point{dx, dy};
		const Point point{std::round(pos.x), std::round(pos.y)};
		const float a = (1.f - smooth((u - .46f) / .54f)) * (.65f + .35f * std::sin(10.f * u + key));
		const float r = std::round(1.f + 2.5f * noise(key + 4));
		box(pixels, point, {r, r + 1.f}, opacity(noise(key + 5) > .28f ? color : light, a));
		box(pixels, point, {std::ceil(r * .6f), std::ceil(r * .6f)}, opacity(light, a));
	}

	for (unsigned i = 0; i < effect.glints.size(); ++i)
	{
		const auto& star = effect.glints[i];
		const float u = (t - star.start) / std::min(1.f - star.start, .37f + noise(i + 307) * .205f);
		if (u <= 0.f || u >= 1.f) continue;
		const float pulse = std::pow(std::sin(pi * u), 1.6f);
		const float size = 1.f + star.radius * pulse;
		const float alpha = clamp01(2.f * pulse);
		const auto point = foot + Point{star.x * (.88f + .72f * u) + 6.f * std::sin(4.f * u + i),
			star.y - u * effect.rise * (.41f + .22f * noise(i + 38))};
		const auto edge = i % 3 ? color : mix(color, light, .6f);
		glow(lights, point, {2.05f * size, 2.05f * size}, edge, .35f * alpha * effect.glow);
		sparkle(pixels, point, size, opacity(edge, alpha), opacity(light, alpha));
	}
	if (!lights.empty()) out.draw(lights.data(), lights.size(), sf::PrimitiveType::Triangles, sf::BlendAdd);
	if (!pixels.empty()) out.draw(pixels.data(), pixels.size(), sf::PrimitiveType::Triangles);
}
}
