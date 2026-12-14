#pragma once
#include "UiResources.hpp"
#include "../util/Log.hpp"
#include <nlohmann/json.hpp>
#include <cmath>
#include <stdexcept>
#include <utility>

namespace maptool::uiStyle
{
using json = nlohmann::json;

inline float number(const json& value, float lo, float hi)
{
	if (!value.is_number()) throw std::runtime_error("expected a number");
	const float v = value.get<float>();
	if (!std::isfinite(v) || v < lo || v > hi) throw std::runtime_error("number out of range");
	return v;
}

inline sf::Vector2f point(const json& value)
{
	if (!value.is_array() || value.size() != 2) throw std::runtime_error("expected [x, y]");
	return { number(value[0], -8192.f, 8192.f), number(value[1], -8192.f, 8192.f) };
}

// Decode independently so a malformed option does not disable the rest of the UI.
struct Section
{
	const json& data;
	const UiResources& ui;
	std::string path;

	Section child(const char* key) const
	{
		static const auto empty = json::object();
		const auto it = data.find(key);
		const auto name = path + "." + key;
		if (it != data.end() && !it->is_object()) Log::warning(name + " must be an object");
		return { it != data.end() && it->is_object() ? *it : empty, ui, name };
	}

	sf::Color color(const json& value) const
	{
		const auto name = value.get<std::string>();
		if (name.starts_with('#')) return UiColor::parse(name).sf();
		if (!ui.colors.contains(name)) throw std::runtime_error("unknown UI color " + name);
		return ui.color(name).sf();
	}

	template<class Fn>
	void optional(const char* key, Fn decode) const
	{
		const auto it = data.find(key);
		if (it == data.end()) return;
		try { decode(*it); }
		catch (const std::exception& error) { Log::warning(path + "." + key + ": " + error.what()); }
	}

	void read(const char* key, float& dest, float lo = 0.f, float hi = 8192.f) const
	{
		optional(key, [&](const json& v) { dest = number(v, lo, hi); });
	}
	void read(const char* key, int& dest, int lo, int hi) const
	{
		optional(key, [&](const json& v) {
			if (!v.is_number_integer()) throw std::runtime_error("expected integer");
			dest = static_cast<int>(number(v, static_cast<float>(lo), static_cast<float>(hi)));
		});
	}
	void read(const char* key, bool& dest) const
	{
		optional(key, [&](const json& v) { dest = v.get<bool>(); });
	}
	void read(const char* key, std::string& dest) const
	{
		optional(key, [&](const json& v) { dest = v.get<std::string>(); });
	}
	void read(const char* key, sf::Vector2f& dest) const
	{
		optional(key, [&](const json& v) { dest = point(v); });
	}
	void read(const char* key, sf::Color& dest) const
	{
		optional(key, [&](const json& v) { dest = color(v); });
	}
	void read(const char* key, sf::FloatRect& dest) const
	{
		optional(key, [&](const json& v) {
			if (!v.is_array() || v.size() != 4) throw std::runtime_error("expected [x, y, w, h]");
			const sf::FloatRect crop{ { number(v[0], 0.f, 1.f), number(v[1], 0.f, 1.f) },
				{ number(v[2], 0.f, 1.f), number(v[3], 0.f, 1.f) } };
			if (crop.size.x <= 0.f || crop.size.y <= 0.f || crop.position.x + crop.size.x > 1.f
				|| crop.position.y + crop.size.y > 1.f) throw std::runtime_error("crop outside frame");
			dest = crop;
		});
	}
};

inline void loadIcon(const Section& source, UiIconStyle& icon)
{
	source.read("sprite", icon.sprite);
	if (!icon.sprite.empty() && (!source.ui.iconTexture() || !source.ui.icons.contains(icon.sprite)))
	{
		Log::warning(source.path + ": unknown sprite " + icon.sprite);
		icon.sprite.clear();
	}
	source.read("viewBox", icon.viewBox, 1.f, 8192.f);
	source.read("stroke", icon.stroke, 0.f, icon.viewBox);
	source.optional("paths", [&](const json& paths) {
		if (!paths.is_array()) throw std::runtime_error("expected paths array");
		std::vector<std::vector<sf::Vector2f>> decoded;
		for (const auto& path : paths)
		{
			if (!path.is_array() || path.size() < (icon.stroke > 0.f ? 2u : 3u))
				throw std::runtime_error("too few points");
			auto& line = decoded.emplace_back();
			for (const auto& p : path)
			{
				const auto v = point(p);
				if (v.x < 0.f || v.x > icon.viewBox || v.y < 0.f || v.y > icon.viewBox)
					throw std::runtime_error("point outside viewBox");
				if (line.empty() || v != line.back()) line.push_back(v);
			}
			if (line.size() < (icon.stroke > 0.f ? 2u : 3u)) throw std::runtime_error("degenerate path");
		}
		icon.paths = std::move(decoded);
	});
}

inline void readFrame(const Section& s, UiFrameStyle& frame)
{
	s.read("top", frame.top);
	s.read("bottom", frame.bottom);
	s.read("shadow", frame.shadow);
	s.read("shadowOutline", frame.shadowOutline);
	s.read("shadowOffset", frame.shadowOffset);
	s.read("shadowStroke", frame.shadowStroke);
	s.read("stroke", frame.stroke);
	s.read("trim", frame.trim);
}

inline void readGem(const Section& s, UiGemStyle& gem)
{
	s.read("visible", gem.visible);
	s.read("showCorners", gem.showCorners);
	s.read("showAccent", gem.showAccent);
	s.read("border", gem.border);
	s.read("stroke", gem.stroke);
	s.read("highlight", gem.highlight);
	s.read("highlightScale", gem.highlightScale);
	s.read("highlightLift", gem.highlightLift);
	s.read("accent", gem.accent);
}
}
