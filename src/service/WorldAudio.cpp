#include "WorldAudio.hpp"
#include "Story.hpp"
#include "../util/Log.hpp"
#include <algorithm>
#include <cmath>
#include <fstream>
#include <nlohmann/json.hpp>

namespace maptool
{
void WorldAudio::load(const std::filesystem::path& resources, const MapManger& maps, const Story& story)
{
	using json = nlohmann::json;
	const auto file = resources / "maps" / "world" / ("chapter" + std::to_string(maps.currentChapter())) / "audio.json";
	*this = WorldAudio{};
	const auto exists = std::filesystem::exists(file);
	std::string context;
	try
	{
		const auto data = exists ? json::parse(std::ifstream(file)) : json::object();
		if (exists && data.at("version") != 1) fail("unsupported version");
		const auto object = [](const json& row, std::initializer_list<std::string_view> fields) {
			if (!row.is_object()) fail("expected object");
			for (const auto& entry : row.items())
				if (std::find(fields.begin(), fields.end(), entry.key()) == fields.end())
					fail("unknown property " + entry.key());
		};
		object(data, { "version", "tracks", "defaults", "maps", "events", "battleDefaults", "battles", "cues" });
		if (data.contains("tracks"))
		{
			if (!data.at("tracks").is_object()) fail("tracks must be an object");
			for (const auto& [id, row] : data.at("tracks").items())
			{
				context = "tracks." + id;
				object(row, { "file", "loop", "resume" });
				const auto& bytes = row.at("file").get_ref<const std::string&>();
				const auto name = std::filesystem::path(std::u8string(bytes.begin(), bytes.end()));
				if (id.empty() || name.empty() || name.has_root_path() || std::find(name.begin(), name.end(), "..") != name.end())
					fail("expected a relative path under resources/audio");
				auto& track = tracks_[id];
				track.file = resources / "audio" / name;
				track.loop = row.value("loop", true);
				track.resume = row.value("resume", false);
				std::error_code ec;
				if (!std::filesystem::is_regular_file(track.file, ec))
				{
					track.failed = true;
					Log::warning(file.generic_string() + " " + context + " missing " + track.file.generic_string());
				}
			}
		}
		const auto patch = [&](const json& row) {
			object(row, { "bgm", "ambience", "bgmVolume", "ambienceVolume", "fade" });
			Patch result;
			const auto number = [&](const char* key, float maximum) {
				const auto& value = row.at(key);
				if (!value.is_number() || value < 0 || value > maximum) fail(std::string("out of range: ") + key);
				return value.get<float>();
			};
			if (row.contains("fade")) result.fade = number("fade", 30.f);
			for (int i = 0; i < 2; ++i)
			{
				const auto key = i == 0 ? "bgm" : "ambience";
				const auto volume = i == 0 ? "bgmVolume" : "ambienceVolume";
				if (row.contains(volume)) result.levels[i] = number(volume, 100.f) / 100.f;
				if (!row.contains(key)) continue;
				const auto& value = row.at(key);
				if (value.is_null()) result.ids[i] = "";
				else
				{
					const auto id = value.get<std::string>();
					if (!tracks_.contains(id)) fail("unknown track " + id);
					result.ids[i] = id;
				}
			}
			return result;
		};
		context = "defaults";
		if (data.contains(context)) defaults_ = patch(data.at(context));
		context = "battleDefaults";
		if (data.contains(context)) battleDefaults_ = patch(data.at(context));
		std::set<std::string> flags, events;
		for (const auto& event : story.events)
		{
			events.insert(event.id);
			flags.insert(event.id);
			if (event.hasChoice()) { flags.insert(event.id + ".yes"); flags.insert(event.id + ".no"); }
		}
		context = "maps";
		if (data.contains("maps") && !data.at("maps").is_array()) fail("expected array");
		for (auto row : data.value("maps", json::array()))
		{
			context = "maps[" + std::to_string(maps_.size()) + "]";
			const auto& xy = row.at("map");
			if (!xy.is_array() || xy.size() != 2 || !xy[0].is_number_integer() || !xy[1].is_number_integer())
				fail("expected map [x,y]");
			auto& rule = maps_.emplace_back();
			rule.x = xy[0].get<int>();
			rule.y = xy[1].get<int>();
			if (std::none_of(maps.chapterMaps().begin(), maps.chapterMaps().end(),
				[&](const MapBounds& map) { return map.x == rule.x && map.y == rule.y; }))
				fail("unknown map " + xy.dump());
			rule.when = row.value("when", "");
			rule.unless = row.value("unless", "");
			for (const auto& flag : {rule.when, rule.unless})
				if (!flag.empty() && !flags.contains(flag)) fail("unknown flag " + flag);
			row.erase("map");
			row.erase("when");
			row.erase("unless");
			rule.patch = patch(row);
		}
		const auto group = [&](const std::string& key, auto& result) {
			if (!data.contains(key)) return;
			context = key;
			if (!data.at(key).is_object()) fail("expected object");
			for (const auto& [id, row] : data.at(key).items())
			{
				context = key + "." + id;
				if (id.empty() || (key == "events" && !events.contains(id))
					|| (key == "battles" && !story.battles.contains(id))) fail("unknown or empty ID");
				result.emplace(id, patch(row));
			}
		};
		group("events", events_);
		group("battles", battles_);
		group("cues", cues_);
		const auto check = [&](const auto& sequence) {
			for (const auto& line : sequence)
				if (line.action && line.action->kind == StoryAction::Kind::Audio && !line.action->cue.empty()
					&& !cues_.contains(line.action->cue))
				{
					context = line.action->source;
					fail("unknown audio cue " + line.action->cue);
				}
		};
		for (const auto& e : story.events) check(e.lines);
		for (const auto& [id, battle] : story.battles)
		{
			check(battle.cast);
			check(battle.afterCast);
			check(battle.victory);
			check(battle.retry);
		}
	}
	catch (const std::exception& e) { fail(file.generic_string() + " " + context + ": " + e.what()); }
}

void WorldAudio::Mix::apply(const Patch& patch)
{
	for (int i = 0; i < 2; ++i)
	{
		if (patch.ids[i]) ids[i] = *patch.ids[i];
		if (patch.levels[i]) levels[i] = *patch.levels[i];
	}
	if (patch.fade) fade = *patch.fade;
}

WorldAudio::Mix WorldAudio::resolve(int x, int y, const std::set<std::string>& flags,
	const std::string& event, bool inBattle, const std::string& battle, const std::string& cue) const
{
	Mix mix;
	mix.apply(defaults_);
	for (const auto& rule : maps_)
		if (rule.x == x && rule.y == y && (rule.when.empty() || flags.contains(rule.when))
			&& (rule.unless.empty() || !flags.contains(rule.unless)))
			mix.apply(rule.patch);
	const auto overlay = [&](const auto& group, const auto& key) {
		if (const auto it = group.find(key); it != group.end()) mix.apply(it->second);
	};
	overlay(events_, event);
	if (inBattle)
	{
		mix.apply(battleDefaults_);
		overlay(battles_, battle);
	}
	overlay(cues_, cue);
	return mix;
}

void WorldAudio::select(Channel& channel, const std::string& id, float level, float fade)
{
	if (channel.selected == id && channel.level == level) return;
	channel.selected = id;
	channel.level = level;
	if (!id.empty() && !channel.voices.contains(id))
	{
		auto& track = tracks_.at(id);
		if (!track.failed)
		{
			auto stream = std::make_unique<sf::Music>();
			if (!stream->openFromFile(track.file))
			{
				track.failed = true;
				Log::warning("cannot decode " + track.file.generic_string());
			}
			else
			{
				stream->setLooping(track.loop);
				stream->setVolume(0.f);
				channel.voices[id].stream = std::move(stream);
			}
		}
	}
	// Retarget even an outgoing voice in place when a short scene is interrupted.
	for (auto& [name, voice] : channel.voices)
	{
		voice.target = name == id ? level : 0.f;
		voice.remaining = fade;
	}
}

void WorldAudio::advance(Channel& channel, float seconds, float volume, bool focused)
{
	for (auto it = channel.voices.begin(); it != channel.voices.end();)
	{
		auto& voice = it->second;
		auto& stream = *voice.stream;
		if (!focused)
		{
			if (stream.getStatus() == sf::SoundSource::Status::Playing) stream.pause();
			stream.setVolume(volume * voice.gain);
			++it;
			continue;
		}
		if (seconds >= voice.remaining) voice.gain = voice.target;
		else voice.gain += (voice.target - voice.gain) * (seconds / voice.remaining);
		voice.remaining = std::max(0.f, voice.remaining - seconds);
		if (voice.gain == 0.f && voice.target == 0.f && it->first != channel.selected)
		{
			if (tracks_.at(it->first).resume) channel.positions[it->first] = stream.getPlayingOffset();
			it = channel.voices.erase(it);
			continue;
		}
		// Set the gain before playback so resume cannot briefly use the old level.
		stream.setVolume(volume * voice.gain);
		if (!voice.started)
		{
			stream.play();
			if (const auto saved = channel.positions.find(it->first); saved != channel.positions.end())
				stream.setPlayingOffset(saved->second);
			voice.started = true;
		}
		else if (stream.getStatus() == sf::SoundSource::Status::Paused) stream.play();
		++it;
	}
}

void WorldAudio::update(int x, int y, const std::set<std::string>& flags, const std::string& event,
	bool inBattle, const std::string& battle, const std::string& cue, float seconds,
	float musicVolume, float ambienceVolume, bool focused)
{
	if (tracks_.empty()) return;
	const auto mix = resolve(x, y, flags, event, inBattle, battle, cue);
	if (channels_[0].selected != mix.ids[0] || channels_[1].selected != mix.ids[1]
		|| channels_[0].level != mix.levels[0] || channels_[1].level != mix.levels[1])
	{
		const auto describe = [&](int i) {
			return mix.ids[i].empty() ? std::string("off") : mix.ids[i] + "@" + std::to_string(std::lround(mix.levels[i] * 100));
		};
		Log::info("world mix map=" + std::to_string(x) + "," + std::to_string(y)
			+ (event.empty() ? "" : " event=" + event) + (inBattle ? " battle=" + battle : "")
			+ (cue.empty() ? "" : " cue=" + cue) + " bgm=" + describe(0) + " ambience=" + describe(1));
	}
	try
	{
		for (int i = 0; i < 2; ++i)
		{
			select(channels_[i], mix.ids[i], mix.levels[i], mix.fade);
			// Apply the player's channel volume without interrupting the chapter's fade.
			advance(channels_[i], seconds, i == 0 ? musicVolume : ambienceVolume, focused);
		}
	}
	catch (const std::exception& e)
	{
		stop();
		tracks_.clear();
		Log::warning(std::string("world audio unavailable: ") + e.what());
	}
}

void WorldAudio::stop()
{
	for (auto& channel : channels_) channel = Channel{};
}

void WorldAudio::testPlayback()
{
	if (tracks_.empty()) return;
	// Verify that overlays inherit missing values, including after a cue clears.
	WorldAudio rules;
	rules.defaults_.ids[0] = "base";
	auto& map = rules.maps_.emplace_back();
	map.x = 1;
	map.y = 2;
	map.when = "done";
	map.unless = "later";
	map.patch.ids[1] = "ambient";
	rules.events_["scene"].levels[1] = .4f;
	rules.battleDefaults_.ids[0] = "combat";
	rules.battles_["fight"].levels[0] = .7f;
	rules.cues_["pause"].ids[0] = "";
	rules.cues_["pause"].fade = 0.f;
	const auto muted = rules.resolve(1, 2, {"done"}, "scene", true, "fight", "pause");
	const auto fight = rules.resolve(1, 2, {"done"}, "scene", true, "fight", "");
	const auto field = rules.resolve(1, 2, {"done", "later"}, "", false, "", "");
	if (!muted.ids[0].empty() || muted.fade != 0.f || muted.ids[1] != "ambient" || muted.levels[1] != .4f
		|| fight.ids[0] != "combat" || fight.levels[0] != .7f || field.ids[0] != "base" || !field.ids[1].empty())
		fail("world audio override or restoration failed");

	// Keep both streams paused at different points in their fades while testing channel changes.
	rules.tracks_["base"] = rules.tracks_["ambient"] = tracks_.begin()->second;
	const auto levels = [&](float musicVolume, float ambienceVolume) {
		rules.update(1, 2, {"done"}, "", false, "", "", .1f, musicVolume, ambienceVolume, false);
	};
	levels(0.f, 0.f);
	auto& bgm = rules.channels_[0].voices.at("base");
	auto& ambience = rules.channels_[1].voices.at("ambient");
	bgm.gain = .5f;
	ambience.gain = .25f;
	levels(40.f, 0.f);
	if (std::abs(bgm.stream->getVolume() - 20.f) > .001f || ambience.stream->getVolume() != 0.f)
		fail("music volume changed ambience or lost fade gain");
	levels(0.f, 60.f);
	if (bgm.stream->getVolume() != 0.f || std::abs(ambience.stream->getVolume() - 15.f) > .001f)
		fail("ambience volume changed music or lost fade gain");
	levels(40.f, 60.f);
	if (std::abs(bgm.stream->getVolume() - 20.f) > .001f || std::abs(ambience.stream->getVolume() - 15.f) > .001f)
		fail("independent music and ambience levels were not restored together");
	rules.stop();

	// Decode the installed files and run the normal mixer with its output muted.
	for (const auto& [name, track] : tracks_)
	{
		sf::Music check;
		if (track.failed || !check.openFromFile(track.file) || check.getDuration().asSeconds() <= 0.f)
			fail("invalid world audio track " + name);
	}
	const auto first = tracks_.begin()->first;
	auto& music = channels_[0];
	select(music, first, .8f, .4f);
	advance(music, .2f, 0.f, true);
	auto* original = music.voices.at(first).stream.get();
	if (std::abs(music.voices.at(first).gain - .4f) > .001f) fail("music did not fade in");
	select(music, first, .8f, .4f);
	advance(music, .2f, 0.f, true);
	if (music.voices.at(first).stream.get() != original || music.voices.at(first).gain != .8f)
		fail("same music restarted");
	advance(music, .1f, 0.f, false);
	if (original->getStatus() != sf::SoundSource::Status::Paused) fail("focus pause failed");
	advance(music, .1f, 0.f, true);
	if (original->getStatus() != sf::SoundSource::Status::Playing) fail("focus resume failed");
	if (tracks_.size() > 1)
	{
		const auto second = std::next(tracks_.begin())->first;
		select(music, second, 1.f, .5f);
		advance(music, .25f, 0.f, true);
		if (music.voices.size() != 2 || music.voices.at(second).gain != .5f) fail("missing crossfade");
		select(music, first, .8f, .1f);
		advance(music, .1f, 0.f, true);
		if (music.voices.size() != 1 || music.voices.at(first).stream.get() != original)
			fail("interrupted crossfade restarted music");
	}
	select(music, "", 1.f, 0.f);
	advance(music, .01f, 0.f, true);
	if (!music.voices.empty()) fail("music did not stop");
	stop();
	Log::info("world audio playback passed for " + std::to_string(tracks_.size()) + " tracks");
}
}
