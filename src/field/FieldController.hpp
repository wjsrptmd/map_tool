#pragma once
#include "../Camera.hpp"
#include "../manager/DialogueManager.hpp"
#include "../manager/KeyManager.hpp"
#include "../manager/MapManger.hpp"
#include "../manager/ObjectManager.hpp"
#include "../service/CharacterService.hpp"
#include <SFML/Graphics.hpp>
#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

namespace maptool
{
struct ObjectRenderState
{
	float alpha = 255.f;
};

// Field (and dialogue-on-field) frame: input, world update, and drawing.
// Game owns the managers and only switches modes; this controller runs while mode is Field or Dialogue.
class FieldController
{
public:
	FieldController(
		MapManger& maps,
		ObjectManager& objects,
		CharacterManager& characters,
		CharacterService& service,
		DialogueManager& dialogues,
		Camera& camera,
		sf::Font& dialogueFont);

	void onChapterOpened();
	void clearPlayerInput();
	void closeDialogue();
	bool dialogueOpen() const noexcept { return dialogueOpen_; }
	// Hostile instance that touched the player during the last update, if any.
	std::optional<int> pollBattleContact();
	void defeatHostile(const std::string& instanceId);
	void grantContactGrace(const std::string& instanceId);
	void grantContactGrace(const std::vector<std::string>& instanceIds);

	// Advance field or dialogue. Does nothing useful while maps are loading except that draw still works.
	void update(float deltaSeconds, KeyManager& keys);
	void draw(sf::RenderTarget& out);
	void drawLoading(sf::RenderTarget& out) const;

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
	void drawWorld(sf::RenderTarget& out);
	void openDialogue(int speaker);
	void showDialogueLine();
	void drawDialogue(sf::RenderTarget& out);

	MapManger& maps_;
	ObjectManager& objects_;
	CharacterManager& characters_;
	CharacterService& service_;
	DialogueManager& dialogues_;
	Camera& camera_;
	sf::Font& dialogueFont_;

	bool dialogueOpen_ = false;
	std::string dialogueLine_;
	sf::String dialogueWrapped_;
	unsigned dialogueWrappedSize_ = 0;
	float dialogueBobSeconds_ = 0.f;
	bool dialogueLastLine_ = false;
	int dialogueSpeaker_ = -1;
	TilePictures pictures_;
	std::map<std::string, sf::Texture> sprites_;
	std::map<std::string, sf::Texture> objectTextures_;
	std::unordered_map<std::string, ObjectRenderState> objectRenderStates_;
	int fadeChapter_ = -1;
	int fadeMapX_ = -1;
	int fadeMapY_ = -1;
};
}
