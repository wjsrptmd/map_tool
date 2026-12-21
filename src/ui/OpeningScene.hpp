#pragma once
#include <SFML/Audio.hpp>
#include <SFML/Graphics.hpp>
#include <filesystem>
#include <optional>

namespace maptool
{
struct UiResources;

// Optional new-game interlude. Times are seconds from the title confirmation.
class OpeningScene
{
public:
	OpeningScene(const std::filesystem::path& file, const sf::Font& font, const UiResources& ui, bool testing);
	void start();
	void setPaused(bool paused);
	void draw(sf::RenderTarget& out, float seconds);
	float titleFade() const { return fade_ * .45f; }
	float cardTime() const { return card_; }
	float cardFadeOutTime() const { return cardFadeOut_; }
	float revealTime() const { return reveal_; }
	float duration() const { return end_; }

private:
	sf::Texture image_, next_;
	std::optional<sf::Shader> effect_;
	sf::Text chapter_, title_;
	std::optional<sf::SoundBuffer> track_;
	std::optional<sf::Sound> voice_;
	float fade_, card_, cardReady_, cardFadeOut_, reveal_, end_;
};
}
