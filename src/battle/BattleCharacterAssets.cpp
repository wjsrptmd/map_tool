#include "BattleCharacterAssets.hpp"
#include "../render/FacingResolve.hpp"
#include "../render/CharacterFrame.hpp"
#include "../util/Log.hpp"
#include <cmath>
#include <filesystem>

namespace maptool
{
namespace
{
constexpr const char* kBattleFacings[] = { "front", "back" };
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

ResolvedBattleAnimation BattleCharacterAssets::resolveAnimation(
	const std::string& actorDefinitionId,
	const std::string& pose,
	const std::string& logicalDirection)
{
	if (actorDefinitionId.empty()) maptool::fail("actorDefinitionId is empty");
	if (!characters_.contains(actorDefinitionId))
		maptool::fail("missing character definition " + actorDefinitionId);
	const Character& body = character(actorDefinitionId);
	const ResolvedFacing mapped = resolveLogicalFacing(logicalDirection);
	const Animation* animation = body.findAnimation(pose, mapped.key);
	if (!animation)
		maptool::fail("character " + actorDefinitionId + " missing " + pose + "/" + mapped.key);
	ResolvedBattleAnimation resolved;
	resolved.animation = animation;
	resolved.mirrored = mapped.mirrored;
	resolved.facingKey = mapped.key;
	return resolved;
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
	(void)CharacterFrame(sheet(), animation, size);
	Log::info("loaded battle sprite " + key + " " + std::to_string(size.x) + "x" + std::to_string(size.y));
	return textures_.emplace(key, std::move(loaded)).first->second;
}

void BattleCharacterAssets::ensureBattleIdle(const std::string& actorDefinitionId)
{
	const Character& body = character(actorDefinitionId);
	validateAnchor(body);
	for (const char* facing : kBattleFacings)
	{
		const Animation* animation = body.findAnimation("battle_idle", facing);
		if (!animation)
			maptool::fail("character " + actorDefinitionId + " missing battle_idle/" + facing);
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

	const CharacterConfig base{ 128, 128 };
	const CharacterFrame native(base, looping, { 512, 128 });
	const CharacterFrame doubleSize(base, looping, { 1024, 256 });
	if (CharacterFrame::sheetScale(base, 4, { 1023, 256 })
		|| CharacterFrame::sheetScale(base, 4, { 512, 256 })
		|| CharacterFrame::sheetScale(base, 4, { 768, 192 })
		|| CharacterFrame::sheetScale(base, 0, { 128, 128 }))
		maptool::fail("invalid character sheet dimensions accepted");
	const CharacterAnchor foot{ 70.f, 124.f };
	if (native.rect(3) != sf::IntRect({ 384, 0 }, { 128, 128 })
		|| doubleSize.rect(3) != sf::IntRect({ 768, 0 }, { 256, 256 })
		|| native.origin(foot) != sf::Vector2f(70.f, 124.f)
		|| doubleSize.origin(foot) != sf::Vector2f(140.f, 248.f)
		|| native.scale(false) != sf::Vector2f(1.f, 1.f)
		|| doubleSize.scale(true) != sf::Vector2f(-0.5f, 0.5f)
		|| native.scale(true) != doubleSize.scale(true, 2.f)
		|| doubleSize.origin(foot) * doubleSize.scale(false).x != native.origin(foot))
		maptool::fail("character sheet scale must preserve the logical frame and foot");

	Character sample;
	sample.id = "test";
	Animation pose;
	pose.frames = 1;
	pose.fps = 0.f;
	pose.loop = true;
	sample.animations["battle_idle"].emplace("front", pose);
	sample.animations["battle_idle"].emplace("back", pose);
	if (!sample.findAnimation("battle_idle", "front")) maptool::fail("findAnimation hit");
	if (!sample.findAnimation("battle_idle", "down")) maptool::fail("findAnimation logical down maps to front");
	if (sample.findAnimation("idle", "front")) maptool::fail("findAnimation miss state");
	if (sample.findAnimation("battle_idle", "side")) maptool::fail("findAnimation miss unknown facing");

	const ResolvedFacing down = resolveLogicalFacing("down");
	const ResolvedFacing right = resolveLogicalFacing("right");
	const ResolvedFacing left = resolveLogicalFacing("left");
	const ResolvedFacing up = resolveLogicalFacing("up");
	if (std::string(down.key) != "front" || down.mirrored) maptool::fail("facing map down");
	if (std::string(right.key) != "front" || !right.mirrored) maptool::fail("facing map right");
	if (std::string(left.key) != "back" || left.mirrored) maptool::fail("facing map left");
	if (std::string(up.key) != "back" || !up.mirrored) maptool::fail("facing map up");

	Log::info("battle character assets self-tests passed");
}
}
