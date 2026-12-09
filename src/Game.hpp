#pragma once
#include "Camera.hpp"
#include "battle/BattleController.hpp"
#include "battle/BattleRenderer.hpp"
#include "field/FieldController.hpp"
#include "service/CharacterService.hpp"
#include "manager/DialogueManager.hpp"
#include "manager/KeyManager.hpp"
#include "manager/MapManger.hpp"
#include "manager/ObjectManager.hpp"
#include <SFML/Graphics.hpp>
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

// Values read from src/game_config.json.
struct GameSettings
{
	std::string project;
	bool debugMode = false;
	Cell viewShift;
	int chapter = 1;
	Cell startMap;
	std::string characterId;
	float speed = 0.f;
	std::vector<std::string> party;
};

// Owns shared world services and switches Field / Dialogue / Battle controllers.
class Game
{
public:
	Game();
	int run(const GameSettings& settings);

private:
	static sf::Color toSf(Color color);
	void loadDialogueFont();
	void openChapter(const GameSettings& settings);
	void startContactBattle(int enemyInstance);
	void returnFromBattle();
	int play(const GameSettings& settings);

	MapManger maps_;
	ObjectManager objects_;
	CharacterManager characters_;
	CharacterService service_;
	KeyManager keys_;
	DialogueManager dialogues_;
	Camera camera_;
	sf::Font dialogueFont_;
	FieldController field_;
	BattleController battle_;
	BattleRenderer battleRenderer_;
	GameMode mode_ = GameMode::Field;
	GameSettings settings_;
};
}
