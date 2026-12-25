#pragma once
#include "BattleScene.hpp"
#include <array>

namespace maptool
{
// Loaded only for --battle-test. Each preset owns its board and a pristine, unstarted session.
class BattleTraining
{
public:
	BattleTraining(const CharacterManager& characters, const UiResources& ui, const std::string& preset);
	void start(BattleScene& scene) const;
	bool handleEvent(const sf::Event& event, const sf::RenderWindow& window, BattleScene& scene);
	void draw(sf::RenderTarget& target, const sf::Font& font, const BattleScene& scene) const;
	void check(BattleScene& scene, const sf::RenderWindow& window, const std::function<void(const std::string&)>& capture);

private:
	struct Preset
	{
		std::string id;
		std::string label;
		std::shared_ptr<const BattleMapDefinition> map;
		BattleSession initial;
	};
	void load(const CharacterManager& characters, const std::string& preset);
	void command(int index, BattleScene& scene);
	const CharacterManager* characters_;
	const UiResources* ui_;
	sf::FloatRect title_, detail_;
	std::array<sf::FloatRect, 5> buttons_;
	std::vector<Preset> presets_;
	std::size_t current_ = 0;
	int criticalPercent_ = 150;
	int hovered_ = -1;
	int pressed_ = -1;
	std::string notice_;
};
}
