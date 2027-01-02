#include "FieldController.hpp"
#include "../render/FacingResolve.hpp"
#include "../model/Localization.hpp"
#include "../ui/UiFrame.hpp"
#include <algorithm>
#include <cmath>

namespace maptool
{
namespace
{
sf::Color color(const StoryColor& rgba)
{
	return {rgba[0], rgba[1], rgba[2], rgba[3]};
}

float wrap(float x, float width)
{
	return x - std::floor(x / width) * width;
}

float ease(float t)
{
	t = std::clamp(t, 0.f, 1.f);
	return t * t * (3.f - 2.f * t);
}

sf::Color opacity(sf::Color ink, float amount)
{
	ink.a = static_cast<std::uint8_t>(ink.a * std::clamp(amount, 0.f, 1.f));
	return ink;
}

// Soft additive light falls to zero at the rim. No cached full-screen images.
void halo(sf::RenderTarget& out, sf::Vector2f point, float radius, sf::Color ink)
{
	if (!ink.a || radius <= 0.f) return;
	sf::Vertex fan[34];
	fan[0] = {point, ink};
	ink.a = 0;
	for (int i = 0; i <= 32; ++i)
	{
		const float angle = i * .19634954f;
		fan[i+1] = {point + sf::Vector2f(std::cos(angle), std::sin(angle)) * radius, ink};
	}
	out.draw(fan, 34, sf::PrimitiveType::TriangleFan, sf::BlendAdd);
}

void glint(sf::RenderTarget& out, sf::Vector2f at, float size, sf::Color ink)
{
	if (size <= 0.f || !ink.a) return;
	halo(out, at, size * 3.2f, opacity(ink, .38f));
	halo(out, at, size * 1.25f, ink);
	drawUiStar(out, at, size, {255, 255, 245, ink.a});
}
}

void FieldController::drawBattleLighting(sf::RenderTarget& target) const
{
	// Tint the battlefield before drawing the HUD, regardless of the current battle zoom.
	const auto& tint = mapAtmosphere_.battleTint;
	if (!tint[3]) return;
	const auto& view = target.getView();
	sf::RectangleShape shade(view.getSize());
	shade.setPosition(view.getCenter() - view.getSize() * .5f);
	shade.setFillColor(color(tint));
	target.draw(shade);
}

void FieldController::resetShot()
{
	shotCamera_.reset();
	view_.setShotZoom(0.f);
	screenColor_ = {};
	eventAtmosphere_.reset();
	deferredAtmosphere_.reset();
	card_.reset();
}

bool FieldController::beginVisual(PlayingAction& play)
{
	const auto& step = play.step;
	if (step.kind == StoryAction::Kind::Screen)
	{
		play.fromColor = step.from.value_or(screenColor_);
		if (!play.fromColor[3])
			std::copy_n(step.color.begin(), 3, play.fromColor.begin());
		screenColor_ = play.fromColor;
		if (deferredAtmosphere_ && screenColor_[3] == 255)
		{
			eventAtmosphere_ = deferredAtmosphere_;
			deferredAtmosphere_.reset();
		}
		return true;
	}

	play.start = currentCamera();
	play.startZoom = view_.worldDrawScale();
	if (step.actor.empty() && !step.to) return true; // Return to the live player view.
	Cell tile;
	if (step.to) tile = *step.to;
	else
	{
		const auto* actor = actionActor(step.actor);
		if (!actor) return false;
		tile = {actor->x, actor->y};
	}
	const auto point = standingPoint(static_cast<float>(tile.x), static_cast<float>(tile.y));
	play.end = FieldCameraState{point.x + step.offset.x, point.y + step.offset.y};
	return true;
}

void FieldController::advanceVisual(const PlayingAction& play)
{
	const auto& step = play.step;
	// Once the last enemy stops, hold the battle framing until the handoff.
	float duration = step.seconds;
	if (step.kind == StoryAction::Kind::Approach)
	{
		duration = step.travel;
		for (const auto& entry : step.entrances) duration = std::max(duration, step.travel + entry.delay);
	}
	const float t = duration == 0.f ? 1.f : std::min(1.f, play.elapsed / duration);
	const float u = t * t * (3.f - 2.f * t);
	if (step.kind == StoryAction::Kind::Screen)
	{
		for (int i = 0; i < 4; ++i)
		{
			const float target = i != 3 && !step.color[3] ? play.fromColor[i] : step.color[i];
			screenColor_[i] = static_cast<std::uint8_t>(std::lround(std::lerp(float(play.fromColor[i]), target, u)));
		}
		return;
	}

	// A scripted shot leaves the shared camera preference intact.
	shotCamera_.reset();
	view_.setShotZoom(0.f);
	if (!play.end && t >= 1.f) return;
	const auto goal = play.end ? *play.end : currentCamera();
	const float zoom = play.end ? step.zoom : view_.cameraZoom();
	view_.setShotZoom(std::lerp(play.startZoom, zoom, u));
	shotCamera_ = FieldCameraState{std::lerp(play.start.centerX, goal.centerX, u),
		std::lerp(play.start.centerY, goal.centerY, u)};
}

void FieldController::drawAtmosphere(sf::RenderTarget& out, const FieldCameraState& camera, const Atmosphere& a) const
{
	const auto size = view_.designSize();
	if (a.top[3] || a.bottom[3])
	{
		sf::Vertex gradient[] = {
			{{0.f, 0.f}, color(a.top)}, {{size.x, 0.f}, color(a.top)},
			{{0.f, size.y}, color(a.bottom)}, {size, color(a.bottom)}
		};
		out.draw(gradient, 4, sf::PrimitiveType::TriangleStrip);
	}
	if (!a.count) return;

	// Deterministic paths, a small parallax shift and one draw call for all motes.
	sf::VertexArray pixels(sf::PrimitiveType::Triangles);
	const auto rect = [&](float x, float y, float w, float h, sf::Color tint) {
		sf::Vertex tl{{x, y}, tint}, tr{{x + w, y}, tint}, bl{{x, y + h}, tint}, br{{x + w, y + h}, tint};
		pixels.append(tl); pixels.append(tr); pixels.append(bl);
		pixels.append(bl); pixels.append(tr); pixels.append(br);
	};
	for (int i = 0; i < a.count; ++i)
	{
		const float depth = .5f + .5f * wrap((i + 1) * .75487767f, 1.f);
		const float time = static_cast<float>(atmosphereSeconds_ * depth);
		const float phase = i * 2.39996f + time * 1.25f;
		const float x = wrap(size.x * (i * .618034f) + time * a.dx + a.sway * std::sin(phase)
			- camera.centerX * .18f * depth, size.x + 32.f) - 16.f;
		const float y = wrap(size.y * (i * .41421356f) + time * a.dy + a.sway * .32f * std::cos(phase * .73f)
			- camera.centerY * .18f * depth, size.y + 32.f) - 16.f;
		const float pulse = .5f + .5f * std::sin(phase * 1.7f);
		auto tint = color(a.color);
		tint.a = static_cast<std::uint8_t>(tint.a * (.13f + .87f * pulse * pulse) * depth);
		const float d = std::max(1.f, std::round(a.size * depth));
		const float px = std::round(x), py = std::round(y);
		rect(px, py, d, d, tint);
		if (a.glint && pulse > .8f)
		{
			tint.a = static_cast<std::uint8_t>(tint.a * (pulse - .8f) * 3.5f);
			rect(px - d, py, d, d, tint);
			rect(px + d, py, d, d, tint);
			rect(px, py - d, d, d, tint);
			rect(px, py + d, d, d, tint);
		}
	}
	out.draw(pixels);
}

void FieldController::drawStoryLight(sf::RenderTarget& out, const FieldCameraState& camera) const
{
	const auto& a = action_->step;
	const auto* source = actionActor(a.actor);
	const auto* receiver = a.target.empty() ? source : actionActor(a.target);
	if (!source || !receiver) return;
	const float t = action_->elapsed / a.seconds;
	const float zoom = view_.worldDrawScale();
	const auto anchor = [&](const auto& actor, Cell offset) {
		const auto point = standingPoint(float(actor.x), float(actor.y));
		return view_.designFromWorld(point, camera) + sf::Vector2f(float(offset.x),float(offset.y)) * zoom;
	};
	const auto start = anchor(*source, a.offset);
	const auto ink = color(a.color);
	const float span = a.height * zoom;
	if (a.target.empty())
	{
		// A short-lived spiral around one actor, rising and fading at the edges.
		const float life = ease(t * 5.f) * ease((1.f - t) * 1.8f);
		halo(out, start, span * 1.45f, opacity(ink, .45f * life));
		for (int i = 0; i < 22; ++i)
		{
			const float phase = 2.4f * i + 3.5f * t;
			const float rise = wrap(i * .382f + .68f * t, 1.f);
			const float orbit = .43f + .47f * rise;
			const auto p = start + sf::Vector2f(std::cos(phase) * orbit,
				.9f - 1.8f * rise + .18f * std::sin(phase)) * span;
			const float twinkle = std::sin(3.141593f * rise) * (.7f + .3f * std::cos(phase * 3.f));
			glint(out, p, span * .13f * twinkle, opacity(ink, life * twinkle * 1.6f));
		}
		return;
	}
	// The target offset describes the unmirrored front view. Reverse its horizontal
	// component when the actor turns their back or their sprite is mirrored.
	auto offset = a.targetOffset;
	const auto& direction = receiver->body.direction;
	const auto facing = resolveLogicalFacing(direction);
	if (facing.mirrored != (direction == "up" || direction == "left")) offset.x = -offset.x;
	const auto end = anchor(*receiver, offset);
	const float side = end.x < start.x ? -1.f : 1.f;
	// For a lower receiver, descend from above instead of looping through
	// the foreground tile where a companion can stand in front of the source.
	const bool below = end.y > start.y;
	const auto p1 = start + (below ? sf::Vector2f(.31f * side, -1.28f) : sf::Vector2f(-.32f * side, -1.55f)) * span;
	// For absorption, approach the anchor nearly horizontally and draw the trail into it.
	const auto incoming = a.absorb ? sf::Vector2f((below ? -.51f : -.84f) * side, .08f)
		: (below ? sf::Vector2f(-.50f * side, -.58f) : sf::Vector2f(-.74f * side, 1.03f));
	const auto p2 = end + incoming * span;
	const auto point = [&](float u) {
		const float v = 1.f - u;
		return start * (v*v*v) + p1 * (3.f*u*v*v) + p2 * (3.f*u*u*v) + end * (u*u*u);
	};
	const float head = ease((t - .14f) / .56f);
	const float tail = ease((t - .51f) / .32f);
	const float contact = ease((t - .69f) / .10f) * ease((1.f - t) / .21f);
	const float pulse = ease(t * 7.f) * (1.f - ease((t - .42f) * 4.f));
	halo(out, start, .85f * span, opacity(ink, pulse * .52f));
	glint(out, start, zoom * (6.f + 1.6f * std::sin(21.f*t)), opacity(ink, pulse));
	if (head > tail)
	{
		sf::Vertex strip[130];
		for (float width : {6.f, 2.5f, .92f})
		{
			for (int i = 0; i <= 64; ++i)
			{
				const float f = i / 64.f;
				const float u = std::lerp(tail, head, f);
				const auto p = point(u);
				const auto d = point(u + .001f) - point(u - .001f);
				const auto normal = sf::Vector2f(-d.y, d.x) / std::max(.0001f, d.length());
				const auto band = normal * (width * zoom * (.20f + .80f * f));
				const auto tint = opacity(width < 1.f ? sf::Color{255,255,232} : ink,
					(.32f + .68f * f) * (width > 3.f ? .18f : .98f));
				strip[2*i] = {p - band, tint};
				strip[2*i+1] = {p + band, tint};
			}
			out.draw(strip, 130, sf::PrimitiveType::TriangleStrip);
		}
	}
	if (a.absorb)
	{
		// The tip stays visible until the tail has caught up, then closes to a point.
		const float remaining = ease((1.f - t) / .20f);
		const float size = (5.6f + 1.8f * contact) * zoom * remaining;
		glint(out, point(head), size, opacity(ink, ease(t * 6.f) * remaining));
		halo(out, end, .67f * span * remaining, opacity(ink, .48f * contact));
		return;
	}
	for (int i = 0; i < 24; ++i)
	{
		const float u = (i + .5f) / 24.f;
		const float age = (t - .14f - .56f * u) * 3.6f;
		if (age <= 0.f || age >= 1.f) continue;
		const auto p = point(ease(u)) + sf::Vector2f(.28f * std::sin(2.4f*i), -.45f) * (age * span);
		glint(out, p, 2.6f * zoom * std::sin(age * 3.141593f), opacity(ink, 1.f - age));
	}
	glint(out, point(head), (5.8f + 5.f * contact) * zoom, opacity(ink, ease(t * 6.f) * ease((1.f-t)*5.f)));
	halo(out, end, span * (.7f + contact), opacity(ink, contact * .74f));
	for (int i = 0; i < 11 && contact > 0.f; ++i)
	{
		const float angle = 2.4f * i;
		const float radius = (.42f + .24f * (i % 3)) * ease((t - .69f) * 3.3f);
		glint(out, end + sf::Vector2f(std::cos(angle), std::sin(angle)) * (radius * span),
			3.8f * zoom * contact, opacity(ink, contact));
	}
}

void FieldController::drawFracture(sf::RenderTarget& out, sf::Vector2f origin, float scale) const
{
	const auto& a = action_->step;
	const float t = action_->elapsed / a.seconds;
	const auto point = [&](Cell p) { return origin + sf::Vector2f(float(p.x),float(p.y)) * scale; };
	const auto center = point(a.offset);
	const auto light = color(a.color);
	const float impact = ease((t - .32f) * 12.f) * ease((.61f - t) * 5.f);
	for (const auto& stroke : a.strokes)
	{
		const auto& path = stroke.path;
		const auto ink = color(stroke.ink);
		const float progress = stroke.incoming ? ease(t / .39f) : ease((t - .39f) / .24f);
		const float reach = progress * float(path.size() - 1);
		if (stroke.incoming)
		{
			const auto i = std::min(std::size_t(reach), path.size() - 2);
			const auto head = point(path[i]) + (point(path[i+1]) - point(path[i])) * (reach - float(i));
			glint(out, head, 16.f * scale, opacity(ink, ease(t * 12.f) * (1.f - ease((t - .39f) * 13.f))));
			continue;
		}
		// Taper each fissure towards its tip, with a lit edge visible for the impact.
		sf::VertexArray seam(sf::PrimitiveType::TriangleStrip), edge(sf::PrimitiveType::TriangleStrip);
		for (std::size_t i = 0; i + 1 < path.size() && float(i) < reach; ++i)
		{
			const auto p = point(path[i]);
			const auto delta = point(path[i+1]) - p;
			const auto normal = sf::Vector2f(-delta.y,delta.x) / std::max(.001f,delta.length());
			const float along = std::min(1.f, reach - float(i));
			const float width = scale * (1.f - float(i) / float(path.size() - 1)) * ease((t - .39f) * 7.f);
			for (float f : {0.f, along})
			{
				const auto q = p + delta * f;
				seam.append({q - normal * (width * 5.f), ink});
				seam.append({q + normal * (width * 3.f), ink});
				edge.append({q + normal * (width * 3.f), opacity(light, .36f + .64f * impact)});
				edge.append({q + normal * (width * 6.f), opacity(light, .30f + .70f * impact)});
			}
		}
		out.draw(seam);
		out.draw(edge);
	}
	glint(out, center, (7.f + 62.f * impact) * scale, opacity(light, .3f + impact));
	halo(out, center, 355.f * scale, opacity(light, .72f * impact));
	// End on a uniform colour for the following screen fade.
	const float fade = ease((t - .82f) / .18f);
	if (fade > 0.f)
	{
		sf::RectangleShape cover(view_.designSize());
		cover.setFillColor(opacity(light, fade));
		out.draw(cover);
	}
}

void FieldController::drawCard(sf::RenderTarget& out) const
{
	const auto& card = *card_;
	const auto size = view_.designSize();
	const auto center = size * .5f;
	const float t = card.fade > 0 ? std::min(1.f, dialogueBobSeconds_ / card.fade) : 1.f;
	const float u = t * t * (3.f - 2.f * t);
	auto sky = card.backdrop;
	for (auto* tint : {&sky.top, &sky.bottom, &sky.color})
		(*tint)[3] = static_cast<std::uint8_t>((*tint)[3] * u);
	drawAtmosphere(out, {}, sky);

	const auto ink = [&](StoryColor rgba, float opacity) {
		rgba[3] = static_cast<std::uint8_t>(rgba[3] * u * opacity);
		return color(rgba);
	};
	const auto label = [&](const std::string& key, unsigned height, float y, float spacing, sf::Color tint) {
		if (key.empty()) return 0.f;
		const auto line = localizedText(key);
		sf::Text text(dialogueFont_, sf::String::fromUtf8(line.begin(), line.end()), height);
		text.setLetterSpacing(spacing);
		const auto bounds = text.getLocalBounds();
		const float fit = std::min(1.f, size.x * .78f / std::max(1.f, bounds.size.x));
		text.setScale({fit, fit});
		text.setOrigin(bounds.getCenter());
		text.setPosition({std::round(center.x), std::round(center.y + y)});
		text.setFillColor(tint);
		out.draw(text);
		return bounds.size.x * fit;
	};
	const auto accent = ink(card.accent, 1.f);
	const float header = label(card.heading, 37, -107.f, 1.35f, accent);
	const float title = label(card.title, 76, 6.f + 14.f * (1.f - u), 1.08f, ink(card.ink, 1.f));
	label(card.footer, 32, 151.f, 1.45f, accent);
	const float half = std::max(100.f, title * .5f);
	for (float side : {-1.f, 1.f})
	{
		const auto star = center + sf::Vector2f(side * (header * .5f + 38.f), -107.f);
		if (header > 0.f)
		{
			drawUiStar(out, star, 11.f * u, accent);
			const float length = std::max(40.f, half - header * .5f - 60.f) * u;
			sf::RectangleShape line({length, 2.f});
			line.setPosition(star + sf::Vector2f(side < 0.f ? -length - 22.f : 22.f, -1.f));
			line.setFillColor(ink(card.accent, .64f));
			out.draw(line);
		}
		if (!card.footer.empty())
			drawUiStar(out, center + sf::Vector2f(side * 25.f, 91.f), 3.f * u, ink(card.accent, .8f));
	}
	if (!card.footer.empty()) drawUiStar(out, center + sf::Vector2f(0.f, 91.f), 8.f * u, accent);
}
}
