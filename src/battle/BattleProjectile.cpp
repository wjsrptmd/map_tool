#include "BattleRenderer.hpp"
#include "BattlePresentation.hpp"
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace maptool
{
namespace
{
constexpr float tau = 6.2831853f;
constexpr sf::Color rim{ 194, 42, 38 }, red{ 250, 57, 16 }, orange{ 255, 115, 8 }, honey{ 255, 181, 12 },
    gold{ 255, 222, 47 }, lemon{ 255, 247, 114 }, white{ 255, 255, 226 };

float unit(float x)
{
	return std::clamp(x, 0.f, 1.f);
}
float ease(float x)
{
	x = unit(x);
	return x * x * (3 - 2 * x);
}
sf::Vector2f polar(float a)
{
	return { std::cos(a), std::sin(a) };
}
sf::Color opacity(sf::Color c, float a)
{
	c.a = static_cast<std::uint8_t>(c.a * unit(a));
	return c;
}
// Stable per-particle variation, independent of combat RNG and frame rate.
float seed(unsigned n)
{
	unsigned a = (n * 747796405u + 2891336453u);
	a = ((a >> ((a >> 28) + 4)) ^ a) * 277803737u;
	return float((a >> 22) ^ a) / 4294967296.f;
}

// Keep the same two-pixel grid for the outline, hot core, sparks and steam.
struct FirePixels
{
	sf::VertexArray quads{ sf::PrimitiveType::Triangles };
	void dot(sf::Vector2f p, sf::Color c)
	{
		const float x = std::floor(p.x / 2) * 2, y = std::floor(p.y / 2) * 2;
		const sf::Vertex a{ { x, y }, c }, b{ { x + 2, y }, c }, d{ { x, y + 2 }, c }, e{ { x + 2, y + 2 }, c };
		quads.append(a);
		quads.append(b);
		quads.append(d);
		quads.append(d);
		quads.append(b);
		quads.append(e);
	}
	void ember(sf::Vector2f p, sf::Vector2f velocity, float size, float a)
	{
		const int n = std::max(1, int(size * 4));
		for (int i = n; i >= 0; --i)
		{
			const float f = float(i) / n;
			dot(p - f * velocity, opacity(f > .62f ? red : f > .26f ? orange : gold, a));
		}
		if (size > .6f)
		{
			dot(p + sf::Vector2f(0, -2), opacity(honey, a));
			dot(p + sf::Vector2f(-2, 0), opacity(lemon, a));
		}
	}
};

void light(sf::RenderTarget& out, sf::Vector2f pos, sf::Vector2f radius, sf::Color color, float strength)
{
	if (strength <= 0) return;
	sf::VertexArray mesh(sf::PrimitiveType::TriangleFan, 33);
	mesh[0] = { pos, opacity(color, strength) };
	for (int i = 0; i <= 31; ++i)
	{
		const sf::Vector2f d = polar(i * tau / 31);
		mesh[i + 1] = { pos + sf::Vector2f(d.x * radius.x, d.y * radius.y), opacity(color, 0) };
	}
	out.draw(mesh, sf::BlendAdd);
}

sf::Color heat(float k)
{
	return k < .08f   ? rim
	       : k < .18f ? red
	       : k < .30f ? orange
	       : k < .43f ? honey
	       : k < .58f ? gold
	       : k < .75f ? lemon
	                  : white;
}

// Sample a warped fire front and three torn ribbons in projectile-local coordinates.
void comet(FirePixels& px, sf::Vector2f pos, sf::Vector2f dir, float travelled, float phase, float size, float alpha)
{
	// Mirror the whole trailing flame when firing left so the tips still rise.
	const sf::Vector2f side = dir.x < 0 ? sf::Vector2f(dir.y, -dir.x) : sf::Vector2f(-dir.y, dir.x);
	const float reach = std::min(98.f, travelled + 6);
	const float r = size * (19.f + std::sin(phase * 1.7f));
	const sf::Vector2f start = pos - dir * reach;
	const int x0 = int(std::min(pos.x, start.x)) - 34, x1 = int(std::max(pos.x, start.x)) + 34;
	const int y0 = int(std::min(pos.y, start.y)) - 50, y1 = int(std::max(pos.y, start.y)) + 32;
	for (int y = y0; y <= y1; y += 2)
		for (int x = x0; x <= x1; x += 2)
		{
			const sf::Vector2f p{ float(x), float(y) };
			const float u = (pos - p).dot(dir), v = (p - pos).dot(side);
			if (u < -r - 4 || u > std::max(reach, r) + 2 || std::abs(v) > 45) continue;
			const float wave = phase - u * .125f;
			const float w = std::sin(wave + .27f * v) + .55f * std::sin(phase * 1.4f + .24f * u - .4f * v);
			const float radius = std::sqrt(u * u + v * v);
			float h = 1 - radius / r + .075f * w;
			if (u > 0 && u < reach && travelled > 1)
			{
				const float f = u / reach;
				const float dy = v + 14 * f * f + f * (6 * std::sin(wave) + 2 * std::sin(wave * 2.1f));
				const float taper = (1 - f);
				const float spread = ease(u / 25);
				const float body = .94f * taper - std::abs(dy + 1.8f * std::sin(wave)) * 1.05f / r;
				const float upper =
				    .66f - .86f * f - std::abs(dy + spread * (13 + 4 * std::sin(wave + .65f))) * 1.2f / r;
				const float lower = .57f - .91f * f - std::abs(dy - spread * (12 + 4 * std::cos(wave))) * 1.34f / r;
				const float flame = std::max({ body, upper, lower }) + w * (.05f + .04f * spread);
				h = std::max(h, std::min(flame, (reach - u) / 14.f - .04f));
			}
			if (h >= 0) px.dot(p, opacity(heat(h), alpha));
		}
	for (int i = 0; i < 24; ++i)
	{
		const float f = std::fmod(phase * .067f + seed(i), 1.f);
		const float u = 10 + f * 108;
		if (u > travelled + 5) continue;
		const float sign = (i % 2 == 0 ? 1.f : -1.f);
		const float v = sign * (8 + seed(i + 55) * 21 + f * 6) - 22 * f * f + 3 * std::sin(5 * f + i);
		const float s = (.45f + seed(i + 100)) * (1 - f);
		px.ember(pos - dir * u + side * v, dir * (s * 7) + sf::Vector2f(0, s * 2), s, alpha * unit(2 - 2 * f));
	}
}

void impact(FirePixels& px, sf::Vector2f pos, float t)
{
	for (int i = 0; i < 22; ++i)
	{
		const float f = unit(t / (.58f + .42f * seed(i + 65)));
		const sf::Vector2f d = polar((i + seed(i)) * tau / 22);
		const float range = 46 + seed(i + 81) * 41;
		const sf::Vector2f p = pos + d * (16 + range * (1 - (1 - f) * (1 - f))) + sf::Vector2f(0, 48 * f * f - 44 * f);
		const float s = 1.5f * (1 - f) * (.5f + seed(i + 150));
		px.ember(p, d * (s * 9), s, 1 - ease((f - .38f) / .62f));
	}
	if (t < .49f)
	{
		const float f = t / .49f;
		const float r = 15 + 26 * std::sin(3.14159f * f);
		for (int y = -64; y <= 64; y += 2)
			for (int x = -64; x <= 64; x += 2)
			{
				const sf::Vector2f p{ float(x), float(y) };
				const float a = std::atan2(p.y, p.x);
				const float spike = std::pow(.5f + .5f * std::cos(a * 8 + 1.f * std::sin(a * 5) + .48f), 5.f);
				const float edge =
				    r * (.79f + .135f * std::sin(5 * a + 1) + .115f * std::sin(12 * a + f * 5) + .69f * spike);
				const float k = 1 - p.length() / edge;
				if (k >= 0) px.dot(pos + p, opacity(heat(k * 1.42f + .045f), 1 - ease((f - .46f) / .54f)));
			}
	}
}

// Leave gaps between the steam puffs so the target stays visible.
void steam(FirePixels& px, sf::Vector2f pos, float t)
{
	for (int i = 0; i < 5; ++i)
	{
		const float f = unit((t - .26f - i * .058f) / (.74f - i * .058f));
		if (f == 0 || f == 1) continue;
		const float a = ease(f * 4.f) * (1 - ease((f - .46f) / .54f));
		const float spread = i == 0 ? 0.f : (i % 2 == 1 ? -1.f : 1.f) * (i < 3 ? 22.f : 36.f);
		const sf::Vector2f center =
		    pos + sf::Vector2f(spread * (.22f + f) + 8 * std::sin(6 * f + i), -f * (84 - 9 * i) + i * 3.f);
		const float r = (4 + 9 * std::sin(f * 3.14159f)) * (1 - i * .085f);
		for (int y = -22; y <= 22; y += 2)
			for (int x = -22; x <= 22; x += 2)
			{
				const sf::Vector2f p{ float(x), float(y) };
				const float d =
				    std::min({ p.length() - r,
				               (p - sf::Vector2f(-.78f, .24f + .55f * std::sin(4 * f + i)) * r).length() - r * .68f,
				               (p - sf::Vector2f(.72f, .55f * std::cos(5 * f + i)) * r).length() - r * .78f });
				if (d < 0)
				{
					const bool shade = (d > -3.f && y > 0) || (x - y < -.84f * r && y > 0);
					const sf::Color color =
					    shade ? sf::Color{ 183, 227, 245, 156 }
					          : (y < -.35f * r ? sf::Color{ 255, 255, 249, 251 } : sf::Color{ 231, 250, 255, 213 });
					px.dot(center + p, opacity(color, a));
				}
			}
	}
}

void drawFireball(sf::RenderTarget& out, sf::Vector2f hand, sf::Vector2f aim, const ProjectileVisual& shot)
{
	const float time = shot.elapsed;
	const float pre = ease(time / ProjectileVisual::launchSeconds);
	const float flight = shot.progress();
	const float t = 1.f - shot.fade;
	// Accelerate slightly along a shallow arc. Short shots keep the same launch and hit times.
	const float f = flight * (.83f + .17f * flight);
	const auto line = aim - hand;
	const float distance = line.length();
	if (distance < 1.f) return;
	const float lift = std::min(13.f, distance * .08f) * 4.f;
	const sf::Vector2f pos = hand + f * line - sf::Vector2f(0, lift * f * (1 - f));
	const sf::Vector2f dir = (line - sf::Vector2f(0, lift * (1 - 2 * f))).normalized();
	const float fade = 1 - ease(t * 4.3f);
	const float scale = (.24f + .51f * pre + .25f * ease(flight * 4.f));
	FirePixels px;
	light(out, hand, { 62, 62 }, { 255, 106, 10 }, .23f * pre * (1 - ease(flight * 4)));
	light(out, pos + sf::Vector2f(0, 40), { 70, 21 }, { 255, 124, 16 }, .32f * pre * fade);
	light(out, pos, { 65, 62 }, { 255, 83, 6 }, .4f * pre * fade);
	light(out, pos, { 37, 35 }, { 255, 148, 20 }, .32f * pre * fade);
	if (time < ProjectileVisual::launchSeconds)
		for (int i = 0; i < 8; ++i)
		{
			const sf::Vector2f d = polar(i * tau / 8 + pre * 1.25f);
			px.ember(hand + d * ((1 - pre) * (23 + seed(i) * 19) + 4), -d * 5.f, .65f, unit(time * 28));
		}
	if (fade > 0) comet(px, pos, dir, (pos - hand).length(), time * 32.f, scale, fade * unit(time * 36));
	if (t > 0)
	{
		light(out, aim, { 106, 86 }, { 255, 142, 32 }, .54f * (1 - ease(t * 2)));
		impact(px, aim, t);
		steam(px, aim, t);
	}
	out.draw(px.quads);
}

void drawStar(sf::RenderTarget& out, sf::Vector2f hand, sf::Vector2f aim, const ProjectileVisual& shot)
{
	const auto line = aim - hand;
	const float progress = shot.progress();
	const auto alpha = [&](float opacity) { return static_cast<std::uint8_t>(opacity * shot.fade); };
	const auto glow = [&](sf::Vector2f center, float radius, sf::Color color) {
		radius *= 2.f;
		sf::CircleShape circle(radius, 16);
		circle.setOrigin({ radius, radius });
		circle.setPosition(center);
		circle.setFillColor(color);
		out.draw(circle);
	};
	const auto head = hand + line * progress;
	const float tail = std::min(progress, 0.95f);
	const int count = std::max(1, static_cast<int>(line.length() * tail * 0.5f));
	for (int i = 0; i < count; ++i)
	{
		const float f = static_cast<float>(i) / count;
		const auto p = head - line * (tail * (1.f - f));
		glow(p, 0.7f + f * 1.5f, { 255, 192, 18, alpha(135.f * f) });
		glow(p, 0.5f + f, { 255, 244, 152, alpha(180.f * f) });
	}
	glow(head, 15.f, { 255, 181, 18, alpha(50) });
	// Use triangles so the five inward corners remain crisp.
	for (const float scale : { 1.f, 0.75f })
	{
		sf::VertexArray fan(sf::PrimitiveType::TriangleFan, 12);
		fan[0] = { head, { 255, 255, 234, alpha(255) } };
		for (int i = 0; i <= 10; ++i)
		{
			const float angle = (i - 2.5f) * 0.62831853f;
			const float r = (i % 2 ? 10.8f : 24.f) * scale;
			const auto edge = scale == 1.f ? sf::Color(212, 128, 10, alpha(255)) : sf::Color(255, 236, 70, alpha(255));
			fan[i + 1] = { head + sf::Vector2f(std::cos(angle), std::sin(angle)) * r, edge };
		}
		out.draw(fan);
	}
}
} // namespace

// Projected endpoints include terrain elevation and stay fixed during hit recoil.
void BattleRenderer::drawProjectile(sf::RenderTarget& out, sf::Vector2f hand, sf::Vector2f aim,
                                    const ProjectileVisual& shot)
{
	if (shot.kind == Projectile::Fire)
		drawFireball(out, hand, aim, shot);
	else if (shot.kind == Projectile::Star)
		drawStar(out, hand, aim, shot);
}
} // namespace maptool
