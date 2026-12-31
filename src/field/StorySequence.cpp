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
		if (step.kind == Kind::Camera && step.seconds == 0.f)
		{
			advanceVisual(play);
			return false;
		}
	}
	else if (step.kind == Kind::Approach)
	{
		if (!beginApproach(play)) return skip("no route for incoming enemies");
		// Ease out of the scripted close-up to the player's normal battle view.
		beginVisual(play);
	}
	else if (step.kind == Kind::Light)
	{
		if (!actionActor(step.actor) || (!step.target.empty() && !actionActor(step.target)))
			return skip("light endpoint missing on this map");
	}
	else if (step.kind != Kind::Wait && step.kind != Kind::Fracture)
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
			const auto* clip = body.findAnimation(step.state, resolveLogicalFacing(body.direction).key);
			if (!clip)
				return skip("missing pose " + step.state + " for " + step.actor);
			body.state = step.state;
			body.elapsed = 0.f;
			if (!step.target.empty())
			{
				if (clip->fps > 0.f && !clip->loop)
					play.helperStart = static_cast<float>(clip->frames) / clip->fps;
				const auto* helper = actionActor(step.target);
				if (helper && std::abs(here.x - helper->x) + std::abs(here.y - helper->y) == 1)
				{
					const auto direction = facing(here - Cell{helper->x, helper->y});
					const auto key = resolveLogicalFacing(direction).key;
					if (helper->body.findAnimation("walk", key) && helper->body.findAnimation("idle", key))
					{
						play.helper = helper->instance;
						directed_.insert(play.helper);
						characters_.at(play.helper).idle(direction);
					}
				}
				if (play.helper < 0) Log::warning(step.source + " missing adjacent pose helper: " + step.target);
			}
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

// Plan every route before spawning anyone. A different approach to the story
// object (or loading an older save) can put an offset in a tree or off the map.
bool FieldController::beginApproach(PlayingAction& play)
{
	const auto origin = service_.playerCell();
	const auto& map = maps_.current();
	auto freeTile = [&](Cell offset) -> std::optional<Cell> {
		const Cell preferred{
			static_cast<int>(std::clamp<long long>(static_cast<long long>(origin.x) + offset.x, 0, map.width - 1)),
			static_cast<int>(std::clamp<long long>(static_cast<long long>(origin.y) + offset.y, 0, map.height - 1))};
		for (int radius = 0; radius < std::max(map.width, map.height); ++radius)
			for (int dy = -radius; dy <= radius; ++dy)
				for (int dx = -radius; dx <= radius; ++dx)
				{
					if (std::max(std::abs(dx), std::abs(dy)) != radius) continue;
					const Cell tile = preferred + Cell{dx, dy};
					if (!service_.standable(tile, -1)) continue;
					if (std::any_of(play.incoming.begin(), play.incoming.end(), [&](const IncomingActor& other) {
						return tile == other.path.front() || tile == other.path.back();
					})) continue;
					if (std::any_of(characters_.actors().begin(), characters_.actors().end(), [&](const auto& actor) {
						return service_.isFollower(actor.instance) && tile == Cell{actor.x, actor.y};
					})) continue;
					return tile;
				}
		return std::nullopt;
	};
	for (const auto& route : play.step.entrances)
	{
		const auto start = freeTile(route.start);
		const auto stop = freeTile(route.stop);
		if (!start || !stop) return false;
		auto path = walkPath(*start, *stop, -1);
		if (path.empty()) return false;
		path.push_front(*start);
		auto id = "approach:" + std::to_string(play.incoming.size());
		if (characters_.hasInstanceId(id)) return false;
		play.incoming.push_back({id, -1, std::move(path)});
	}
	for (std::size_t i = 0; i < play.incoming.size(); ++i)
	{
		auto& actor = play.incoming[i];
		ActorSpawn spawn;
		spawn.instanceId = actor.id;
		spawn.chapter = maps_.currentChapter();
		spawn.mapX = maps_.currentMapX();
		spawn.mapY = maps_.currentMapY();
		const auto start = actor.path.front();
		actor.instance = characters_.appear(play.step.entrances[i].character, start.x, start.y, spawn);
	}
	advanceApproach(play);
	return true;
}

