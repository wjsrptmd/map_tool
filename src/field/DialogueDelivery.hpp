#pragma once
#include <SFML/Audio.hpp>
#include <SFML/Graphics.hpp>
#include <filesystem>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace maptool
{
class Story;

// Presentation of one localized line. Neither the story cursor nor the save data
// depends on the number of characters revealed so far.
class DialogueDelivery
{
public:
	void load(const std::filesystem::path& folder, const Story& story);
	void begin(const std::string& speaker, const std::string& key, const std::string& text);
	void clear();
	void setVolume(float volume) { master_ = volume; }
	void update(float seconds);
	bool typing() const { return shown_ < text_.size(); }
	bool reveal();
	std::optional<sf::Sprite> portrait() const;
	void drawBubble(sf::RenderTarget& out, sf::Vector2f anchor) const;
	void drawText(sf::RenderTarget& out, sf::Text& wrapped) const;
	void test(sf::RenderTarget& out, const sf::Font& font);

private:
	struct Style
	{
		std::string expression, bubble, voice;
		float speed = 0.f, pause = .12f, interval = .105f, volume = .3f;
		sf::Color accent{255, 210, 111};
		std::map<std::string, std::vector<std::string>> emphasis;
	};
	struct Frame
	{
		std::string file;
		sf::IntRect rect;
	};
	struct Bubble
	{
		std::vector<std::string> rows;
		sf::Color ink;
	};
	struct Speaker
	{
		Style style;
		std::map<std::string, Frame> frames;
	};
	struct Tick
	{
		sf::SoundBuffer buffer;
		std::optional<sf::Sound> sound;
	};
	Style defaults_, style_;
	std::map<std::string, Speaker> speakers_;
	std::map<std::string, Style> lines_;
	std::map<std::string, Bubble> bubbles_;
	std::map<std::string, sf::Texture> textures_;
	std::map<std::string, std::unique_ptr<Tick>> ticks_;
	std::string speaker_;
	std::u32string text_;
	std::vector<bool> marked_;
	std::size_t shown_ = 0;
	float master_ = 0.f, next_ = 0.f, cooldown_ = 0.f, age_ = 0.f;
};
}
