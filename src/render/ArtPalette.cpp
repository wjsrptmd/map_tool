#include "ArtPalette.hpp"
#include "../model/Character.hpp"
#include "../model/MapFile.hpp"
#include <nlohmann/json.hpp>
#include <algorithm>
#include <array>
#include <cmath>
#include <fstream>
#include <map>
#include <stdexcept>
#include <vector>

namespace maptool
{
namespace
{
using json = nlohmann::json;
using Path = std::filesystem::path;

sf::Color blend(sf::Color a, sf::Color b, float weight)
{
	const auto channel = [weight](int x, int y) { return static_cast<std::uint8_t>(std::lround(x + weight * (y - x))); };
	return {channel(a.r,b.r), channel(a.g,b.g), channel(a.b,b.b), a.a};
}

struct Ramp
{
	int from, to, chroma;
	bool erase;
	std::array<sf::Color, 256> colors;

	explicit Ramp(const json& data)
	{
		const auto hue = data.at("hue").get<std::array<int,2>>();
		from = hue[0];
		to = hue[1];
		chroma = data.value("chroma", 24);
		if (from < 0 || to > 360 || from >= to || chroma < 1 || chroma > 255)
			throw std::runtime_error("invalid hue interval or chroma");
		erase = data.value("erase", false);
		if (erase)
		{
			if (data.contains("stops")) throw std::runtime_error("erase and palette stops are mutually exclusive");
			return;
		}
		int previous = -1;
		for (const auto& row : data.at("stops"))
		{
			const auto rgb = row.get<std::array<int,4>>();
			const int index = rgb[0];
			if ((previous < 0 && index != 0) || index <= previous ||
				std::any_of(rgb.begin(),rgb.end(),[](int n) { return n < 0 || n > 255; }))
				throw std::runtime_error("expected ordered [lightness, red, green, blue] stops from 0 to 255");
			colors[index] = sf::Color(std::uint8_t(rgb[1]), std::uint8_t(rgb[2]), std::uint8_t(rgb[3]));
			for (int i = previous + 1; i < index; ++i)
				colors[i] = blend(colors[previous],colors[index],float(i-previous)/(index-previous));
			previous = index;
		}
		if (previous != 255) throw std::runtime_error("missing final palette stop");
	}

	sf::Color sample(sf::Color source) const
	{
		const int r = source.r, g = source.g, b = source.b;
		const auto [low,high] = std::minmax({r,g,b});
		const int range = high - low;
		if (!range || !source.a) return source;
		float hue = high == r ? 60.f * (g-b)/range : high == g ?
			120.f + 60.f * (b-r)/range : 240.f + 60.f * (r-g)/range;
		if (hue < 0.f) hue += 360.f;
		if (hue < from || hue > to) return source;
		// Soften the selection near grey and at the edges of the hue range.
		const float strength = std::min({1.f, float(range)/chroma, (hue-from)/5.f, (to-hue)/5.f});
		if (erase)
		{
			source.a = static_cast<std::uint8_t>(std::lround(source.a * (1.f - strength)));
			return source;
		}
		return blend(source, colors[(low+high)/2], strength);
	}
};

struct Region
{
	const Ramp* ramp;
	std::vector<sf::Vector2f> polygon;
};

struct Material
{
	int frameWidth = 0;
	std::vector<Region> regions;
	Path colorLayer;

	void apply(sf::Image& image) const
	{
		if (!regions.empty()) applyRamps(image);
		if (colorLayer.empty()) return;

		// A registered layer can follow moving parts across frames. Its alpha
		// controls the tint only; coverage always comes from the sprite.
		const sf::Image layer(colorLayer);
		const auto size = image.getSize();
		if (layer.getSize() != size)
			throw std::runtime_error("palette layer size mismatch: " + colorLayer.generic_string());
		const auto* pixel = layer.getPixelsPtr();
		for (unsigned y = 0; y < size.y; ++y)
			for (unsigned x = 0; x < size.x; ++x, pixel += 4)
			{
				if (pixel[3] == 0) continue;
				const auto base = image.getPixel({x,y});
				if (base.a)
					image.setPixel({x,y},blend(base,{pixel[0],pixel[1],pixel[2]},pixel[3]/255.f));
			}
	}

