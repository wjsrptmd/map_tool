#pragma once
#include "BattleTypes.hpp"
#include <string>
#include <vector>

namespace maptool
{
class BattleCharacterAssets;
class BattleSession;

struct BattleUnitVisualState
{
	BattleUnitId unitId = 0;
	std::string pose = "battle_idle";
	std::string direction = "down";
	float elapsed = 0.f;
	float visualX = 0.f;
	float visualY = 0.f;
	float elevation = 0.f;
	float alpha = 255.f;
	bool visible = true;
};

// Per-unit screen state. Semantic battle_idle checks go through BattleCharacterAssets.
class BattlePresentation
{
public:
	explicit BattlePresentation(BattleCharacterAssets& assets);

	void begin(const BattleSession& session);
	void update(float deltaSeconds, const BattleSession& session);
	void showMovement(const BattleSession& session, BattleUnitId unit, const std::vector<Cell>& path, float progress);
	void showAction(const BattleSession& session, const CommandResult& action, float elapsed);
	void clear();

	const BattleUnitVisualState* visual(BattleUnitId unitId) const noexcept;
	const std::vector<BattleUnitVisualState>& visuals() const noexcept { return visuals_; }

private:
	void syncFromSession(const BattleSession& session);
	void validateAndInitUnit(const BattleUnit& unit);
	BattleUnitVisualState* mutableVisual(BattleUnitId unitId) noexcept;

	BattleCharacterAssets& assets_;
	std::vector<BattleUnitVisualState> visuals_;
};
}
