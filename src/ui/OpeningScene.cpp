#include "OpeningScene.hpp"
#include "../render/ArtPalette.hpp"
#include "UiFrame.hpp"
#include "UiResources.hpp"
#include "../model/Localization.hpp"
#include "../util/Log.hpp"
#include <nlohmann/json.hpp>
#include <algorithm>
#include <cmath>
#include <fstream>
#include <stdexcept>

namespace maptool
{
namespace
{
float fade(float start, float finish, float now)
{
	const float f = std::clamp((now - start) / (finish - start), 0.f, 1.f);
	return f * f * (3.f - 2.f * f);
}

std::uint8_t opacity(float level)
{
	return static_cast<std::uint8_t>(255.f * std::clamp(level, 0.f, 1.f) + .5f);
}

void centered(sf::Text& text, const std::string& key, float spacing)
{
	const auto line = localizedText(key);
	text.setString(sf::String::fromUtf8(line.begin(), line.end()));
	text.setLetterSpacing(spacing);
	const auto bounds = text.getLocalBounds();
	const auto center = bounds.getCenter();
	text.setOrigin({ std::round(center.x), std::round(center.y) });
	if (bounds.size.x > 1450.f)
	{
		const auto scale = 1450.f / bounds.size.x;
		text.setScale({ scale, scale });
	}
}
}

OpeningScene::OpeningScene(const std::filesystem::path& file, const sf::Font& font, const UiResources& ui, bool testing)
	: chapter_(font, {}, 38), title_(font, {}, 78)
{
	std::ifstream input(file);
	const auto data = nlohmann::json::parse(input);
	if (data.at("version") != 1) throw std::runtime_error("unsupported opening version");
	auto path = [&](const char* field) {
		const std::filesystem::path relative(data.at(field).get<std::string>());
		if (relative.empty() || relative.has_root_path() || std::find(relative.begin(), relative.end(), "..") != relative.end())
			throw std::runtime_error(std::string(field) + " must be a chapter-relative path");
		return file.parent_path() / relative;
	};
	fade_ = data.at("fadeSeconds").get<float>();
	card_ = data.at("cardAt").get<float>();
	reveal_ = data.at("revealAt").get<float>();
	end_ = data.at("duration").get<float>();
	if (!(fade_ > 0.f && fade_ < card_ && card_ < reveal_ && reveal_ < end_ && std::isfinite(end_)))
		throw std::runtime_error("expected 0 < fadeSeconds < cardAt < revealAt < duration");
	// Preserve the original timing for chapters that omit the optional durations.
	const float span = reveal_ - card_;
	cardReady_ = card_ + data.value("cardFadeInSeconds", span * .28f);
	cardFadeOut_ = reveal_ - data.value("cardFadeOutSeconds", span * .21f);
	if (!(card_ < cardReady_ && cardReady_ <= cardFadeOut_ && cardFadeOut_ < reveal_))
		throw std::runtime_error("cardFadeInSeconds and cardFadeOutSeconds must be positive and fit between cardAt and revealAt");
	centered(chapter_, data.at("chapterKey").get<std::string>(), 1.32f);
	centered(title_, data.at("titleKey").get<std::string>(), 1.08f);
	const auto image = path("image");
	if (!loadArtTexture(image_,image)) throw std::runtime_error("cannot load " + image.generic_string());
	// Extra assets may fail independently. A still image with the chapter title can always play.
	auto warn = [&](const std::string& message) {
		if (testing) throw std::runtime_error(message);
		Log::warning(file.generic_string() + ": " + message);
	};
	if (data.contains("nextImage") && !loadArtTexture(next_,path("nextImage")))
		warn("cannot load " + path("nextImage").generic_string());
	if (data.contains("effect"))
	{
		const auto shader = path("effect");
		if (sf::Shader::isAvailable() && effect_.emplace().loadFromFile(shader, sf::Shader::Type::Fragment))
			effect_->setUniform("texture", sf::Shader::CurrentTexture);
		else
		{
			effect_.reset();
			warn("cannot run " + shader.generic_string() + ", using still image");
		}
	}
	if (ui.audio && (testing || ui.musicVolume() > 0.f) && data.contains("soundtrack"))
	{
		const auto track = path("soundtrack");
		try
		{
			if (!track_.emplace().loadFromFile(track)) throw std::runtime_error("cannot decode audio");
			voice_.emplace(*track_).setVolume(ui.musicVolume());
		}
		catch (const std::exception& error)
		{
			warn(track.generic_string() + ": " + error.what());
		}
	}
}

void OpeningScene::start()
{
	if (voice_) voice_->play();
}

void OpeningScene::setPaused(bool paused)
{
	if (!voice_) return;
	if (paused) voice_->pause();
	else if (voice_->getStatus() == sf::Sound::Status::Paused) voice_->play();
}

void OpeningScene::draw(sf::RenderTarget& out, float seconds)
{
	const auto size = out.getView().getSize();
	const auto center = size * .5f;
	// Dip to black between the two characters, who occupy the same side of the frame.
	const float cut = titleFade();
	if (seconds < cut)
	{
		sf::RectangleShape shade(size);
		shade.setFillColor({ 0, 0, 0, opacity(fade(0.f, cut, seconds)) });
		out.draw(shade);
		return;
	}
	const float scene = fade(cut, fade_, seconds);
	const float card = fade(card_, cardReady_, seconds);
	const float blackout = fade(cardFadeOut_, reveal_, seconds);
	const bool reveal = seconds >= reveal_;
	const auto& texture = reveal ? next_ : image_;
	out.clear(sf::Color::Black);
	if (texture.getSize().x)
	{
		const sf::Vector2f pixels(texture.getSize());
		const float fit = std::min(size.x / pixels.x, size.y / pixels.y);
		sf::Sprite art(texture);
		art.setScale({ fit, fit });
		art.setPosition((size - pixels * fit) * .5f);
		const float level = reveal ? fade(reveal_, std::lerp(reveal_, end_, .69f), seconds) : scene;
		art.setColor({ 255, 255, 255, opacity(level) });
		sf::RenderStates states;
		if (!reveal && effect_)
		{
			effect_->setUniform("seconds", seconds);
			states.shader = &*effect_;
		}
		out.draw(art, states);
	}
	if (reveal || card <= 0.f) return;

	sf::RectangleShape veil(size);
	veil.setFillColor({ 4, 7, 31, opacity(.92f * card) });
	out.draw(veil);
	const auto alpha = opacity(card);
	const sf::Color gold{ 255, 212, 125, alpha };
	const auto header = center - sf::Vector2f{ 0.f, 67.f };
	chapter_.setPosition(header);
	chapter_.setFillColor(gold);
	out.draw(chapter_);
	const float offset = chapter_.getGlobalBounds().size.x * .5f + 35.f;
	for (float side : { -1.f, 1.f })
	{
		const auto star = header + sf::Vector2f{ side * offset, 0.f };
		drawUiStar(out, star, 12.f * card, gold);
		sf::RectangleShape rule({ 122.f * card, 2.f });
		rule.setOrigin({ side < 0.f ? rule.getSize().x : 0.f, 1.f });
		rule.setPosition(star + sf::Vector2f{ side * 20.f, 0.f });
		rule.setFillColor({ 241, 195, 114, opacity(.72f * card) });
		out.draw(rule);
	}
	title_.setPosition(center + sf::Vector2f{ 0.f, std::round(39.f + 12.f * (1.f - card)) });
	title_.setFillColor({ 255, 246, 213, opacity(fade(.12f, 1.f, card)) });
	out.draw(title_);
	if (blackout > 0.f)
	{
		veil.setFillColor({ 0, 0, 0, opacity(blackout) });
		out.draw(veil);
	}
}
}
