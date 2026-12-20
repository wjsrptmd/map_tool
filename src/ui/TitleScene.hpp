#pragma once
#include <SFML/Graphics.hpp>
#include <filesystem>
#include <optional>
#include <vector>

namespace maptool
{
struct UiResources;

struct TitleStyle
{
	struct Button
	{
		sf::Color top, bottom, edge, inset, accent, text;
	};
	sf::Vector2f logoCenter{ 380.f, 199.f }, logoSize{ 680.f, 340.f };
	sf::Color logoText{ 255, 239, 190 }, logoOutline{ 17, 27, 75 };
	sf::Vector2f buttonOrigin{ 184.f, 395.f }, buttonSize{ 392.f, 78.f };
	float buttonStep = 96.f;
	int fontSize = 34;
	bool showStars = true;
	sf::Color shadow{ 6, 12, 40, 92 }, selectedStar{ 255, 249, 204 };
	Button normal{ {26,54,102,232}, {10,23,59,239}, {235,208,149}, {154,199,244,86}, {235,208,149}, {255,249,225} };
	Button selected{ {255,248,213}, {247,201,112}, {255,243,184}, {153,95,33,160}, {159,100,33}, {22,36,70} };
};

// All simulation coordinates use the native pixels of the background and actor layers.
class TitleScene
{
public:
	TitleScene(const std::filesystem::path& ui, sf::Vector2f canvas, const sf::Font& font, const UiResources& resources);
	const TitleStyle& style() const { return style_; }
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

	TitleStyle style_;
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
