#pragma once
#include "Camera.hpp"
#include "battle/BattleScene.hpp"
#include "field/FieldController.hpp"
#include "ui/FieldMenu.hpp"
#include "service/CharacterService.hpp"
#include "service/WorldAudio.hpp"
#include "manager/DialogueManager.hpp"
#include "manager/KeyManager.hpp"
#include "manager/MapManger.hpp"
#include "manager/ObjectManager.hpp"
#include "model/PartyMember.hpp"
#include <SFML/Graphics.hpp>
#include <cstdint>
#include <string>
#include <vector>

namespace maptool
{
enum class GameMode
{
	Field,
	Dialogue,
	Battle,
	Result
};

// Values read from resources/config/game_config.json.
struct GameSettings
{
	std::string project;
	bool debugMode = false;
	std::optional<std::string> trainingPreset;
	bool checkTraining = false;
	Cell viewShift;
	int chapter = 1;
	Cell startMap;
	std::string characterId;
	float speed = 1.f;          // global time scale (anim + battle pacing)
	float characterSpeed = 0.f; // field move speed from character.speed
	float cameraZoom = 1.f;     // field and battle camera zoom (>1 in, <1 out)
	std::uint8_t occlusionAlpha = 160;
	float occlusionFadeSpeed = 8.f;
	int battleRadius = 4;
	std::vector<PartyMember> party;
};

// Owns shared world services and switches Field / Dialogue / Battle controllers.
class Game
{
public:
	Game();
	int run(const GameSettings& settings, bool demoSelfTest = false);

private:
	static sf::Color toSf(Color color);
	bool loadDialogueFont();
	void applyLanguage(const Language& language, sf::RenderWindow& window, bool persist = true);
	std::string windowTitle() const;
	void openChapter(const GameSettings& settings);
	SaveRecord captureSave() const;
	void restoreSave(const SaveRecord& record);
	void applyPartyEdits();
	bool handleSaveRequest(const SaveRequest& request);
	void startContactBattle(const CharacterService::FieldBattleContact& contact);
	void applyFieldBattlePositions();
	void returnFromBattle();
	void refreshStory();
	void updateField(float seconds);
	void updateStory();
	void updateAudio(float seconds, float gain, bool focused);
	float battleZoom() const;
	void drawBattle(sf::RenderTarget& target);
	std::shared_ptr<const BattleMapDefinition> storyFieldMap(const StoryBattle& battle) const;
	void startStoryBattle();
	void showBattleCue(OpeningCue cue);
	void finishStoryBattle(bool won);
	bool showTitle(sf::RenderWindow& window, bool selfTest);
	void testBattleRules(const std::string& lead, const std::string& opponent);
	void testStory(sf::RenderWindow& window);
	int play(const GameSettings& settings, bool demoSelfTest);

	MapManger maps_;
	ObjectManager objects_;
	CharacterManager characters_;
	CharacterService service_;
	KeyManager keys_;
	DialogueManager dialogues_;
	Camera camera_;
	sf::Font dialogueFont_;
	std::filesystem::path dialogueFontPath_;
	FieldController field_;
	FieldMenu menu_;
	BattleScene battle_;
	std::optional<ObjectShadows> arenaShadows_;
	GameMode mode_ = GameMode::Field;
	GameSettings settings_;
	Story story_;
	WorldAudio audio_;
	StoryState state_;
	ItemCatalog catalog_;
	Inventory bag_;
	const StoryEvent* running_ = nullptr;
	const StoryEvent* retry_ = nullptr;
	bool victory_ = false;
	int battleOption_ = -1;
	Cell storyMap_;
	std::optional<SaveService> saves_;
};
}
