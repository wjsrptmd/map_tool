#include "BattleCharacterAssets.hpp"
#include "../render/ArtPalette.hpp"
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

// Measure once at load time, using the same opacity threshold as unit picking.
float visibleTop(const sf::Image& image, const CharacterFrame& layout, int frame)
{
	const auto rect = layout.rect(frame);
	for (int y = 0; y < rect.size.y; ++y)
		for (int x = 0; x < rect.size.x; ++x)
			if (image.getPixel(sf::Vector2u(rect.position + sf::Vector2i{ x, y })).a >= 128)
				return static_cast<float>(y) / layout.scaleFactor;
	return 0.f;
}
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

const sf::Image& BattleCharacterAssets::spritePixels(const sf::Texture& texture) const
{
	auto [cached, added] = spriteImages_.try_emplace(&texture);
	if (added) cached->second = texture.copyToImage();
	return cached->second;
}

const BattleSpriteSheet& BattleCharacterAssets::spriteSheet(const Animation& animation)
{
	const auto key = animation.equipmentKey.empty() ? animation.image.generic_string() : animation.equipmentKey;
	const auto& layers = characters_.activeLayers(animation);
	if (const auto found = sheets_.find(key); found != sheets_.end())
	{
		if (found->second.layers == layers) return found->second;
		spriteImages_.erase(&found->second.texture);
	}

	if (!std::filesystem::is_regular_file(animation.image))
		maptool::fail("missing character image " + animation.image.generic_string());

	const auto image = characterImage(animation.image, layers);
	const auto size = image.getSize();
	const CharacterFrame layout(sheet(), animation, size);
	BattleSpriteSheet loaded{ sf::Texture(image), layers, {} };
	loaded.texture.setSmooth(sheet().textureSmooth);
	loaded.topInsets.reserve(animation.frames);
	for (int frame = 0; frame < animation.frames; ++frame)
		loaded.topInsets.push_back(visibleTop(image, layout, frame));
	Log::info("loaded battle sprite " + key + " " + std::to_string(size.x) + "x" + std::to_string(size.y));
	return sheets_.insert_or_assign(key, std::move(loaded)).first->second;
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
		spriteSheet(*animation);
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

	// Two cycles of the same subrange, with the same lead-in and return only once.
	Animation idle;
	idle.frames = 8;
	idle.fps = 2.f;
	idle.loop = true;
	idle.idlePlayback = IdlePlayback{ 3.f, { 6, 7 }, { { 1, 3 }, { 2, 4 } }, 6 };
	if (animationFrame(idle, 0.9f) != 0 || animationFrame(idle, 1.1f) != 6
		|| animationFrame(idle, 1.6f) != 7 || animationFrame(idle, 2.99f) != 0
		|| animationFrame(idle, 3.f) != 1 || animationFrame(idle, 4.f) != 3
		|| animationFrame(idle, 4.5f) != 2 || animationFrame(idle, 5.99f) != 4
		|| animationFrame(idle, 6.f) != 0 || animationFrame(idle, 9.f) != 1)
		maptool::fail("idle playback pause, ranges or loop");
	Character actor;
	actor.animations["idle"]["front"] = idle;
	actor.animations["walk"]["front"] = looping;
	actor.idle("down");
	actor.advance(3.5f);
	if (actor.frame() != 2) maptool::fail("idle motion must start after the pause");
	actor.walk("down");
	actor.advance(0.6f);
	if (actor.frame() != 1) maptool::fail("idle playback affected walk");
	actor.idle("down");
	actor.advance(2.99f);
	if (actor.frame() != 0) maptool::fail("walking must restart the idle pause");

	const IdleBlink blink{ 20, 32, 36, 12, 0, 5, 6, 4.f, 0.25f, { 1.f, 3.f } };
	if (blink.frame(.99f) != 0 || blink.frame(1.f) != 5 || blink.frame(1.125f) != 6
		|| blink.frame(1.1875f) != 5 || blink.frame(1.25f) != 0 || blink.frame(3.125f) != 6
		|| blink.frame(5.125f) != 6 || blink.frame(6.f) != 0 || blink.frame(7.125f) != 6)
		maptool::fail("idle blink must follow its own clock across motion loops");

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

	sf::Image pixels({ 1024, 256 }, sf::Color::Transparent);
	pixels.setPixel({ 0, 32 }, sf::Color::White);
	pixels.setPixel({ 290, 4 }, sf::Color{ 255, 255, 255, 127 });
	pixels.setPixel({ 511, 110 }, sf::Color::White);
	if (visibleTop(pixels, doubleSize, 0) != 16.f || visibleTop(pixels, doubleSize, 1) != 55.f
		|| visibleTop(pixels, doubleSize, 2) != 0.f)
		maptool::fail("battle HP bars must follow the visible top of each scaled frame");

	const sf::Texture texture;
	const CharacterFrame faceSheet(base, idle, { 2048, 256 });
	sf::Sprite body(texture, faceSheet.rect(1));
	body.setOrigin(faceSheet.origin(foot));
	body.setScale(faceSheet.scale(true, 1.5f));
	body.setPosition({ 112.f, 200.f });
	const auto eyes = faceSheet.blinkSprite(body, blink, 1.125f);
	if (eyes.getTextureRect() != sf::IntRect({ 6 * 256 + 40, 64 }, { 72, 24 })
		|| eyes.getTransform().transformPoint({ 0.f, 0.f }) != body.getTransform().transformPoint({ 40.f, 64.f })
		|| eyes.getScale() != body.getScale())
		maptool::fail("idle blink must preserve the mirrored face at double resolution");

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
