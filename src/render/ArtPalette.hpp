#pragma once
#include <SFML/Graphics/Image.hpp>
#include <SFML/Graphics/Texture.hpp>
#include <filesystem>

namespace maptool
{
// Optional resource palettes are resolved once per texture, before filtering or animation.
sf::Image artImage(const std::filesystem::path& path);
bool loadArtTexture(sf::Texture& texture, const std::filesystem::path& path);
}
