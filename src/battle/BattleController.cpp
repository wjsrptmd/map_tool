#include "BattleController.hpp"
#include "BattleCharacterAssets.hpp"
#include "BattleSkills.hpp"
#include "BattleResolver.hpp"
#include "BattleRules.hpp"
#include "SkillNames.hpp"
#include "../model/Localization.hpp"
#include "../util/Log.hpp"
#include <algorithm>
#include <cmath>


namespace maptool
{
namespace
{
constexpr float kEnemyThinkSeconds = 0.25f;
constexpr float kMoveTilesPerSecond = 7.f;
constexpr float kExpCountSpeed = 0.8f;
}

BattleController::BattleController(BattleCharacterAssets& assets)
	: assets_(assets)
	, presentation_(assets)
{
}

void BattleController::beginSession(BattleSession session)
{
	opening_ = {};
	openingCue_ = OpeningCue::None;
	castingOpening_ = false;
	lastAction_.reset();
	campaign_.reset();
	loot_ = {};
	rewards_.clear();
	rewardTime_ = rewardEnd_ = 0.f;
	session_ = std::move(session);
	session_.beginBattle();
	active_ = true;
	outcome_ = Outcome::None;
	clearSelection();
	pendingSession_.reset();
	movingUnit_.reset();
	animationElapsed_ = 0.f;
	showingDefend_ = false;
	const auto* actor = session_.unit(session_.activeId());
	cursor_ = actor ? actor->cell : Cell{};
	focus_ = cursor_;
	presentation_.begin(session_);
	updateEntry(0.f);
}

void BattleController::updateEntry(float deltaSeconds)
{
	const float previous = animationElapsed_;
	animationElapsed_ += deltaSeconds;
	entryRemaining_ = presentation_.showEntry(session_, animationElapsed_);
	presentation_.playSounds(previous, animationElapsed_, playSound_);
	if (entryRemaining_ > 0.f)
	{
		inputState_ = BattleInputState::Animating;
		return;
	}
	if (session_.phase() == BattlePhase::EnemyPhase)
	{
		inputState_ = BattleInputState::EnemyThinking;
		enemyThinkTimer_ = kEnemyThinkSeconds;
		return;
	}
	inputState_ = BattleInputState::FreeCursor;
	if (!opening_.skill.empty()) onInteract();
}

void BattleController::setOpening(const BattleOpening& opening)
{
	if (opening.skill.empty()) return;
	if (session_.tactics().teamTurns)
		for (const auto& u : session_.units())
			if (u.team == Team::Player && u.actorDefinitionId == opening.actor && session_.selectAlly(u.id))
			{
				cursor_ = focus_ = u.cell;
				break;
			}
	const auto* actor = session_.unit(session_.activeId());
	if (!actor || actor->team != Team::Player || actor->actorDefinitionId != opening.actor
		|| std::find(actor->skills.begin(), actor->skills.end(), opening.skill) == actor->skills.end()
		|| session_.skillTargets(actor->id, opening.skill).empty())
		maptool::fail("unplayable opening on " + session_.mapId());
	opening_ = opening;
	for (const auto& unit : session_.units())
	{
		const BattleUnit* closest = nullptr;
		for (const auto& other : session_.units())
		{
			if (unit.team == other.team || other.turnState == UnitTurnState::Defeated) continue;
			if (!closest || manhattan(other.cell, unit.cell) < manhattan(closest->cell, unit.cell)) closest = &other;
		}
		if (closest) session_.unit(unit.id)->direction = battleDirection(closest->cell - unit.cell);
	}
	// A guided opening can change the initial facing and thus the entry clip.
	updateEntry(0.f);
}

OpeningCue BattleController::takeOpeningCue() noexcept
{
	const auto cue = openingCue_;
	openingCue_ = OpeningCue::None;
	return cue;
}

std::uint64_t BattleController::nextEncounterSeed()
{
	++encounterCounter_;
	const std::uint64_t mixed = seedRng_() ^ (encounterCounter_ * 0x9e3779b97f4a7c15ULL);
	return mixed == 0 ? 1 : mixed;
}

void BattleController::startTraining(std::shared_ptr<const BattleMapDefinition> map, BattleSession session)
{
	fieldOrigin_.reset();
	encounterEnemyInstanceIds_.clear();
	selectedMap_ = std::move(map);
	beginSession(std::move(session));
}

bool BattleController::replayTrainingAction()
{
	if (!lastAction_ || inputState_ == BattleInputState::Animating) return false;
	// Replay from the exact board before the command, including movement, MP and facing.
	const auto saved = *lastAction_;
	beginSession(saved.before);
	entryRemaining_ = 0.f;
	presentation_.update(0.f, session_);
	executeAction(saved.command);
	return true;
}

void BattleController::startEncounter(
	const std::vector<BattleParticipant>& allies,
	const std::vector<BattleParticipant>& enemies)
{
	startEncounterWithSeed(allies, enemies, nextEncounterSeed());
}

void BattleController::startEncounterWithSeed(
	const std::vector<BattleParticipant>& allies,
	const std::vector<BattleParticipant>& enemies,
	std::uint64_t encounterSeed, const std::string& arena,
	std::shared_ptr<const BattleMapDefinition> fieldMap)
{
	if (allies.empty()) maptool::fail("battle encounter needs at least one ally");
	if (enemies.empty()) maptool::fail("battle encounter needs at least one enemy");
	fieldOrigin_.reset();

	if (!mapPool_) mapPool_.emplace();
	const BattleMapSelection selection = arena.empty() ? mapPool_->pickDefault(encounterSeed)
		: mapPool_->pickArena(arena, encounterSeed);
	// A scripted encounter can inherit the live field without changing its story seed or rules.
	if (fieldMap)
	{
		if (!fieldMap->fieldMovement || fieldMap->playerSpawns.size() != allies.size()
			|| fieldMap->enemySpawns.size() != enemies.size())
			maptool::fail("story field positions do not match the participants");
		fieldOrigin_ = fieldMap->cliffSampleOrigin;
	}
	selectedMap_ = fieldMap ? std::move(fieldMap) : selection.definition;
	if (allies.size() > selectedMap_->playerSpawns.size())
		maptool::fail("party size " + std::to_string(allies.size())
			+ " exceeds player spawns on " + selectedMap_->id);
	std::vector<BattleParticipant> cappedEnemies = enemies;
	if (cappedEnemies.size() > selectedMap_->enemySpawns.size())
		cappedEnemies.resize(selectedMap_->enemySpawns.size());
	encounterEnemyInstanceIds_.clear();
	for (const auto& enemy : cappedEnemies)
		if (!enemy.instanceId.empty())
			encounterEnemyInstanceIds_.push_back(enemy.instanceId);

	encounterSeed_ = selection.encounterSeed;
	mapSelectionSeed_ = selection.mapSelectionSeed;
	battleRandomSeed_ = selection.battleRandomSeed;
	Log::info("battle map " + selectedMap_->id
		+ " seed " + std::to_string(encounterSeed_)
		+ " board " + std::to_string(selectedMap_->width) + "x" + std::to_string(selectedMap_->height)
		+ " allies " + std::to_string(allies.size())
		+ " enemies " + std::to_string(cappedEnemies.size()));
	beginSession(BattleSession::makeEncounter(allies, cappedEnemies, *selectedMap_, battleRandomSeed_));
}

void BattleController::startFieldEncounter(
	const std::vector<BattleParticipant>& allies,
	const std::vector<BattleParticipant>& enemies,
	BattleMapDefinition definition,
	Cell fieldOrigin,
	Cell allyCell,
	Cell enemyCell)
{
	if (allies.empty()) maptool::fail("battle encounter needs at least one ally");
	if (enemies.empty()) maptool::fail("battle encounter needs at least one enemy");
	if (static_cast<int>(allies.size()) != static_cast<int>(definition.playerSpawns.size())
		|| static_cast<int>(enemies.size()) != static_cast<int>(definition.enemySpawns.size()))
		maptool::fail("field battle spawns do not match the participants");

	selectedMap_ = std::make_shared<const BattleMapDefinition>(std::move(definition));
	fieldOrigin_ = fieldOrigin;
	encounterEnemyInstanceIds_.clear();
	for (const auto& enemy : enemies)
		if (!enemy.instanceId.empty())
			encounterEnemyInstanceIds_.push_back(enemy.instanceId);
	encounterSeed_ = nextEncounterSeed();
	mapSelectionSeed_ = 0;
	battleRandomSeed_ = encounterSeed_;
	Log::info("field battle origin " + std::to_string(fieldOrigin.x) + "," + std::to_string(fieldOrigin.y)
		+ " board " + std::to_string(selectedMap_->width) + "x" + std::to_string(selectedMap_->height)
		+ " allies " + std::to_string(allies.size())
		+ " enemies " + std::to_string(enemies.size()));
	BattleSession session = BattleSession::makeEncounter(allies, enemies, *selectedMap_, battleRandomSeed_);
	const bool horizontal = allyCell.y == enemyCell.y;
	const std::string allyFacing = horizontal
		? (allyCell.x < enemyCell.x ? "right" : "left")
		: (allyCell.y < enemyCell.y ? "down" : "up");
	const std::string enemyFacing = horizontal
		? (allyCell.x < enemyCell.x ? "left" : "right")
		: (allyCell.y < enemyCell.y ? "up" : "down");
	for (const auto& unit : session.units())
	{
		if (BattleUnit* body = session.unit(unit.id))
			body->direction = unit.team == Team::Player ? allyFacing : enemyFacing;
	}
	beginSession(std::move(session));
}

const BattleMapDefinition& BattleController::mapDefinition() const
{
	if (!selectedMap_) maptool::fail("battle map definition is not selected");
	return *selectedMap_;
}

void BattleController::leave()
{
	active_ = false;
	entryRemaining_ = 0.f;
	inputState_ = BattleInputState::BattleEnded;
	pendingSession_.reset();
	movingUnit_.reset();
	movementPath_.clear();
	presentation_.clear();
}

bool BattleController::isPlayerTurn() const noexcept
{
	return session_.phase() == BattlePhase::PlayerPhase;
}

const BattleUnit* BattleController::selectedUnit() const
{
	return selected_ ? session_.unit(*selected_) : nullptr;
}

const BattleSession::Supply* BattleController::targetingItem() const
{
	const auto& stock = session_.supplies();
	return inputState_ == BattleInputState::ChoosingTarget && menuAction_ == BattleMenuAction::Item
		&& choiceIndex_ < stock.size() ? &stock[choiceIndex_] : nullptr;
}

const SkillDefinition* BattleController::targetingSkill() const
{
	const auto* actor = selectedUnit();
	if (!actor || inputState_ != BattleInputState::ChoosingTarget || targetingItem()) return nullptr;
	return session_.usableSkill(actor->id, commandSkill_.empty() ? actor->base.basicAttack : commandSkill_);
}

const BattleUnit* BattleController::targetUnit() const
{
	if (inputState_ == BattleInputState::ChoosingMove || inputState_ == BattleInputState::ChoosingFacing
		|| (inputState_ == BattleInputState::ChoosingTarget && attackTargetIds_.empty())) return nullptr;
	const auto id = session_.board().occupant(cursor_);
	if (!id || (id == selected_ && inputState_ != BattleInputState::ChoosingTarget)) return nullptr;
	const auto* target = session_.unit(*id);
	return target && target->turnState != UnitTurnState::Defeated ? target : nullptr;
}

bool BattleController::actionAvailable(BattleMenuAction action) const
{
	const auto* unit = selectedUnit();
	if (!unit) return false;
	if (!opening_.skill.empty()) return action == BattleMenuAction::Skill;
	if (action == BattleMenuAction::Item)
	{
		const auto& stock = session_.supplies();
		return unit->team == Team::Player && session_.phase() == BattlePhase::PlayerPhase
			&& unit->id == session_.activeId() && (unit->turnState == UnitTurnState::Ready || unit->turnState == UnitTurnState::Moved)
			&& std::any_of(stock.begin(),stock.end(),[](const auto& supply){ return supply.count>0; });
	}
	if (action == BattleMenuAction::Move) return unit->turnState == UnitTurnState::Ready && moveTiles_.reachable.size() > 1;
	if (action == BattleMenuAction::Attack) return session_.usableSkill(unit->id, unit->base.basicAttack) != nullptr;
	return action != BattleMenuAction::Skill || (!unit->skills.empty() && !unit->silenced());
}

bool BattleController::skillAvailable(const std::string& skillId) const
{
	const auto* unit = selectedUnit();
	if (!opening_.skill.empty() && opening_.skill != skillId) return false;
	// A usable skill can show its range even when there is no legal target to confirm.
	return unit && session_.usableSkill(unit->id, skillId) != nullptr;
}

std::vector<BattleUnitId> BattleController::elementTargets() const
{
	// The same ordering is used by the board markers, the HUD and the actual cast.
	if (!session_.tactics().useElements || !opening_.replacement.empty()) return {};
	const auto* skill = targetingSkill();
	const auto* target = targetUnit();
	if (!skill || !target || !session_.tactics().rules->elements.skills.contains(skill->id)
		|| std::find(attackTargetIds_.begin(), attackTargetIds_.end(), target->id) == attackTargetIds_.end()) return {};
	return session_.recipients(*selectedUnit(), *target, *skill);
}

std::vector<BattleUnitId> BattleController::statusTargets() const
{
	const auto* skill = targetingSkill();
	const auto* target = targetUnit();
	if (!skill || !target || !opening_.replacement.empty()
		|| std::find(attackTargetIds_.begin(), attackTargetIds_.end(), target->id) == attackTargetIds_.end()) return {};
	if (!skill->removesEffects() && !BattleResolver::status(session_.tactics(), *selectedUnit(), *target, *skill).enabled)
		return {};
	return session_.recipients(*selectedUnit(), *target, *skill);
}

std::set<std::pair<BattleUnitId, std::string>> BattleController::previewTraits() const
{
	std::set<std::pair<BattleUnitId, std::string>> active;
	const auto* skill = targetingSkill();
	const auto* target = targetUnit();
	if (!session_.tactics().rules || !skill || !target || !opening_.replacement.empty()
		|| std::find(attackTargetIds_.begin(), attackTargetIds_.end(), target->id) == attackTargetIds_.end()) return active;
	const auto& actor = *selectedUnit();
	const auto add = [&](BattleUnitId unit, const std::string& trait) {
		if (!trait.empty()) active.emplace(unit, trait);
	};
	const auto ids = session_.recipients(actor, *target, *skill);
	for (const auto id : ids)
	{
		const auto& recipient = *session_.unit(id);
		const int distance = manhattan(target->cell, recipient.cell);
		const auto status = BattleResolver::status(session_.tactics(), actor, recipient, *skill, distance);
		add(id, status.block);
		for (const auto& trait : status.casterTraits) add(actor.id, trait);
		for (const auto& trait : status.targetTraits) add(id, trait);
		if (skill->effect == SkillEffect::Heal)
		{
			std::vector<std::string> used;
			BattleResolver::healing(session_.tactics(), actor, recipient, *skill, &used);
			for (const auto& trait : used) add(actor.id, trait);
		}
		else if (skill->effect == SkillEffect::Strike || skill->effect == SkillEffect::Spell)
		{
			const auto hit = BattleResolver::forecast(session_.board(), session_.tactics(), actor, recipient, *skill, false, distance);
			for (const auto& trait : hit.attackTraits) add(actor.id, trait);
			for (const auto& trait : hit.defenseTraits) add(id, trait);
			if (hit.counterBp && hit.hitBp < 10000) add(actor.id, hit.evadeCounterSurvival);
			if (hit.normalBp())
			{
				add(id, hit.survival);
				if (hit.counterBp && (id == ids.front() || hit.canReply)) add(actor.id, hit.counterSurvival);
			}
			if (hit.criticalBp())
			{
				add(id, hit.criticalSurvival);
				if (hit.counterBp && (id == ids.front() || hit.canReply)) add(actor.id, hit.criticalCounterSurvival);
			}
		}
	}
	return active;
}

std::string BattleController::oddsText() const
{
	if (!session_.tactics().rules || !opening_.replacement.empty()) return {};
	const auto* skill = targetingSkill();
	const auto* target = targetUnit();
	if (!skill || !target || (skill->effect != SkillEffect::Strike && skill->effect != SkillEffect::Spell)
		|| std::find(attackTargetIds_.begin(), attackTargetIds_.end(), target->id) == attackTargetIds_.end()) return {};
	const auto& actor = *selectedUnit();
	const auto& recipient = *session_.unit(session_.recipients(actor, *target, *skill).front());
	const auto hit = BattleResolver::forecast(session_.board(), session_.tactics(), actor, recipient, *skill);
	if (hit.immune) return localizedText("battle.roll.immune");
	const auto percent = [](int bp) {
		std::string value = std::to_string(bp / 100);
		if (bp % 100) value += "." + std::to_string(bp / 10 % 10);
		if (bp % 10) value += std::to_string(bp % 10);
		return value + "%";
	};
	const auto field = [&](const char* key, int bp) {
		return localizedText(std::string("battle.roll.") + key) + " " + percent(bp);
	};
	return field("hit", hit.hitBp) + "   " + field("evade", 10000 - hit.hitBp)
		+ "   " + field("onHit", hit.criticalRateBp) + "   " + field("kill", hit.killBp)
		+ "   " + field("counter", hit.counterBp);
}

std::string BattleController::contextText() const
{
	if (!opening_.skill.empty() && inputState_ == BattleInputState::UnitCommand)
		return localizedText(opening_.hint);
	switch (inputState_)
	{
	case BattleInputState::UnitCommand:
		if (const auto* unit = selectedUnit(); unit && unit->turnState == UnitTurnState::Moved)
		{
			const auto* basic = findSkillDefinition(unit->base.basicAttack);
			if (basic && !basic->canAttackAfterMove)
				return localizedText("battle.hud.noAttackAfterMove");
		}
		return actionAvailable(BattleMenuAction::Move) ? localizedText("battle.hud.chooseMoveOrAction")
			: localizedText("battle.hud.chooseAction");
	case BattleInputState::ChoosingMove: return localizedText("battle.chooseMove");
	case BattleInputState::ChoosingSkill: return localizedText("battle.hud.chooseSkill");
	case BattleInputState::ChoosingItem: return localizedText("battle.hud.useItem");
	case BattleInputState::ChoosingFacing: return localizedText("battle.hud.face");
	case BattleInputState::ChoosingTarget:
	{
		if (attackTargetIds_.empty()) return localizedText("battle.hud.noAttackTarget");
		const auto* skill = targetingSkill();
		const auto* target = targetUnit();
		if (!skill || !target || std::find(attackTargetIds_.begin(), attackTargetIds_.end(), target->id) == attackTargetIds_.end())
			return localizedText("battle.hud.chooseTarget");
		const auto& actor = *selectedUnit();
		const auto cost = localizedText("ui.status.gauges.mp") + " " + std::to_string(skill->cost);
		// A scripted replacement is revealed only when the player commits.
		if (!opening_.replacement.empty())
			return skillDisplayName(skill->id) + " · " + cost + "  |  " + localizedText("battle.hud.chooseTarget");
		if (skill->effect == SkillEffect::Shield)
			return localizedText("battle.hud.shield") + " " + std::to_string(std::max(target->shield,
				BattleResolver::shield(session_.tactics(), actor, *skill))) + "  |  " + cost;
		if (skill->effect == SkillEffect::Heal)
			return localizedText("battle.hud.heal") + " +" + std::to_string(BattleResolver::healing(session_.tactics(), actor, *target, *skill)) + "  |  " + cost;
		if (skill->effect != SkillEffect::Strike && skill->effect != SkillEffect::Spell)
			return skillDisplayName(skill->id) + " · " + cost + "  |  " + localizedText("battle.hud.chooseTarget");
		const auto& recipient = *session_.unit(session_.recipients(actor, *target, *skill).front());
		const auto hit = BattleResolver::forecast(session_.board(), session_.tactics(), actor, recipient, *skill);
		std::string text;
		if (!commandSkill_.empty()) text = skillDisplayName(skill->id) + " · ";
		if (recipient.id != target->id) text += localizedText("battle.hud.tooltip.coverTitle") + " · ";
		if (hit.dash) text += localizedText("battle.hud.dash") + " · ";
		if (hit.flank) text += localizedText("battle.hud.flank") + " · ";
		if (hit.rear) text += localizedText("battle.hud.rear") + " · ";
		if (hit.highGround) text += localizedText("battle.hud.high") + " · ";
		text += localizedText("battle.hud.damage") + " " + std::to_string(hit.shownDamage());
		if (hit.criticalRateBp > 0 && hit.criticalRateBp < 10000 && hit.hitBp)
			text += " · " + localizedText("battle.roll.critical") + " " + std::to_string(hit.criticalDamage);
		if (skill->id == actor.base.basicAttack || hit.counterBp)
			text += "  |  " + localizedText("battle.hud.counter") + " " + (hit.shownCounter() ? std::to_string(hit.shownCounter()) : "–");
		if (skill->cost) text += "  |  " + cost;
		return text;
	}
	case BattleInputState::Animating:
		if (movingUnit_) return localizedText("battle.executingMove");
		if (showingDefend_)
			return localizedText("battle.hud.waiting");
		return localizedText("battle.hud.acting");
	case BattleInputState::EnemyThinking: return localizedText("battle.enemyThinking");
	case BattleInputState::BattleEnded: return localizedText(session_.tactics().training
		? "battle.training.restart" : "battle.hud.return");
	default: return localizedText(session_.tactics().teamTurns ? "battle.hud.chooseAlly" : "battle.hud.chooseUnit");
	}
}

void BattleController::clearSelection()
{
	selected_.reset();
	movementPath_.clear();
	moveTiles_ = {};
	attackTargetIds_.clear();
	menuAction_ = BattleMenuAction::Attack;
	choiceIndex_ = 0;
	commandSkill_.clear();
	inputState_ = BattleInputState::FreeCursor;
}

void BattleController::moveCursor(Cell step)
{
	if (step.x == 0 && step.y == 0) return;
	if (inputState_ == BattleInputState::Animating || inputState_ == BattleInputState::EnemyThinking
		|| inputState_ == BattleInputState::BattleEnded) return;
	if (inputState_ == BattleInputState::ChoosingFacing)
	{
		facing_ = step;
		return;
	}
	Cell next = cursor_ + step;

	if (inputState_ == BattleInputState::ChoosingTarget)
	{
		// Snap to next target in list by direction preference.
		if (attackTargetIds_.empty()) return;
		BattleUnitId current = 0;
		if (const auto occ = session_.board().occupant(cursor_)) current = *occ;
		std::size_t index = 0;
		for (std::size_t i = 0; i < attackTargetIds_.size(); ++i)
			if (attackTargetIds_[i] == current) index = i;
		if (step.x > 0 || step.y > 0) index = (index + 1) % attackTargetIds_.size();
		else index = (index + attackTargetIds_.size() - 1) % attackTargetIds_.size();
		if (const BattleUnit* target = session_.unit(attackTargetIds_[index]))
			cursor_ = target->cell;
		focus_ = cursor_;
		return;
	}

	if (choosingList())
	{
		moveChoice(step.x > 0 || step.y > 0 ? 1 : -1);
		return;
	}

	if (!session_.board().inBounds(next)) return;
	cursor_ = next;
	focus_ = cursor_;
}

void BattleController::beginAnimating(BattleSession next, const CommandResult& result)
{
	animationDuration_ = presentation_.prepareAction(session_, result);
	animationElapsed_ = 0.f;
	showingDefend_ = !result.events.empty() && result.events.front().type == BattleEventType::Defended;
	pendingSession_.emplace(std::move(next));
	inputState_ = BattleInputState::Animating;
}

void BattleController::finishAnimating()
{
	if (castingOpening_)
	{
		openingCue_ = OpeningCue::AfterCast;
		castingOpening_ = false;
	}
	session_ = std::move(*pendingSession_);
	pendingSession_.reset();
	const bool playerMoved = movingUnit_ && movingUnit_ == selected_ && session_.phase() == BattlePhase::PlayerPhase;
	movingUnit_.reset();
	if (playerMoved)
	{
		movementPath_.clear();
		moveTiles_ = {};
		menuAction_ = BattleMenuAction::Attack;
		if (!actionAvailable(menuAction_))
		{
			const auto& skills = selectedUnit()->skills;
			menuAction_ = std::any_of(skills.begin(), skills.end(), [&](const auto& id) { return skillAvailable(id); })
				? BattleMenuAction::Skill : BattleMenuAction::Defend;
		}
		inputState_ = BattleInputState::UnitCommand;
		return;
	}
	clearSelection();
	if (const auto* actor = session_.unit(session_.activeId()))
		cursor_ = focus_ = actor->cell;
	if (session_.phase() == BattlePhase::Finished)
	{
		if (!session_.living(Team::Enemy))
		{
			outcome_ = Outcome::Victory;
			if (campaign_) prepareRewards();
		}
		else if (!session_.living(Team::Player)) outcome_ = Outcome::Defeat;
		inputState_ = BattleInputState::BattleEnded;
		return;
	}
	if (session_.phase() == BattlePhase::EnemyPhase)
	{
		inputState_ = BattleInputState::EnemyThinking;
		enemyThinkTimer_ = kEnemyThinkSeconds;
	}
}

void BattleController::usePartyResources(const ItemCatalog& catalog, const Inventory& bag, const std::string& keyItem)
{
	session_.setSupplies(catalog, bag);
	campaign_.emplace(catalog, bag, keyItem);
}

void BattleController::commitVictoryLoot(Inventory& bag) const
{
	if (!campaign_ || outcome_ != Outcome::Victory) return;
	// Assign the displayed balance and stacks. Never roll again during confirmation.
	if (loot_.gold > 0) bag.gold = campaign_->bag.gold;
	for (const auto& item : loot_.items)
		if (!item.key) bag.counts[item.id] = campaign_->bag.count(item.id);
}

void BattleController::prepareRewards()
{
	const auto foes = session_.defeatedEnemies();
	auto& campaign = *campaign_;
	session_.updateInventory(campaign.bag);
	loot_ = campaign.catalog.awardDrops(campaign.bag, foes, lootRng_);
	if (!campaign.keyItem.empty())
		loot_.items.push_back({campaign.keyItem, campaign.keyItem, 1, true});

	const auto& rules = growthRules();
	for (const auto& unit : session_.units())
	{
		if (unit.team != Team::Player) continue;
		const auto& before = unit.growth;
		auto after = before;
		after.gainExperience(rules.victoryExperience(foes,before.level));
		auto& reward = rewards_.emplace_back();
		reward.unit = unit.id;
		reward.total = after.totalExperience()-before.totalExperience();
		for (int level=before.level; level<=after.level; ++level)
		{
			const int limit = rules.requiredExperience(level);
			reward.bars.push_back({level,level==before.level ? before.exp : 0,level==after.level ? after.exp : limit,limit});
		}
		const float normalDuration = 1.55f + std::min(2.5f,(after.level-before.level)*.75f);
		reward.duration = reward.total > 0 ? normalDuration / kExpCountSpeed : 0.f;
		rewardEnd_ = std::max(rewardEnd_, reward.duration);
	}
}

BattleController::Reward::Progress BattleController::Reward::at(float seconds) const
{
	// Each crossed level gets a visible full bar, including an exact threshold gain.
	const float segment = duration/static_cast<float>(bars.size());
	std::int64_t credited = 0;
	for (std::size_t i=0; i<bars.size(); ++i)
	{
		const auto& bar = bars[i];
		const float t = seconds - segment*i;
		if (i+1<bars.size() && t>=segment)
		{
			credited += bar.to-bar.from;
			continue;
		}
		const float part = segment>0.f ? std::clamp((t/segment-.12f)/.78f,0.f,1.f) : 1.f;
		const double smooth = double(part)*part*(3.-2.*part);
		const int gain = static_cast<int>(std::llround((bar.to-bar.from)*smooth));
		const float flash = i ? std::max(0.f,1.f-t/.6f) : 0.f;
		return {bar.level,bar.from+gain,bar.threshold,credited+gain,flash};
	}
	return {};
}

void BattleController::finishResults()
{
	if (!active_ || inputState_ != BattleInputState::BattleEnded) return;
	if (countingRewards()) rewardTime_ = rewardEnd_;
	else leave();
}

void BattleController::moveTo(Cell cell)
{
	if (selected_ && opening_.skill.empty()) beginMovement(MoveCommand{ *selected_, cell }, moveTiles_);
}

bool BattleController::beginMovement(const MoveCommand& command, const MoveReach& reach)
{
	const auto* unit = session_.unit(command.unit);
	if (!unit || !session_.board().inBounds(command.destination)) return false;
	auto path = BattlePathfinder::reconstructPath(reach, unit->cell, command.destination, session_.board().width());
	if (path.size() < 2) return false;

	BattleSession next = session_;
	const auto result = next.execute(command);
	if (!result.ok)
	{
		Log::warning("battle move rejected: " + result.error);
		return false;
	}
	pendingSession_.emplace(std::move(next));
	movingUnit_ = command.unit;
	movementPath_ = std::move(path);
	cursor_ = focus_ = command.destination;
	animationElapsed_ = 0.f;
	animationDuration_ = static_cast<float>(movementPath_.size() - 1) / kMoveTilesPerSecond;
	inputState_ = BattleInputState::Animating;
	return true;
}

void BattleController::executeAction(const BattleCommand& command)
{
	BattleSession next = session_;
	auto actual = command;
	if (!opening_.skill.empty())
	{
		auto* cast = std::get_if<SkillCommand>(&actual);
		if (!cast || cast->skillId != opening_.skill || cast->caster != session_.activeId()) return;
		if (!opening_.replacement.empty())
		{
			// Apply only the new spell on a trial session. Cancelling or losing never edits the field party.
			auto& caster = *next.unit(cast->caster);
			auto& slots = caster.skills;
			caster.growth.replaceSkill(caster.actorDefinitionId, opening_.skill, opening_.replacement);
			std::replace(slots.begin(), slots.end(), opening_.skill, opening_.replacement);
			cast->skillId = opening_.replacement;
		}
	}
	const auto result = next.execute(actual);
	if (!result.ok)
	{
		Log::warning("battle action rejected: " + result.error);
		return;
	}
	if (!opening_.skill.empty())
	{
		if (!opening_.replacement.empty())
		{
			auto& caster = *session_.unit(session_.activeId());
			auto& slots = caster.skills;
			caster.growth.replaceSkill(caster.actorDefinitionId, opening_.skill, opening_.replacement);
			std::replace(slots.begin(), slots.end(), opening_.skill, opening_.replacement);
		}
		opening_ = {};
		openingCue_ = OpeningCue::Cast;
		castingOpening_ = true;
	}
	if (session_.tactics().training)
		lastAction_ = RecordedAction{ session_, actual };
	beginAnimating(std::move(next), result);
}

void BattleController::actOnTarget(Cell cell)
{
	if (!selected_) return;
	const auto target = session_.board().occupant(cell);
	if (!target || std::find(attackTargetIds_.begin(), attackTargetIds_.end(), *target) == attackTargetIds_.end()) return;
	cursor_ = focus_ = cell;
	if (const auto* row = targetingItem()) executeAction(ItemCommand{*selected_,row->item.id,*target});
	else if (commandSkill_.empty()) executeAction(AttackCommand{ *selected_, *target });
	else executeAction(SkillCommand{ *selected_, *target, commandSkill_ });
}

void BattleController::chooseTarget(std::string skillId)
{
	attackTargetIds_ = skillId.empty() ? session_.attackTargets(*selected_) : session_.skillTargets(*selected_, skillId);
	commandSkill_ = std::move(skillId);
	inputState_ = BattleInputState::ChoosingTarget;
	if (!attackTargetIds_.empty())
	{
		if (const auto* target = session_.unit(attackTargetIds_.front()))
			cursor_ = focus_ = target->cell;
	}
}

bool BattleController::focusCommand(BattleMenuAction action)
{
	if (inputState_ != BattleInputState::UnitCommand || !actionAvailable(action)) return false;
	menuAction_ = action;
	return true;
}

void BattleController::selectCommand(BattleMenuAction action)
{
	if (!focusCommand(action)) return;
	cursor_ = focus_ = selectedUnit()->cell;
	switch (action)
	{
	case BattleMenuAction::Move: inputState_ = BattleInputState::ChoosingMove; break;
	case BattleMenuAction::Attack: chooseTarget({}); break;
	case BattleMenuAction::Item:
	{
		const auto& stock = session_.supplies();
		const auto it = std::find_if(stock.begin(),stock.end(),[&](const auto& row){ return !session_.itemTargets(*selectedUnit(),row).empty(); });
		choiceIndex_ = it==stock.end() ? 0 : static_cast<std::size_t>(it-stock.begin());
		inputState_ = BattleInputState::ChoosingItem;
		break;
	}
	case BattleMenuAction::Skill:
		choiceIndex_ = 0;
		inputState_ = BattleInputState::ChoosingSkill;
		break;
	case BattleMenuAction::Defend:
		if (session_.tactics().teamTurns)
		{
			facing_ = facingStep(selectedUnit()->direction);
			inputState_ = BattleInputState::ChoosingFacing;
		}
		else executeAction(DefendCommand{ *selected_ });
		break;
	}
}

void BattleController::selectSkill(std::size_t index)
{
	const auto* unit = selectedUnit();
	if (inputState_ != BattleInputState::ChoosingSkill || !unit || index >= unit->skills.size()) return;
	choiceIndex_ = index;
	if (skillAvailable(unit->skills[index])) chooseTarget(unit->skills[index]);
}

std::size_t BattleController::choiceCount() const
{
	const auto* unit = selectedUnit();
	if (!unit || !choosingList()) return 0;
	return inputState_ == BattleInputState::ChoosingItem ? session_.supplies().size() : unit->skills.size();
}

void BattleController::selectChoice(std::size_t index)
{
	if (inputState_ == BattleInputState::ChoosingSkill) return selectSkill(index);
	if (inputState_ != BattleInputState::ChoosingItem || index >= choiceCount()) return;
	choiceIndex_ = index;
	const auto& supply = session_.supplies()[index];
	auto targets = session_.itemTargets(*selectedUnit(), supply);
	if (targets.empty()) return;
	commandSkill_.clear();
	attackTargetIds_ = std::move(targets);
	cursor_ = focus_ = session_.unit(attackTargetIds_.front())->cell;
	inputState_ = BattleInputState::ChoosingTarget;
}

void BattleController::moveChoice(int delta)
{
	const auto count = choiceCount();
	if (!count) return;
	choiceIndex_ = static_cast<std::size_t>(std::clamp(static_cast<int>(choiceIndex_) + delta, 0, static_cast<int>(count)-1));
}

void BattleController::tickEnemy()
{
	auto command = BattleAI::nextCommand(session_);
	if (!command)
	{
		if (const auto* actor = session_.unit(session_.activeId()); actor && actor->team == Team::Enemy)
			command = WaitCommand{ actor->id };
	}
	if (!command)
	{
		inputState_ = BattleInputState::FreeCursor;
		return;
	}
	if (const auto* move = std::get_if<MoveCommand>(&*command))
	{
		if (beginMovement(*move, session_.moveReach(move->unit))) return;
		*command = WaitCommand{ move->unit };
	}
	BattleSession next = session_;
	auto result = next.execute(*command);
	if (!result.ok)
	{
		// Force wait to avoid soft-lock.
		if (const auto* attack = std::get_if<AttackCommand>(&*command))
			result = next.execute(WaitCommand{ attack->attacker });
		else if (const auto* skill = std::get_if<SkillCommand>(&*command))
			result = next.execute(WaitCommand{ skill->caster });
	}
	if (result.ok) beginAnimating(std::move(next), result);
	else
	{
		inputState_ = BattleInputState::FreeCursor;
	}
}

void BattleController::onCancel()
{
	if (inputState_ == BattleInputState::BattleEnded
		|| inputState_ == BattleInputState::Animating || inputState_ == BattleInputState::EnemyThinking)
		return;
	if (inputState_ == BattleInputState::ChoosingMove || choosingList()
		|| inputState_ == BattleInputState::ChoosingFacing)
	{
		cursor_ = focus_ = selectedUnit()->cell;
		inputState_ = BattleInputState::UnitCommand;
		return;
	}

	if (inputState_ == BattleInputState::ChoosingTarget)
	{
		cursor_ = focus_ = selectedUnit()->cell;
		inputState_ = targetingItem() ? BattleInputState::ChoosingItem : BattleInputState::UnitCommand;
		attackTargetIds_.clear();
		commandSkill_.clear();
		return;
	}
	if (inputState_ != BattleInputState::UnitCommand || !canCancelCommand()) return;
	if (session_.undoMove())
	{
		presentation_.update(0.f, session_);
		chooseAlly(*selected_);
	}
	else clearSelection();
}

bool BattleController::chooseAlly(BattleUnitId id)
{
	if ((!opening_.skill.empty() && id != session_.activeId()) || !session_.selectAlly(id)) return false;
	selected_ = id;
	cursor_ = focus_ = selectedUnit()->cell;
	moveTiles_ = opening_.skill.empty() ? session_.moveReach(id) : MoveReach{};
	menuAction_ = opening_.skill.empty() ? BattleMenuAction::Attack : BattleMenuAction::Skill;
	inputState_ = BattleInputState::UnitCommand;
	return true;
}

void BattleController::cycleAlly()
{
	const auto& units = session_.units();
	const auto current = session_.board().occupant(cursor_).value_or(session_.activeId());
	const auto it = std::find_if(units.begin(), units.end(), [&](const auto& u) { return u.id == current; });
	for (std::size_t i = 1; i <= units.size(); ++i)
	{
		const auto& u = units[(static_cast<std::size_t>(it - units.begin()) + i) % units.size()];
		if (session_.selectAlly(u.id))
		{
			cursor_ = focus_ = u.cell;
			return;
		}
	}
}

void BattleController::onInteract()
{
	if (inputState_ == BattleInputState::BattleEnded
		|| inputState_ == BattleInputState::Animating || inputState_ == BattleInputState::EnemyThinking)
		return;
	if (!isPlayerTurn() && session_.phase() != BattlePhase::Finished) return;

	if (inputState_ == BattleInputState::FreeCursor || inputState_ == BattleInputState::UnitSelected)
	{
		if (const auto occ = session_.board().occupant(cursor_)) chooseAlly(*occ);
		return;
	}

	if (inputState_ == BattleInputState::ChoosingFacing)
	{
		executeAction(DefendCommand{ *selected_, facing_ });
		return;
	}

	if (inputState_ == BattleInputState::ChoosingMove)
	{
		// Only the destination matters here. Occupied or unreachable cells leave the grid open.
		moveTo(cursor_);
		return;
	}

	if (inputState_ == BattleInputState::UnitCommand)
	{
		if (!opening_.skill.empty() || cursor_ == selectedUnit()->cell) selectCommand(menuAction_);
		else if (const auto occ = session_.board().occupant(cursor_))
		{
			if (chooseAlly(*occ) || !actionAvailable(BattleMenuAction::Attack)) return;
			const auto targets = session_.attackTargets(*selected_);
			if (std::find(targets.begin(), targets.end(), *occ) == targets.end()) return;
			menuAction_ = BattleMenuAction::Attack;
			chooseTarget({});
			cursor_ = focus_ = session_.unit(*occ)->cell;
		}
		else if (actionAvailable(BattleMenuAction::Move)) moveTo(cursor_);
		return;
	}

	if (choosingList())
	{
		selectChoice(choiceIndex_);
		return;
	}
	if (inputState_ == BattleInputState::ChoosingTarget) actOnTarget(cursor_);
}

void BattleController::hoverCell(std::optional<Cell> cell)
{
	if (!active_ || !cell) return;
	if (inputState_ == BattleInputState::Animating || inputState_ == BattleInputState::EnemyThinking
		|| inputState_ == BattleInputState::BattleEnded
		|| choosingList())
		return;
	if (!session_.board().inBounds(*cell)) return;
	if (inputState_ == BattleInputState::ChoosingFacing)
	{
		if (manhattan(*cell, selectedUnit()->cell) == 1) facing_ = *cell - selectedUnit()->cell;
		return;
	}
	if (inputState_ == BattleInputState::ChoosingTarget)
	{
		const auto occ = session_.board().occupant(*cell);
		if (!occ || std::find(attackTargetIds_.begin(), attackTargetIds_.end(), *occ) == attackTargetIds_.end())
			return;
		if (const BattleUnit* unit = session_.unit(*occ))
			cursor_ = unit->cell;
		return;
	}
	cursor_ = *cell;
}

void BattleController::clickCell(std::optional<Cell> cell, bool primary)
{
	if (!active_ || inputState_ == BattleInputState::BattleEnded) return;
	if (!primary)
	{
		onCancel();
		return;
	}
	if (inputState_ == BattleInputState::Animating || inputState_ == BattleInputState::EnemyThinking)
		return;
	if (choosingList()) return;
	if (!cell || !session_.board().inBounds(*cell)) return;

	if (inputState_ == BattleInputState::ChoosingTarget)
	{
		actOnTarget(*cell);
		return;
	}
	if (inputState_ == BattleInputState::ChoosingFacing)
	{
		if (manhattan(*cell, selectedUnit()->cell) > 1) return;
		hoverCell(cell);
		onInteract();
		return;
	}
	if (inputState_ == BattleInputState::UnitCommand || inputState_ == BattleInputState::ChoosingMove)
	{
		if (opening_.skill.empty() && *cell != selectedUnit()->cell)
		{
			cursor_ = *cell;
			onInteract();
		}
		return;
	}
	hoverCell(cell);
	focus_ = cursor_;
	onInteract();
}

void BattleController::runAnimationSelfTests(const std::string& lead, const std::string& opponent)
{
	const auto expect = [](bool condition, const char* message) {
		if (!condition) maptool::fail(std::string("battle animation self-test: ") + message);
	};
	BattleController probe(assets_);
	const auto* effect = enemyDefeatEffect();
	const bool audible = effect && effect->sound && effect->sound->volume > 0.f;
	int defeatSounds = 0;
	const auto recordDefeat = [&](const BattleSound&) { ++defeatSounds; };
	probe.setSoundPlayer(recordDefeat);
	KeyManager keys;
	BattleMapDefinition map;
	map.id = "animation_self_test";
	map.width = 5;
	map.height = 2;
	map.elevations.assign(map.height, std::vector<int>(map.width, 0));
	map.playerSpawns = { { 1, 0 } };
	map.enemySpawns = { { 2, 0 } };
	const auto checkEntry = [&] {
		float duration = 0.f;
		std::vector<std::pair<float, std::filesystem::path>> expected;
		const auto& entries = battleSounds().entries;
		for (const auto& unit : probe.session_.units())
		{
			const auto* clip = assets_.findAnimation(unit.actorDefinitionId, unit.entryAnimation, unit.direction);
			const auto* visual = probe.presentation_.visual(unit.id);
			const bool plays = clip && clip->fps > 0.f && clip->frames > 0;
			expect(visual && visual->pose == (plays ? unit.entryAnimation : "battle_idle"), "initial pose by direction");
			if (!plays) continue;
			assets_.spriteSheet(*clip);
			const float seconds = static_cast<float>(clip->frames) / clip->fps;
			duration = std::max(duration, seconds);
			const auto it = entries.find(unit.actorDefinitionId);
			if (it == entries.end() || it->second.volume <= 0.f) continue;
			const auto& cue = it->second;
			const float time = seconds * cue.at;
			if (std::none_of(expected.begin(), expected.end(), [&](const auto& e) {
				return e.second == cue.file && std::abs(e.first - time) < .001f;
			})) expected.emplace_back(time, cue.file);
		}
		expect((probe.inputState_ == BattleInputState::Animating) == (duration > 0.f), "entry is optional");
		if (duration == 0.f) return;
		std::stable_sort(expected.begin(), expected.end(), [](const auto& a, const auto& b) { return a.first < b.first; });
		std::size_t heard = 0;
		probe.setSoundPlayer([&](const BattleSound& cue) {
			expect(heard < expected.size() && expected[heard].second == cue.file &&
				expected[heard].first <= probe.animationElapsed_, "unexpected or early entry sound");
			++heard;
		});
		probe.update(0.f, keys);
		expect(heard == 0, "paused entry is silent");
		const auto active = probe.session_.activeId();
		const auto cursor = probe.cursor_;
		probe.clickCell(cursor, true);
		probe.hoverCell(Cell{ 0, 0 });
		probe.update(duration * .5f, keys);
		expect(heard == expected.size() || expected[heard].first > duration * .5f, "entry sound on time");
		expect(probe.cursor_ == cursor && !probe.selected_ && !probe.pendingSession_ &&
			probe.inputState_ == BattleInputState::Animating, "no input or AI during entry");
		probe.update(duration * .5f, keys);
		expect(heard == expected.size(), "entry sounds play once even when skipping frames");
		probe.setSoundPlayer(recordDefeat);
		expect(probe.session_.activeId() == active && probe.inputState_ != BattleInputState::Animating,
			"entry does not consume a turn");
		for (const auto& visual : probe.presentation_.visuals())
			expect(visual.pose == "battle_idle", "entry returns to idle");
	};
	{
		BattleCombatProfile leader;
		leader.hp = leader.maxHp = 20;
		leader.attributes.agility = 10;
		auto fieldMap = map;
		fieldMap.enemySpawns.push_back({ 1, 1 });
		probe.startFieldEncounter({ { lead, {}, leader } },
			{ { opponent, "field_actor" }, { opponent, {} } }, fieldMap, {}, { 1, 0 }, { 2, 0 });
		checkEntry();
		auto& battle = probe.session_;
		for (const auto& unit : battle.units())
			Log::info("battle self-test actor " + unit.actorDefinitionId + " basicAttack " + unit.base.basicAttack);
		expect(probe.encounterEnemyInstanceIds() == std::vector<std::string>{ "field_actor" },
			"only the field actor counts for defeat records");
		{
			BattleSounds bank;
			bank.skills["shot"] = {BattleSound{"cast", 60.f, .5f}, BattleSound{"flight"}, BattleSound{"impact"}};
			bank.skills[battle.unit(2)->base.basicAttack].cast = BattleSound{"counter"};
			bank.hit = BattleSound{"hit"};
			bank.critical = BattleSound{"critical"};
			bank.miss = BattleSound{"miss"};
			bank.immune = BattleSound{"immune"};
			bank.tick = BattleSound{"tick"};
			bank.resisted = BattleSound{"resisted"};
			CommandResult shot;
			shot.skillId = "shot";
			shot.motion = {AttackMode::Projectile, .2f, .3f};
			using Event = BattleEventType;
			using Result = BattleEvent::StatusResult;
			auto& view = probe.presentation_;
			std::string heard;
			const auto listen = [&](float from, float to) {
				view.playSounds(from, to, [&](const BattleSound& cue) { heard += cue.file.string() + " "; });
			};
			shot.events = {{Event::Damaged,1,2,2}, {Event::Damaged,1,3,4,{},true}, {Event::Damaged,2,1,1}};
			const auto end = view.prepareAction(battle, shot, bank);
			listen(0.f, .09f);
			expect(heard.empty(), "no premature cast sound");
			listen(.09f, .2f);
			listen(.2f, .2f);
			expect(heard == "cast flight ", "phase timing and no repeat on pause");
			listen(.2f, end);
			expect(heard == "cast flight impact critical counter hit ", "one area impact then separate counter");
			const auto check = [&](const std::string& expected) {
				heard.clear();
				listen(0.f, view.prepareAction(battle, shot, bank));
				expect(heard == expected, "battle sound by outcome");
			};
			shot.events = {{Event::Missed,1,2,0}};
			check("cast flight miss ");
			shot.events.front().value = 1;
			check("cast flight immune ");
			for (const int amount : {3, 0})
			{
				shot.events = {{Event::Healed,1,1,amount}};
				check("cast flight impact ");
				view.update(0.f, battle);
				view.showAction(.5f);
				const auto& healed = *view.visual(1);
				expect(healed.hitLabel == HitLabel::Heal && healed.popup == amount, "show actual healing including zero");
			}
			view.update(0.f, battle);
			expect(view.visual(1)->hitLabel == HitLabel::None, "clear healing indicator");
			shot.events = {{Event::Applied,1,2,0,{},false,false,Result::Resisted}};
			check("cast flight resisted ");
			shot = {};
			shot.events = {{Event::Damaged,2,2,1,{},false,false,Result::Tick}};
			check("tick ");
			shot.events.clear();
			shot.skillId = "guard";
			bank.skills["guard"].impact = BattleSound{"guard"};
			check("guard ");
			bank.skills["guard"].impact->volume = 0.f;
			check("");
			shot = {};
			bank.items["food"] = BattleSound{"bite"};
			bank.items["drink"] = BattleSound{"gulp", 70.f, .5f};
			shot.itemId = "food";
			shot.events = {{Event::ItemHp,1,1,2}};
			check("bite ");
			shot.itemId = "drink";
			shot.events = {{Event::ItemMp,1,2,3}};
			heard.clear();
			const auto itemTime = view.prepareAction(battle, shot, bank);
			listen(0.f, itemTime * .25f);
			expect(heard.empty(), "item sound waits for its cue");
			listen(itemTime * .25f, itemTime * .75f);
			listen(itemTime * .75f, itemTime);
			expect(heard == "gulp ", "one item cue without attack sounds");
			shot.itemId.clear();
			check("");
			// An actor-specific melee strike replaces the generic swing and ordinary hit only.
			bank.basicMelee[lead] = {BattleSound{"staff-swing", 80.f, .4f}, BattleSound{"staff-hit"}};
			shot = {};
			shot.skillId = battle.unit(1)->base.basicAttack;
			shot.events = {{Event::Damaged,1,2,2}};
			check("staff-swing staff-hit ");
			shot.events.front().critical = true;
			check("staff-swing critical ");
			shot.events = {{Event::Missed,1,2,0}};
			check("staff-swing miss ");
			shot.events.front().value = 1;
			check("staff-swing immune ");
			shot.skillId = "shot";
			shot.motion = {AttackMode::Projectile, .2f, .3f};
			shot.events = {{Event::Damaged,1,2,1}};
			check("cast flight impact hit ");
			shot.events = {{Event::Damaged,2,1,1}, {Event::Damaged,1,2,1}};
			check("cast flight impact hit staff-swing staff-hit ");
			// Hit-only melee must suppress the shared swing, including on counters.
			bank.basicMelee[lead] = {std::nullopt, BattleSound{"impact-only"}};
			check("cast flight impact hit impact-only ");
			shot = {};
			shot.skillId = battle.unit(1)->base.basicAttack;
			shot.events = {{Event::Damaged,1,2,2}};
			check("impact-only ");
			// Line up a compound cue's bite with contact without leaking it on a miss.
			shot.motion.cast = .3f;
			bank.basicMelee[lead].hitLeadSeconds = .175f;
			heard.clear();
			const float biteEnd = view.prepareAction(battle, shot, bank);
			listen(0.f, .124f);
			expect(heard.empty(), "bite not due before its lead");
			listen(.124f, .126f);
			expect(heard == "impact-only ", "bite transient aligned with contact");
			listen(.126f, biteEnd);
			expect(heard == "impact-only ", "no second hit at contact");
			shot.events.front().critical = true;
			heard.clear();
			view.prepareAction(battle, shot, bank);
			listen(0.f, .299f);
			expect(heard.empty(), "critical does not inherit melee lead");
			listen(.299f, .301f);
			expect(heard == "critical ", "critical stays on contact");
			bank.basicMelee[lead].useHitOnCritical = true;
			heard.clear();
			view.prepareAction(battle, shot, bank);
			listen(0.f, .126f);
			expect(heard == "impact-only ", "actor-specific critical uses its own lead");
			listen(.126f, biteEnd);
			expect(heard == "impact-only ", "no duplicate critical over bite");
			shot.events = {{Event::Missed,1,2,0}};
			check("miss ");
		}
		battle.unit(2)->hp = battle.unit(3)->hp = 1;
		if (effect)
		{
			auto& view = probe.presentation_;
			const auto defeatSoundDue = [&](float previous, float elapsed) {
				int count = 0;
				view.playSounds(previous, elapsed, [&](const BattleSound&) { ++count; });
				expect(count <= 1, "simultaneous defeats play only one sound");
				return count == 1;
			};
			// One impact, two casualties. Both effects must finish in parallel.
			CommandResult group;
			for (const auto id : {2u, 3u})
			{
				group.events.push_back({BattleEventType::Damaged, 1, id, 1});
				group.events.push_back({BattleEventType::Defeated, 1, id});
			}
			const auto duration = view.prepareAction(battle, group);
			expect(defeatSoundDue(0.f, duration) == audible, "defeat sound when skipping animation frames");
			if (audible)
			{
				const float cue = duration - effect->duration * (1.f - effect->sound->at);
				expect(!defeatSoundDue(0.f, cue - .001f) && defeatSoundDue(cue - .001f, cue + .001f)
					&& !defeatSoundDue(cue + .001f, duration), "one sound at the configured defeat time");
			}
			view.update(0.f, battle);
			view.showAction(duration - .5f * effect->duration);
			for (const auto id : {2u, 3u})
			{
				const auto& v = *view.visual(id);
				expect(v.visible && v.hp == 0 && v.defeatProgress > .49f && v.defeatProgress < .51f,
					"simultaneous enemy defeat effects");
			}
			for (const auto id : {1u, 2u})
			{
				view.update(0.f, battle);
				CommandResult tick;
				tick.events.push_back({BattleEventType::Damaged, id, id, battle.unit(id)->hp,
					{}, false, false, BattleEvent::StatusResult::Tick});
				tick.events.push_back({BattleEventType::Defeated, id, id});
				const auto end = view.prepareAction(battle, tick);
				expect(defeatSoundDue(0.f, end) == (audible && id == 2), "only enemy turn deaths trigger sound");
				view.showAction(std::lerp(.46f, end, .5f));
				const auto& v = *view.visual(id);
				expect(v.visible && v.hp == 0 && (id == 1 ? v.defeatProgress < 0.f :
					v.defeatProgress > .49f && v.defeatProgress < .51f), "turn damage respects team defeat effect");
			}
			view.update(0.f, battle);
		}
		expect(battle.execute(AttackCommand{ 1, 2 }).ok && battle.phase() == BattlePhase::EnemyPhase,
			"second enemy keeps battle active");
		expect(battle.execute(WaitCommand{ 3 }).ok, "remaining enemy can act");
		const auto last = battle.execute(AttackCommand{ 1, 3 });
		expect(last.ok && battle.phase() == BattlePhase::Finished
			&& std::any_of(last.events.begin(), last.events.end(), [](const auto& event) {
				return event.type == BattleEventType::BattleWon;
			}), "victory after both enemies fall");
		probe.leave();
	}
	{
		auto opening = map;
		opening.enemySpawns.push_back({ 4, 0 });
		auto mixed = BattleSession::makeEncounter({ { lead, {} } },
			{ { opponent, "field_actor" }, { opponent, {} } }, opening, 1);
		mixed.unit(1)->attributes.agility = 8;
		mixed.unit(2)->attributes.agility = 7;
		mixed.unit(3)->attributes.agility = 9;
		mixed.unit(3)->base.basicAttack = "test_bow";
		probe.beginSession(std::move(mixed));
		checkEntry();
		auto& battle = probe.session_;
		const auto playEnemy = [&](BattleUnitId id) {
			expect(battle.activeId() == id && probe.inputState_ == BattleInputState::EnemyThinking, "AI follows agility");
			const int before = battle.unit(1)->hp;
			for (int step = 0; step < 8 && battle.activeId() == id; ++step)
				probe.update(kEnemyThinkSeconds + probe.animationDuration_, keys);
			expect(battle.unit(1)->hp < before, "enemy actively attacks");
		};
		playEnemy(3);
		expect(battle.activeId() == 1 && probe.inputState_ == BattleInputState::FreeCursor, "player acts between enemies");
		probe.executeAction(WaitCommand{ 1 });
		probe.update(probe.animationDuration_, keys);
		playEnemy(2);
		expect(battle.activeId() == 3 && battle.round() == 2, "fast archer acts again");
		probe.leave();
	}
	const auto checkMovementPose = [&](BattleUnitId id) {
		const auto& actor = assets_.character(probe.session_.unit(id)->actorDefinitionId);
		const auto* visual = probe.presentation_.visual(id);
		expect(visual != nullptr, "moving unit has a visual");
		const auto& facing = visual->direction;
		const char* expectedPose = actor.findAnimation("battle_walk", facing) ? "battle_walk"
			: actor.findAnimation("walk", facing) ? "walk" : "battle_idle";
		expect(visual->pose == expectedPose, "movement uses combat walk, field walk or idle in order");
		assets_.spriteSheet(actor.animation(visual->pose, facing));
	};

	const auto begin = [&] {
		auto session = BattleSession::makeEncounter({ BattleParticipant{ lead, {} } },
			{ BattleParticipant{ opponent, {} } }, map, 1);
		session.unit(1)->attributes.agility = 10;
		probe.beginSession(std::move(session));
		checkEntry();
	};

	begin();
	{
		auto& hero = *probe.session_.unit(1);
		hero.base.basicAttack = "test_bow";
		hero.skills = { "test_spell", "test_strike" };
		hero.mp = hero.base.maxMp = 6;
		probe.onInteract();
		expect(probe.actionAvailable(BattleMenuAction::Attack) && probe.skillAvailable("test_spell"),
			"stationary attack and spell enabled");
		probe.selectCommand(BattleMenuAction::Move);
		expect(probe.inputState_ == BattleInputState::ChoosingMove, "move opens destination selection");
		probe.clickCell(probe.session_.unit(2)->cell, true);
		expect(probe.inputState_ == BattleInputState::ChoosingMove, "occupied tile keeps destination selection open");
		probe.moveCursor({ -1, 0 });
		probe.moveCursor({ 0, 1 });
		probe.onInteract();
		expect(probe.inputState_ == BattleInputState::Animating, "confirming a reachable tile starts movement");
		probe.update(probe.animationDuration_ * .5f, keys);
		checkMovementPose(1);
		probe.update(probe.animationDuration_, keys);
		expect(!probe.actionAvailable(BattleMenuAction::Attack) && !probe.skillAvailable("test_spell"),
			"bow and stationary spell disabled in menu after movement");
		probe.selectCommand(BattleMenuAction::Attack);
		expect(probe.inputState_ == BattleInputState::UnitCommand, "disabled attack cannot enter targeting");
		expect(probe.skillAvailable("test_strike") && probe.menuAction_ == BattleMenuAction::Skill,
			"mobile skill remains selectable after bow movement");
		expect(probe.actionAvailable(BattleMenuAction::Defend), "defend still available after movement");
		probe.selectCommand(BattleMenuAction::Skill);
		probe.selectSkill(1);
		expect(probe.inputState_ == BattleInputState::ChoosingTarget && probe.targetingSkill()
			&& probe.attackTargetIds_.empty() && !probe.targetUnit(), "out-of-range strike can preview range");
		probe.clickCell(probe.session_.unit(2)->cell, true);
		probe.onInteract();
		expect(probe.inputState_ == BattleInputState::ChoosingTarget && probe.selectedUnit()->mp == 6,
			"invalid click or confirm should leave skill targeting open");
		probe.onCancel();
		expect(probe.inputState_ == BattleInputState::UnitCommand && probe.selectedUnit()->turnState == UnitTurnState::Moved,
			"cancel targeting preserves pending move");
		probe.onCancel();
		expect(probe.selectedUnit() && probe.selectedUnit()->cell == map.playerSpawns.front()
			&& probe.selectedUnit()->turnState == UnitTurnState::Ready, "cancel pending move restores original position");
	}
	begin();
	// Exercise both facings and their mirrors with a non-default cast duration.
	for (const Cell delta : { Cell{0,1}, Cell{0,-1}, Cell{1,0}, Cell{-1,0} })
	{
		const auto* clip = assets_.findAnimation(lead, "battle_cast", battleDirection(delta));
		if (!clip) continue;
		assets_.spriteSheet(*clip);
		auto battle = probe.session_;
		if (delta.y < 0) battle.unit(1)->cell.y = 1;
		battle.unit(2)->cell = battle.unit(1)->cell + delta;
		CommandResult spell;
		spell.skillId = "test_spell";
		spell.motion = {AttackMode::Projectile, .2f, .35f};
		spell.motion.visual = std::make_shared<AttackVisual>();
		spell.events = {{BattleEventType::Damaged,1,2,1}};
		auto& view = probe.presentation_;
		view.prepareAction(battle, spell);
		const float delay = view.castLead();
		if (clip->releaseFrame >= 0)
		{
			expect(std::abs(delay - std::max(0.f, clip->releaseFrame / clip->fps - spell.motion.cast)) < .0001f,
				"clip and skill agree on release");
			if (delay > 0.f)
			{
				view.update(0.f, battle);
				view.showAction(delay * .5f);
				expect(view.visual(1)->pose == "battle_cast" && !view.effect(), "hold staff before cast effect");
			}
		}
		for (const float t : {.05f, .15f, .2f, .4f})
		{
			view.update(0.f, battle);
			view.showAction(delay + t);
			const auto& caster = *view.visual(1);
			expect(!caster.offsetX && !caster.offsetY && !caster.dashing && caster.direction == battleDirection(delta),
				"spell does not step toward target");
			if (t <= .2f) expect(caster.pose == "battle_cast", "caster raises staff");
			if (t == .2f && clip->frames > 1 && clip->fps > 0.f)
				expect(animationFrame(*clip, caster.elapsed) == (clip->releaseFrame >= 0 ? clip->releaseFrame : clip->frames / 2),
					"staff reaches the release pose");
			if (t >= .2f)
				expect(view.effect() && view.effect()->phase == EffectPhase::Flight, "projectile flies during recovery");
		}
		// Instant spells share the casting clip and show the impact directly at the target.
		spell.skillId = "test_area";
		spell.motion.mode = AttackMode::Instant;
		spell.motion.travel = 0.f;
		view.prepareAction(battle, spell);
		view.update(0.f, battle);
		view.showAction(view.castLead() + .2f);
		expect(view.visual(1)->pose == "battle_cast" && view.effect() && view.effect()->phase == EffectPhase::Impact,
			"same casting pose for a spell without a projectile");
		view.update(0.f, probe.session_);
	}
	// Only a basic melee command or the return strike may use the dedicated clip.
	if (const auto* clip = assets_.findAnimation(lead, "battle_basic_melee", "right"))
	{
		auto& view = probe.presentation_;
		const auto& battle = probe.session_;
		assets_.spriteSheet(*clip);
		CommandResult action;
		action.skillId = battle.unit(1)->base.basicAttack;
		action.events = {{BattleEventType::Damaged,1,2,1}};
		view.prepareAction(battle,action);
		view.showAction(0.f);
		expect(view.visual(1)->pose == "battle_basic_melee", "dedicated basic attack animation");
		if (const auto strike = basicMeleeVisualFor(lead); strike && clip->fps > 0.f && clip->frames > 1)
		{
			const float contact = float(clip->frames / 2) / clip->fps;
			const float sample = contact + .5f * std::min(strike->hitStop, strike->duration);
			const int hp = battle.unit(2)->hp;
			view.update(0.f, battle);
			view.showAction(sample);
			expect(view.effect() && view.effect()->motion.visual == strike && view.effect()->phase == EffectPhase::Impact,
				"basic strike plays its configured impact");
			expect(view.visual(1)->elapsed == contact && view.visual(2)->hp == hp - 1,
				"hit stop holds the swing without delaying damage");
			const auto* attacker = view.visual(1);
			const float advance = std::abs(attacker->offsetX) + std::abs(attacker->offsetY);
			expect(std::abs(advance - strike->lunge) < .001f,
				"basic attack uses its configured travel at contact");
			auto miss = action;
			miss.events = {{BattleEventType::Missed,1,2,0}};
			view.update(0.f, battle);
			view.prepareAction(battle, miss);
			view.showAction(sample);
			expect(!view.effect() && view.visual(1)->elapsed == sample && view.visual(2)->hp == hp,
				"miss skips impact and hit stop");
		}
		action.skillId = "test_strike";
		view.update(0.f,battle);
		view.prepareAction(battle,action);
		view.showAction(0.f);
		expect(view.visual(1)->pose != "battle_basic_melee", "a melee skill keeps its own presentation");
		action.skillId = battle.unit(1)->base.basicAttack;
		action.motion.mode = AttackMode::Projectile;
		view.update(0.f,battle);
		view.prepareAction(battle,action);
		view.showAction(0.f);
		expect(view.visual(1)->pose != "battle_basic_melee", "ranged basic attacks do not swing");
		// The projectile should fly on a miss without the shared burst landing.
		action.motion.visual = std::make_shared<AttackVisual>();
		action.motion.cast = 0.f;
		action.motion.travel = .25f;
		for (const BattleEvent& result : {BattleEvent{BattleEventType::Damaged, 1, 2, 1},
			BattleEvent{BattleEventType::Missed, 1, 2, 0}, BattleEvent{BattleEventType::Missed, 1, 2, 1}})
		{
			action.events = {result};
			view.update(0.f, battle);
			view.prepareAction(battle, action);
			view.showAction(.125f);
			expect(view.effect() && view.effect()->phase == EffectPhase::Flight, "basic shot keeps flight");
			view.update(0.f, battle);
			view.showAction(.25f);
			expect(bool(view.effect()) == (result.type == BattleEventType::Damaged), "basic shot impacts only on hit");
		}
		view.update(0.f,battle);
	}
	const int heroHp = probe.session_.unit(1)->hp;
	const int goblinHp = probe.session_.unit(2)->hp;
	BattleSession expected = probe.session_;
	expect(expected.execute(AttackCommand{ 1, 2 }).ok, "test attack must be valid");
	probe.executeAction(AttackCommand{ 1, 2 });
	probe.update(0.f, keys);
	expect(probe.presentation_.visual(2)->hp == goblinHp, "HP stays unchanged during wind-up");
	const float attackStep = probe.animationDuration_ / 100.f;
	bool hitBeforeCounter = false;
	bool counterPose = false;
	for (int frame = 0; frame < 110 && probe.inputState_ == BattleInputState::Animating; ++frame)
	{
		probe.update(attackStep, keys);
		const auto* hero = probe.presentation_.visual(1);
		const auto* goblin = probe.presentation_.visual(2);
		if (probe.inputState_ != BattleInputState::Animating) break;
		expect(probe.session_.unit(1)->hp == heroHp && probe.session_.unit(2)->hp == goblinHp,
			"combat results are held until playback ends");
		if (goblin->hp < goblinHp && hero->hp == heroHp) hitBeforeCounter = true;
		if (goblin->hp < goblinHp && (goblin->pose == "battle_attack" || goblin->pose == "battle_basic_melee" || goblin->offsetX != 0.f))
			counterPose = true;
	}
	expect(hitBeforeCounter && counterPose && probe.session_.unit(1)->hp < heroHp, "counter follows the first hit");
	expect(defeatSounds == 0, "nonlethal hit played a defeat sound");
	expect(probe.session_.unit(1)->hp == expected.unit(1)->hp && probe.session_.unit(2)->hp == expected.unit(2)->hp,
		"playback commits the resolved HP exactly once");

	begin();
	probe.session_.unit(2)->hp = 1;
	probe.executeAction(AttackCommand{ 1, 2 });
	const float defeatStep = probe.animationDuration_ / 100.f;
	bool sawDefeat = false;
	for (int frame = 0; frame < 110 && probe.inputState_ == BattleInputState::Animating; ++frame)
	{
		probe.update(defeatStep, keys);
		const auto* goblin = probe.presentation_.visual(2);
		if (goblin->hp == 0 && goblin->visible && (enemyDefeatEffect()
			? goblin->defeatProgress > 0.f : goblin->alpha > 0.f && goblin->alpha < 255.f))
			sawDefeat = true;
	}
	expect(sawDefeat && !probe.presentation_.visual(2)->visible && probe.outcome_ == Outcome::Victory,
		"defeat effect finishes before the victory screen");
	expect(defeatSounds == (audible ? 1 : 0), "defeat sound must play exactly once");

	map.enemySpawns = { { 4, 0 } };
	begin();
	probe.executeAction(WaitCommand{ 1 });
	probe.update(probe.animationDuration_, keys);
	probe.update(kEnemyThinkSeconds, keys);
	const Cell enemyStart = probe.session_.unit(2)->cell;
	expect(probe.movingUnit_ == 2, "enemy movement uses the shared animation path");
	probe.update(probe.animationDuration_ * 0.5f, keys);
	checkMovementPose(2);
	expect(probe.session_.unit(2)->cell == enemyStart && probe.presentation_.visual(2)->visualX < enemyStart.x,
		"enemy sprite walks before occupancy is committed");
	probe.update(probe.animationDuration_, keys);
	expect(probe.session_.unit(2)->cell != enemyStart && probe.inputState_ == BattleInputState::EnemyThinking,
		"enemy continues its turn after arriving");

	Log::info("battle animation self-tests passed");
}

void BattleController::update(float deltaSeconds, KeyManager& keys)
{
	if (!active_) return;
	if (inputState_ == BattleInputState::BattleEnded)
	{
		if (keys.pressed(KeyAction::Interact)) finishResults();
		else rewardTime_ = std::min(rewardEnd_,rewardTime_+std::max(0.f,deltaSeconds));
		return;
	}

	if (entryRemaining_ > 0.f)
	{
		updateEntry(deltaSeconds);
		return;
	}
	if (inputState_ == BattleInputState::Animating)
	{
		const float previous = animationElapsed_;
		animationElapsed_ += deltaSeconds;
		if (!movingUnit_) presentation_.playSounds(previous, animationElapsed_, playSound_);
		if (animationElapsed_ >= animationDuration_)
		{
			finishAnimating();
			presentation_.update(deltaSeconds, session_);
			return;
		}
		presentation_.update(deltaSeconds, session_);
		if (movingUnit_)
			presentation_.showMovement(session_, *movingUnit_, movementPath_, animationElapsed_ * kMoveTilesPerSecond, animationElapsed_);
		else
			presentation_.showAction(animationElapsed_);
		return;
	}

	if (inputState_ == BattleInputState::EnemyThinking)
	{
		enemyThinkTimer_ -= deltaSeconds;
		if (enemyThinkTimer_ <= 0.f)
		{
			enemyThinkTimer_ = kEnemyThinkSeconds;
			tickEnemy();
		}
		presentation_.update(deltaSeconds, session_);
		return;
	}

	if (keys.pressed(KeyAction::Cancel))
	{
		onCancel();
		return;
	}
	if (keys.pressed(KeyAction::Inventory) &&
		(inputState_ == BattleInputState::UnitCommand || inputState_ == BattleInputState::ChoosingItem))
	{
		if (inputState_ == BattleInputState::ChoosingItem) onCancel();
		else selectCommand(BattleMenuAction::Item);
		return;
	}
	if (inputState_ == BattleInputState::FreeCursor && session_.tactics().teamTurns && keys.pressed(KeyAction::BattleCommandNext))
		cycleAlly();
	if (inputState_ == BattleInputState::UnitCommand && keys.pressed(KeyAction::BattleCommandNext))
	{
		constexpr int commandCount = static_cast<int>(BattleMenuAction::Defend) + 1;
		do
		{
			menuAction_ = static_cast<BattleMenuAction>((static_cast<int>(menuAction_) + 1) % commandCount);
		}
		while (!actionAvailable(menuAction_));
		cursor_ = focus_ = selectedUnit()->cell;
	}
	if (keys.pressed(KeyAction::Interact)) onInteract();
	if (keys.pressed(KeyAction::MoveUp)) moveCursor({ 0, -1 });
	if (keys.pressed(KeyAction::MoveDown)) moveCursor({ 0, 1 });
	if (keys.pressed(KeyAction::MoveLeft)) moveCursor({ -1, 0 });
	if (keys.pressed(KeyAction::MoveRight)) moveCursor({ 1, 0 });
	presentation_.update(deltaSeconds, session_);
}
}
