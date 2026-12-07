#pragma once
#include "Camera.hpp"
#include "service/CharacterService.hpp"
#include "manager/DialogueManager.hpp"
#include "manager/KeyManager.hpp"
#include "manager/MapManger.hpp"
#include "manager/ObjectManager.hpp"
#include <SFML/Graphics.hpp>
#include <cstdint>
#include <map>
#include <string>
#include <unordered_map>

namespace maptool
{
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
};

// Per-instance fade. The key is ObjectInstance::instanceId, never the shared object id.
struct ObjectRenderState
{
    float alpha = 255.f;
};

// Window, input, and drawing. Map data stays in MapManger.
class Game
{
public:
    Game();
    int run(const GameSettings& settings, bool selfTest);

private:
    class TilePictures
    {
    public:
        const sf::Texture* get(const MapManger& maps, const std::string& id);

    private:
        std::map<std::string, sf::Texture> loaded_;
    };

    static sf::Color toSf(Color color);
    static Cell directionStep(KeyAction action);
    const sf::Texture& spriteTexture(const Animation& animation);
    void drawTile(sf::RenderTarget& out, const sf::Texture* texture, sf::Vector2f position) const;
    void drawActor(sf::RenderTarget& out, const CharacterManager::Actor& actor, float tileX, float tileY, int camX, int camY);
    const sf::Texture& objectTexture(const ObjectInfo& info);
    void drawObject(sf::RenderTarget& out, const ObjectInstance& instance, int camX, int camY, std::uint8_t alpha);
    void updateObjectFade(float deltaSeconds);
    void drawGame(sf::RenderTarget& out);
    void drawLoading(sf::RenderTarget& out) const;
    void loadDialogueFont();
    void openDialogue(int speaker);
    void closeDialogue();
    void drawDialogue(sf::RenderTarget& out) const;
    void openChapter(const GameSettings& settings);
    bool checkPlacements(const GameSettings& settings);
    bool checkNpcMovement();
    bool checkKeys();
    bool checkDialogue();
    bool checkTerrain(int actorId, Cell start);
    bool checkPlayerGlide(int actorId, Cell start);
    bool checkRenderOrder(int actorId, Cell start);
    bool selfTest(const GameSettings& settings);
    int play(const GameSettings& settings);

    MapManger maps_;
    ObjectManager objects_;
    CharacterManager characters_;
    CharacterService service_;
    KeyManager keys_;
    DialogueManager dialogues_;
    sf::Font dialogueFont_;
    bool dialogueOpen_ = false;
    sf::String dialogueText_;
    Camera camera_;
    TilePictures pictures_;
    std::map<std::string, sf::Texture> sprites_;
    std::map<std::string, sf::Texture> objectTextures_;
    std::unordered_map<std::string, ObjectRenderState> objectRenderStates_;
    int fadeChapter_ = -1;
    int fadeMapX_ = -1;
    int fadeMapY_ = -1;
};
}