void FieldController::advanceApproach(PlayingAction& play)
{
	for (std::size_t i = 0; i < play.incoming.size(); ++i)
	{
		auto& actor = play.incoming[i];
		const auto& path = actor.path;
		const float time = play.elapsed - play.step.entrances[i].delay;
		const float distance = std::clamp(time / play.step.travel, 0.f, 1.f) * static_cast<float>(path.size() - 1);
		actor.segment = std::min(static_cast<std::size_t>(distance), path.size() - 2);
		actor.progress = distance - static_cast<float>(actor.segment);
		const auto next = path[actor.segment + 1];
		const auto direction = facing(time >= play.step.travel ? service_.playerCell() - next : next - path[actor.segment]);
		auto& body = characters_.at(actor.instance);
		if (body.direction != direction) body.idle(direction);
		const auto tile = time <= 0.f ? path.front() : next;
		characters_.move(actor.instance, tile.x, tile.y);
	}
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
	if (action_ && action_->helper == instance)
	{
		const auto& helper = characters_.actor(instance);
		const auto& target = characters_.actor(action_->actor);
		// Approach the near shoulder. From the foreground, step around to the
		// same side of the screen, just behind the prone actor in draw order.
		const Cell d{helper.x - target.x, helper.y - target.y};
		const float side = (d.x - d.y) * .55f;
		const float depth = d.x + d.y > 0 ? -.25f : -.55f;
		along = action_->helperProgress;
		const float ease = along * along * (3.f - 2.f * along);
		x = std::lerp(float(helper.x), target.x + .5f * (depth + side), ease);
		y = std::lerp(float(helper.y), target.y + .5f * (depth - side), ease);
		return true;
	}
	if (action_ && action_->step.kind == Kind::Approach)
	{
		for (const auto& actor : action_->incoming)
		{
			if (actor.instance != instance) continue;
			const auto start = actor.path[actor.segment];
			const auto delta = actor.path[actor.segment + 1] - start;
			along = actor.progress;
			x = start.x + delta.x * along;
			y = start.y + delta.y * along;
			return true;
		}
	}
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
	// Keep actual landing cells in roster order, including any obstacle detours.
	for (const auto& incoming : action_->incoming)
	{
		const auto& actor = characters_.actor(incoming.instance);
		approachStops_.push_back({actor.x, actor.y});
		characters_.dismissByInstanceId(incoming.id);
	}
	if (action_->helper >= 0)
	{
		auto& helper = characters_.at(action_->helper);
		helper.idle(helper.direction);
	}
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
		if (play.helper >= 0 && play.elapsed > play.helperStart)
		{
			// The final frame holds while the helper jumps, steps closer and settles.
			const float remainingPose = play.step.seconds - play.helperStart;
			const float t = (play.elapsed - play.helperStart) / remainingPose;
			const float hop = std::min(t / .26f, 1.f);
			play.helperLift = 12.f * 4.f * hop * (1.f - hop);
			play.helperAlert = std::max(0.f, .56f - t) * remainingPose;
			play.helperProgress = std::clamp((t - .26f) / .48f, 0.f, 1.f);
			auto& helper = characters_.at(play.helper);
			if (play.helperProgress > 0.f && play.helperProgress < 1.f) helper.walk(helper.direction);
			else helper.idle(helper.direction);
		}
		if (play.step.kind == Kind::Approach) advanceApproach(play);
		if (play.step.kind == Kind::Camera || play.step.kind == Kind::Screen || play.step.kind == Kind::Approach)
			advanceVisual(play);
		if (seconds < remaining) break;
		seconds -= dt;
		if (play.step.kind == Kind::Move && !play.path.empty() && beginActionStep()) continue;
		finishAction();
		nextStoryLine();
	}
}
}
