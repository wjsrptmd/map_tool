#pragma once
#include "BattleMapDefinition.hpp"
#include <cstdint>
#include <map>
#include <string>
#include <vector>

namespace maptool
{
class BattleMapPool
{
public:
	explicit BattleMapPool(const std::filesystem::path& index = "map_pool.json");

	BattleMapSelection pick(
		const std::string& poolId,
		const std::vector<std::string>& requiredTags,
		std::uint64_t encounterSeed) const;

	BattleMapSelection pickDefault(std::uint64_t encounterSeed) const;
	BattleMapSelection pickArena(const std::string& id, std::uint64_t encounterSeed) const;
	const BattleMapDefinition& map(const std::string& id) const;
	const std::string& defaultPool() const noexcept { return defaultPool_; }

	// Loads real resources and checks seed stability. Throws on failure.
	static void runSelfTests(const std::string& lead, const std::string& opponent);

private:
	struct MapEntry
	{
		std::string path;
		std::vector<std::string> tags;
		std::shared_ptr<const BattleMapDefinition> definition;
	};

	std::string defaultPool_;
	std::map<std::string, std::vector<std::string>> pools_;
	std::map<std::string, MapEntry> maps_;
};
}
