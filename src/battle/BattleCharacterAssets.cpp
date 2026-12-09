#include "BattleCharacterAssets.hpp"
#include "../util/Log.hpp"
#include <cmath>
#include <filesystem>

namespace maptool
{
namespace
{
constexpr const char* kDirections[] = { "up", "down", "left", "right" };
}

BattleCharacterAssets::BattleCharacterAssets(CharacterManager& characters)
	: characters_(characters)
{
}

bool BattleCharacterAssets::contains(const std::string& actorDefinitionId) const
{
	return characters_.contains(actorDefinitionId);
}

const Character& BattleCharacterAssets::character(const std::string& actorDefinitionId)
{
	if (actorDefinitionId.empty()) maptool::fail("actorDefinitionId is empty");
	if (!characters_.contains(actorDefinitionId))
		maptool::fail("missing character definition " + actorDefinitionId);
	return characters_.character(actorDefinitionId);
}

const Animation* BattleCharacterAssets::findAnimation(
	const std::string& actorDefinitionId,
	const std::string& state,
	const std::string& direction)
{
	return character(actorDefinitionId).findAnimation(state, direction);
}

void BattleCharacterAssets::validateAnchor(const Character& character) const
{
	const float ax = character.anchor.x;
	const float ay = character.anchor.y;
	if (!std::isfinite(ax) || !std::isfinite(ay))
		maptool::fail("character " + character.id + " has non-finite anchor");
	const float fw = static_cast<float>(sheet().frameWidth);
	const float fh = static_cast<float>(sheet().frameHeight);
	if (ax < -fw || ax > fw * 2.f || ay < -fh || ay > fh * 2.f)
		maptool::fail("character " + character.id + " anchor is out of range");
}

const sf::Texture& BattleCharacterAssets::texture(const Animation& animation)
{
	const auto key = animation.image.generic_string();
	if (const auto found = textures_.find(key); found != textures_.end())
		return found->second;

	if (!std::filesystem::is_regular_file(animation.image))
		maptool::fail("missing character image " + key);

	sf::Texture loaded(animation.image);
	loaded.setSmooth(sheet().textureSmooth);
	const auto size = loaded.getSize();
	const auto width = static_cast<unsigned>(sheet().frameWidth * animation.frames);
	const auto height = static_cast<unsigned>(sheet().frameHeight);
	if (size.x != width || size.y != height)
		maptool::fail(key + " has the wrong size " + std::to_string(size.x) + "x" + std::to_string(size.y)
			+ ", expected " + std::to_string(width) + "x" + std::to_string(height));
	Log::info("loaded battle sprite " + key + " " + std::to_string(size.x) + "x" + std::to_string(size.y));
	return textures_.emplace(key, std::move(loaded)).first->second;
}

void BattleCharacterAssets::ensureBattleIdle(const std::string& actorDefinitionId)
{
	const Character& body = character(actorDefinitionId);
	validateAnchor(body);
	for (const char* direction : kDirections)
	{
		const Animation* animation = body.findAnimation("battle_idle", direction);
		if (!animation)
			maptool::fail("character " + actorDefinitionId + " missing battle_idle/" + direction);
		texture(*animation);
	}
}

void BattleCharacterAssets::runSelfTests()
{
	Animation still;
	still.frames = 1;
	still.fps = 0.f;
	still.loop = true;
	if (animationFrame(still, 0.f) != 0 || animationFrame(still, 1.5f) != 0)
		maptool::fail("animationFrame fps 0 must stay on frame 0");

	Animation looping;
	looping.frames = 4;
	looping.fps = 2.f;
	looping.loop = true;
	if (animationFrame(looping, 0.f) != 0) maptool::fail("animationFrame start");
	if (animationFrame(looping, 0.6f) != 1) maptool::fail("animationFrame loop mid");
	if (animationFrame(looping, 2.0f) != 0) maptool::fail("animationFrame loop wrap");

	Animation once;
	once.frames = 3;
	once.fps = 1.f;
	once.loop = false;
	if (animationFrame(once, 10.f) != 2) maptool::fail("animationFrame clamp");

	Character sample;
	sample.id = "test";
	Animation pose;
	pose.frames = 1;
	pose.fps = 0.f;
	pose.loop = true;
	sample.animations["battle_idle"].emplace("down", pose);
	if (!sample.findAnimation("battle_idle", "down")) maptool::fail("findAnimation hit");
	if (sample.findAnimation("battle_idle", "up")) maptool::fail("findAnimation miss direction");
	if (sample.findAnimation("idle", "down")) maptool::fail("findAnimation miss state");
	Log::info("battle character assets self-tests passed");
}
}
