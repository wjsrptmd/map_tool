#include "FieldController.hpp"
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
