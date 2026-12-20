#include "Character.hpp"
#include "../render/FacingResolve.hpp"
#include <algorithm>
#include <cmath>
#include <stdexcept>
#include "../util/Log.hpp"

namespace maptool
{
int IdlePlayback::frame(float elapsed, float fps) const
{
	const float time = std::fmod(elapsed, waitSeconds + motionFrames / fps);
	if (time < waitSeconds)
	{
		// Center the resting clip in the pause and hold the neutral pose on either side.
		const float index = (time - waitSeconds * 0.5f) * fps + waitFrames.size() * 0.5f;
		return index >= 0.f && index < waitFrames.size() ? waitFrames.first + static_cast<int>(index) : 0;
	}

	int index = std::min(static_cast<int>((time - waitSeconds) * fps), motionFrames - 1);
	for (const auto& range : motion)
	{
		if (index < range.size()) return range.first + index;
		index -= range.size();
	}
	return 0;
}

int IdleBlink::frame(float elapsed) const
{
	const float time = std::fmod(elapsed, periodSeconds);
	for (const float start : starts)
	{
		if (time < start) break;
		if (time >= start + duration) continue;
		return time < start + duration * 0.25f || time >= start + duration * 0.75f ? half : closed;
	}
	return open;
}

int animationFrame(const Animation& animation, float elapsed)
{
	if (animation.frames <= 1 || animation.fps <= 0.f || elapsed <= 0.f) return 0;
	if (animation.idlePlayback) return animation.idlePlayback->frame(elapsed, animation.fps);
	const int index = static_cast<int>(elapsed * animation.fps);
	if (!animation.loop) return std::min(index, animation.frames - 1);
	return index % animation.frames;
}

namespace
{
std::string resourceFacing(const std::string& pose, const std::string& facing)
{
	// Battle and field iso poses use front/back. Orthogonal keys remain valid when present.
	if (pose == "idle" || pose == "walk" || pose.rfind("battle_", 0) == 0)
	{
		if (facing == "front" || facing == "back") return facing;
		if (facing == "up" || facing == "down" || facing == "left" || facing == "right")
			return resolveLogicalFacing(facing).key;
	}
	return facing;
}
}

const Animation* Character::findAnimation(const std::string& pose, const std::string& facing) const noexcept
{
	const auto states = animations.find(pose);
	if (states == animations.end()) return nullptr;
	const std::string key = resourceFacing(pose, facing);
	const auto found = states->second.find(key);
	if (found != states->second.end()) return &found->second;
	// Exact key miss: also try the raw facing for non-iso poses.
	if (key != facing)
	{
		const auto raw = states->second.find(facing);
		if (raw != states->second.end()) return &raw->second;
	}
	return nullptr;
}

const Animation& Character::animation(const std::string& pose, const std::string& facing) const
{
	if (const Animation* found = findAnimation(pose, facing)) return *found;
	maptool::fail("missing animation " + pose + "/" + resourceFacing(pose, facing));
}

void Character::pose(const std::string& nextState, const std::string& facing)
{
	animation(nextState, facing);
	if (state == nextState && direction == facing) return;
	state = nextState;
	direction = facing;
	elapsed = 0.f;
}

void Character::walk(const std::string& facing)
{
	pose("walk", facing);
}

void Character::idle(const std::string& facing)
{
	pose("idle", facing);
}

void Character::advance(float seconds)
{
	if (seconds > 0.f) elapsed += seconds;
}

int Character::frame() const
{
	return animationFrame(animation(state, direction), elapsed);
}
}
