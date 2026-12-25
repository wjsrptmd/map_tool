#pragma once
#include "BattleSkills.hpp"
#include <algorithm>
#include <string>
#include <vector>

namespace maptool
{
class BattleCharacterAssets;
class BattleSession;

struct AttackPlayback
{
	AttackMotion motion;
	BattleUnitId source;
	BattleUnitId target;
	EffectPhase phase;
	float progress; // 0..1 within this phase.
};

enum class HitLabel { None, Critical, Miss, Immune, Survived, Status, Resisted };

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
	float squash = 0.f;
	float alpha = 255.f;
	int hp = 0;
	bool infiniteHp = false;
	bool visible = true;
	bool dashing = false;
	int popup = 0;
	HitLabel hitLabel = HitLabel::None;
	std::string statusTag;
	BattleEvent::StatusResult statusResult = BattleEvent::StatusResult::None;
	float popupRise = 0.f;
};

// Per-unit screen state. Semantic battle_idle checks go through BattleCharacterAssets.
class BattlePresentation
{
public:
	explicit BattlePresentation(BattleCharacterAssets& assets);

	void begin(const BattleSession& session);
	void update(float deltaSeconds, const BattleSession& session);
	// Returns seconds remaining until every visible unit is ready.
	float showEntry(const BattleSession& session, float elapsed);
	void showMovement(const BattleSession& session, BattleUnitId unit, const std::vector<Cell>& path, float progress, float elapsed);
	float prepareAction(const BattleSession& session, const CommandResult& action);
	void showAction(float elapsed);
	void clear();

	const std::optional<AttackPlayback>& effect() const noexcept { return effect_; }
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
		AttackMotion motion;
		bool secondary;
		bool healing;
		bool dash;
		HitLabel label;
		std::string statusTag;
		BattleEvent::StatusResult statusResult;
	};

	void syncFromSession(const BattleSession& session);
	void validateAndInitUnit(const BattleUnit& unit);
	BattleUnitVisualState* mutableVisual(BattleUnitId unitId) noexcept;

	BattleCharacterAssets& assets_;
	std::vector<BattleUnitVisualState> visuals_;
	std::vector<HitCue> hits_;
	std::optional<AttackPlayback> effect_;
	float idleElapsed_ = 0.f;
};
}
