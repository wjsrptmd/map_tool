#pragma once
#include <SFML/Audio/Music.hpp>
#include <array>
#include <filesystem>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <vector>

namespace maptool
{
class Story;
class MapManger;

// Music and ambience have independent levels and overrides. The title, opening and
// one-shot effects keep their own playback and never enter the field mixer.
class WorldAudio
{
public:
	void load(const std::filesystem::path& resources, const MapManger& maps, const Story& story);
	void update(int x, int y, const std::set<std::string>& flags, const std::string& event,
		bool inBattle, const std::string& battle, const std::string& cue, float seconds,
		float musicVolume, float ambienceVolume, bool focused);
	void testPlayback();
	void stop();

private:
	struct Track
	{
		std::filesystem::path file;
		bool loop = true;
		bool resume = false;
		bool failed = false;
	};
	struct Patch
	{
		// Absent inherits, an empty ID explicitly silences the channel.
		std::array<std::optional<std::string>, 2> ids;
		std::array<std::optional<float>, 2> levels;
		std::optional<float> fade;
	};
	struct MapRule
	{
		int x, y;
		std::string when, unless;
		Patch patch;
	};
	struct Mix
	{
		std::array<std::string, 2> ids;
		std::array<float, 2> levels{ 1.f, 1.f };
		float fade = .75f;
		void apply(const Patch& patch);
	};
	struct Voice
	{
		std::unique_ptr<sf::Music> stream;
		float gain = 0.f;
		float target = 0.f;
		float remaining = 0.f;
		bool started = false;
	};
	struct Channel
	{
		std::string selected;
		float level = 0.f;
		std::map<std::string, Voice> voices;
		std::map<std::string, sf::Time> positions;
	};
	Mix resolve(int x, int y, const std::set<std::string>& flags, const std::string& event,
		bool inBattle, const std::string& battle, const std::string& cue) const;
	void select(Channel& channel, const std::string& id, float level, float fade);
	void advance(Channel& channel, float seconds, float volume, bool focused);
	std::map<std::string, Track> tracks_;
	Patch defaults_, battleDefaults_;
	std::vector<MapRule> maps_;
	std::map<std::string, Patch> events_, battles_, cues_;
	std::array<Channel, 2> channels_;
};
}
