#pragma once
#include "BattleSkills.hpp"
#include <algorithm>
#include <functional>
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

enum class HitLabel { None, Critical, Miss, Immune, Survived, Status, Resisted, Heal, ItemHp, ItemMp };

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
	float defeatProgress = -1.f; // 0..1 during the enemy's configured effect.
	int hp = 0;
	int mp = 0;
	bool infiniteHp = false;
	bool visible = true;
	bool dashing = false;
	int popup = 0;
	HitLabel hitLabel = HitLabel::None;
	std::string statusTag;
	BattleEvent::StatusResult statusResult = BattleEvent::StatusResult::None;
	float popupRise = 0.f;
};

// Combat and field recovery share cue ordering, phase offsets and duplicate suppression.
class ActionSounds
{
public:
	static constexpr float itemSeconds = 0.65f;
	void clear() { cues_.clear(); }
	bool empty() const { return cues_.empty(); }
	bool finished(float elapsed) const { return cues_.empty() || cues_.back().time <= elapsed; }
	void add(const std::optional<BattleSound>& sound, float start, float duration);
	void item(const BattleSounds& bank, const std::string& id, float start);
	void skill(const BattleSounds& bank, const std::string& id, const AttackMotion& motion,
		float start, float impact, float recovery, bool landed);
	void play(float previous, float elapsed, const std::function<void(const BattleSound&)>& play) const;

private:
	struct TimedSound { float time; BattleSound sound; };
	std::vector<TimedSound> cues_;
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
	float prepareAction(const BattleSession& session, const CommandResult& action, const BattleSounds& sounds = battleSounds());
	void playSounds(float previous, float elapsed, const std::function<void(const BattleSound&)>& play) const
	{
		sounds_.play(previous,elapsed,play);
	}
	void showAction(float elapsed);
	void clear();

	float castLead() const noexcept { return hits_.empty() ? 0.f : hits_.front().castLead; }
	const std::vector<BattleUnitId>& secondaryImpacts() const noexcept { return secondaryImpacts_; }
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
		const char* attackPose;
		bool hurtSprite;
		float defeatDuration;
		bool dissolve;
		bool collapse;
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
		float hitStop = 0.f;
		bool basicAttack = false;
		float castRelease = -1.f; // Contact in clip seconds.
		float castLead = 0.f; // Posing before the skill's cast effect starts.

		bool basicMelee() const noexcept { return basicAttack && motion.mode == AttackMode::Melee; }
	};

	void syncFromSession(const BattleSession& session);
	void validateAndInitUnit(const BattleUnit& unit);
	BattleUnitVisualState* mutableVisual(BattleUnitId unitId) noexcept;

	BattleCharacterAssets& assets_;
	std::vector<BattleUnitVisualState> visuals_;
	std::vector<BattleUnitId> secondaryImpacts_;
	std::vector<HitCue> hits_;
	ActionSounds sounds_;
	void scheduleSounds(const BattleSession& session, const CommandResult& action, const BattleSounds& sounds);
	std::optional<AttackPlayback> effect_;
	float idleElapsed_ = 0.f;
};
}
