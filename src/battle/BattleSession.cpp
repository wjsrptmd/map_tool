#include "BattleSession.hpp"
#include "BattleProjection.hpp"
#include "BattleAI.hpp"
#include "BattleResolver.hpp"
#include "BattleSkills.hpp"
#include "BattleTargeting.hpp"
#include "../model/MapFile.hpp"
#include "../model/PartyMember.hpp"
#include "../util/Log.hpp"
#include <nlohmann/json.hpp>
#include <algorithm>
#include <cmath>
#include <limits>
#include <type_traits>
#include <variant>

namespace maptool
{
namespace
{
void expect(bool ok, const char* message)
{
	if (!ok) maptool::fail(std::string("battle self-test failed: ") + message);
}

BattleUnit makeUnit(BattleUnitId id, Team team, Cell cell, BattleStats stats, const std::string& instance, const std::string& actor)
{
	BattleUnit unit;
	unit.id = id;
	unit.instanceId = instance;
	unit.actorDefinitionId = actor;
	unit.combatDefinitionId = instance;
	unit.team = team;
	unit.cell = cell;
	unit.direction = team == Team::Player ? "right" : "left";
	unit.base = stats;
	unit.attributes.agility = stats.agility;
	unit.hp = stats.maxHp;
	unit.mp = stats.maxMp;
	unit.turnState = UnitTurnState::Ready;
	return unit;
}

void applyProfile(BattleUnit& unit, const BattleParticipant& participant)
{
	if (!participant.profile) return;
	const BattleCombatProfile& profile = *participant.profile;
	unit.classId = profile.classId;
	unit.attributes = profile.attributes;
	unit.base.maxHp = profile.maxHp;
	unit.base.maxMp = profile.maxMp;
	unit.hp = profile.hp;
	if (unit.hp == 0) unit.turnState = UnitTurnState::Defeated;
	unit.mp = profile.mp;
	unit.mpRegen = profile.mpRegen;
	unit.skills = profile.skills;
	std::string skillList;
	for (const auto& skillId : profile.skills)
	{
		if (!skillList.empty()) skillList += ",";
		skillList += skillId;
	}
	Log::info("battle unit " + participant.actorDefinitionId
		+ " class " + profile.classId
		+ " hp " + std::to_string(profile.hp) + "/" + std::to_string(profile.maxHp)
		+ " mp " + std::to_string(profile.mp) + "/" + std::to_string(profile.maxMp)
		+ " skills " + skillList);
}

BattleMapDefinition partyTestMap()
{
	BattleMapDefinition map;
	map.id = "party_resources";
	map.width = 4;
	map.height = 4;
	map.elevations.assign(4, std::vector<int>(4, 0));
	map.playerSpawns = { { 0, 1 }, { 0, 2 } };
	map.enemySpawns = { { 3, 1 } };
	return map;
}

}

BattleCombatProfile BattleSession::profileFrom(const PartyMember& member)
{
	BattleCombatProfile profile;
	profile.classId = member.classId;
	profile.attributes.strength = member.strength;
	profile.attributes.agility = member.agility;
	profile.attributes.vitality = member.vitality;
	profile.attributes.endurance = member.endurance;
	profile.attributes.intelligence = member.intelligence;
	profile.attributes.willpower = member.willpower;
	profile.attributes.heart = member.heart;
	profile.hp = member.hp;
	profile.maxHp = member.maxHp;
	profile.mp = member.mp;
	profile.mpRegen = member.mpRegen;
	profile.maxMp = member.maxMp;
	profile.skills = member.skills;
	return profile;
}

void BattleSession::updatePartyResources(std::vector<PartyMember>& party) const
{
	// makeEncounter inserts allies in party order, including duplicate character IDs.
	std::size_t slot = 0;
	for (const auto& unit : units_)
	{
		if (unit.team != Team::Player) continue;
		if (slot >= party.size() || party[slot].id != unit.actorDefinitionId)
			maptool::fail("battle party order mismatch");
		auto& member = party[slot++];
		if (!member.profile)
		{
			// ID-only members used battle defaults on their first encounter.
			member.profile = true;
			member.maxHp = unit.base.maxHp;
			member.maxMp = unit.base.maxMp;
		}
		member.hp = unit.hp;
		member.mp = unit.mp;
	}
	if (slot != party.size()) maptool::fail("battle party size mismatch");
}

BattleSession BattleSession::makeTestBattle()
{
	BattleSession session;
	session.board_ = BattleBoard(8, 8, 1);
	// A blocked wall column to exercise pathfinding.
	for (int y = 2; y <= 5; ++y) session.board_.setEnterable({ 3, y }, false, 1);

	const BattleStats hero{ 20, 0, 8, 2, 0, 0, 5, 4, 0, "test_melee" };
	BattleStats ally{ 16, 0, 6, 1, 0, 0, 4, 3, 0, "test_melee" };
	BattleStats foe{ 14, 0, 5, 1, 0, 0, 3, 3, 0, "test_melee" };
	session.units_.push_back(makeUnit(session.nextId_++, Team::Player, { 1, 3 }, hero, "player_leader", "test_actor_1"));
	session.units_.push_back(makeUnit(session.nextId_++, Team::Player, { 1, 4 }, ally, "player_ally", "test_actor_2"));
	session.units_.push_back(makeUnit(session.nextId_++, Team::Enemy, { 6, 3 }, foe, "enemy_bandit_01", "test_actor_5"));
	session.units_.push_back(makeUnit(session.nextId_++, Team::Enemy, { 6, 5 }, foe, "enemy_bandit_02", "test_actor_5"));

	session.rebuildOccupancy();
	session.phase_ = BattlePhase::Starting;
	session.round_ = 1;
	return session;
}

BattleSession BattleSession::makeEncounter(
	const std::vector<BattleParticipant>& allies,
	const std::vector<BattleParticipant>& enemies,
	const BattleMapDefinition& map,
	std::uint64_t battleRandomSeed)
{
	if (map.width <= 0 || map.height <= 0)
		maptool::fail("battle map " + map.id + " has an invalid size");
	if (allies.empty()) maptool::fail("battle encounter needs at least one ally");
	if (enemies.empty()) maptool::fail("battle encounter needs at least one enemy");
	if (allies.size() > map.playerSpawns.size())
		maptool::fail("battle map " + map.id + " has " + std::to_string(map.playerSpawns.size())
			+ " player spawns for " + std::to_string(allies.size()) + " allies");
	if (enemies.size() > map.enemySpawns.size())
		maptool::fail("battle map " + map.id + " has " + std::to_string(map.enemySpawns.size())
			+ " enemy spawns for " + std::to_string(enemies.size()) + " enemies");

	BattleSession session;
	session.mapId_ = map.id;
	session.tactics_ = battleTactics();
	session.battleRandomSeed_ = battleRandomSeed;
	session.board_ = BattleBoard(map.width, map.height, map.defaultMoveCost);
	session.board_.useFieldMovement(map.fieldMovement);
	for (const auto& cost : map.moveCosts)
		session.board_.setEnterable(cost.cell, true, cost.cost);
	for (const Cell cell : map.blocked)
		session.board_.setEnterable(cell, false, map.defaultMoveCost);

	if (static_cast<int>(map.elevations.size()) != map.height)
		maptool::fail("battle map " + map.id + " elevations height mismatch");
	for (int y = 0; y < map.height; ++y)
	{
		if (static_cast<int>(map.elevations[static_cast<std::size_t>(y)].size()) != map.width)
			maptool::fail("battle map " + map.id + " elevations width mismatch");
		for (int x = 0; x < map.width; ++x)
			session.board_.setElevation({ x, y }, map.elevations[static_cast<std::size_t>(y)][static_cast<std::size_t>(x)],
				map.fieldMovement ? 255 : BattleBoard::kMaxElevation);
	}
	if (map.fieldMovement)
	{
		if (static_cast<int>(map.movementEdges.size()) != map.height)
			maptool::fail("battle map " + map.id + " movement edge height mismatch");
		for (int y = 0; y < map.height; ++y)
		{
			if (static_cast<int>(map.movementEdges[static_cast<std::size_t>(y)].size()) != map.width)
				maptool::fail("battle map " + map.id + " movement edge width mismatch");
			for (int x = 0; x < map.width; ++x)
				session.board_.setMovementEdges({ x, y }, map.movementEdges[static_cast<std::size_t>(y)][static_cast<std::size_t>(x)]);
		}
	}
	for (const auto& slope : map.slopes)
		session.board_.setSlope(slope.cell, slope.direction);

	for (std::size_t i = 0; i < allies.size(); ++i)
	{
		const auto& ally = allies[i];
		if (ally.actorDefinitionId.empty()) maptool::fail("ally actorDefinitionId is empty");
		const std::string instance = ally.instanceId.empty()
			? ("ally_" + std::to_string(i))
			: ally.instanceId;
		BattleUnit spawned = makeUnit(
			session.nextId_++, Team::Player, map.playerSpawns[i], battleStatsFor(Team::Player, ally.actorDefinitionId), instance, ally.actorDefinitionId);
		spawned.instanceId = ally.instanceId;
		applyProfile(spawned, ally);
		session.units_.push_back(std::move(spawned));
	}
	for (std::size_t i = 0; i < enemies.size(); ++i)
	{
		const auto& enemy = enemies[i];
		if (enemy.actorDefinitionId.empty()) maptool::fail("enemy actorDefinitionId is empty");
		const std::string instance = enemy.instanceId.empty()
			? ("enemy_" + std::to_string(i))
			: enemy.instanceId;
		BattleUnit spawned = makeUnit(
			session.nextId_++, Team::Enemy, map.enemySpawns[i], battleStatsFor(Team::Enemy, enemy.actorDefinitionId), instance, enemy.actorDefinitionId);
		spawned.instanceId = enemy.instanceId;
		spawned.skills = combatSkillsFor(enemy.actorDefinitionId);
		applyProfile(spawned, enemy);
		session.units_.push_back(std::move(spawned));
	}
	session.rebuildOccupancy();
	session.phase_ = BattlePhase::Starting;
	session.round_ = 1;
	return session;
}

BattleUnit* BattleSession::unit(BattleUnitId id)
{
	for (auto& unit : units_)
		if (unit.id == id) return &unit;
	return nullptr;
}

const BattleUnit* BattleSession::unit(BattleUnitId id) const
{
	for (const auto& unit : units_)
		if (unit.id == id) return &unit;
	return nullptr;
}

void BattleSession::rebuildOccupancy()
{
	board_.clearOccupants();
	for (const auto& unit : units_)
		if (unit.turnState != UnitTurnState::Defeated)
			board_.place(unit.id, unit.cell);
}

void BattleSession::beginBattle()
{
	if (phase_ != BattlePhase::Starting) return;
	CommandResult ignored;
	checkEnd(ignored);
	if (phase_ != BattlePhase::Finished) startNextTurn(ignored);
}

bool BattleSession::selectAlly(BattleUnitId id)
{
	const auto* ally = unit(id);
	const auto* current = unit(activeId_);
	if (phase_ != BattlePhase::PlayerPhase || !ally || ally->team != Team::Player
		|| ally->turnState != UnitTurnState::Ready || !current || current->turnState != UnitTurnState::Ready
		|| (!tactics_.teamTurns && id != activeId_)) return false;
	activeId_ = id;
	return true;
}

bool BattleSession::undoMove()
{
	auto* actor = unit(activeId_);
	if (phase_ != BattlePhase::PlayerPhase || !actor || actor->turnState != UnitTurnState::Moved || !moveOrigin_)
		return false;
	board_.moveOccupant(actor->cell, moveOrigin_->cell);
	actor->cell = moveOrigin_->cell;
	actor->direction = moveOrigin_->direction;
	actor->dashVector = {};
	actor->turnState = UnitTurnState::Ready;
	moveOrigin_.reset();
	return true;
}

void BattleSession::startNextTurn(CommandResult& result)
{
	// Agility determines the suggested unit within a side. Choosing a different
	// ally never reapplies regeneration or resets an effect.
	const auto refresh = [&](BattleUnit& u) {
		u.coverAlly.reset();
		u.defending = false;
		if (round_ > 1)
			u.mp += std::min(std::max(0, u.base.maxMp - u.mp), std::max(0, u.mpRegen));
	};
	const auto pick = [&](std::optional<Team> team) {
		BattleUnit* next = nullptr;
		for (auto& u : units_)
			if (u.turnState == UnitTurnState::Ready && (!team || u.team == *team)
				&& (!next || u.attributes.agility > next->attributes.agility)) next = &u;
		return next;
	};
	BattleUnit* next = nullptr;
	if (tactics_.teamTurns)
	{
		if (phase_ != BattlePhase::Starting)
			next = pick(phase_ == BattlePhase::PlayerPhase ? Team::Player : Team::Enemy);
		if (!next)
		{
			const Team side = phase_ == BattlePhase::PlayerPhase ? Team::Enemy : Team::Player;
			if (phase_ == BattlePhase::EnemyPhase) ++round_;
			for (auto& u : units_)
			{
				if (u.team != side || u.turnState == UnitTurnState::Defeated) continue;
				u.turnState = UnitTurnState::Ready;
				refresh(u);
			}
			next = pick(side);
		}
	}
	else
	{
		next = pick(std::nullopt);
		if (!next)
		{
			++round_;
			for (auto& u : units_)
				if (u.turnState != UnitTurnState::Defeated) u.turnState = UnitTurnState::Ready;
			next = pick(std::nullopt);
		}
		refresh(*next);
	}
	activeId_ = next->id;
	const auto phase = next->team == Team::Player ? BattlePhase::PlayerPhase : BattlePhase::EnemyPhase;
	if (phase_ != phase) setPhase(phase, result);
}

bool BattleSession::living(Team team) const
{
	for (const auto& unit : units_)
		if (unit.team == team && unit.turnState != UnitTurnState::Defeated)
			return true;
	return false;
}

MoveReach BattleSession::moveReach(BattleUnitId id, std::optional<int> searchBudget) const
{
	const BattleUnit* u = unit(id);
	if (!u || u->turnState == UnitTurnState::Defeated) return {};
	if (id != activeId_ || u->turnState != UnitTurnState::Ready) return {};
	const auto ally = [&](BattleUnitId occupant) {
		const auto* other = unit(occupant);
		return other && other->team == u->team;
	};
	return BattlePathfinder::reachable(board_, u->cell, searchBudget.value_or(u->movement()), ally, u->movement());
}

std::vector<BattleUnitId> BattleSession::attackTargets(BattleUnitId id, std::optional<Cell> from) const
{
	const auto* actor = unit(id);
	return actor ? skillTargets(id, actor->base.basicAttack, from) : std::vector<BattleUnitId>{};
}

const SkillDefinition* BattleSession::usableSkill(BattleUnitId id, const std::string& skillId, std::optional<Cell> from) const
{
	const auto* caster = unit(id);
	if (!caster || id != activeId_ || (caster->turnState != UnitTurnState::Ready && caster->turnState != UnitTurnState::Moved))
		return nullptr;
	if (skillId != caster->base.basicAttack && std::find(caster->skills.begin(), caster->skills.end(), skillId) == caster->skills.end())
		return nullptr;
	const auto* skill = findSkillDefinition(skillId);
	if (!skill || caster->mp < skill->cost) return nullptr;
	const bool moved = caster->turnState == UnitTurnState::Moved || (from && *from != caster->cell);
	return moved && !skill->canAttackAfterMove ? nullptr : skill;
}

std::vector<BattleUnitId> BattleSession::skillTargets(BattleUnitId id, const std::string& skillId, std::optional<Cell> from) const
{
	const auto* skill = usableSkill(id, skillId, from);
	if (!skill) return {};
	const auto& caster = *unit(id);
	return BattleTargeting::targetsInRange(board_, units_, caster, *skill, from.value_or(caster.cell));
}

BattleUnit& BattleSession::requireLiving(BattleUnitId id, Team expected)
{
	BattleUnit* u = unit(id);
	if (!u) maptool::fail("unknown battle unit");
	if (u->team != expected) maptool::fail("unit belongs to the wrong team for this phase");
	if (u->turnState == UnitTurnState::Defeated) maptool::fail("unit is defeated");
	return *u;
}

CommandResult BattleSession::execute(const BattleCommand& command)
{
	CommandResult result = std::visit([&](const auto& cmd) -> CommandResult
	{
		using T = std::decay_t<decltype(cmd)>;
		const auto actor = [&] {
			if constexpr (std::is_same_v<T, AttackCommand>) return cmd.attacker;
			else if constexpr (std::is_same_v<T, SkillCommand>) return cmd.caster;
			else return cmd.unit;
		}();
		if (!activeId_ || actor != activeId_) return { false, "not this unit's turn", {} };
		if constexpr (std::is_same_v<T, MoveCommand>) return executeMove(cmd);
		else if constexpr (std::is_same_v<T, AttackCommand>)
			return executeSkill({ cmd.attacker, cmd.target, unit(cmd.attacker)->base.basicAttack });
		else if constexpr (std::is_same_v<T, SkillCommand>) return executeSkill(cmd);
		else if constexpr (std::is_same_v<T, DefendCommand>) return endUnitTurn(cmd.unit, true, cmd.facing);
		else return endUnitTurn(cmd.unit, false);
	}, command);
	if (result.ok) afterCommand(result);
	return result;
}

CommandResult BattleSession::executeMove(const MoveCommand& command)
{
	CommandResult result;
	if (phase_ != BattlePhase::PlayerPhase && phase_ != BattlePhase::EnemyPhase)
	{
		result.error = "cannot move outside a team phase";
		return result;
	}
	BattleUnit* u = unit(command.unit);
	if (!u)
	{
		result.error = "unknown unit";
		return result;
	}
	if ((phase_ == BattlePhase::PlayerPhase && u->team != Team::Player)
		|| (phase_ == BattlePhase::EnemyPhase && u->team != Team::Enemy))
	{
		result.error = "unit cannot act in this phase";
		return result;
	}
	if (u->turnState != UnitTurnState::Ready)
	{
		result.error = "unit has already moved or acted";
		return result;
	}

	if (!board_.inBounds(command.destination) || board_.occupant(command.destination))
	{
		result.error = "destination is not reachable";
		return result;
	}
	const auto path = BattlePathfinder::reconstructPath(moveReach(u->id), u->cell, command.destination, board_.width());
	if (path.empty())
	{
		result.error = "no path to destination";
		return result;
	}

	if (u->team == Team::Player) moveOrigin_ = MoveOrigin{ u->cell, u->direction };
	u->dashVector = BattleResolver::straightMove(path);
	board_.moveOccupant(u->cell, command.destination);
	u->cell = command.destination;
	if (path.size() >= 2)
		u->direction = battleDirection(path.back() - path[path.size() - 2]);
	u->turnState = UnitTurnState::Moved;
	result.ok = true;
	result.events.push_back({ BattleEventType::Moved, u->id, std::nullopt, 0, u->cell });
	return result;
}

std::vector<BattleUnitId> BattleSession::recipients(const BattleUnit& caster, const BattleUnit& target, const SkillDefinition& skill) const
{
	// Cover can intercept a direct hit. A blast affects each eligible occupant just once.
	if (skill.radius == 0 && (skill.effect == SkillEffect::Strike || skill.effect == SkillEffect::Spell))
		for (const auto& guard : units_)
			if (guard.id != caster.id && coversAlly(guard, target)) return { guard.id };

	std::vector<BattleUnitId> ids{ target.id };
	if (skill.radius == 0) return ids;
	for (const auto& other : units_)
	{
		if (other.team != target.team || other.id == target.id || other.id == caster.id
			|| other.turnState == UnitTurnState::Defeated) continue;
		if (manhattan(target.cell, other.cell) <= skill.radius) ids.push_back(other.id);
	}
	return ids;
}

CommandResult BattleSession::executeSkill(const SkillCommand& command)
{
	CommandResult result;
	if (phase_ != BattlePhase::PlayerPhase && phase_ != BattlePhase::EnemyPhase)
	{
		result.error = "cannot use a skill outside a team phase";
		return result;
	}
	BattleUnit* caster = unit(command.caster);
	BattleUnit* target = unit(command.target);
	if (!caster || !target)
	{
		result.error = "unknown caster or target";
		return result;
	}
	if ((phase_ == BattlePhase::PlayerPhase && caster->team != Team::Player)
		|| (phase_ == BattlePhase::EnemyPhase && caster->team != Team::Enemy))
	{
		result.error = "caster cannot act in this phase";
		return result;
	}
	if (caster->turnState != UnitTurnState::Ready && caster->turnState != UnitTurnState::Moved)
	{
		result.error = "caster cannot act";
		return result;
	}
	if (target->turnState == UnitTurnState::Defeated)
	{
		result.error = "target is already defeated";
		return result;
	}

	const auto* skill = usableSkill(caster->id, command.skillId);
	if (!skill)
	{
		result.error = "skill unavailable for this unit, movement state or MP";
		return result;
	}
	const auto targets = BattleTargeting::targetsInRange(board_, units_, *caster, *skill, caster->cell);
	if (std::find(targets.begin(), targets.end(), target->id) == targets.end())
	{
		result.error = "invalid target or out of skill range";
		return result;
	}

	// Spend once the command is accepted. A later miss still keeps the cost.
	caster->mp -= skill->cost;
	result.motion = skill->motion;
	const auto affected = recipients(*caster, *target, *skill);
	auto* primary = unit(affected.front());
	if (primary != target) primary->coverAlly.reset();
	caster->direction = battleDirection(primary->cell - caster->cell);
	result.ok = true;
	const bool offensive = skill->effect == SkillEffect::Strike || skill->effect == SkillEffect::Spell;
	int counter = 0;
	const auto damage = [&](BattleUnit& from, BattleUnit& to, int amount) {
		to.defending = false;
		to.hp = std::max(0, to.hp - amount);
		result.events.push_back({ BattleEventType::Damaged, from.id, to.id, amount, to.cell });
		if (to.hp == 0)
		{
			to.turnState = UnitTurnState::Defeated;
			board_.clear(to.cell);
			result.events.push_back({ BattleEventType::Defeated, from.id, to.id, 0, to.cell });
		}
	};

	for (const auto id : affected)
	{
		auto& recipient = *unit(id);
		if (offensive)
		{
			const auto hit = BattleResolver::forecast(board_, tactics_, *caster, recipient, *skill);
			if (id == primary->id)
			{
				result.dash = hit.dash;
				counter = hit.counter;
			}
			recipient.exposed = 0;
			damage(*caster, recipient, hit.damage);
			continue;
		}
		switch (skill->effect)
		{
		case SkillEffect::Cover: caster->coverAlly = recipient.id; break;
		case SkillEffect::Heal:
		{
			const int amount = std::min(skill->power, recipient.base.maxHp - recipient.hp);
			recipient.hp += amount;
			result.events.push_back({ BattleEventType::Healed, caster->id, recipient.id, amount, recipient.cell });
			continue;
		}
		case SkillEffect::Empower: recipient.attackBonus = skill->power; break;
		case SkillEffect::Expose: recipient.exposed = skill->power; break;
		case SkillEffect::Slow: recipient.moveBonus = -skill->power; break;
		case SkillEffect::Haste: recipient.moveBonus = skill->power; break;
		default: break;
		}
		if (skill->motion.visual)
			result.events.push_back({ BattleEventType::Applied, caster->id, recipient.id, 0, recipient.cell });
	}
	if (offensive) caster->attackBonus = 0;
	if (counter)
	{
		primary->direction = battleDirection(caster->cell - primary->cell);
		damage(*primary, *caster, counter);
	}
	if (caster->turnState != UnitTurnState::Defeated)
		caster->turnState = UnitTurnState::Acted;
	return result;
}

CommandResult BattleSession::endUnitTurn(BattleUnitId id, bool defend, Cell facing)
{
	CommandResult result;
	BattleUnit* u = unit(id);
	if (!u)
	{
		result.error = "unknown unit";
		return result;
	}
	const auto teamPhase = u->team == Team::Player ? BattlePhase::PlayerPhase : BattlePhase::EnemyPhase;
	if ((defend || phase_ == BattlePhase::PlayerPhase || phase_ == BattlePhase::EnemyPhase) && phase_ != teamPhase)
	{
		result.error = defend ? "unit cannot defend in this phase" : "unit cannot wait in this phase";
		return result;
	}
	if (u->turnState != UnitTurnState::Ready && u->turnState != UnitTurnState::Moved)
	{
		result.error = defend ? "unit cannot defend" : "unit cannot wait";
		return result;
	}
	if (facing != Cell{})
	{
		if (facing != Cell{ 0, 1 } && facing != Cell{ 0, -1 } && facing != Cell{ -1, 0 } && facing != Cell{ 1, 0 })
			return { false, "invalid facing", {} };
		u->direction = battleDirection(facing);
	}
	u->turnState = UnitTurnState::Acted;
	u->defending = defend;
	result.ok = true;
	result.events.push_back({ defend ? BattleEventType::Defended : BattleEventType::Waited, u->id, std::nullopt, 0, u->cell });
	return result;
}

void BattleSession::setPhase(BattlePhase phase, CommandResult& result)
{
	phase_ = phase;
	result.events.push_back({ BattleEventType::PhaseChanged, 0, std::nullopt, static_cast<int>(phase), {} });
}

void BattleSession::checkEnd(CommandResult& result)
{
	if (!living(Team::Enemy))
	{
		setPhase(BattlePhase::Victory, result);
		result.events.push_back({ BattleEventType::BattleWon, 0, std::nullopt, 0, {} });
		setPhase(BattlePhase::Finished, result);
		return;
	}
	if (!living(Team::Player))
	{
		setPhase(BattlePhase::Defeat, result);
		result.events.push_back({ BattleEventType::BattleLost, 0, std::nullopt, 0, {} });
		setPhase(BattlePhase::Finished, result);
	}
}

void BattleSession::afterCommand(CommandResult& result)
{
	if (auto* actor = unit(activeId_); actor && actor->turnState != UnitTurnState::Moved)
	{
		moveOrigin_.reset();
		actor->dashVector = {};
		actor->moveBonus = 0;
	}
	checkEnd(result);
	if (phase_ == BattlePhase::Finished)
	{
		activeId_ = 0;
		return;
	}
	const auto* actor = unit(activeId_);
	if (actor && actor->turnState != UnitTurnState::Moved) startNextTurn(result);
}

void BattleSession::runSelfTests()
{
	const BattleTactics teams{ true, 20, 40, 15, 3, 50, false };
	{
		auto battle = makeTestBattle();
		auto& caster = *battle.unit(1);
		caster.skills = { "test_area" };
		caster.mp = caster.base.maxMp = 10;
		battle.unit(3)->cell = { 2, 3 };
		battle.unit(4)->cell = { 2, 4 };
		battle.rebuildOccupancy();
		battle.beginBattle();
		const auto result = battle.execute(SkillCommand{ 1, 3, "test_area" });
		expect(result.ok && result.motion.mode == AttackMode::Instant && caster.mp == 7
			&& battle.unit(3)->hp == 10 && battle.unit(4)->hp == 10
			&& battle.unit(2)->hp == 16 && caster.hp == 20, "area attack hits each enemy once for one cost");
	}
	{
		auto battle = makeTestBattle();
		battle.tactics_ = teams;
		battle.unit(4)->attributes.agility = 100;
		for (auto& u : battle.units_)
		{
			u.base.maxMp = 10;
			u.mp = 1;
			u.mpRegen = 2;
		}
		battle.beginBattle();
		expect(battle.activeId() == 1 && battle.selectAlly(2) && !battle.selectAlly(3), "choose ready allies before fast enemies");
		const auto start = battle.unit(2)->cell;
		const auto facing = battle.unit(2)->direction;
		expect(battle.execute(MoveCommand{ 2, { 1, 6 } }).ok && !battle.selectAlly(1), "movement locks the actor");
		expect(battle.undoMove() && !battle.undoMove() && battle.board_.occupant(start) == 2
			&& !battle.board_.occupant({ 1, 6 }) && battle.unit(2)->direction == facing
			&& battle.unit(2)->dashVector == Cell{} && battle.selectAlly(1), "undo restores position and facing");
		expect(battle.selectAlly(2) && !battle.execute(DefendCommand{ 2, { 1, 1 } }).ok
			&& battle.execute(DefendCommand{ 2, { 0, -1 } }).ok && !battle.selectAlly(2)
			&& battle.unit(2)->direction == "up" && !battle.undoMove(), "wait commits one cardinal direction");
		expect(battle.execute(WaitCommand{ 1 }).ok && battle.activeId() == 4 && battle.unit(2)->defending
			&& !battle.selectAlly(1) && battle.unit(4)->mp == 1, "enemy phase follows all players");
		expect(battle.execute(WaitCommand{ 4 }).ok && battle.activeId() == 3 && battle.execute(WaitCommand{ 3 }).ok
			&& battle.round() == 2 && !battle.unit(2)->defending, "one round includes both sides");
		expect(battle.selectAlly(2) && battle.selectAlly(1) && battle.unit(1)->mp == 3
			&& battle.unit(2)->mp == 3 && battle.unit(3)->mp == 1, "team regeneration applies once");
	}
	{
		auto battle = makeTestBattle();
		battle.tactics_ = teams;
		auto& actor = *battle.unit(1);
		auto& enemy = *battle.unit(3);
		actor.cell = { 1, 1 };
		enemy.cell = { 5, 1 };
		battle.rebuildOccupancy();
		battle.beginBattle();
		expect(battle.execute(MoveCommand{ 1, { 4, 1 } }).ok, "straight approach");
		const auto& melee = *findSkillDefinition(actor.base.basicAttack);
		const auto forecast = [&] { return BattleResolver::forecast(battle.board_, teams, actor, enemy, melee); };
		auto hit = forecast();
		expect(hit.dash && !hit.rear && !hit.flank && hit.damage == 11 && hit.counter == 3, "frontal charge");
		enemy.direction = "up";
		hit = forecast();
		expect(hit.flank && hit.damage == 12 && hit.counter == 3, "flank stacks additively with charge");
		enemy.direction = "right";
		enemy.defending = true;
		battle.board_.setElevation(actor.cell, 1);
		hit = forecast();
		expect(hit.highGround && hit.dash && hit.rear && hit.damage == 7 && !hit.counter, "high ground, rear and defense");
		const auto cast = BattleResolver::forecast(battle.board_, teams, actor, enemy, *findSkillDefinition("test_spell"));
		expect(!cast.dash && !cast.highGround && !cast.rear && !cast.counter && cast.damage == 2, "spell ignores position bonuses");
		const auto result = battle.execute(AttackCommand{ 1, 3 });
		expect(result.ok && result.dash && enemy.hp == enemy.base.maxHp - hit.damage && actor.hp == actor.base.maxHp
			&& !enemy.defending && actor.dashVector == Cell{} && !battle.undoMove(), "forecast agrees with committed hit");
		expect(BattleResolver::straightMove({ { 0, 0 }, { 1, 0 }, { 1, 1 }, { 1, 2 } }) == Cell{}, "turns break charge");
	}
	{
		auto battle = makeTestBattle();
		battle.tactics_ = teams;
		battle.unit(1)->cell = { 2, 1 };
		battle.unit(3)->cell = { 4, 1 };
		battle.unit(3)->base.move = 5;
		battle.rebuildOccupancy();
		battle.beginBattle();
		battle.execute(WaitCommand{ 1 });
		battle.execute(WaitCommand{ 2 });
		const auto move = BattleAI::nextCommand(battle);
		expect(move && std::holds_alternative<MoveCommand>(*move) && battle.execute(*move).ok
			&& battle.unit(3)->cell == Cell{ 1, 1 }, "AI finds the exposed rear");
		const auto strike = BattleAI::nextCommand(battle);
		expect(strike && std::holds_alternative<AttackCommand>(*strike) && battle.execute(*strike).ok
			&& battle.unit(3)->hp == battle.unit(3)->base.maxHp, "AI rear attack avoids counter");
	}
	{
		auto session = makeTestBattle();
		auto& enemy = *session.unit(3);
		enemy.cell = { 4, 3 };
		enemy.base.move = 1;
		enemy.attributes.agility = 10;
		session.unit(1)->cell = { 2, 3 };
		session.rebuildOccupancy();
		session.beginBattle();
		const auto move = BattleAI::nextCommand(session);
		expect(move && std::holds_alternative<MoveCommand>(*move) && session.execute(*move).ok,
			"enemy pursues around a wall");
		expect(enemy.cell == Cell{ 4, 2 } && session.activeId() == 3, "detour keeps moving unit active");
		const auto wait = BattleAI::nextCommand(session);
		expect(wait && std::holds_alternative<WaitCommand>(*wait) && session.execute(*wait).ok
			&& session.activeId() == 1, "out of range after moving ends turn");
	}
	{
		auto session = makeTestBattle();
		session.unit(4)->attributes.agility = 9;
		session.unit(3)->attributes.agility = 5;
		session.beginBattle();
		expect(session.activeId() == 4 && !session.execute(WaitCommand{ 3 }).ok, "fastest enemy acts alone");
		expect(session.execute(WaitCommand{ 4 }).ok && session.activeId() == 1, "agility tie uses participant order");
		expect(!session.execute(WaitCommand{ 2 }).ok && session.moveReach(2).reachable.empty(), "inactive ally cannot act");
		expect(session.execute(WaitCommand{ 1 }).ok && session.activeId() == 3, "enemy before slower ally");
		expect(session.execute(WaitCommand{ 3 }).ok && session.activeId() == 2, "slower ally finishes cycle");
		expect(session.execute(WaitCommand{ 2 }).ok && session.activeId() == 4, "fastest unit acts again");
	}
	for (int distance = 1; distance <= 4; ++distance)
	{
		BattleSession session = makeTestBattle();
		session.beginBattle();
		auto& hero = *session.unit(1);
		hero.cell = { 5, 4 - distance };
		session.rebuildOccupancy();
		expect((!session.attackTargets(1).empty()) == (distance == 1), "default reach is one");
		hero.base.basicAttack = "test_bow";
		const int hp = hero.hp;
		const auto result = session.execute(AttackCommand{ 1, 3 });
		expect(result.ok == (distance <= 3), "basic attack uses Manhattan range");
		expect((hero.hp < hp) == (distance == 1), "counter only at distance one");
	}
	{
		auto session = makeTestBattle();
		auto& hero = *session.unit(1);
		hero.base.basicAttack = "test_bow";
		hero.skills = { "test_spell", "test_strike", "test_cover" };
		hero.mp = 6;
		session.unit(3)->cell = { 2, 2 };
		session.rebuildOccupancy();
		session.beginBattle();
		expect(!session.skillTargets(1, "test_spell").empty(), "stationary spell allowed");
		expect(session.execute(MoveCommand{ 1, { 2, 3 } }).ok, "move before skill");
		expect(!session.execute(SkillCommand{ 1, 3, "test_spell" }).ok && hero.mp == 6,
			"restricted spell preserves MP");
		expect(!session.execute(SkillCommand{ 1, 3, "test_bow" }).ok, "skill command cannot bypass bow restriction");
		expect(session.execute(SkillCommand{ 1, 3, "test_strike" }).ok && hero.mp == 2,
			"mobile skill remains usable with a stationary basic attack");
	}
	{
		auto session = makeTestBattle();
		auto& enemy = *session.unit(3);
		enemy.attributes.agility = 10;
		enemy.base.basicAttack = "test_bow";
		enemy.skills = { "test_spell", "test_strike" };
		enemy.mp = 6;
		session.unit(1)->cell = { 4, 3 };
		session.rebuildOccupancy();
		session.beginBattle();
		expect(session.execute(MoveCommand{ 3, { 5, 3 } }).ok, "mixed attacker repositions");
		const auto action = BattleAI::nextCommand(session);
		const auto* skill = action ? std::get_if<SkillCommand>(&*action) : nullptr;
		expect(skill && skill->skillId == "test_strike" && session.execute(*action).ok && enemy.mp == 2,
			"AI can use a mobile skill after moving with a stationary basic attack");
	}
	for (int distance : { 3, 4 })
	{
		BattleSession session = makeTestBattle();
		auto& archer = *session.unit(3);
		archer.base.basicAttack = "test_bow";
		archer.base.move = 1;
		session.unit(1)->cell = { 6 - distance, 1 };
		archer.cell = { 6, 1 };
		session.rebuildOccupancy();
		session.beginBattle();
		session.execute(WaitCommand{ 1 });
		session.execute(WaitCommand{ 2 });
		auto command = BattleAI::nextCommand(session);
		if (distance == 4)
		{
			expect(command && std::holds_alternative<MoveCommand>(*command), "AI moves into range");
			expect(session.execute(*command).ok, "AI move succeeds");
			command = BattleAI::nextCommand(session);
			expect(command && std::holds_alternative<WaitCommand>(*command), "bow waits after repositioning");
			expect(session.attackTargets(3).empty() && !session.execute(AttackCommand{ 3, 1 }).ok, "no shot after moving");
			expect(session.execute(*command).ok && !archer.defending, "moving alone grants no defense");
			for (BattleUnitId id : { 4, 1, 2 }) expect(session.execute(WaitCommand{ id }).ok, "cycle to next shot");
			command = BattleAI::nextCommand(session);
		}
		expect(command && std::holds_alternative<AttackCommand>(*command), "AI fires from range three");
		expect(manhattan(archer.cell, session.unit(1)->cell) == 3, "AI keeps firing position");
		expect(session.execute(*command).ok && archer.hp == archer.base.maxHp, "AI shot without counter");
	}
	{
		BattleSession session = makeTestBattle();
		session.beginBattle();
		expect(session.phase() == BattlePhase::PlayerPhase, "player phase start");
		const BattleUnit& hero = *session.unit(1);
		const MoveReach reach = session.moveReach(hero.id);
		expect(!reach.reachable.empty(), "hero has move tiles");
		expect(!reach.steps.count(BattlePathfinder::key({ 3, 3 }, session.board().width())), "wall blocks cell");
	}
	{
		BattleSession session = makeTestBattle();
		session.beginBattle();
		auto moved = session.execute(MoveCommand{ 1, { 2, 3 } });
		expect(moved.ok, "hero move");
		expect(session.unit(1)->turnState == UnitTurnState::Moved, "moved state");
		auto bad = session.execute(MoveCommand{ 1, { 2, 4 } });
		expect(!bad.ok, "second move rejected");
		auto waited = session.execute(WaitCommand{ 1 });
		expect(waited.ok, "wait after move");
		expect(session.unit(1)->turnState == UnitTurnState::Acted, "acted after wait");
	}
	{
		BattleSession session = makeTestBattle();
		session.beginBattle();
		// Place hero next to enemy by direct setup.
		session.unit(1)->cell = { 5, 3 };
		session.rebuildOccupancy();
		session.unit(1)->turnState = UnitTurnState::Ready;
		auto attack = session.execute(AttackCommand{ 1, 3 });
		expect(attack.ok, "melee attack");
		expect(session.unit(3)->hp < session.unit(3)->base.maxHp, "damage applied");
	}
	{
		BattleSession session = makeTestBattle();
		session.beginBattle();
		session.unit(3)->hp = 1;
		session.unit(3)->base.defense = 0;
		session.unit(1)->cell = { 5, 3 };
		session.unit(1)->base.attack = 50;
		session.rebuildOccupancy();
		session.unit(1)->turnState = UnitTurnState::Ready;
		auto attack = session.execute(AttackCommand{ 1, 3 });
		expect(attack.ok, "killing blow");
		expect(session.unit(3)->turnState == UnitTurnState::Defeated, "enemy defeated");
		expect(!session.board().occupant({ 6, 3 }), "occupancy cleared");
	}
	{
		BattleSession session = makeTestBattle();
		session.beginBattle();
		session.unit(3)->hp = 0;
		session.unit(3)->turnState = UnitTurnState::Defeated;
		session.unit(4)->hp = 0;
		session.unit(4)->turnState = UnitTurnState::Defeated;
		session.rebuildOccupancy();
		CommandResult result;
		result.ok = true;
		session.afterCommand(result);
		expect(session.phase() == BattlePhase::Finished, "victory finishes battle");
		bool won = false;
		for (const auto& event : result.events)
			if (event.type == BattleEventType::BattleWon) won = true;
		expect(won, "battle won event");
	}
	{
		// A narrow lane leaves no alternate route around the occupied cells.
		auto battle = makeTestBattle();
		battle.tactics_ = teams;
		battle.board_ = BattleBoard(7, 1);
		battle.board_.setEnterable({ 1, 0 }, true, 2);
		battle.unit(1)->cell = { 0, 0 };
		battle.unit(2)->cell = { 1, 0 };
		battle.unit(3)->cell = { 3, 0 };
		battle.unit(4)->cell = { 6, 0 };
		battle.unit(1)->base.move = 5;
		battle.rebuildOccupancy();
		battle.beginBattle();
		const auto reach = battle.moveReach(1);
		expect(reach.reachable == std::vector<Cell>{ { 0, 0 }, { 2, 0 } }
			&& reach.steps.at(2).cost == 3 && !reach.steps.contains(3) && !reach.steps.contains(4),
			"ally costs movement but cannot be a destination, enemy blocks passage");
		expect(BattlePathfinder::reconstructPath(reach, { 0, 0 }, { 1, 0 }, 7).empty()
			&& BattlePathfinder::reconstructPath(reach, { 0, 0 }, { 2, 0 }, 7)
				== std::vector<Cell>{ { 0, 0 }, { 1, 0 }, { 2, 0 } }, "ally is an intermediate path step only");
		for (const int x : { 1, 3, 4 })
			expect(!battle.execute(MoveCommand{ 1, { x, 0 } }).ok, "reject occupied or enemy-blocked destination");
		expect(battle.execute(MoveCommand{ 1, { 2, 0 } }).ok && battle.board_.occupant({ 1, 0 }) == 2
			&& battle.board_.occupant({ 2, 0 }) == 1 && battle.undoMove()
			&& battle.board_.occupant({ 0, 0 }) == 1 && battle.board_.occupant({ 1, 0 }) == 2
			&& !battle.board_.occupant({ 2, 0 }), "moving through an ally and undo preserve both occupants");

		battle.unit(3)->cell = { 6, 0 };
		battle.unit(4)->cell = { 4, 0 };
		battle.rebuildOccupancy();
		battle.execute(WaitCommand{ 1 });
		battle.execute(WaitCommand{ 2 });
		for (const int budget : { 2, 3 })
		{
			battle.unit(3)->base.move = budget;
			const auto command = BattleAI::nextCommand(battle);
			const auto* move = command ? std::get_if<MoveCommand>(&*command) : nullptr;
			expect(move && move->unit == 3 && move->destination == Cell{ budget == 2 ? 5 : 3, 0 },
				"AI stops short of its ally or passes it when movement allows");
		}
	}
	{
		// Pathfinder paths stay inside the move budget.
		BattleBoard board(5, 5, 1);
		const MoveReach reach = BattlePathfinder::reachable(board, { 2, 2 }, 2);
		const auto path = BattlePathfinder::reconstructPath(reach, { 2, 2 }, { 2, 4 }, 5);
		expect(path.size() == 3, "path length for dist 2");
		expect(path.front() == Cell{ 2, 2 } && path.back() == Cell{ 2, 4 }, "path ends");
	}
	{
		BattleBoard board(4, 4, 1);
		board.setElevation({ 1, 1 }, 1);
		board.setElevation({ 2, 1 }, 2);
		expect(board.canTraverse({ 0, 1 }, { 1, 1 }) == false, "cliff height 1 without slope blocked");
		expect(board.canTraverse({ 1, 1 }, { 2, 1 }) == false, "cliff height 2 blocked");
		board.setSlope({ 0, 1 }, "right");
		expect(board.canTraverse({ 0, 1 }, { 1, 1 }), "slope up allowed");
		expect(board.canTraverse({ 1, 1 }, { 0, 1 }), "slope down allowed");
		const MoveReach reach = BattlePathfinder::reachable(board, { 0, 1 }, 3);
		expect(reach.steps.count(BattlePathfinder::key({ 1, 1 }, 4)) != 0, "pathfinder uses slope");
		expect(reach.steps.count(BattlePathfinder::key({ 2, 1 }, 4)) == 0, "pathfinder blocks height 2");
	}
	{
		BattleProjection projection;
		const ProjectedPoint a = projection.project(0.f, 0.f, 0.f);
		expect(a.x == 0.f && a.y == 0.f, "project origin");
		const ProjectedPoint b = projection.project(1.f, 0.f, 0.f);
		expect(b.x == 64.f && b.y == 32.f, "project +x");
		const ProjectedPoint c = projection.project(0.f, 1.f, 0.f);
		expect(c.x == -64.f && c.y == 32.f, "project +y");
		const ProjectedPoint d = projection.project(0.f, 0.f, 1.f);
		expect(d.y == -32.f, "elevation raises screen y negative");
		const auto roundTrip = projection.unproject(b.x, b.y, 0.f);
		expect(std::abs(roundTrip.first - 1.f) < 0.001f && std::abs(roundTrip.second - 0.f) < 0.001f, "unproject");
		expect(projection.hitTestCell(b.x, b.y, 1.f, 0.f, 0.f), "hitTest center");
		expect(!projection.hitTestCell(b.x + 80.f, b.y, 1.f, 0.f, 0.f), "hitTest outside");
		BattleMapDefinition map;
		map.width = 3;
		map.height = 2;
		map.elevations = { { 0, 0, 1 }, { 0, 0, 1 } };
		const BattleViewRect bounds = projection.boardBounds(map);
		expect(bounds.width > 0.f && bounds.height > 0.f, "bounds positive");
	}
	{
		const auto members = readPartyMembers(nlohmann::json::parse(R"({
			"members": [{
				"id": "test_actor_1",
				"classId": "warrior",
				"stats": { "str": 12, "agi": 8, "vit": 11, "end": 10, "int": 4, "wil": 6 },
				"resources": {
					"hp": { "current": 40, "max": 40 },
					"mp": { "current": 12, "max": 12, "regenPerTurn": 3 }
				},
				"skills": ["test_strike", "test_cover"]
			}]
		})"), "sample party");
		expect(members.size() == 1 && members[0].profile, "sample member is an object");
		expect(members[0].id == "test_actor_1" && members[0].classId == "warrior", "sample identity");
		expect(members[0].strength == 12 && members[0].agility == 8 && members[0].vitality == 11, "sample body stats");
		expect(members[0].endurance == 10 && members[0].intelligence == 4 && members[0].willpower == 6, "sample mind stats");
		expect(members[0].hp == 40 && members[0].maxHp == 40, "sample hp");
		expect(members[0].mp == 12 && members[0].maxMp == 12 && members[0].mpRegen == 3, "sample mp");

		BattleParticipant ally;
		ally.actorDefinitionId = members[0].id;
		ally.profile = profileFrom(members[0]);
		BattleParticipant enemy;
		enemy.actorDefinitionId = "test_actor_5";
		BattleSession session = makeEncounter({ ally }, { enemy }, partyTestMap(), 1);
		session.beginBattle();
		const BattleUnit& hero = *session.unit(1);
		expect(hero.classId == "warrior", "class stored on the unit");
		expect(hero.attributes.strength == 12 && hero.attributes.vitality == 11 && hero.attributes.endurance == 10, "vit and end stored");
		expect(hero.attributes.willpower == 6 && hero.attributes.intelligence == 4, "wil and int stored");
		expect(hero.hp == 40 && hero.base.maxHp == 40, "encounter uses sample hp");
		expect(hero.mp == 12 && hero.base.maxMp == 12 && hero.mpRegen == 3, "first turn keeps sample mp");
		expect(hero.skills.size() == 2 && hero.skills[0] == "test_strike" && hero.skills[1] == "test_cover", "sample skills stay in order");
		auto unowned = session.execute(SkillCommand{ hero.id, 2, "test_spell" });
		expect(!unowned.ok && hero.mp == 12 && hero.turnState == UnitTurnState::Ready, "sample warrior cannot cast an unowned spell");
	}
	{
		const auto mixed = readPartyMembers(nlohmann::json::parse(R"({
			"members": [
				"test_actor_9",
				{
					"id": "test_actor_2",
					"classId": "wizard",
					"stats": { "str": 3, "agi": 5, "vit": 4, "end": 4, "int": 12, "wil": 9 },
					"resources": {
						"hp": { "current": 10, "max": 40 },
						"mp": { "current": 1, "max": 6, "regenPerTurn": 3 }
					},
					"skills": ["test_spell"]
				}
			]
		})"), "party-test");
		expect(mixed.size() == 2 && !mixed[0].profile && mixed[0].id == "test_actor_9", "string member keeps battle defaults");
		expect(mixed[0].skills.empty(), "string member has no skills");
		expect(mixed[1].profile && mixed[1].hp == 10 && mixed[1].maxHp == 40, "current below max is kept");
		expect(mixed[1].mp == 1, "partial mp are kept");
		expect(mixed[1].skills.size() == 1 && mixed[1].skills[0] == "test_spell", "spell owner keeps the spell id");

		BattleParticipant plain;
		plain.actorDefinitionId = mixed[0].id;
		BattleParticipant loaded;
		loaded.actorDefinitionId = mixed[1].id;
		loaded.profile = profileFrom(mixed[1]);
		BattleParticipant enemy;
		enemy.actorDefinitionId = "test_actor_5";
		BattleSession session = makeEncounter({ plain, loaded }, { enemy }, partyTestMap(), 1);
		session.unit(1)->attributes.agility = 4;
		session.unit(3)->attributes.agility = 3;
		session.beginBattle();
		expect(session.unit(1)->hp == 20 && session.unit(1)->mp == 0, "string ally uses battle defaults");
		expect(session.unit(2)->hp == 10 && session.unit(2)->base.maxHp == 40, "object ally uses recorded hp");
		expect(session.unit(2)->mp == 1, "first turn does not regen recorded resources");
		expect(session.unit(1)->skills.empty() && session.unit(2)->skills.size() == 1, "only the object ally brings skills");
		session.unit(2)->mp = 6;
		session.unit(2)->cell = { 1, 1 };
		session.rebuildOccupancy();
		session.unit(2)->turnState = UnitTurnState::Ready;
		auto spell = session.execute(SkillCommand{ 2, 3, "test_spell" });
		expect(spell.ok && session.unit(2)->mp == 3, "owned spell spends MP once");
		auto denied = session.execute(SkillCommand{ 1, 3, "test_spell" });
		expect(!denied.ok && session.unit(1)->mp == 0 && session.unit(1)->turnState == UnitTurnState::Ready, "string ally cannot cast the spell");
		auto party = mixed;
		session.unit(1)->hp = 0;
		session.unit(2)->hp = 7;
		session.updatePartyResources(party);
		plain.profile = profileFrom(party[0]);
		loaded.profile = profileFrom(party[1]);
		auto next = makeEncounter({ plain, loaded }, { enemy }, partyTestMap(), 2);
		next.beginBattle();
		expect(next.unit(1)->turnState == UnitTurnState::Defeated && next.unit(1)->hp == 0, "fallen ally stays down");
		expect(next.unit(2)->hp == 7 && next.unit(2)->mp == 3, "resources carry across battles");
		expect(next.unit(2)->base.maxHp == 40 && next.unit(2)->skills == mixed[1].skills, "party profile remains intact");
	}
	{
		const auto reject = [](const char* body, const char* member, const char* field)
		{
			SuppressFailLog quiet;
			bool threw = false;
			std::string message;
			try { readPartyMembers(nlohmann::json::parse(body), "party-test"); }
			catch (const std::exception& error) { threw = true; message = error.what(); }
			expect(threw, "invalid party member rejected");
			expect(message.find(member) != std::string::npos && message.find(field) != std::string::npos,
				"invalid party member names the member and the field");
		};
		reject(R"({
			"members": [{
				"id": "test_actor_1", "classId": "warrior",
				"stats": { "str": 1, "agi": 1, "vit": 1, "end": 1, "int": 1, "wil": 1 },
				"resources": { "hp": { "current": 1, "max": 0 }, "mp": { "current": 0, "max": 0, "regenPerTurn": 3 } },
				"skills": []
			}]
		})", "members[0]", "resources.hp.max");
		reject(R"({
			"members": [{
				"id": "test_actor_3", "classId": "warrior",
				"stats": { "str": 1, "agi": 1, "vit": 1, "end": 1, "int": 1, "wil": 1 },
				"resources": { "hp": { "current": 1, "max": 10 }, "mp": { "current": 0, "max": 0, "regenPerTurn": -1 } },
				"skills": []
			}]
		})", "id test_actor_3", "resources.mp.regenPerTurn");
		reject(R"({
			"members": [{
				"id": "test_actor_4", "classId": "wizard",
				"stats": { "agi": 1, "vit": 1, "end": 1, "int": 1, "wil": 1 },
				"resources": { "hp": { "current": 1, "max": 10 }, "mp": { "current": 0, "max": 0, "regenPerTurn": 3 } },
				"skills": []
			}]
		})", "members[0]", "stats.str");
		reject(R"({
			"members": [{
				"id": "test_actor_1", "classId": "warrior",
				"stats": { "str": 1, "agi": 1, "vit": 1, "end": 1, "int": 1, "wil": 1 },
				"resources": { "hp": { "current": 1, "max": 10 }, "mp": { "current": 0, "max": 0, "regenPerTurn": 3 } },
				"skills": ["test_strike", "test_strike"]
			}]
		})", "skills[1]", "duplicates test_strike");
		reject(R"({
			"members": [{
				"id": "test_actor_6", "classId": "warrior",
				"stats": { "str": 1, "agi": 1, "vit": 1, "end": 1, "int": 1, "wil": 1 },
				"resources": { "hp": { "current": 1, "max": 10 }, "mp": { "current": 0, "max": 0, "regenPerTurn": 3 } },
				"skills": ["not_a_skill"]
			}]
		})", "id test_actor_6", "skills[0]");
		const auto emptySkills = readPartyMembers(nlohmann::json::parse(R"({
			"members": [{
				"id": "test_actor_7", "classId": "warrior",
				"stats": { "str": 1, "agi": 1, "vit": 1, "end": 1, "int": 1, "wil": 1 },
				"resources": { "hp": { "current": 1, "max": 10 }, "mp": { "current": 0, "max": 0, "regenPerTurn": 3 } },
				"skills": []
			}]
		})"), "party-test");
		expect(emptySkills.size() == 1 && emptySkills[0].skills.empty(), "empty skill list is valid");
	}
	{
		BattleSession session = makeTestBattle();
		session.unit(1)->mp = 6;
		session.unit(1)->base.maxMp = 6;
		session.beginBattle();
		session.unit(1)->cell = { 5, 3 };
		session.rebuildOccupancy();
		session.unit(1)->turnState = UnitTurnState::Ready;
		const int beforeHp = session.unit(3)->hp;
		auto attack = session.execute(AttackCommand{ 1, 3 });
		expect(attack.ok, "basic attack");
		expect(session.unit(3)->hp < beforeHp, "basic attack deals damage");
		expect(session.unit(1)->mp == 6, "basic attack spends no resources");
		expect(session.unit(1)->turnState == UnitTurnState::Acted, "basic attack still spends the action");
	}
	{
		BattleSession session = makeTestBattle();
		session.beginBattle();
		session.unit(1)->mp = 6;
		session.unit(1)->attributes.strength = 12;
		session.unit(1)->cell = { 1, 3 };
		session.rebuildOccupancy();
		session.unit(1)->turnState = UnitTurnState::Ready;
		auto unowned = session.execute(SkillCommand{ 1, 3, "test_strike" });
		expect(!unowned.ok && session.unit(1)->turnState == UnitTurnState::Ready, "unowned MP skill is rejected");
		session.unit(1)->skills = { "test_strike" };
		auto missed = session.execute(SkillCommand{ 1, 3, "test_strike" });
		expect(!missed.ok, "skill out of range rejected");
		expect(session.unit(1)->mp == 6, "rejected skill spends nothing");
		expect(session.unit(1)->turnState == UnitTurnState::Ready, "rejected skill leaves the action");

		session.unit(1)->mp = 3;
		session.unit(1)->cell = { 5, 3 };
		session.rebuildOccupancy();
		auto poor = session.execute(SkillCommand{ 1, 3, "test_strike" });
		expect(!poor.ok, "skill without enough MP rejected");
		expect(session.unit(1)->mp == 3 && session.unit(1)->turnState == UnitTurnState::Ready, "short MP is unchanged");

		session.unit(1)->mp = 6;
		auto strike = session.execute(SkillCommand{ 1, 3, "test_strike" });
		expect(strike.ok, "MP skill confirmed");
		expect(session.unit(1)->mp == 2, "power strike spends MP once");
		expect(session.unit(1)->turnState == UnitTurnState::Acted, "MP skill spends the action");
		auto again = session.execute(SkillCommand{ 1, 3, "test_strike" });
		expect(!again.ok && session.unit(1)->mp == 2, "second skill does not spend again");
	}
	{
		BattleSession session = makeTestBattle();
		session.beginBattle();
		session.unit(1)->mp = 2;
		session.unit(1)->attributes.intelligence = 4;
		session.unit(1)->skills = { "test_spell" };
		session.unit(1)->cell = { 4, 3 };
		session.rebuildOccupancy();
		session.unit(1)->turnState = UnitTurnState::Ready;
		auto poor = session.execute(SkillCommand{ 1, 3, "test_spell" });
		expect(!poor.ok, "spell without enough MP rejected");
		expect(session.unit(1)->mp == 2, "short MP is unchanged");
		expect(session.unit(1)->turnState == UnitTurnState::Ready, "rejected spell leaves the action");

		session.unit(1)->mp = 6;
		const int beforeHp = session.unit(3)->hp;
		auto spell = session.execute(SkillCommand{ 1, 3, "test_spell" });
		expect(spell.ok, "MP spell confirmed");
		expect(session.unit(3)->hp < beforeHp, "MP spell deals damage");
		expect(session.unit(1)->mp == 3, "MP spell spends MP once");
	}
	{
		BattleSession session = makeTestBattle();
		session.unit(1)->mp = 4;
		session.unit(1)->mpRegen = 3;
		session.unit(1)->base.maxMp = 6;
		session.unit(2)->mp = 5;
		session.unit(2)->base.maxMp = 12;
		session.unit(2)->mpRegen = 3;
		session.unit(3)->mp = 1;
		session.unit(3)->base.maxMp = 6;
		session.unit(3)->mpRegen = 3;
		session.beginBattle();
		expect(session.unit(1)->mp == 4, "opening phase keeps current MP");
		expect(session.unit(3)->mp == 1, "enemies wait for their own phase");
		expect(session.execute(WaitCommand{ 1 }).ok && session.execute(WaitCommand{ 2 }).ok, "players finish the opening phase");
		expect(session.phase() == BattlePhase::EnemyPhase, "enemy phase follows");
		expect(session.execute(WaitCommand{ 3 }).ok && session.execute(WaitCommand{ 4 }).ok, "enemies finish their first phase");
		expect(session.phase() == BattlePhase::PlayerPhase && session.round() == 2, "second player phase");
		expect(session.unit(1)->mp == 6 && session.unit(2)->mp == 5, "only the current unit regenerates MP");
		expect(session.execute(WaitCommand{ 1 }).ok && session.unit(2)->mp == 8, "second ally regenerates at turn start");
		expect(session.execute(WaitCommand{ 2 }).ok, "second ally waits");
		expect(session.unit(3)->mp == 4, "enemy MP regenerates on its own second phase");
	}
	{
		BattleSession session = makeTestBattle();
		session.beginBattle();
		session.unit(1)->skills = { "test_cover" };
		session.unit(1)->mp = 6;
		session.unit(1)->cell = { 5, 3 };
		session.unit(2)->cell = { 5, 4 };
		session.unit(3)->cell = { 6, 4 };
		session.rebuildOccupancy();
		session.unit(1)->turnState = UnitTurnState::Ready;
		const int allyHp = session.unit(2)->hp;
		const int guardHp = session.unit(1)->hp;
		auto covered = session.execute(SkillCommand{ 1, 2, "test_cover" });
		expect(covered.ok && session.unit(1)->mp == 3, "cover spends MP once");
		expect(session.unit(1)->coverAlly && *session.unit(1)->coverAlly == 2, "cover remembers the ally");
		expect(session.execute(WaitCommand{ 2 }).ok, "other ally waits");
		expect(session.phase() == BattlePhase::EnemyPhase, "cover lasts into the enemy phase");
		session.unit(4)->turnState = UnitTurnState::Acted;
		auto redirected = session.execute(AttackCommand{ 3, 2 });
		expect(redirected.ok, "covered ally is attacked");
		expect(session.unit(2)->hp == allyHp, "covered ally keeps HP");
		expect(session.unit(1)->hp < guardHp, "cover takes the hit");
		expect(!session.unit(1)->coverAlly, "cover ends after one attack");
		expect(session.unit(3)->hp == session.unit(3)->base.maxHp, "redirected hit is not a melee counter");
	}
}
}