	void applyRamps(sf::Image& image) const
	{
		const auto size = sf::Vector2i(image.getSize());
		const int width = frameWidth ? frameWidth : size.x;
		if (size.x % width) throw std::runtime_error("palette frameWidth does not divide sprite sheet");
		std::vector<const Ramp*> scanline(width);
		std::vector<float> edges;
		for (int y = 0; y < size.y; ++y)
		{
			std::fill(scanline.begin(), scanline.end(), nullptr);
			const float cy = (y+.5f)/size.y;
			// Rasterize the selection once per row, repeated for every frame in a strip.
			for (const auto& area : regions)
			{
				if (area.polygon.empty())
				{
					std::fill(scanline.begin(),scanline.end(),area.ramp);
					continue;
				}
				edges.clear();
				auto a = area.polygon.back();
				for (const auto b : area.polygon)
				{
					if ((a.y > cy) != (b.y > cy))
						edges.push_back(std::lerp(a.x,b.x,(cy-a.y)/(b.y-a.y)));
					a = b;
				}
				std::sort(edges.begin(),edges.end());
				const auto column = [width](float x) { return std::clamp(int(std::round(x*width)),0,width); };
				for (std::size_t i = 1; i < edges.size(); i += 2)
					std::fill(scanline.begin()+column(edges[i-1]),scanline.begin()+column(edges[i]),area.ramp);
			}
			for (int x = 0; x < size.x; ++x)
			{
				const auto* ramp = scanline[x%width];
				if (!ramp) continue;
				const auto before = image.getPixel({unsigned(x),unsigned(y)});
				const auto after = ramp->sample(before);
				if (before != after) image.setPixel({unsigned(x),unsigned(y)},after);
			}
		}
	}
};

Path palettePath(const Path& root, const std::string& name)
{
	const Path path(std::u8string(name.begin(),name.end()));
	if (path.empty() || path.has_root_path() || std::find(path.begin(),path.end(),"..") != path.end())
		throw std::runtime_error("invalid palette path " + name);
	return (root/path).lexically_normal();
}

struct Palettes
{
	std::map<std::string,Ramp> ramps;
	std::map<Path,Material> materials;

	Palettes()
	{
		const auto root = projectDirectory();
		const auto file = root / "config/art_palettes.json";
		if (!std::filesystem::exists(file)) return;
		try
		{
			const auto data = json::parse(std::ifstream(file));
			if (data.at("version") != 1) throw std::runtime_error("unsupported version");
			for (const auto& [id,row] : data.at("ramps").items()) ramps.try_emplace(id,row);
			for (const auto& row : data.at("textures"))
			{
				Material material;
				material.frameWidth = row.value("frameWidth",0);
				const auto grid = row.at("grid").get<std::array<int,2>>();
				if (material.frameWidth < 0 || grid[0] <= 0 || grid[1] <= 0)
					throw std::runtime_error("invalid frameWidth or grid");
				for (const auto& item : row.at("regions"))
				{
					const auto name = item.at("ramp").get<std::string>();
					if (!ramps.contains(name)) throw std::runtime_error("unknown ramp " + name);
					Region area{&ramps.at(name),{}};
					if (item.contains("polygon"))
					{
						const auto p = item.at("polygon").get<std::vector<int>>();
						if (p.size() < 6 || p.size()%2) throw std::runtime_error("invalid polygon");
						for (std::size_t i = 0; i < p.size(); i += 2)
						{
							if (p[i]<0 || p[i]>grid[0] || p[i+1]<0 || p[i+1]>grid[1])
								throw std::runtime_error("point outside palette grid");
							area.polygon.push_back({float(p[i])/grid[0],float(p[i+1])/grid[1]});
						}
					}
					material.regions.push_back(std::move(area));
				}
				for (const auto& entry : row.at("files"))
				{
					const auto& name = entry.get_ref<const std::string&>();
					if (!materials.emplace(palettePath(root,name),material).second)
						throw std::runtime_error("duplicate texture " + name);
				}
			}
			if (data.contains("colorLayers"))
			{
				const auto& layers = data.at("colorLayers");
				if (!layers.is_object()) throw std::runtime_error("expected a texture to color layer mapping");
				for (const auto& [name,entry] : layers.items())
				{
					auto& layer = materials[palettePath(root,name)].colorLayer;
					if (!layer.empty()) throw std::runtime_error("duplicate palette layer for " + name);
					layer = palettePath(root,entry.get_ref<const std::string&>());
				}
			}
		}
		catch (const std::exception& error) { throw std::runtime_error(file.generic_string() + ": " + error.what()); }
	}
};

const Material* materialFor(const Path& path)
{
	static const Palettes pack;
	const auto it = pack.materials.find(path.lexically_normal());
	return it == pack.materials.end() ? nullptr : &it->second;
}
}

sf::Image artImage(const Path& path)
{
	sf::Image image(path);
	if (const auto* material = materialFor(path)) material->apply(image);
	return image;
}

sf::Image characterImage(const Path& path, const std::vector<EquipmentLayer>& layers)
{
	auto image = artImage(path);
	for (const auto& layer : layers)
	{
		const auto& file = layer.image;
		if (layer.tint)
		{
			Material tint;
			tint.colorLayer = file;
			tint.apply(image);
			continue;
		}
		sf::Image overlay;
		if (!overlay.loadFromFile(file) || overlay.getSize() != image.getSize()
			|| !image.copy(overlay, {0, 0}, {}, true))
			throw std::runtime_error("invalid equipment layer " + file.generic_string() + " for " + path.generic_string());
	}
	return image;
}

bool loadArtTexture(sf::Texture& texture, const Path& path)
{
	const auto* material = materialFor(path);
	if (!material) return texture.loadFromFile(path);
	sf::Image image;
	if (!image.loadFromFile(path)) return false;
	material->apply(image);
	return texture.loadFromImage(image);
}
}
