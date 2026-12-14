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
	float offsetX = 0.f;
	float offsetY = 0.f;
	float alpha = 255.f;
	int hp = 0;
	bool visible = true;
};

// Per-unit screen state. Semantic battle_idle checks go through BattleCharacterAssets.
class BattlePresentation
{
public:
	explicit BattlePresentation(BattleCharacterAssets& assets);

	void begin(const BattleSession& session);
	void update(float deltaSeconds, const BattleSession& session);
	void showMovement(const BattleSession& session, BattleUnitId unit, const std::vector<Cell>& path, float progress, float elapsed);
	float prepareAction(const BattleSession& session, const CommandResult& action);
	void showAction(float elapsed);
	void clear();

	const BattleUnitVisualState* visual(BattleUnitId unitId) const noexcept;
	const std::vector<BattleUnitVisualState>& visuals() const noexcept { return visuals_; }

private:
	struct HitCue
	{
		BattleUnitId source;
		BattleUnitId target;
		int damage;
		Cell direction;
		bool attackSprite;
		bool hurtSprite;
		bool defeated;
		float start;
		float impact;
		float attackEnd;
		float hurtEnd;
	};

	void syncFromSession(const BattleSession& session);
	void validateAndInitUnit(const BattleUnit& unit);
	BattleUnitVisualState* mutableVisual(BattleUnitId unitId) noexcept;

	BattleCharacterAssets& assets_;
	std::vector<BattleUnitVisualState> visuals_;
	std::vector<HitCue> hits_;
	float idleElapsed_ = 0.f;
};
}
