#include "BattleController.hpp"
#include "BattleCharacterAssets.hpp"
#include "SkillNames.hpp"
#include "../model/Localization.hpp"
#include "../util/Log.hpp"
#include <algorithm>

namespace
{
struct CommandChoice
{
	std::string label;
	std::string skillId;
	bool wait = false;
};

std::vector<CommandChoice> commandChoices(const maptool::BattleUnit& unit)
{
	std::vector<CommandChoice> choices;
	choices.push_back({ maptool::localizedText("battle.attack", "공격"), {}, false });
	for (const std::string& skillId : unit.skills)
		choices.push_back({ maptool::skillDisplayName(skillId), skillId, false });
	choices.push_back({ maptool::localizedText("battle.wait", "대기"), {}, true });
	return choices;
}
}

namespace maptool
{
BattleController::BattleController(BattleCharacterAssets& assets)
	: assets_(assets)
	, presentation_(assets)
{
}

void BattleController::beginSession(BattleSession session)
{
	session_ = std::move(session);
	session_.beginPlayerPhase();
	active_ = true;
	outcome_ = Outcome::None;
	inputState_ = BattleInputState::FreeCursor;
	selected_.reset();
	pending_.reset();
	moveTiles_ = {};
	attackTargetIds_.clear();
	commandIndex_ = 0;
	animating_ = {};
	animTimer_ = 0.f;
	cursor_ = session_.unit(1) ? session_.unit(1)->cell : Cell{};
	focus_ = cursor_;
	presentation_.begin(session_);
	refreshStatus();
}

std::uint64_t BattleController::nextEncounterSeed()
{
	++encounterCounter_;
	const std::uint64_t mixed = seedRng_() ^ (encounterCounter_ * 0x9e3779b97f4a7c15ULL);
	return mixed == 0 ? 1 : mixed;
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
	std::uint64_t encounterSeed)
{
	if (allies.empty()) maptool::fail("battle encounter needs at least one ally");
	if (enemies.empty()) maptool::fail("battle encounter needs at least one enemy");
	fieldOrigin_.reset();

	const BattleMapSelection selection = mapPool_.pickDefault(encounterSeed);
	selectedMap_ = selection.definition;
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
	inputState_ = BattleInputState::BattleEnded;
	presentation_.clear();
}

bool BattleController::isPlayerTurn() const noexcept
{
	return session_.phase() == BattlePhase::PlayerPhase;
}

void BattleController::refreshStatus()
{
	std::string phase;
	switch (session_.phase())
	{
	case BattlePhase::PlayerPhase: phase = localizedText("battle.playerPhase", "아군 페이즈"); break;
	case BattlePhase::EnemyPhase: phase = localizedText("battle.enemyPhase", "적군 페이즈"); break;
	case BattlePhase::Victory: phase = localizedText("battle.victory", "승리"); break;
	case BattlePhase::Defeat: phase = localizedText("battle.defeat", "패배"); break;
	case BattlePhase::Finished: phase = localizedText("battle.finished", "종료"); break;
	default: phase = localizedText("battle.start", "시작"); break;
	}

	statusLine_ = phase + "  R" + std::to_string(session_.round());
	if (!session_.mapId().empty())
		statusLine_ += "  " + session_.mapId();
	statusLine_ += "  " + localizedText("battle.cursor", "cursor") + " " + std::to_string(cursor_.x) + "," + std::to_string(cursor_.y);

	if (inputState_ == BattleInputState::UnitCommand && selected_)
	{
		if (const BattleUnit* unit = session_.unit(*selected_))
		{
			const auto choices = commandChoices(*unit);
			statusLine_ += "  ";
			for (std::size_t i = 0; i < choices.size(); ++i)
			{
				if (i != 0) statusLine_ += " ";
				if (static_cast<int>(i) == commandIndex_) statusLine_ += "[" + choices[i].label + "]";
				else statusLine_ += choices[i].label;
			}
		}
	}
	else if (inputState_ == BattleInputState::ChoosingMove)
		statusLine_ += "  " + localizedText("battle.chooseMove", "이동할 칸 선택 (취소: Esc)");
	else if (inputState_ == BattleInputState::ChoosingTarget)
		statusLine_ += "  " + (commandSkill_.empty() ? localizedText("battle.chooseAttack", "공격 대상 선택")
			: localizedText("battle.chooseSkill", "기술 대상 선택"));
	else if (inputState_ == BattleInputState::Animating)
		statusLine_ += "  ...";
	else if (inputState_ == BattleInputState::EnemyThinking)
		statusLine_ += "  " + localizedText("battle.enemyThinking", "적 행동 중");
	else if (session_.phase() == BattlePhase::Finished)
		statusLine_ += "  " + localizedText("battle.return", "Enter/Esc: 필드 복귀");
	else
		statusLine_ += "  " + localizedText("battle.controls", "선택: Space  취소: Esc");
}

void BattleController::clearSelection()
{
	selected_.reset();
	pending_.reset();
	moveTiles_ = {};
	attackTargetIds_.clear();
	commandIndex_ = 0;
	commandSkill_.clear();
	inputState_ = BattleInputState::FreeCursor;
}

void BattleController::moveCursor(Cell step)
{
	if (step.x == 0 && step.y == 0) return;
	Cell next = cursor_ + step;
	if (!session_.board().inBounds(next)) return;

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

	if (inputState_ == BattleInputState::UnitCommand && selected_)
	{
		const BattleUnit* unit = session_.unit(*selected_);
		const int count = unit ? static_cast<int>(commandChoices(*unit).size()) : 0;
		if (count > 0 && (step.y != 0 || step.x != 0))
		{
			if (step.x > 0 || step.y > 0) commandIndex_ = (commandIndex_ + 1) % count;
			else commandIndex_ = (commandIndex_ + count - 1) % count;
		}
		return;
	}

	cursor_ = next;
	focus_ = cursor_;
}

namespace
{
constexpr float kActionHoldSeconds = 0.40f;
constexpr float kEnemyThinkSeconds = 0.25f;
}

void BattleController::beginAnimating(CommandResult result)
{
	animating_ = std::move(result);
	animTimer_ = kActionHoldSeconds;
	inputState_ = BattleInputState::Animating;
}

void BattleController::finishAnimating()
{
	animating_ = {};
	if (session_.phase() == BattlePhase::Finished)
	{
		if (!session_.living(Team::Enemy)) outcome_ = Outcome::Victory;
		else if (!session_.living(Team::Player)) outcome_ = Outcome::Defeat;
		inputState_ = BattleInputState::BattleEnded;
		refreshStatus();
		return;
	}
	if (session_.phase() == BattlePhase::EnemyPhase)
	{
		inputState_ = BattleInputState::EnemyThinking;
		refreshStatus();
		return;
	}
	inputState_ = BattleInputState::FreeCursor;
	selected_.reset();
	pending_.reset();
	moveTiles_ = {};
	attackTargetIds_.clear();
	refreshStatus();
}

void BattleController::tickEnemy()
{
	auto command = BattleAI::nextCommand(session_);
	if (!command)
	{
		// Safety: if AI finds nothing but phase is enemy, wait on first ready enemy.
		for (const auto& unit : session_.units())
		{
			if (unit.team == Team::Enemy && (unit.turnState == UnitTurnState::Ready || unit.turnState == UnitTurnState::Moved))
			{
				command = WaitCommand{ unit.id };
				break;
			}
		}
	}
	if (!command)
	{
		inputState_ = BattleInputState::FreeCursor;
		refreshStatus();
		return;
	}
	CommandResult result = session_.execute(*command);
	if (!result.ok)
	{
		// Force wait to avoid soft-lock.
		if (const auto* move = std::get_if<MoveCommand>(&*command))
			result = session_.execute(WaitCommand{ move->unit });
		else if (const auto* attack = std::get_if<AttackCommand>(&*command))
			result = session_.execute(WaitCommand{ attack->attacker });
		else if (const auto* skill = std::get_if<SkillCommand>(&*command))
			result = session_.execute(WaitCommand{ skill->caster });
	}
	if (result.ok) beginAnimating(std::move(result));
	else
	{
		inputState_ = BattleInputState::FreeCursor;
		refreshStatus();
	}
}

void BattleController::onCancel()
{
	if (inputState_ == BattleInputState::BattleEnded)
	{
		leave();
		return;
	}
	if (inputState_ == BattleInputState::Animating || inputState_ == BattleInputState::EnemyThinking)
		return;

	if (inputState_ == BattleInputState::ChoosingMove && pending_ && selected_)
	{
		clearSelection();
		refreshStatus();
		return;
	}
	if (inputState_ == BattleInputState::UnitCommand && pending_ && selected_)
	{
		if (!session_.revertMove(*pending_)) return;
		cursor_ = pending_->origin;
		moveTiles_ = session_.moveReach(*selected_);
		inputState_ = BattleInputState::ChoosingMove;
		attackTargetIds_.clear();
		refreshStatus();
		return;
	}
	if (inputState_ == BattleInputState::ChoosingTarget)
	{
		commandSkill_.clear();
		inputState_ = BattleInputState::UnitCommand;
		refreshStatus();
		return;
	}
	if (inputState_ == BattleInputState::UnitSelected || inputState_ == BattleInputState::ChoosingMove)
	{
		clearSelection();
		refreshStatus();
	}
}

void BattleController::onInteract()
{
	if (inputState_ == BattleInputState::BattleEnded)
	{
		leave();
		return;
	}
	if (inputState_ == BattleInputState::Animating || inputState_ == BattleInputState::EnemyThinking)
		return;
	if (!isPlayerTurn() && session_.phase() != BattlePhase::Finished) return;

	if (inputState_ == BattleInputState::FreeCursor || inputState_ == BattleInputState::UnitSelected)
	{
		const auto occ = session_.board().occupant(cursor_);
		if (!occ) return;
		const BattleUnit* unit = session_.unit(*occ);
		if (!unit || unit->team != Team::Player) return;
		if (unit->turnState != UnitTurnState::Ready) return;
		selected_ = unit->id;
		pending_ = PendingTurn{ unit->id, unit->cell, unit->direction, {} };
		moveTiles_ = session_.moveReach(unit->id);
		inputState_ = BattleInputState::ChoosingMove;
		refreshStatus();
		return;
	}

	if (inputState_ == BattleInputState::ChoosingMove && selected_)
	{
		const int width = session_.board().width();
		if (!moveTiles_.costSoFar.count(BattlePathfinder::key(cursor_, width)))
			return;
		if (cursor_ != pending_->origin)
		{
			CommandResult moved = session_.execute(MoveCommand{ *selected_, cursor_ });
			if (!moved.ok) return;
			pending_->selectedPath = BattlePathfinder::reconstructPath(moveTiles_, pending_->origin, cursor_, width);
		}
		else
		{
			// Stay in place without consuming move via execute; mark as Moved-equivalent for actions.
			BattleUnit* unit = session_.unit(*selected_);
			if (unit) unit->turnState = UnitTurnState::Moved;
		}
		attackTargetIds_ = session_.attackTargets(*selected_);
		commandSkill_.clear();
		if (const BattleUnit* unit = session_.unit(*selected_))
			commandIndex_ = attackTargetIds_.empty() ? static_cast<int>(commandChoices(*unit).size()) - 1 : 0;
		inputState_ = BattleInputState::UnitCommand;
		refreshStatus();
		return;
	}

	if (inputState_ == BattleInputState::UnitCommand && selected_)
	{
		const BattleUnit* unit = session_.unit(*selected_);
		if (!unit) return;
		const auto choices = commandChoices(*unit);
		if (commandIndex_ < 0 || commandIndex_ >= static_cast<int>(choices.size())) return;
		const CommandChoice& choice = choices[static_cast<std::size_t>(commandIndex_)];
		if (choice.wait)
		{
			CommandResult waited = session_.execute(WaitCommand{ *selected_ });
			if (waited.ok) beginAnimating(std::move(waited));
			return;
		}
		commandSkill_ = choice.skillId;
		attackTargetIds_ = choice.skillId.empty()
			? session_.attackTargets(*selected_)
			: session_.skillTargets(*selected_, choice.skillId);
		if (attackTargetIds_.empty())
		{
			commandSkill_.clear();
			return;
		}
		if (const BattleUnit* target = session_.unit(attackTargetIds_.front()))
			cursor_ = target->cell;
		inputState_ = BattleInputState::ChoosingTarget;
		refreshStatus();
		return;
	}

	if (inputState_ == BattleInputState::ChoosingTarget && selected_)
	{
		const auto occ = session_.board().occupant(cursor_);
		if (!occ) return;
		if (std::find(attackTargetIds_.begin(), attackTargetIds_.end(), *occ) == attackTargetIds_.end())
			return;
		CommandResult acted = commandSkill_.empty()
			? session_.execute(AttackCommand{ *selected_, *occ })
			: session_.execute(SkillCommand{ *selected_, *occ, commandSkill_ });
		if (acted.ok) beginAnimating(std::move(acted));
	}
}

void BattleController::hoverCell(std::optional<Cell> cell)
{
	if (!active_ || !cell) return;
	if (inputState_ == BattleInputState::Animating || inputState_ == BattleInputState::EnemyThinking
		|| inputState_ == BattleInputState::BattleEnded || inputState_ == BattleInputState::UnitCommand)
		return;
	if (!session_.board().inBounds(*cell)) return;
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
	if (!active_) return;
	if (!primary)
	{
		onCancel();
		return;
	}
	if (inputState_ == BattleInputState::BattleEnded)
	{
		onInteract();
		return;
	}
	if (inputState_ == BattleInputState::Animating || inputState_ == BattleInputState::EnemyThinking)
		return;
	if (!cell || !session_.board().inBounds(*cell)) return;

	if (inputState_ == BattleInputState::UnitCommand && selected_)
	{
		const auto occ = session_.board().occupant(*cell);
		if (occ && std::find(attackTargetIds_.begin(), attackTargetIds_.end(), *occ) != attackTargetIds_.end())
		{
			if (const BattleUnit* target = session_.unit(*occ))
			{
				cursor_ = target->cell;
				focus_ = cursor_;
			}
			CommandResult acted = commandSkill_.empty()
				? session_.execute(AttackCommand{ *selected_, *occ })
				: session_.execute(SkillCommand{ *selected_, *occ, commandSkill_ });
			if (acted.ok) beginAnimating(std::move(acted));
			return;
		}
		if (const BattleUnit* unit = session_.unit(*selected_); unit && *cell == unit->cell)
		{
			cursor_ = *cell;
			focus_ = cursor_;
			commandIndex_ = static_cast<int>(commandChoices(*unit).size()) - 1;
			onInteract();
		}
		return;
	}

	hoverCell(cell);
	focus_ = cursor_;
	onInteract();
}

void BattleController::update(float deltaSeconds, KeyManager& keys)
{
	if (!active_) return;

	if (inputState_ == BattleInputState::Animating)
	{
		animTimer_ -= deltaSeconds;
		if (animTimer_ <= 0.f) finishAnimating();
		presentation_.update(deltaSeconds, session_);
		refreshStatus();
		return;
	}

	if (inputState_ == BattleInputState::EnemyThinking)
	{
		animTimer_ -= deltaSeconds;
		if (animTimer_ <= 0.f)
		{
			animTimer_ = kEnemyThinkSeconds;
			tickEnemy();
		}
		presentation_.update(deltaSeconds, session_);
		refreshStatus();
		return;
	}

	if (keys.pressed(KeyAction::Cancel)) onCancel();
	if (keys.pressed(KeyAction::Interact)) onInteract();
	if (keys.pressed(KeyAction::MoveUp)) moveCursor({ 0, -1 });
	if (keys.pressed(KeyAction::MoveDown)) moveCursor({ 0, 1 });
	if (keys.pressed(KeyAction::MoveLeft)) moveCursor({ -1, 0 });
	if (keys.pressed(KeyAction::MoveRight)) moveCursor({ 1, 0 });
	presentation_.update(deltaSeconds, session_);
	refreshStatus();
}
}
