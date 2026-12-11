#include "BattleTileCatalog.hpp"
#include "../model/MapFile.hpp"
#include "../util/Log.hpp"
#include <nlohmann/json.hpp>
#include <algorithm>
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
	const auto tilesRoot = projectDirectory() / "tiles";
	std::error_code error;
	if (!std::filesystem::is_directory(tilesRoot, error))
		maptool::fail("tiles not found: " + tilesRoot.generic_string());
	std::vector<std::filesystem::path> folders;
	for (const auto& entry : std::filesystem::directory_iterator(tilesRoot))
	{
		if (!entry.is_directory())
			maptool::fail(tilesRoot.generic_string() + " contains " + entry.path().filename().generic_string());
		const auto id = entry.path().filename().generic_string();
		if (!isTileId(id)) maptool::fail(id + " is not a numeric tile id");
		folders.push_back(entry.path());
	}
	std::sort(folders.begin(), folders.end());
	for (const auto& folder : folders)
	{
		const auto folderId = folder.filename().generic_string();
		const auto file = folder / "info.json";
		std::ifstream in(file);
		if (!in) maptool::fail("failed to open " + file.generic_string());
		nlohmann::json root;
		try { root = nlohmann::json::parse(in); }
		catch (const std::exception& error)
		{
			maptool::fail(file.generic_string() + ": " + error.what());
		}
		if (!root.is_object() || !root.contains("id") || !root["id"].is_string())
			maptool::fail(file.generic_string() + " needs id");
		const auto id = root["id"].get<std::string>();
		if (id != folderId) maptool::fail(file.generic_string() + " id does not match its folder");
		if (images_.contains(id)) maptool::fail(file.generic_string() + " repeats tile " + id);
		if (!root.contains("image") || !root["image"].is_string() || root["image"].get<std::string>().empty())
			maptool::fail(file.generic_string() + " needs image");
		images_.emplace(id, fileInside(folder, folder, root["image"].get<std::string>(), file.generic_string() + " image"));
	}
	if (images_.empty()) maptool::fail(tilesRoot.generic_string() + " has no tiles");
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
