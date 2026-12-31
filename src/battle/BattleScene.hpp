#pragma once
#include "BattleCharacterAssets.hpp"
#include "BattleController.hpp"
#include "BattleProjection.hpp"
#include "BattleRenderer.hpp"
#include "BattleTypes.hpp"
#include "../manager/CharacterManager.hpp"
#include "../manager/KeyManager.hpp"
#include <SFML/Audio/Sound.hpp>
#include <SFML/Audio/SoundBuffer.hpp>
#include <SFML/Graphics.hpp>
#include <cstdint>
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <vector>

namespace maptool
{
// Composition root for battle. Game owns only this object for combat.
class BattleScene
{
public:
	BattleScene(CharacterManager& characters, const MapManger& maps);

	void setSpeed(float speed);
	void loadAudio(const UiResources& ui);
	void setEffectsVolume(float volume);
	void queueFieldSkill(const std::string& id);
	void queueFieldItem(const std::string& id);
	void updateFieldSounds(float seconds);
	void setOpening(const BattleOpening& opening) { controller_.setOpening(opening); }
	OpeningCue takeOpeningCue() noexcept { return controller_.takeOpeningCue(); }
	float speed() const noexcept { return speed_; }

	void startTraining(std::shared_ptr<const BattleMapDefinition> map, BattleSession session);
	void setTrainingRoll(TrainingRoll roll) { controller_.setTrainingRoll(roll); }
	bool replayTrainingAction() { cancelPrimary(); return controller_.replayTrainingAction(); }
	void startEncounter(
		const std::vector<BattleParticipant>& allies,
		const std::vector<BattleParticipant>& enemies);
	void startEncounterWithSeed(
		const std::vector<BattleParticipant>& allies,
		const std::vector<BattleParticipant>& enemies,
		std::uint64_t encounterSeed, const std::string& arena = {},
		std::shared_ptr<const BattleMapDefinition> fieldMap = {});
	void startFieldEncounter(
		const std::vector<BattleParticipant>& allies,
		const std::vector<BattleParticipant>& enemies,
		BattleMapDefinition definition,
		Cell fieldOrigin,
		Cell allyCell,
		Cell enemyCell);
	const std::optional<Cell>& fieldOrigin() const noexcept;
	void update(float deltaSeconds, KeyManager& keys);
	void hoverCell(std::optional<Cell> cell);
	void clickCell(std::optional<Cell> cell, bool primary);
	void pressPrimary(sf::Vector2f design, std::optional<Cell> cell);
	void dragPrimary(sf::Vector2f design);
	void releasePrimary();
	void cancelPrimary();
	bool handleHudEvent(const sf::Event& event, const sf::RenderWindow& window, const UiResources& ui);
	bool panning() const noexcept { return pressing_; }
	std::optional<Cell> cellAt(sf::Vector2f design, sf::Vector2f origin,
		const BattleViewMetrics& metrics = {}) const;
	sf::Vector2f frameOrigin(sf::Vector2f viewCenter, const BattleViewMetrics& metrics, float zoom) const;
	void draw(sf::RenderTarget& target, sf::Vector2f origin, const BattleViewMetrics& metrics,
		const UiResources& ui, const ObjectShadows* shadows, const ShadowSettings& settings);
	void drawHud(sf::RenderTarget& target, const UiResources& ui, const sf::Font& fallback, const KeyManager& keys);
	void leave();
	void testFieldSounds(const std::string& item = {}, const std::string& skill = {});
	void runAnimationSelfTests(const std::string& lead, const std::string& opponent);
	std::map<std::string, int> playTestEncounter(const sf::RenderWindow& window, const UiResources& ui,
		bool expectDefeat, const std::string& preferSkill,
		const std::function<void(OpeningCue)>& show,
		const std::function<void(const std::string&)>& preview);

	bool active() const noexcept;
	BattleController::Outcome outcome() const noexcept;
	const std::vector<std::string>& encounterEnemyInstanceIds() const noexcept;
	const BattleSession& session() const noexcept;
	void usePartyResources(const ItemCatalog& catalog, const Inventory& bag, const std::string& keyItem = {})
	{
		controller_.usePartyResources(catalog, bag, keyItem);
	}
	const VictoryLoot& victoryLoot() const { return controller_.victoryLoot(); }
	void commitVictoryLoot(Inventory& bag) const { controller_.commitVictoryLoot(bag); }
	const BattleMapDefinition& mapDefinition() const;
	BattleViewRect viewBounds(const BattleViewMetrics& metrics = {}) const;

private:
	friend class BattleTraining;
	BattleCharacterAssets assets_;
	BattleController controller_;
	BattleRenderer renderer_;
	struct Voice
	{
		explicit Voice(const std::filesystem::path& path) : buffer(path), sound(buffer) {}
		sf::SoundBuffer buffer;
		sf::Sound sound;
		float gain = 1.f;
	};
	std::map<std::filesystem::path, Voice> voices_;
	void playEffect(const BattleSound& cue);
	ActionSounds fieldSounds_;
	float fieldSoundTime_ = 0.f;
	float effectsVolume_ = 0.f;
	float speed_ = 1.f;
	bool pressing_ = false;
	bool dragged_ = false;
	sf::Vector2f pressDesign_{};
	sf::Vector2f lastDesign_{};
	sf::Vector2f cameraPan_{};
	std::optional<Cell> pressCell_;
	std::optional<BattleHudHit> hudPress_;
	std::optional<sf::Vector2i> hudPointer_;
};
}
