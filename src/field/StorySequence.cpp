#include "FieldController.hpp"
#include "../render/FacingResolve.hpp"
#include "../util/Log.hpp"
#include <algorithm>
#include <cmath>

namespace maptool
{
namespace
{
using Kind = StoryAction::Kind;

std::string facing(Cell d)
{
	if (std::abs(d.x) > std::abs(d.y)) return d.x > 0 ? "right" : "left";
	return d.y > 0 ? "down" : "up";
}
}

const CharacterManager::Actor* FieldController::actionActor(const std::string& name) const
{
	if (name == "player") return &characters_.actor(service_.player());
	if (name == "event" && dialogueActor_.empty()) return nullptr;
	const auto* actor = characters_.findByInstanceId(name == "event" ? dialogueActor_ : name);
	if (!actor || actor->chapter != maps_.currentChapter()
		|| actor->mapX != maps_.currentMapX() || actor->mapY != maps_.currentMapY()) return nullptr;
	return actor;
}

// Instant commands are consumed by nextStoryLine without spending a frame or a button press.
bool FieldController::startAction(const StoryAction& step, bool returning)
{
	const auto skip = [&](const std::string& reason) {
		Log::warning(step.source + " skipped: " + reason);
		return false;
	};
	if (step.kind == Kind::Audio)
	{
		audioMix_ = step.cue;
		return false;
	}
	if (step.kind == Kind::Sound)
	{
		if (storySound_) storySound_(step.cue);
		return false;
	}

	if (step.returnToOrigin)
	{
		if (!returnFollower_ || returnFollower_->actor != step.actor)
			return skip("no independent follower walk for " + step.actor);
		auto back = std::move(*returnFollower_);
		returnFollower_.reset();
		back.seconds = step.seconds;
		return startAction(back, true);
	}

	PlayingAction play{step};
	if (step.kind == Kind::Camera || step.kind == Kind::Screen)
	{
		if (!beginVisual(play)) return skip("camera target not on this map: " + step.actor);
	}
	else if (step.kind != Kind::Wait)
	{
		const auto* actor = actionActor(step.actor);
		if (!actor) return skip("actor not on this map: " + step.actor);
		play.actor = actor->instance;
		auto& body = characters_.at(play.actor);
		const Cell here{actor->x, actor->y};
		if (step.kind == Kind::Face)
		{
			auto direction = step.direction;
			if (!step.target.empty())
			{
				const auto* target = actionActor(step.target);
				if (!target) return skip("target not on this map: " + step.target);
				const Cell delta = Cell{target->x, target->y} - here;
				if (delta == Cell{}) return false;
				direction = facing(delta);
			}
			if (!body.findAnimation("idle", resolveLogicalFacing(direction).key))
				return skip("missing idle pose for " + step.actor);
			body.idle(direction);
			directed_.insert(play.actor);
			return false;
		}
		if (step.kind == Kind::Pose)
		{
			if (!body.findAnimation(step.state, resolveLogicalFacing(body.direction).key))
				return skip("missing pose " + step.state + " for " + step.actor);
			body.state = step.state;
			body.elapsed = 0.f;
		}
		if (step.kind == Kind::Move)
		{
			const auto goal = step.to.value_or(here + CharacterService::directionStep(step.direction));
			if (goal == here) return false;
			if (step.to) play.path = walkPath(here, goal, play.actor);
			else play.path.push_back(goal); // A directional step must not detour.
			if (play.path.empty()) return skip("unreachable destination for " + step.actor);
			if (!actor->player && service_.isFollower(play.actor) && !returning && !returnFollower_)
			{
				returnFollower_ = step;
				returnFollower_->direction.clear();
				returnFollower_->to = here;
			}
		}
	}
	action_ = std::move(play);
	if (step.kind == Kind::Move && !beginActionStep())
	{
		action_.reset();
		return false;
	}
	dialogueLastLine_ = false;
	dialogueEffect_.clear();
	dialogueBobSeconds_ = 0.f;
	return true;
}

bool FieldController::beginActionStep()
{
	auto& play = *action_;
	const auto& actor = characters_.actor(play.actor);
	play.from = {actor.x, actor.y};
	const auto next = play.path.front();
	const auto delta = next - play.from;
	const auto direction = facing(delta);
	const auto key = resolveLogicalFacing(direction).key;
	if (!actor.body.findAnimation("walk", key) || !actor.body.findAnimation("idle", key)
		|| !maps_.canStep(play.from, next) || !service_.standable(next, play.actor)
		|| (actor.player && !service_.stepInStory(delta, play.step.seconds)))
	{
		Log::warning(play.step.source + " cannot walk " + play.step.actor + " to "
			+ std::to_string(next.x) + "," + std::to_string(next.y));
		return false;
	}
	directed_.insert(play.actor);
	if (!actor.player)
	{
		service_.relocate(play.actor, next);
		characters_.at(play.actor).walk(direction);
	}
	play.path.pop_front();
	play.elapsed = 0.f;
	return true;
}

// NPCs reserve their landing tile immediately, like normal field movement. The
// same foot position must determine both depth ordering and sprite placement.
bool FieldController::actorSlide(int instance, float& x, float& y, float& along) const
{
	if (!action_ || action_->actor != instance || action_->step.kind != Kind::Move || instance == service_.player())
		return service_.slide(instance, x, y, along);
	const auto& actor = characters_.actor(instance);
	along = action_->elapsed / action_->step.seconds;
	x = action_->from.x + (actor.x - action_->from.x) * along;
	y = action_->from.y + (actor.y - action_->from.y) * along;
	return true;
}

void FieldController::finishAction()
{
	const auto actor = action_->actor;
	if (action_->step.kind == Kind::Move && actor == service_.player() && service_.playerGliding())
		service_.advancePlayer(action_->step.seconds, {}, CharacterService::BoundaryMove::StayOnMap);
	if (action_->step.kind == Kind::Move || action_->step.kind == Kind::Pose)
	{
		auto& body = characters_.at(actor);
		body.idle(body.direction);
	}
	action_.reset();
}

void FieldController::updateAction(float seconds)
{
	// Carry excess frame time through adjacent timed steps, never through dialogue.
	while (action_ && seconds > 0.f)
	{
		auto& play = *action_;
		const float remaining = play.step.seconds - play.elapsed;
		const float dt = std::min(remaining, seconds);
		characters_.advance(dt);
		if (service_.playerGliding()) service_.advancePlayer(dt, {}, CharacterService::BoundaryMove::StayOnMap);
		play.elapsed += dt;
		if (play.step.kind == Kind::Camera || play.step.kind == Kind::Screen)
			advanceVisual(play);
		if (seconds < remaining) break;
		seconds -= dt;
		if (play.step.kind == Kind::Move && !play.path.empty() && beginActionStep()) continue;
		finishAction();
		nextStoryLine();
	}
}
}
