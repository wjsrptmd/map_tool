#include "TitleScene.hpp"
#include "../render/ArtPalette.hpp"
#include "UiStyleReader.hpp"
#include "../model/Localization.hpp"
#include "../util/Log.hpp"
#include <nlohmann/json.hpp>
#include <algorithm>
#include <array>
#include <cmath>
#include <fstream>
#include <numbers>

namespace maptool
{
namespace
{
constexpr float tau = 2.f * std::numbers::pi_v<float>;
void readTitleStyle(const uiStyle::Section& section, TitleStyle& style, sf::Vector2f canvas)
{
	section.read("logoCenter", style.logoCenter);
	section.read("logoSize", style.logoSize);
	section.read("logoText", style.logoText);
	section.read("logoOutline", style.logoOutline);
	section.read("buttonOrigin", style.buttonOrigin);
	section.read("buttonSize", style.buttonSize);
	section.read("buttonStep", style.buttonStep, 1.f, canvas.y);
	section.read("fontSize", style.fontSize, 1, 160);
	section.read("showStars", style.showStars);
	section.read("selectedStar", style.selectedStar);
	section.read("shadow", style.shadow);
	const auto readButton = [&](const char* name, TitleStyle::Button& b) {
		const auto s = section.child(name);
		s.read("top", b.top);
		s.read("bottom", b.bottom);
		s.read("edge", b.edge);
		s.read("inset", b.inset);
		s.read("accent", b.accent);
		s.read("text", b.text);
	};
	readButton("normal", style.normal);
	readButton("selected", style.selected);
	if (style.logoSize.x <= 0 || style.logoSize.y <= 0) fail(section.path + ".logoSize must be positive");
	const auto end = style.buttonOrigin + style.buttonSize;
	if (style.buttonSize.x < 48 || style.buttonSize.y < 32 || style.buttonStep < style.buttonSize.y
		|| style.buttonOrigin.x < 0 || style.buttonOrigin.y < 0 || end.x > canvas.x || end.y + 3 * style.buttonStep > canvas.y)
		fail(section.path + " invalid buttonOrigin, buttonSize or buttonStep");
}

float sceneNumber(const nlohmann::json& value, const std::string& field)
{
	if (!value.is_number() || !std::isfinite(value.get<float>()))
		fail("title_scene.json " + field + " must be a finite number");
	return value.get<float>();
}

float ramp(float x)
{
	x = std::clamp(x, 0.f, 1.f);
	return x * x * (3.f - 2.f * x);
}

void glow(sf::RenderTarget& out, sf::Vector2f p, float radius, sf::Color color)
{
	constexpr int sides = 48;
	sf::Vertex fan[sides + 2];
	fan[0] = { p, color };
	color.a = 0;
	for (int i = 0; i <= sides; ++i)
	{
		const float a = i * tau / sides;
		fan[i + 1] = { p + sf::Vector2f{ std::cos(a), std::sin(a) } * radius, color };
	}
	out.draw(fan, sides + 2, sf::PrimitiveType::TriangleFan, sf::BlendAdd);
}

// Subpixel glints fade to transparent at the tips instead of snapping to UI pixels.
void glint(sf::RenderTarget& out, sf::Vector2f p, float radius, sf::Color color)
{
	const sf::Color fade{ color.r, color.g, color.b, 0 };
	sf::Vertex rays[24];
	for (int i = 0; i < 4; ++i)
	{
		const float theta = i * tau * .25f;
		const sf::Vector2f u{ std::cos(theta), std::sin(theta) };
		const sf::Vector2f d{ -u.y * radius * .18f, u.x * radius * .18f };
		const auto tip = p + u * (radius * (i % 2 == 0 ? .8f : 1.f));
		rays[6 * i] = rays[6 * i + 3] = { p, color };
		rays[6 * i + 1] = { p - d, fade };
		rays[6 * i + 2] = rays[6 * i + 4] = { tip, fade };
		rays[6 * i + 5] = { p + d, fade };
	}
	out.draw(rays, 24, sf::PrimitiveType::Triangles, sf::BlendAdd);
}

void load(sf::Texture& texture, const std::filesystem::path& file)
{
	if (!loadArtTexture(texture,file)) fail("cannot load " + file.generic_string());
	texture.setSmooth(true);
}
}

TitleScene::TitleScene(const std::filesystem::path& ui, sf::Vector2f canvas, const sf::Font& font, const UiResources& resources)
{
	load(sky_, ui / "title.png");
	const auto size = sf::Vector2f(sky_.getSize());
	const float scale = std::max(canvas.x / size.x, canvas.y / size.y);
	placement_.translate((canvas - size * scale) * .5f).scale({ scale, scale });

	const auto file = ui / "title_scene.json";
	if (!std::filesystem::exists(file))
	{
		style_.buttonOrigin = { 164.f, 274.f };
		return;
	}
	std::ifstream input(file);
	if (!input) fail("cannot read " + file.generic_string());
	const auto config = nlohmann::json::parse(input);
	if (config.at("version") != 1) fail("unsupported title_scene.json version");
	const bool animatedScene = config.value("animated", true);
	if (!animatedScene) style_.buttonOrigin = { 164.f, 274.f };
	const uiStyle::Section root{ config, resources, file.generic_string() };
	readTitleStyle(root.child("style"), style_, canvas);
	if (!animatedScene) return;
	if (config.contains("periodSeconds"))
	{
		periodSeconds_ = sceneNumber(config.at("periodSeconds"), "periodSeconds");
		if (periodSeconds_ <= 0.f) fail("title_scene.json periodSeconds must be positive");
	}
	load(actor_, ui / "title_actor.png");
	if (actor_.getSize() != sky_.getSize()) fail("title layers must have the same dimensions");
	refreshLanguage(ui, font);
	auto point = [](const nlohmann::json& a) {
		return sf::Vector2f{ a.at(0).get<float>(), a.at(1).get<float>() };
	};
	if (config.contains("star"))
	{
		const auto& star = config.at("star");
		if (!star.is_object()) fail("title_scene.json star must be an object");
		if (star.contains("enabled") && !star.at("enabled").is_boolean())
			fail("title_scene.json star.enabled must be a boolean");
		// Older scenes specified the geometry alone. Disabled stars need no coordinates.
		if (star.value("enabled", true))
		{
			auto starPoint = [&](const char* key) {
				const std::string field = std::string("star.") + key;
				if (!star.contains(key) || !star.at(key).is_array() || star.at(key).size() != 2)
					fail("title_scene.json " + field + " must be [x, y]");
				const auto& xy = star.at(key);
				return sf::Vector2f{ sceneNumber(xy[0], field), sceneNumber(xy[1], field) };
			};
			if (!star.contains("radius") || !star.contains("bob"))
				fail("title_scene.json star requires radius and bob");
			star_ = Star{ starPoint("center"), starPoint("reflection"),
				sceneNumber(star.at("radius"), "star.radius"), sceneNumber(star.at("bob"), "star.bob") };
			if (star_->radius <= 0.f || star_->bob < 0.f)
				fail("title_scene.json star.radius must be positive and star.bob nonnegative");
		}
	}

	if (config.contains("blink"))
	{
		const auto& blink = config.at("blink");
		// Phases follow duration changes. Legacy starts remain absolute seconds.
		const bool relative = blink.contains("phases");
		if (relative == blink.contains("starts"))
			fail("title_scene.json blink requires either phases or starts");
		const auto& times = blink.at(relative ? "phases" : "starts");
		const std::string field = relative ? "blink.phases" : "blink.starts";
		if (!times.is_array()) fail("title_scene.json " + field + " must be an array");
		for (const auto& value : times)
		{
			const float t = sceneNumber(value, field);
			if (t < 0.f || t >= (relative ? 1.f : periodSeconds_))
				fail("title_scene.json " + field + (relative ? " must be in [0, 1)" : " must be in [0, periodSeconds)"));
			blinks_.push_back(relative ? t * periodSeconds_ : t);
		}
		// The cels share eye coordinates, but the rest of the illustration must stay still.
		const auto half = artImage(ui / "title_blink_half.png"), closed = artImage(ui / "title_blink_closed.png");
		for (const auto& rect : blink.at("eyes"))
		{
			const auto box = rect.get<std::array<int, 4>>();
			const sf::IntRect area{ { box[0], box[1] }, { box[2] - box[0], box[3] - box[1] } };
			if (box[0] < 0 || box[1] < 0 || area.size.x < 12 || area.size.y < 12
				|| box[2] > static_cast<int>(std::min(half.getSize().x, closed.getSize().x))
				|| box[3] > static_cast<int>(std::min(half.getSize().y, closed.getSize().y)))
				fail("invalid title_scene.json eye area");
			auto& eye = eyes_.emplace_back();
			if (!eye.half.loadFromImage(half, false, area) || !eye.closed.loadFromImage(closed, false, area))
				fail("cannot load title blink cels");
			eye.half.setSmooth(true);
			eye.closed.setSmooth(true);
			// A feathered border blends the skin around the lashes into the resting face.
			const auto extent = sf::Vector2f(area.size);
			const float x[] = { 0.f, 5.f, extent.x - 5.f, extent.x };
			const float y[] = { 0.f, 5.f, extent.y - 5.f, extent.y };
			auto vertex = [&](int i, int j) {
				const sf::Vector2f uv{ x[i], y[j] };
				const bool edge = i == 0 || j == 0 || i == 3 || j == 3;
				const sf::Color tint = edge ? sf::Color(255, 255, 255, 0) : sf::Color::White;
				eye.patch.append({ sf::Vector2f(area.position) + uv, tint, uv });
			};
			for (int j = 0; j < 3; ++j)
				for (int i = 0; i < 3; ++i)
				{
					vertex(i, j); vertex(i + 1, j); vertex(i, j + 1);
					vertex(i, j + 1); vertex(i + 1, j); vertex(i + 1, j + 1);
				}
		}
	}

	// A continuous strip keeps adjoining pieces sewn together. Only weighted joints move.
	constexpr float step = 10.f;
	const int columns = static_cast<int>(std::ceil(size.x / step));
	for (float y = 0.f; y < size.y; y += step)
	{
		for (int i = 0; i <= columns; ++i)
		{
			const float x = std::min(size.x, i * step);
			const sf::Vector2f a{ x, y }, b{ x, std::min(y + step, size.y) };
			if (i == 0) mesh_.append({ a, sf::Color::White, a });
			mesh_.append({ a, sf::Color::White, a });
			mesh_.append({ b, sf::Color::White, b });
			if (i == columns) mesh_.append({ b, sf::Color::White, b });
		}
	}
	if (config.contains("breathing"))
	{
		const auto& breath = config.at("breathing");
		const auto left = point(breath.at("shoulders").at(0));
		const auto right = point(breath.at("shoulders").at(1));
		const auto axis = right - left;
		const auto radius = point(breath.at("radius"));
		const float rise = breath.at("rise");
		if (axis.x <= 0.f || radius.x <= 0.f || radius.y <= 0.f || rise < 0.f)
			fail("invalid title_scene.json breathing region");
		// Lift the collar between the shoulders. Ease to zero toward chin, wrists and waist.
		for (std::size_t i = 0; i < mesh_.getVertexCount(); ++i)
		{
			const auto p = mesh_[i].texCoords;
			const float u = std::clamp((p.x - left.x) / axis.x, 0.f, 1.f);
			const auto delta = p - (left + axis * u);
			const float horizontal = ramp(1.f - std::abs(delta.x) / radius.x);
			const float vertical = ramp(1.f - std::abs(delta.y) / (radius.y * (delta.y < 0.f ? .4f : 1.f)));
			const float weight = horizontal * vertical;
			if (weight > 0.f)
				shoulders_.push_back({ i, sf::Vector2f{ .14f * (2.f * u - 1.f), -1.f } * (rise * weight) });
		}
	}
	if (!config.contains("wind")) return;
	if (!config.at("wind").is_array()) fail("title_scene.json wind must be an array");
	for (const auto& item : config.at("wind"))
	{
		const auto anchor = point(item.at("anchor"));
		const auto direction = point(item.at("tip")) - anchor;
		const auto box = item.at("box").get<std::array<float, 4>>();
		if (direction.length() < 1.f || box[2] <= box[0] || box[3] <= box[1]) fail("invalid title_scene.json wind region");
		Strand strand{ direction.normalized(), direction.length(), item.at("bend").get<float>(),
			item.at("depth").get<float>(), item.at("delay").get<float>(), {} };
		for (std::size_t i = 0; i < mesh_.getVertexCount(); ++i)
		{
			const auto p = mesh_[i].texCoords;
			const float along = (p - anchor).dot(strand.axis) / strand.length;
			const float edge = std::min({ p.x - box[0], box[2] - p.x, p.y - box[1], box[3] - p.y });
			if (along > 0.f && edge > 0.f)
				strand.bindings.push_back({ i, std::min(along, 1.f), ramp(edge / 30.f) });
		}
		wind_.push_back(std::move(strand));
	}
}

void TitleScene::refreshLanguage(const std::filesystem::path& ui, const sf::Font& font)
{
	if (!animated()) return;
	title_.reset();
	const auto logoFile = ui / ("title_logo_" + activeLanguage().code + ".png");
	if (std::filesystem::exists(logoFile))
	{
		load(logo_, logoFile);
		(void)logo_.generateMipmap();
	}
	else
	{
		const auto name = localizedText("ui.title.name");
		title_.emplace(font, sf::String::fromUtf8(name.begin(), name.end()), 63);
		title_->setFillColor(style_.logoText);
		title_->setOutlineColor(style_.logoOutline);
		title_->setOutlineThickness(3.f);
		const auto bounds = title_->getLocalBounds();
		const float fit = std::min({ 1.f, style_.logoSize.x * .9f / std::max(1.f, bounds.size.x),
			style_.logoSize.y / std::max(1.f, bounds.size.y) });
		title_->setScale({ fit, fit });
		title_->setOrigin(bounds.getCenter());
		title_->setPosition(style_.logoCenter);
	}
}

void TitleScene::pose(float phase)
{
	// Pinned chains, with a travelling gust and a slower out-of-plane bend. Each
	// segment keeps its rest length in 3D. The projected tip trails the root.
	constexpr int links = 16;
	for (const auto& strand : wind_)
		for (const auto& bind : strand.bindings)
		{
			auto& v = mesh_[bind.vertex];
			v.position = v.texCoords;
			v.color = sf::Color::White;
		}
	// A slightly shorter inhale and two subtly different breaths per loop.
	const float cycle = 2.f * phase + .14f * std::sin(phase);
	const float inhale = .5f - .5f * std::cos(cycle + .26f * (1.f - std::cos(cycle)));
	const float lift = inhale * (.95f + .05f * std::sin(phase));
	for (const auto& bind : shoulders_)
	{
		auto& v = mesh_[bind.vertex];
		v.position = v.texCoords + bind.lift * lift;
	}
	for (const auto& strand : wind_)
	{
		const auto axis = strand.axis;
		const sf::Vector2f normal{ -axis.y, axis.x };
		std::array<sf::Vector3f, links + 1> offsets{};
		const float length = strand.length / links;
		for (int i = 1; i <= links; ++i)
		{
			const float u = (i - .5f) / links;
			const float gust = 3.f * phase - strand.delay - 2.6f * u;
			const float lift = .82f * std::sin(gust) + .33f * std::sin(phase - strand.delay)
				+ .21f * std::sin(5.f * phase - 5.4f * u - strand.delay);
			const float yaw = 2.f * u * strand.bend / strand.length * lift;
			const float pitch = 2.f * u * strand.depth / strand.length * std::sin(gust + .9f);
			const auto delta = (axis * std::cos(yaw) + normal * std::sin(yaw)) * std::cos(pitch) - axis;
			offsets[i] = offsets[i - 1] + sf::Vector3f{ delta.x, delta.y, std::sin(pitch) } * length;
		}
		for (const auto& bind : strand.bindings)
		{
			const float joint = bind.distance * links;
			const int i = std::min(static_cast<int>(joint), links - 1);
			const auto delta = offsets[i + 1] - offsets[i];
			const auto offset = offsets[i] + delta * (joint - i);
			auto& v = mesh_[bind.vertex];
			const float perspective = 1600.f / (1600.f - offset.z);
			const float edge = ramp((actor_.getSize().x - v.texCoords.x) / 22.f);
			v.position += sf::Vector2f{ offset.x * edge, offset.y } * (perspective * bind.weight);
			const auto shade = static_cast<std::uint8_t>(255.f - 46.f * std::abs(delta.z / length) * bind.weight);
			v.color = { shade, shade, 255 };
		}
	}
}

void TitleScene::drawBlink(sf::RenderTarget& out, float seconds) const
{
	for (const float start : blinks_)
	{
		float age = seconds - start;
		if (age < 0.f) age += periodSeconds_;
		if (age >= .19f) continue;
		// Hold the half-open cel longer on the way back up.
		const bool closed = age >= .045f && age < .115f;
		sf::RenderStates states(placement_);
		for (const auto& eye : eyes_)
		{
			states.texture = closed ? &eye.closed : &eye.half;
			out.draw(eye.patch, states);
		}
		break;
	}
}

void TitleScene::drawStar(sf::RenderTarget& out, float phase) const
{
	if (!star_) return;
	const auto center = placement_.transformPoint(star_->center + sf::Vector2f{ 0.f, star_->bob * std::sin(2.f * phase) });
	const auto hand = placement_.transformPoint(star_->reflection);
	const float r = (placement_.transformPoint({ star_->radius, 0.f }) - placement_.transformPoint({})).x;
	const float pulse = .5f + .5f * std::sin(2.f * phase + .4f);
	glow(out, hand, r * 1.6f, { 255, 153, 34, static_cast<std::uint8_t>(48 + 36 * pulse) });
	glow(out, center, r * (3.2f + .25f * pulse), { 255, 127, 26, 60 });
	glow(out, center, r * 1.85f, { 255, 125, 16, 105 });
	glow(out, center, r * 1.19f, { 255, 177, 37, 204 });

	// Ten alternating facets around a raised, bright center.
	std::array<sf::Vector2f, 10> points;
	const float turn = .055f * std::sin(phase - .6f);
	for (int i = 0; i < 10; ++i)
	{
		const float angle = i * tau / 10.f + turn;
		const sf::Vector2f axis{ std::sin(angle), -std::cos(angle) };
		points[i] = center + axis * (r * (i % 2 == 0 ? 1.f : .47f));
		if (i % 2 == 0) glow(out, points[i], .52f * r, { 255, 153, 22, 82 });
	}
	std::array<sf::Vertex, 30> facets;
	for (int i = 0; i < 10; ++i)
	{
		const bool bright = i % 2 == 0;
		facets[3 * i] = { center, { 255, 255, 244 } };
		facets[3 * i + 1] = { points[i], bright ? sf::Color(255, 255, 223) : sf::Color(250, 143, 12) };
		facets[3 * i + 2] = { points[(i + 1) % 10], bright ? sf::Color(255, 228, 114) : sf::Color(255, 197, 49) };
	}
	out.draw(facets.data(), facets.size(), sf::PrimitiveType::Triangles);
	std::array<sf::Vertex, 22> rim;
	for (int i = 0; i <= 10; ++i)
	{
		const auto tip = points[i % 10] - center;
		rim[2 * i] = { center + tip * .974f, { 255, 255, 214 } };
		rim[2 * i + 1] = { center + tip * 1.08f, { 255, 209, 70, 0 } };
	}
	out.draw(rim.data(), rim.size(), sf::PrimitiveType::TriangleStrip);
	glow(out, center, r * .58f, { 255, 215, 86, 102 });
	glint(out, center, r * (.51f + .19f * pulse), { 255, 254, 189, 158 });

	// Small motes rise around the star and fade out without leaving a trail.
	for (int i = 0; i < 44; ++i)
	{
		const float a = i * 2.4f + .19f * std::sin(phase + i);
		const float age = std::fmod(phase * (2 + i % 3) / tau + .47513f * i, 1.f);
		const float light = std::sin(age * tau * .5f);
		const float distance = r * (.83f + .19f * (i % 8));
		const auto p = center + sf::Vector2f{ std::cos(a), std::sin(a) + (.6f - age) * .56f } * distance;
		const auto alpha = static_cast<std::uint8_t>(230 * light);
		glow(out, p, 7.f * light, { 255, 159, 24, static_cast<std::uint8_t>(alpha / 3) });
		glow(out, p, 2.2f * light, { 255, 219, 94, alpha });
		if (i % 7 == 0) glint(out, p, 12.f * light, { 255, 243, 174, alpha });
	}
}

void TitleScene::draw(sf::RenderTarget& out, float seconds, bool showLogo)
{
	out.draw(sf::Sprite(sky_), placement_);
	if (!animated()) return;
	seconds = std::fmod(seconds, periodSeconds_);
	const float phase = tau * (seconds / periodSeconds_);
	pose(phase);
	sf::RenderStates states(placement_);
	states.texture = &actor_;
	out.draw(mesh_, states);
	drawBlink(out, seconds);
	drawStar(out, phase);
	if (!showLogo) return;
	if (title_) out.draw(*title_);
	else
	{
		sf::Sprite logo(logo_);
		logo.setOrigin(sf::Vector2f(logo_.getSize()) * .5f);
		logo.setPosition(style_.logoCenter);
		const float fit = std::min(style_.logoSize.x / logo_.getSize().x, style_.logoSize.y / logo_.getSize().y);
		logo.setScale({ fit, fit });
		out.draw(logo);
	}
}
}
