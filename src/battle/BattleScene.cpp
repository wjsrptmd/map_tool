#include "BattleScene.hpp"
#include "BattleSkills.hpp"
#include "../field/FieldView.hpp"
#include "../ui/UiResources.hpp"
#include "../util/Log.hpp"
#include <algorithm>
#include <cmath>
#include <limits>
#include <utility>

namespace maptool
{
namespace
{
sf::View hudView(sf::Vector2u window, sf::Vector2f canvas)
{
	sf::View view(canvas * 0.5f, canvas);
	view.setViewport(FieldViewTransform::fitViewport(window, canvas));
	return view;
}
}
BattleScene::BattleScene(CharacterManager& characters, const MapManger& maps)
	: assets_(characters)
	, controller_(assets_)
	, renderer_(assets_, maps)
{
}

void BattleScene::loadAudio(const UiResources& ui)
{
	controller_.setSoundPlayer({});
	fieldSounds_.clear();
	effectsVolume_ = 0.f;
	voices_.clear();
	if (!ui.audio) return;
	const auto load = [&](const std::optional<BattleSound>& cue) {
		if (!cue || cue->volume <= 0.f) return;
		try { voices_.try_emplace(cue->file, cue->file); }
		catch (const std::exception& error)
		{
			Log::warning("battle sound unavailable " + cue->file.generic_string() + ": " + error.what());
		}
	};
	const auto& bank = battleSounds();
	for (const auto& [actor, cue] : bank.entries)
	{
		if (assets_.contains(actor)) load(cue);
		else Log::warning("battle entry sound references unknown character " + actor);
	}
	for (const auto& [id, cue] : bank.items) load(cue);
	for (const auto& [actor, clips] : bank.basicMelee)
	{
		if (!assets_.contains(actor))
		{
			Log::warning("battle melee sound references unknown character " + actor);
			continue;
		}
		load(clips.swing);
		load(clips.hit);
	}
	for (const auto& [id, clips] : bank.skills)
	{
		load(clips.cast);
		load(clips.flight);
		load(clips.impact);
	}
	load(bank.hit);
	load(bank.critical);
	load(bank.miss);
	load(bank.immune);
	load(bank.resisted);
	load(bank.tick);
	if (const auto* defeat = enemyDefeatEffect()) load(defeat->sound);
	Log::info("loaded battle sounds " + std::to_string(voices_.size()));
	effectsVolume_ = ui.effectsVolume();
	controller_.setSoundPlayer([this](const BattleSound& cue) { playEffect(cue); });
}

void BattleScene::playEffect(const BattleSound& cue)
{
	if (effectsVolume_ <= 0.f) return;
	const auto it = voices_.find(cue.file);
	if (it == voices_.end()) return;
	auto& voice = it->second;
	voice.gain = cue.volume / 100.f;
	voice.sound.setVolume(effectsVolume_ * voice.gain);
	voice.sound.play();
}

void BattleScene::queueFieldSkill(const std::string& id)
{
	fieldSounds_.clear();
	fieldSoundTime_ = 0.f;
	const auto* skill = findSkillDefinition(id);
	if (!skill || effectsVolume_ <= 0.f) return;
	// There is no character wind-up in the picker. Start at the spell's cast phase.
	const auto& motion = skill->motion;
	const float impact = std::max(0.f,motion.cast) + motion.travel;
	const float recovery = motion.visual ? motion.visual->duration : .38f;
	fieldSounds_.skill(battleSounds(),id,motion,0.f,impact,recovery,true);
}

void BattleScene::queueFieldItem(const std::string& id)
{
	fieldSounds_.clear();
	fieldSoundTime_ = 0.f;
	if (effectsVolume_ > 0.f) fieldSounds_.item(battleSounds(),id,0.f);
}

void BattleScene::updateFieldSounds(float seconds)
{
	if (seconds <= 0.f || fieldSounds_.empty()) return;
	const float previous = fieldSoundTime_;
	fieldSoundTime_ += seconds * speed_;
	fieldSounds_.play(previous,fieldSoundTime_,[this](const BattleSound& cue) { playEffect(cue); });
	if (fieldSounds_.finished(fieldSoundTime_)) fieldSounds_.clear();
}

void BattleScene::setEffectsVolume(float volume)
{
	if (effectsVolume_ == volume) return;
	effectsVolume_ = volume;
	if (volume <= 0.f) fieldSounds_.clear();
	for (auto& [file, voice] : voices_)
	{
		if (voice.sound.getStatus() == sf::SoundSource::Status::Stopped) continue;
		if (volume == 0.f) voice.sound.stop();
		else voice.sound.setVolume(volume * voice.gain);
	}
}

void BattleScene::setSpeed(float speed)
{
	if (!(speed > 0.f)) maptool::fail("battle speed must be positive");
	speed_ = speed;
}

void BattleScene::startTraining(std::shared_ptr<const BattleMapDefinition> map, BattleSession session)
{
	leave();
	controller_.startTraining(std::move(map), std::move(session));
}

void BattleScene::startEncounter(
	const std::vector<BattleParticipant>& allies,
	const std::vector<BattleParticipant>& enemies)
{
	controller_.startEncounter(allies, enemies);
}

void BattleScene::startFieldEncounter(
	const std::vector<BattleParticipant>& allies,
	const std::vector<BattleParticipant>& enemies,
	BattleMapDefinition definition,
	Cell fieldOrigin,
	Cell allyCell,
	Cell enemyCell)
{
	controller_.startFieldEncounter(allies, enemies, std::move(definition), fieldOrigin, allyCell, enemyCell);
}

void BattleScene::startEncounterWithSeed(
	const std::vector<BattleParticipant>& allies,
	const std::vector<BattleParticipant>& enemies,
	std::uint64_t encounterSeed, const std::string& arena,
	std::shared_ptr<const BattleMapDefinition> fieldMap)
{
	controller_.startEncounterWithSeed(allies, enemies, encounterSeed, arena, std::move(fieldMap));
}

void BattleScene::update(float deltaSeconds, KeyManager& keys)
{
	const Cell cameraBefore = controller_.cameraCell();
	// Keyboard cycling takes over until the mouse moves again.
	if (controller_.inputState() == BattleInputState::UnitCommand && keys.pressed(KeyAction::BattleCommandNext))
		hudPointer_.reset();
	// Global speed scales idle frames, action holds, enemy think, and future move/attack tweens.
	controller_.update(deltaSeconds * speed_, keys);
	if (!pressing_ && controller_.cameraCell() != cameraBefore)
		cameraPan_ = {};
}

void BattleScene::hoverCell(std::optional<Cell> cell)
{
	controller_.hoverCell(cell);
}

void BattleScene::clickCell(std::optional<Cell> cell, bool primary)
{
	const Cell cameraBefore = controller_.cameraCell();
	controller_.clickCell(cell, primary);
	if (controller_.cameraCell() != cameraBefore)
		cameraPan_ = {};
}

void BattleScene::pressPrimary(sf::Vector2f design, std::optional<Cell> cell)
{
	if (controller_.entryRemaining() > 0.f || controller_.inputState() == BattleInputState::BattleEnded) return;
	pressing_ = true;
	dragged_ = false;
	pressDesign_ = design;
	lastDesign_ = design;
	pressCell_ = cell;
}

void BattleScene::dragPrimary(sf::Vector2f design)
{
	if (!pressing_) return;
	const sf::Vector2f step = design - lastDesign_;
	lastDesign_ = design;
	const sf::Vector2f total = design - pressDesign_;
	constexpr float kClickSlop = 12.f;
	if (total.x * total.x + total.y * total.y > kClickSlop * kClickSlop)
		dragged_ = true;
	if (dragged_)
		cameraPan_ += step;
}

void BattleScene::releasePrimary()
{
	if (!pressing_) return;
	pressing_ = false;
	const bool click = !dragged_;
	dragged_ = false;
	if (!click) return;
	clickCell(pressCell_, true);
}

void BattleScene::cancelPrimary()
{
	pressing_ = false;
	dragged_ = false;
	hudPress_.reset();
	hudPointer_.reset();
}

bool BattleScene::handleHudEvent(const sf::Event& event, const sf::RenderWindow& window, const UiResources& ui)
{
	if (!controller_.active() || controller_.entryRemaining() > 0.f || pressing_) return false;
	const auto hitAt = [&](sf::Vector2i pixel) {
		const auto view = hudView(window.getSize(), ui.canvas);
		if (!window.getViewport(view).contains(pixel)) return std::optional<BattleHudHit>{};
		return renderer_.hudHit(controller_, ui, window.mapPixelToCoords(pixel, view));
	};
	if (const auto* moved = event.getIf<sf::Event::MouseMoved>())
	{
		hudPointer_ = moved->position;
		const auto hit = hitAt(moved->position);
		if (!hudPress_ && hit && hit->commandFocus)
			controller_.focusCommand(*hit->commandFocus);
		if (!hudPress_ && hit && hit->control == BattleHudControl::Portrait && controller_.targetingItem())
			controller_.hoverCell(controller_.session().unit(hit->unitId)->cell);
		if (!hudPress_ && hit && hit->control == BattleHudControl::Entry)
			controller_.moveChoice(static_cast<int>(hit->choiceIndex) - static_cast<int>(controller_.choiceIndex()));
		return hudPress_.has_value() || hit.has_value();
	}
	if (const auto* pressed = event.getIf<sf::Event::MouseButtonPressed>())
	{
		if (pressed->button != sf::Mouse::Button::Left) return false;
		hudPointer_ = pressed->position;
		hudPress_ = hitAt(pressed->position);
		return hudPress_.has_value();
	}
	if (const auto* released = event.getIf<sf::Event::MouseButtonReleased>())
	{
		if (released->button != sf::Mouse::Button::Left || !hudPress_) return false;
		const auto armed = std::exchange(hudPress_, std::nullopt);
		const auto hit = hitAt(released->position);
		if (hit != armed) return true;
		switch (hit->control)
		{
		case BattleHudControl::Command: controller_.selectCommand(*hit->commandFocus); break;
		case BattleHudControl::Entry: controller_.selectChoice(hit->choiceIndex); break;
		case BattleHudControl::Portrait:
		{
			const auto* unit = controller_.session().unit(hit->unitId);
			if (!unit || unit->team != Team::Player) break;
			// Reuse map selection, including the movement and opening locks.
			if (controller_.targetingItem() || unit->turnState == UnitTurnState::Ready || controller_.selected() == unit->id)
			{
				controller_.clickCell(unit->cell, true);
				if (controller_.selected() == unit->id) cameraPan_ = {};
			}
			break;
		}
		case BattleHudControl::Rollback: clickCell(std::nullopt, false); break;
		case BattleHudControl::Return: controller_.finishResults(); break;
		case BattleHudControl::Surface: break;
		}
		hudPointer_ = released->position;
		return true;
	}
	if (const auto* wheel = event.getIf<sf::Event::MouseWheelScrolled>())
	{
		const auto hit = hitAt(wheel->position);
		if (hit && controller_.choosingList() && wheel->wheel == sf::Mouse::Wheel::Vertical)
			controller_.moveChoice(wheel->delta > 0.f ? -1 : 1);
		return hit.has_value();
	}
	return false;
}

std::optional<Cell> BattleScene::cellAt(sf::Vector2f design, sf::Vector2f origin,
	const BattleViewMetrics& metrics) const
{
	if (!controller_.active()) return std::nullopt;
	const BattleBoard& board = controller_.session().board();
	if (board.width() <= 0 || board.height() <= 0 || !(metrics.elevationStep > 0.f)) return std::nullopt;
	if (const auto hit = renderer_.unitAt(controller_, design - origin)) return hit;

	BattleProjection projection(metrics);
	const float localX = design.x - origin.x;
	const float localY = design.y - origin.y;
	const auto approx = projection.unproject(localX, localY, 0.f);
	int maxElevation = 0;
	for (int y = 0; y < board.height(); ++y)
		for (int x = 0; x < board.width(); ++x)
			maxElevation = std::max(maxElevation, board.at(Cell{ x, y }).elevation);
	const auto high = projection.unproject(localX, localY, static_cast<float>(maxElevation));
	const int firstX = std::max(0, static_cast<int>(std::ceil(approx.first - 0.5f)));
	const int firstY = std::max(0, static_cast<int>(std::ceil(approx.second - 0.5f)));
	const int lastX = std::min(board.width() - 1, static_cast<int>(std::floor(high.first + 0.5f)));
	const int lastY = std::min(board.height() - 1, static_cast<int>(std::floor(high.second + 0.5f)));

	std::optional<Cell> best;
	float bestDepth = -std::numeric_limits<float>::infinity();
	for (int y = firstY; y <= lastY; ++y)
	{
		for (int x = firstX; x <= lastX; ++x)
		{
			const float depth = projection.project(static_cast<float>(x), static_cast<float>(y)).y;
			const float level = std::clamp(
				(depth - localY) / metrics.elevationStep,
				0.f,
				static_cast<float>(board.at(Cell{ x, y }).elevation));
			if (!projection.hitTestCell(localX, localY, static_cast<float>(x), static_cast<float>(y), level))
				continue;
			if (!best || depth >= bestDepth)
			{
				best = Cell{ x, y };
				bestDepth = depth;
			}
		}
	}
	return best;
}

sf::Vector2f BattleScene::frameOrigin(sf::Vector2f viewCenter, const BattleViewMetrics& metrics, float zoom) const
{
	BattleProjection projection(metrics);
	// Keep the board stationary between commands when the whole arena fits.
	// Use the same origin for input, drawing and the story preview.
	const auto& map = controller_.mapDefinition();
	if (controller_.session().tactics().teamTurns && !map.fieldMovement
		&& (map.width + map.height) * metrics.tileWidth * zoom <= 4.f * viewCenter.x)
	{
		const auto bounds = projection.boardBounds(map);
		if (bounds.height * zoom <= 2.f * viewCenter.y)
			return viewCenter + cameraPan_ - sf::Vector2f{ bounds.left + bounds.width * .5f,
				bounds.top + bounds.height * .5f };
	}
	const Cell cursor = controller_.cameraCell();
	float elevation = 0.f;
	const BattleBoard& board = controller_.session().board();
	if (board.inBounds(cursor))
		elevation = static_cast<float>(board.at(cursor).elevation);
	const auto foot = projection.project(static_cast<float>(cursor.x), static_cast<float>(cursor.y), elevation);
	return { viewCenter.x - foot.x + cameraPan_.x, viewCenter.y - foot.y + cameraPan_.y };
}

void BattleScene::draw(sf::RenderTarget& target, sf::Vector2f origin, const BattleViewMetrics& metrics,
	const UiResources& ui, const ObjectShadows* shadows, const ShadowSettings& settings)
{
	BattleProjection projection(metrics);
	renderer_.draw(target, controller_, projection, origin, ui, hudView(target.getSize(), ui.canvas), shadows, settings);
}

void BattleScene::drawHud(sf::RenderTarget& target, const UiResources& ui, const sf::Font& fallback, const KeyManager& keys)
{
	// The HUD portrait uses battle_idle and could reveal equipment before it appears.
	if (controller_.entryRemaining() > 0.f) return;
	const auto previous = target.getView();
	const auto view = hudView(target.getSize(), ui.canvas);
	target.setView(view);
	std::optional<sf::Vector2f> pointer;
	if (!pressing_ && hudPointer_ && target.getViewport(view).contains(*hudPointer_))
		pointer = target.mapPixelToCoords(*hudPointer_, view);
	const auto keyLabel = [&](KeyAction action) {
		const auto name = KeyManager::keyName(keys.binding(action));
		const auto found = ui.keyLabels.find(name);
		return found == ui.keyLabels.end() ? name : found->second;
	};
	renderer_.drawHud(target, controller_, ui, fallback, keyLabel(KeyAction::Interact), keyLabel(KeyAction::Cancel),
		keyLabel(KeyAction::BattleCommandNext), pointer);
	target.setView(previous);
}

void BattleScene::runAnimationSelfTests(const std::string& lead, const std::string& opponent)
{
	controller_.runAnimationSelfTests(lead, opponent);
}

void BattleScene::leave()
{
	fieldSounds_.clear();
	for (auto& [file, voice] : voices_)
		if (voice.sound.getStatus() != sf::SoundSource::Status::Stopped) voice.sound.stop();
	cancelPrimary();
	cameraPan_ = {};
	renderer_.setHintTop(0.f);
	controller_.leave();
}

bool BattleScene::active() const noexcept
{
	return controller_.active();
}

BattleController::Outcome BattleScene::outcome() const noexcept
{
	return controller_.outcome();
}

const std::vector<std::string>& BattleScene::encounterEnemyInstanceIds() const noexcept
{
	return controller_.encounterEnemyInstanceIds();
}

const std::optional<Cell>& BattleScene::fieldOrigin() const noexcept
{
	return controller_.fieldOrigin();
}

const BattleSession& BattleScene::session() const noexcept
{
	return controller_.session();
}

const BattleMapDefinition& BattleScene::mapDefinition() const
{
	return controller_.mapDefinition();
}

BattleViewRect BattleScene::viewBounds(const BattleViewMetrics& metrics) const
{
	return renderer_.viewBounds(mapDefinition(), metrics);
}
}
