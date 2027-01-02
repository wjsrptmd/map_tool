#pragma once
#include <SFML/Graphics/Image.hpp>
#include <SFML/Graphics/Texture.hpp>
#include <filesystem>
#include <vector>

namespace maptool
{
struct EquipmentLayer;
// Optional resource palettes are resolved once per texture, before filtering or animation.
sf::Image artImage(const std::filesystem::path& path);
sf::Image characterImage(const std::filesystem::path& path, const std::vector<EquipmentLayer>& layers);
bool loadArtTexture(sf::Texture& texture, const std::filesystem::path& path);
}
