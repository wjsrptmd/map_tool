#include "BattleTileCatalog.hpp"
#include "../model/MapFile.hpp"
#include "../util/Log.hpp"
#include <nlohmann/json.hpp>
#include <fstream>
#include <system_error>

namespace maptool
{
namespace
{
bool isTileId(const std::string& id)
{
	if (id.empty()) return false;
	for (const unsigned char c : id)
		if (c < '0' || c > '9') return false;
	return true;
}

std::filesystem::path fileInside(const std::filesystem::path& root, const std::filesystem::path& base, const std::string& text, const std::string& where)
{
	const std::filesystem::path relative(text);
	if (relative.empty() || relative.is_absolute())
		maptool::fail(where + " path must stay inside " + root.generic_string());
	const auto combined = base / relative;
	std::error_code error;
	if (!std::filesystem::is_regular_file(combined, error))
		maptool::fail(where + " file not found: " + combined.generic_string());
	error.clear();
	const auto full = std::filesystem::weakly_canonical(combined, error);
	if (error) maptool::fail(where + " file not found: " + combined.generic_string());
	error.clear();
	const auto rootPath = std::filesystem::weakly_canonical(root, error);
	if (error) maptool::fail(where + " root not found: " + root.generic_string());
	const auto fullText = full.generic_string();
	const auto rootText = rootPath.generic_string();
	if (fullText.size() < rootText.size() || fullText.compare(0, rootText.size(), rootText) != 0
		|| (fullText.size() > rootText.size() && fullText[rootText.size()] != '/'))
		maptool::fail(where + " path escapes " + rootText + ": " + fullText);
	return full;
}
}

BattleTileCatalog::BattleTileCatalog(const std::string& catalogId)
	: id_(catalogId)
{
	if (catalogId != "field")
		maptool::fail("unknown battle tileCatalog " + catalogId);
	const auto mapsRoot = projectDirectory() / "maps";
	const auto file = mapsRoot / "map_info.json";
	std::ifstream in(file);
	if (!in) maptool::fail("failed to open " + file.generic_string());
	nlohmann::json root;
	try { root = nlohmann::json::parse(in); }
	catch (const std::exception& error)
	{
		maptool::fail(file.generic_string() + ": " + error.what());
	}
	if (!root.is_object() || !root.contains("tiles") || !root["tiles"].is_array())
		maptool::fail(file.generic_string() + " needs tiles array");
	for (std::size_t index = 0; index < root["tiles"].size(); ++index)
	{
		const auto& value = root["tiles"][index];
		const auto where = file.generic_string() + " tiles[" + std::to_string(index) + "]";
		if (!value.is_object()) maptool::fail(where + " needs an object");
		if (!value.contains("id") || !value["id"].is_string()) maptool::fail(where + " needs id");
		const auto id = value["id"].get<std::string>();
		if (!isTileId(id)) maptool::fail(where + " id is not a numeric tile id");
		if (images_.contains(id)) maptool::fail(where + " repeats tile " + id);
		if (!value.contains("image") || !value["image"].is_string())
			maptool::fail(where + " needs image");
		const auto image = value["image"].get<std::string>();
		if (image.empty()) maptool::fail(where + " has an empty image");
		images_.emplace(id, fileInside(mapsRoot, mapsRoot, image, where + " image"));
	}
	if (images_.empty()) maptool::fail(file.generic_string() + " has no tiles");
	Log::info("battle tile catalog " + catalogId + " tiles " + std::to_string(images_.size()));
}

bool BattleTileCatalog::contains(const std::string& tileId) const
{
	return images_.contains(tileId);
}

const std::filesystem::path& BattleTileCatalog::image(const std::string& tileId) const
{
	const auto found = images_.find(tileId);
	if (found == images_.end()) maptool::fail("unknown battle tile " + tileId);
	return found->second;
}

std::map<std::string, std::filesystem::path> BattleTileCatalog::imagesFor(
	const std::vector<std::vector<std::string>>& tiles,
	const std::string& where) const
{
	std::map<std::string, std::filesystem::path> used;
	for (std::size_t y = 0; y < tiles.size(); ++y)
	{
		for (std::size_t x = 0; x < tiles[y].size(); ++x)
		{
			const auto& id = tiles[y][x];
			if (id.empty())
				maptool::fail(where + " tiles[" + std::to_string(y) + "][" + std::to_string(x) + "] is empty");
			const auto found = images_.find(id);
			if (found == images_.end())
				maptool::fail(where + " tiles[" + std::to_string(y) + "][" + std::to_string(x) + "] unknown tile " + id);
			used.emplace(id, found->second);
		}
	}
	return used;
}
}
