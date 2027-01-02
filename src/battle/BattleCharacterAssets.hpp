#pragma once
#include "../manager/CharacterManager.hpp"
#include "../model/Character.hpp"
#include <SFML/Graphics.hpp>
#include <map>
#include <string>
#include <vector>

namespace maptool
{
struct ResolvedBattleAnimation
{
	const Animation* animation = nullptr;
	bool mirrored = false;
	std::string facingKey;
};

struct BattleSpriteSheet
{
	sf::Texture texture;
	std::vector<EquipmentLayer> layers;
	std::vector<float> topInsets; // Visible top of each frame in logical pixels.
};

// Shared battle character definitions and SFML textures for Presentation + Renderer.
class BattleCharacterAssets
{
public:
	explicit BattleCharacterAssets(CharacterManager& characters);

	CharacterManager& characters() noexcept { return characters_; }
	const CharacterManager& characters() const noexcept { return characters_; }
	const CharacterConfig& sheet() const noexcept { return characters_.config(); }

	bool contains(const std::string& actorDefinitionId) const;
	const Character& character(const std::string& actorDefinitionId);
	const Animation* findAnimation(
		const std::string& actorDefinitionId,
		const std::string& state,
		const std::string& direction);

	ResolvedBattleAnimation resolveAnimation(
		const std::string& actorDefinitionId,
		const std::string& pose,
		const std::string& logicalDirection);

	const sf::Image& spritePixels(const sf::Texture& texture) const;
	const BattleSpriteSheet& spriteSheet(const Animation& animation);

	// Semantic + image checks for battle_idle front/back originals.
	void ensureBattleIdle(const std::string& actorDefinitionId);

	static void runSelfTests();

private:
	void validateAnchor(const Character& character) const;

	CharacterManager& characters_;
	std::map<std::string, BattleSpriteSheet> sheets_;
	mutable std::map<const sf::Texture*, sf::Image> spriteImages_;
};
}
