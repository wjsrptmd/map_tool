#pragma once
#include <filesystem>
#include <map>
#include <string>
#include <vector>

namespace maptool
{
class BattleTileCatalog
{
public:
	explicit BattleTileCatalog(const std::string& catalogId);

	const std::string& id() const noexcept { return id_; }
	bool contains(const std::string& tileId) const;
	const std::filesystem::path& image(const std::string& tileId) const;

	// Copies paths for the tile ids actually used by a battle map.
	std::map<std::string, std::filesystem::path> imagesFor(
		const std::vector<std::vector<std::string>>& tiles,
		const std::string& where) const;

private:
	std::string id_;
	std::map<std::string, std::filesystem::path> images_;
};
}
