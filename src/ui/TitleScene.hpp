#pragma once
#include <SFML/Graphics.hpp>
#include <filesystem>
#include <optional>
#include <vector>

namespace maptool
{
// All simulation coordinates use the native pixels of the background and actor layers.
class TitleScene
{
public:
	TitleScene(const std::filesystem::path& ui, sf::Vector2f canvas, const sf::Font& font);
	void refreshLanguage(const std::filesystem::path& ui, const sf::Font& font);
	bool animated() const { return actor_.getSize().x != 0; }
	const std::vector<float>& blinkTimes() const { return blinks_; }
	void draw(sf::RenderTarget& out, float seconds, bool showLogo);
	float periodSeconds() const { return periodSeconds_; }
	bool hasStar() const { return star_.has_value(); }

private:
	struct Star
	{
		sf::Vector2f center, reflection;
		float radius, bob;
	};
	struct Binding
	{
		std::size_t vertex;
		float distance, weight;
	};
	struct Strand
	{
		sf::Vector2f axis;
		float length, bend, depth, delay;
		std::vector<Binding> bindings;
	};
	struct Shoulder
	{
		std::size_t vertex;
		sf::Vector2f lift;
	};
	struct Eye
	{
		sf::Texture half, closed;
		sf::VertexArray patch{ sf::PrimitiveType::Triangles };
	};
	void drawBlink(sf::RenderTarget& out, float seconds) const;
	void pose(float phase);
	void drawStar(sf::RenderTarget& out, float phase) const;

	sf::Texture sky_, actor_, logo_;
	std::optional<sf::Text> title_;
	sf::Transform placement_;
	sf::VertexArray mesh_{ sf::PrimitiveType::TriangleStrip };
	std::vector<Strand> wind_;
	std::vector<Shoulder> shoulders_;
	std::vector<float> blinks_;
	std::vector<Eye> eyes_;
	float periodSeconds_ = 8.f; // Default for version 1 scenes without an explicit duration.
	std::optional<Star> star_;
};
}
