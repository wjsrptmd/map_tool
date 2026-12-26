#include "DialogueDelivery.hpp"
#include "../render/ArtPalette.hpp"
#include "../model/Localization.hpp"
#include "../service/Story.hpp"
#include "../util/Log.hpp"
#include <nlohmann/json.hpp>
#include <algorithm>
#include <cmath>
#include <fstream>
#include <string_view>

namespace maptool
{
namespace
{
using nlohmann::json;

void check(const json& row, std::initializer_list<std::string_view> allowed)
{
	if (!row.is_object()) fail("expected object");
	for (const auto& item : row.items())
		if (std::find(allowed.begin(), allowed.end(), item.key()) == allowed.end())
			fail("unknown property " + item.key());
}

sf::Color readColor(const json& value)
{
	if (!value.is_array() || value.size() != 3) fail("expected RGB");
	for (const auto& c : value)
		if (!c.is_number_integer() || c < 0 || c > 255) fail("invalid color component");
	return {value[0].get<std::uint8_t>(), value[1].get<std::uint8_t>(), value[2].get<std::uint8_t>()};
}

std::u32string unicode(const std::string& s)
{
	return sf::String::fromUtf8(s.begin(), s.end()).toUtf32();
}
}

void DialogueDelivery::load(const std::filesystem::path& folder, const Story& story)
{
	const auto file = folder / "dialogue.json";
	clear();
	*this = DialogueDelivery{};
	if (!std::filesystem::exists(file)) return;
	std::string context;
	try
	{
		const auto root = json::parse(std::ifstream(file));
		check(root, {"version", "defaults", "speakers", "bubbles", "lines"});
		if (root.at("version") != 1) fail("unsupported version");
		const auto path = [&](const std::string& name) {
			const auto rel = std::filesystem::path(std::u8string(name.begin(), name.end()));
			if (name.empty() || rel.has_root_path() || std::find(rel.begin(), rel.end(), "..") != rel.end())
				fail("expected chapter-relative asset path");
			return folder / rel;
		};
		const auto group = [&](const char* name) {
			context = name;
			auto rows = root.value(name, json::object());
			if (!rows.is_object()) fail("expected keyed object");
			if (rows.contains("")) fail("empty ID");
			return rows;
		};
		const auto bubbles = group("bubbles");
		for (const auto& [id, row] : bubbles.items())
		{
			context = "bubbles." + id;
			check(row, {"ink", "pixels"});
			auto& bubble = bubbles_[id];
			bubble.ink = readColor(row.at("ink"));
			bubble.rows = row.at("pixels").get<std::vector<std::string>>();
			if (bubble.rows.empty() || bubble.rows.size() > 20) fail("expected 1-20 pixel rows");
			for (const auto& pixels : bubble.rows)
				if (pixels.empty() || pixels.size() > 20 || pixels.size() != bubble.rows[0].size()
					|| pixels.find_first_not_of(".#") != std::string::npos)
					fail("expected a rectangular pixel grid of . and #");
		}
		const auto patch = [&](const json& row, Style& style) {
			check(row, {"expression", "bubble", "voice", "speed", "pause", "interval", "volume", "accent", "emphasis"});
			const auto id = [&](const char* key, std::string& target) {
				if (!row.contains(key)) return;
				const auto& value = row.at(key);
				target = value.is_null() ? "" : value.get<std::string>();
			};
			id("expression", style.expression);
			id("bubble", style.bubble);
			id("voice", style.voice);
			if (!style.bubble.empty() && !bubbles_.contains(style.bubble)) fail("unknown bubble " + style.bubble);
			if (!style.voice.empty() && !ticks_.contains(style.voice))
			{
				const auto source = path(style.voice);
				auto tick = std::make_unique<Tick>();
				if (std::filesystem::is_regular_file(source) && tick->buffer.loadFromFile(source))
					tick->sound.emplace(tick->buffer);
				else Log::warning("dialogue sound unavailable: " + style.voice);
				ticks_.emplace(style.voice, std::move(tick));
			}
			const auto number = [&](const char* key, float& value, float lo, float hi) {
				if (!row.contains(key)) return;
				const auto& n = row.at(key);
				if (!n.is_number() || n < lo || n > hi) fail(std::string("out of range: ") + key);
				value = n.get<float>();
			};
			number("speed", style.speed, 0.f, 300.f);
			number("pause", style.pause, 0.f, 2.f);
			number("interval", style.interval, .03f, 2.f);
			if (row.contains("volume"))
			{
				number("volume", style.volume, 0.f, 100.f);
				style.volume /= 100.f;
			}
			if (row.contains("accent")) style.accent = readColor(row.at("accent"));
			if (row.contains("emphasis"))
			{
				style.emphasis = row.at("emphasis").get<decltype(style.emphasis)>();
				for (const auto& [code, words] : style.emphasis)
					for (const auto& word : words)
						if (word.empty()) fail("empty emphasis phrase");
			}
		};
		context = "defaults";
		if (root.contains("defaults")) patch(root.at("defaults"), defaults_);
		const auto people = group("speakers");
		for (const auto& [id, row] : people.items())
		{
			context = "speakers." + id;
			check(row, {"image", "frames", "style"});
			auto& person = speakers_[id];
			person.style = defaults_;
			if (row.contains("style")) patch(row.at("style"), person.style);
			const auto frames = row.value("frames", json::object());
			if (!frames.is_object()) fail("expected frames object");
			for (const auto& [name, rect] : frames.items())
			{
				context = "speakers." + id + ".frames." + name;
				if (name.empty()) fail("empty expression ID");
				auto& frame = person.frames[name];
				frame.file = (rect.is_string() ? rect : row.at("image")).get<std::string>();
				const auto source = path(frame.file);
				auto [it, inserted] = textures_.try_emplace(frame.file);
				if (inserted)
				{
					if (std::filesystem::is_regular_file(source) && loadArtTexture(it->second,source))
						it->second.setSmooth(true);
					else Log::warning("dialogue image unavailable: " + frame.file);
				}
				const auto size = sf::Vector2i(it->second.getSize());
				frame.rect = {{0, 0}, size};
				if (rect.is_string()) continue;
				if (!rect.is_array() || rect.size() != 4) fail("expected [x,y,width,height] or image path");
				for (const auto& n : rect)
					if (!n.is_number_integer() || n < 0 || n > 65535) fail("invalid frame coordinate");
				const auto box = rect.get<std::array<int, 4>>();
				if (!box[2] || !box[3] || (size.x && (box[0] + box[2] > size.x || box[1] + box[3] > size.y)))
					fail("frame outside portrait image");
				frame.rect = {{box[0], box[1]}, {box[2], box[3]}};
			}
			if (!person.style.expression.empty() && !person.frames.contains(person.style.expression))
				fail("unknown speaker expression " + person.style.expression);
		}

		std::map<std::string, std::string> byKey;
		const auto collect = [&](const auto& sequence) {
			for (const auto& line : sequence)
				if (!line.action) byKey[line.text] = line.speaker;
		};
		for (const auto& e : story.events) collect(e.lines);
		for (const auto& [id, b] : story.battles) { collect(b.cast); collect(b.afterCast); collect(b.victory); collect(b.retry); }
		const auto lines = group("lines");
		for (const auto& [key, row] : lines.items())
		{
			context = "lines." + key;
			if (!byKey.contains(key)) fail("unknown story text");
			const auto person = speakers_.find(byKey.at(key));
			auto& style = lines_[key];
			style = person == speakers_.end() ? defaults_ : person->second.style;
			patch(row, style);
			if (!style.expression.empty() && (person == speakers_.end() || !person->second.frames.contains(style.expression)))
				fail("unknown expression " + style.expression + " for " + byKey.at(key));
		}
		Log::info("dialogue presentation loaded " + std::to_string(lines_.size()) + " line overrides");
	}
	catch (const std::exception& ex) { fail(file.generic_string() + " " + context + ": " + ex.what()); }
}

void DialogueDelivery::clear()
{
	if (auto it = ticks_.find(style_.voice); it != ticks_.end() && it->second->sound) it->second->sound->stop();
	style_ = {};
	speaker_.clear();
	text_.clear();
	marked_.clear();
	shown_ = 0;
	next_ = cooldown_ = age_ = 0.f;
}

void DialogueDelivery::begin(const std::string& speaker, const std::string& key, const std::string& text)
{
	clear();
	speaker_ = speaker;
	if (auto line = lines_.find(key); line != lines_.end()) style_ = line->second;
	else if (auto person = speakers_.find(speaker); person != speakers_.end()) style_ = person->second.style;
	else style_ = defaults_;
	text_ = unicode(text);
	marked_.assign(text_.size(), false);
	if (auto entry = style_.emphasis.find(activeLanguage().code); entry != style_.emphasis.end())
		for (const auto& word : entry->second)
		{
			const auto phrase = unicode(word);
			for (auto pos = text_.find(phrase); pos != std::u32string::npos; pos = text_.find(phrase, pos + phrase.size()))
				std::fill_n(marked_.begin() + pos, phrase.size(), true);
		}
	if (style_.speed == 0.f) shown_ = text_.size();
}

bool DialogueDelivery::reveal()
{
	if (!typing()) return false;
	shown_ = text_.size();
	return true;
}

void DialogueDelivery::setVolume(float volume)
{
	if (master_ == volume) return;
	master_ = volume;
	// A tick can still be sounding when the window loses focus or SFX are muted.
	const auto it = ticks_.find(style_.voice);
	if (it != ticks_.end() && it->second->sound)
		it->second->sound->setVolume(std::clamp(master_ * style_.volume, 0.f, 100.f));
}

void DialogueDelivery::update(float seconds)
{
	age_ += seconds;
	if (!typing()) return;
	next_ -= seconds;
	cooldown_ = std::max(0.f, cooldown_ - seconds);
	bool tick = false;
	while (typing() && next_ <= 0.f)
	{
		const auto c = text_[shown_++];
		next_ += 1.f / style_.speed;
		if (std::u32string_view(U".!?…,，。！？\n").find(c) != std::u32string_view::npos)
		{
			if (!typing() || c != text_[shown_]) next_ += style_.pause;
		}
		else if (c > U' ') tick = true;
	}
	// At most one tick per frame, even during time catch-up. Revealing a whole
	// line with confirm never queues a burst of sounds.
	if (!tick || cooldown_ > 0.f || style_.voice.empty() || master_ <= 0.f || style_.volume <= 0.f) return;
	auto& sound = ticks_.at(style_.voice)->sound;
	if (!sound) return;
	cooldown_ = style_.interval;
	sound->setVolume(std::clamp(master_ * style_.volume, 0.f, 100.f));
	sound->play();
}

std::optional<sf::Sprite> DialogueDelivery::portrait() const
{
	const auto person = speakers_.find(speaker_);
	if (person == speakers_.end() || style_.expression.empty()) return {};
	const auto frame = person->second.frames.find(style_.expression);
	if (frame == person->second.frames.end()) return {};
	const auto& texture = textures_.at(frame->second.file);
	if (!texture.getSize().x) return {};
	return sf::Sprite(texture, frame->second.rect);
}

void DialogueDelivery::drawBubble(sf::RenderTarget& out, sf::Vector2f anchor) const
{
	if (style_.bubble.empty()) return;
	const auto& bubble = bubbles_.at(style_.bubble);
	const float bob = 3.f * std::sin(4.f * age_);
	const float x = std::round(anchor.x), y = std::round(anchor.y + bob);
	const sf::Color border{56, 37, 63}, paper{255, 249, 224};
	const auto panel = [&](sf::Color fill, float pad, float offset) {
		sf::ConvexShape shape(8);
		const sf::Vector2f points[] = {
			{-35-pad,-22-pad}, {-25-pad,-32-pad}, {25+pad,-32-pad}, {35+pad,-22-pad},
			{35+pad,22+pad}, {25+pad,32+pad},
			{-25-pad,32+pad}, {-35-pad,22+pad}
		};
		for (std::size_t i = 0; i < 8; ++i) shape.setPoint(i, points[i]);
		shape.setPosition({x, y + offset});
		shape.setFillColor(fill);
		out.draw(shape);
		sf::ConvexShape tail(3);
		tail.setPoint(0, {-22-pad, 27.f});
		tail.setPoint(1, {-5+pad, 28.f});
		tail.setPoint(2, {-26-pad, 44+pad});
		tail.setPosition({x, y + offset});
		tail.setFillColor(fill);
		out.draw(tail);
	};
	panel({29, 17, 53, 85}, 3.f, 5.f);
	panel(border, 3.f, 0.f);
	panel(paper, 0.f, 0.f);
	const auto& rows = bubble.rows;
	const float scale = std::floor(44.f / static_cast<float>(std::max(rows.size(), rows[0].size())));
	const float left = std::round(x - rows[0].size() * scale * .5f);
	const float top = std::round(y - rows.size() * scale * .5f);
	sf::RectangleShape dot({scale, scale});
	dot.setFillColor(bubble.ink);
	for (std::size_t j = 0; j < rows.size(); ++j)
		for (std::size_t i = 0; i < rows[j].size(); ++i)
			if (rows[j][i] == '#')
			{
				dot.setPosition({left + i * scale, top + j * scale});
				out.draw(dot);
			}
}

void DialogueDelivery::drawText(sf::RenderTarget& out, sf::Text& wrapped) const
{
	const auto& full = wrapped.getString();
	if (!typing() && style_.emphasis.empty()) { out.draw(wrapped); return; }
	// Wrap the complete sentence first. Soft breaks either replace one space or
	// are inserted mid-word, so map glyph clusters back to source code points.
	std::vector<std::size_t> indices;
	indices.reserve(full.getSize());
	std::size_t source = 0;
	for (const auto c : full)
	{
		indices.push_back(source);
		if (source < text_.size() && (c != U'\n' || text_[source] == U' ' || text_[source] == U'\n'))
			++source;
	}
	wrapped.setGlyphPreProcessor([this, indices = std::move(indices)](const sf::Text::ShapedGlyph& glyph,
		std::uint32_t&, sf::Color& fill, sf::Color&, float&) {
		if (glyph.cluster >= indices.size()) return;
		const auto index = indices[glyph.cluster];
		if (index >= shown_) fill = sf::Color::Transparent;
		else if (marked_[index]) fill = style_.accent;
	});
	out.draw(wrapped);
}

void DialogueDelivery::test(sf::RenderTarget& out, const sf::Font& font)
{
	DialogueDelivery sample;
	sample.defaults_.speed = 10.f;
	sample.defaults_.pause = .2f;
	sample.defaults_.emphasis[activeLanguage().code] = {"별빛"};
	sample.begin("", "", "가…별빛");
	sample.update(.11f);
	if (sample.shown_ != 2 || !sample.typing() || !sample.marked_[2] || !sample.marked_[3])
		fail("dialogue reveal or Unicode emphasis");
	sample.update(.2f);
	if (sample.shown_ != 2 || !sample.reveal() || sample.reveal()) fail("dialogue pause or confirm");
	sample.clear();
	if (sample.typing() || sample.portrait()) fail("dialogue cleanup");
	// Both kinds of soft break must reveal and accent the same letters.
	for (const auto& source : {"AB CD", "ABCD"})
	{
		sample.defaults_.emphasis[activeLanguage().code] = {"CD"};
		sample.begin("", "", source);
		sample.update(.11f);
		sf::Text probe(font, "AB\nCD", 28);
		sample.drawText(out, probe);
		const auto check = [&](sf::Color expected) {
			const auto& vertices = probe.getVertexData();
			const auto& glyphs = probe.getShapedGlyphs();
			const auto& last = glyphs.back();
			if (!last.vertexCount || vertices[last.vertexOffset].color != expected)
				fail("wrapped dialogue visibility or emphasis");
		};
		check(sf::Color::Transparent);
		sample.reveal();
		sample.drawText(out, probe);
		check(sample.defaults_.accent);
	}
	for (const auto& [file, texture] : textures_)
		if (!texture.getSize().x) fail("invalid dialogue portrait " + file);
	if (!ticks_.empty())
	{
		sample.style_.voice = "test";
		sample.style_.volume = .25f;
		auto& tick = sample.ticks_["test"] = std::make_unique<Tick>();
		auto& sound = tick->sound.emplace(ticks_.begin()->second->buffer);
		sample.setVolume(40.f);
		if (std::abs(sound.getVolume() - 10.f) > .001f) fail("dialogue effects level lost its line volume");
		sample.setVolume(0.f);
		if (sound.getVolume() != 0.f) fail("dialogue effect did not mute");
	}
	for (auto& [file, tick] : ticks_)
	{
		if (!tick->sound || tick->buffer.getSampleCount() == 0) fail("invalid dialogue tick " + file);
		tick->sound->setVolume(0);
		tick->sound->play();
		tick->sound->stop();
	}
	Log::info("dialogue reveal, punctuation, emphasis, " + std::to_string(textures_.size())
		+ " portrait images and " + std::to_string(ticks_.size()) + " typing sounds passed");
}
}
