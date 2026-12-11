#include "BattleSession.hpp"
#include "BattleProjection.hpp"
#include "BattleResolver.hpp"
#include "BattleTargeting.hpp"
#include "../util/Log.hpp"
#include <algorithm>
#include <cmath>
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
}

namespace
{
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
	unit.hp = stats.maxHp;
	unit.mp = stats.maxMp;
	unit.turnState = UnitTurnState::Ready;
	return unit;
}
}

BattleSession BattleSession::makeTestBattle()
{
	BattleSession session;
	session.board_ = BattleBoard(8, 8, 1);
	// A blocked wall column to exercise pathfinding.
	for (int y = 2; y <= 5; ++y) session.board_.setEnterable({ 3, y }, false, 1);

	BattleStats hero{ 20, 0, 8, 2, 0, 0, 5, 4, 0 };
	BattleStats ally{ 16, 0, 6, 1, 0, 0, 4, 3, 0 };
	BattleStats foe{ 14, 0, 5, 1, 0, 0, 3, 3, 0 };
	session.units_.push_back(makeUnit(session.nextId_++, Team::Player, { 1, 3 }, hero, "player_leader", "00000001"));
	session.units_.push_back(makeUnit(session.nextId_++, Team::Player, { 1, 4 }, ally, "player_ally", "00000002"));
	session.units_.push_back(makeUnit(session.nextId_++, Team::Enemy, { 6, 3 }, foe, "enemy_bandit_01", "00000005"));
	session.units_.push_back(makeUnit(session.nextId_++, Team::Enemy, { 6, 5 }, foe, "enemy_bandit_02", "00000005"));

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

	BattleStats hero{ 20, 0, 8, 2, 0, 0, 5, 4, 0 };
	BattleStats foe{ 14, 0, 5, 1, 0, 0, 3, 3, 0 };
	for (std::size_t i = 0; i < allies.size(); ++i)
	{
		const auto& ally = allies[i];
		if (ally.actorDefinitionId.empty()) maptool::fail("ally actorDefinitionId is empty");
		const std::string instance = ally.instanceId.empty()
			? ("ally_" + std::to_string(i))
			: ally.instanceId;
		session.units_.push_back(makeUnit(
			session.nextId_++, Team::Player, map.playerSpawns[i], hero, instance, ally.actorDefinitionId));
	}
	for (std::size_t i = 0; i < enemies.size(); ++i)
	{
		const auto& enemy = enemies[i];
		if (enemy.actorDefinitionId.empty()) maptool::fail("enemy actorDefinitionId is empty");
		const std::string instance = enemy.instanceId.empty()
			? ("enemy_" + std::to_string(i))
			: enemy.instanceId;
		session.units_.push_back(makeUnit(
			session.nextId_++, Team::Enemy, map.enemySpawns[i], foe, instance, enemy.actorDefinitionId));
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

void BattleSession::beginPlayerPhase()
{
	CommandResult ignored;
	setPhase(BattlePhase::PlayerPhase, ignored);
	for (auto& unit : units_)
		if (unit.team == Team::Player && unit.turnState != UnitTurnState::Defeated)
			unit.turnState = UnitTurnState::Ready;
}

bool BattleSession::teamActed(Team team) const
{
	for (const auto& unit : units_)
		if (unit.team == team && unit.turnState != UnitTurnState::Defeated && unit.turnState != UnitTurnState::Acted)
			return false;
	return true;
}

bool BattleSession::living(Team team) const
{
	for (const auto& unit : units_)
		if (unit.team == team && unit.turnState != UnitTurnState::Defeated)
			return true;
	return false;
}

MoveReach BattleSession::moveReach(BattleUnitId id) const
{
	const BattleUnit* u = unit(id);
	if (!u || u->turnState == UnitTurnState::Defeated) return {};
	if (u->turnState != UnitTurnState::Ready) return {};
	return BattlePathfinder::reachable(board_, u->cell, u->base.move, u->id);
}

std::vector<BattleUnitId> BattleSession::attackTargets(BattleUnitId id) const
{
	return BattleTargeting::meleeTargets(board_, units_, id);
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
		if constexpr (std::is_same_v<T, MoveCommand>) return executeMove(cmd);
		else if constexpr (std::is_same_v<T, AttackCommand>) return executeAttack(cmd);
		else return executeWait(cmd);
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

	const MoveReach reach = BattlePathfinder::reachable(board_, u->cell, u->base.move, u->id);
	const int width = board_.width();
	if (!reach.costSoFar.count(BattlePathfinder::key(command.destination, width)))
	{
		result.error = "destination is not reachable";
		return result;
	}
	const auto path = BattlePathfinder::reconstructPath(reach, u->cell, command.destination, width);
	if (path.empty())
	{
		result.error = "no path to destination";
		return result;
	}

	board_.moveOccupant(u->cell, command.destination);
	u->cell = command.destination;
	if (path.size() >= 2)
	{
		const Cell delta = path[path.size() - 1] - path[path.size() - 2];
		if (delta.x > 0) u->direction = "right";
		else if (delta.x < 0) u->direction = "left";
		else if (delta.y > 0) u->direction = "down";
		else if (delta.y < 0) u->direction = "up";
	}
	u->turnState = UnitTurnState::Moved;
	result.ok = true;
	result.events.push_back({ BattleEventType::Moved, u->id, std::nullopt, 0, u->cell });
	return result;
}

CommandResult BattleSession::executeAttack(const AttackCommand& command)
{
	CommandResult result;
	if (phase_ != BattlePhase::PlayerPhase && phase_ != BattlePhase::EnemyPhase)
	{
		result.error = "cannot attack outside a team phase";
		return result;
	}
	BattleUnit* attacker = unit(command.attacker);
	BattleUnit* target = unit(command.target);
	if (!attacker || !target)
	{
		result.error = "unknown attacker or target";
		return result;
	}
	if ((phase_ == BattlePhase::PlayerPhase && attacker->team != Team::Player)
		|| (phase_ == BattlePhase::EnemyPhase && attacker->team != Team::Enemy))
	{
		result.error = "attacker cannot act in this phase";
		return result;
	}
	if (attacker->turnState != UnitTurnState::Ready && attacker->turnState != UnitTurnState::Moved)
	{
		result.error = "attacker cannot act";
		return result;
	}
	if (target->turnState == UnitTurnState::Defeated)
	{
		result.error = "target is already defeated";
		return result;
	}

	const auto targets = BattleTargeting::meleeTargets(board_, units_, attacker->id);
	if (std::find(targets.begin(), targets.end(), target->id) == targets.end())
	{
		result.error = "target is out of melee range";
		return result;
	}

	const int damage = BattleResolver::physicalDamage(*attacker, *target);
	target->hp = std::max(0, target->hp - damage);
	result.ok = true;
	result.events.push_back({ BattleEventType::Damaged, attacker->id, target->id, damage, target->cell });
	if (target->hp <= 0)
	{
		target->turnState = UnitTurnState::Defeated;
		board_.clear(target->cell);
		result.events.push_back({ BattleEventType::Defeated, attacker->id, target->id, 0, target->cell });
	}
	else if (manhattan(attacker->cell, target->cell) == 1)
	{
		// Counter once if the defender still has melee reach (always true at dist 1).
		const int counter = BattleResolver::physicalDamage(*target, *attacker);
		attacker->hp = std::max(0, attacker->hp - counter);
		result.events.push_back({ BattleEventType::Damaged, target->id, attacker->id, counter, attacker->cell });
		if (attacker->hp <= 0)
		{
			attacker->turnState = UnitTurnState::Defeated;
			board_.clear(attacker->cell);
			result.events.push_back({ BattleEventType::Defeated, target->id, attacker->id, 0, attacker->cell });
		}
	}

	if (attacker->turnState != UnitTurnState::Defeated)
		attacker->turnState = UnitTurnState::Acted;
	return result;
}

CommandResult BattleSession::executeWait(const WaitCommand& command)
{
	CommandResult result;
	BattleUnit* u = unit(command.unit);
	if (!u)
	{
		result.error = "unknown unit";
		return result;
	}
	if ((phase_ == BattlePhase::PlayerPhase && u->team != Team::Player)
		|| (phase_ == BattlePhase::EnemyPhase && u->team != Team::Enemy))
	{
		result.error = "unit cannot wait in this phase";
		return result;
	}
	if (u->turnState != UnitTurnState::Ready && u->turnState != UnitTurnState::Moved)
	{
		result.error = "unit cannot wait";
		return result;
	}
	u->turnState = UnitTurnState::Acted;
	result.ok = true;
	result.events.push_back({ BattleEventType::Waited, u->id, std::nullopt, 0, u->cell });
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

void BattleSession::maybeAdvancePhase(CommandResult& result)
{
	if (phase_ == BattlePhase::Finished || phase_ == BattlePhase::Victory || phase_ == BattlePhase::Defeat)
		return;

	if (phase_ == BattlePhase::PlayerPhase && teamActed(Team::Player))
	{
		for (auto& unit : units_)
			if (unit.team == Team::Enemy && unit.turnState != UnitTurnState::Defeated)
				unit.turnState = UnitTurnState::Ready;
		setPhase(BattlePhase::EnemyPhase, result);
		return;
	}
	if (phase_ == BattlePhase::EnemyPhase && teamActed(Team::Enemy))
	{
		++round_;
		for (auto& unit : units_)
			if (unit.team == Team::Player && unit.turnState != UnitTurnState::Defeated)
				unit.turnState = UnitTurnState::Ready;
		setPhase(BattlePhase::PlayerPhase, result);
	}
}

void BattleSession::afterCommand(CommandResult& result)
{
	checkEnd(result);
	if (phase_ != BattlePhase::Finished) maybeAdvancePhase(result);
}

bool BattleSession::revertMove(const PendingTurn& pending)
{
	BattleUnit* u = unit(pending.unit);
	if (!u || u->turnState == UnitTurnState::Defeated) return false;
	if (u->turnState != UnitTurnState::Moved && u->turnState != UnitTurnState::Ready) return false;
	if (u->cell != pending.origin)
	{
		if (!board_.inBounds(pending.origin)) return false;
		if (board_.occupant(pending.origin) && board_.occupant(pending.origin) != u->id) return false;
		board_.clear(u->cell);
		u->cell = pending.origin;
		board_.place(u->id, u->cell);
	}
	u->direction = pending.originalDirection;
	u->turnState = UnitTurnState::Ready;
	return true;
}

void BattleSession::runSelfTests()
{
	{
		BattleSession session = makeTestBattle();
		session.beginPlayerPhase();
		expect(session.phase() == BattlePhase::PlayerPhase, "player phase start");
		const BattleUnit& hero = *session.unit(1);
		const MoveReach reach = session.moveReach(hero.id);
		expect(!reach.reachable.empty(), "hero has move tiles");
		expect(!reach.costSoFar.count(BattlePathfinder::key({ 3, 3 }, session.board().width())), "wall blocks cell");
	}
	{
		BattleSession session = makeTestBattle();
		session.beginPlayerPhase();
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
		session.beginPlayerPhase();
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
		session.beginPlayerPhase();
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
		session.beginPlayerPhase();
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
		// Cancel-move restoration is controller-side; pathfinder path stays inside move budget.
		BattleBoard board(5, 5, 1);
		const MoveReach reach = BattlePathfinder::reachable(board, { 2, 2 }, 2, std::nullopt);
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
		const MoveReach reach = BattlePathfinder::reachable(board, { 0, 1 }, 3, std::nullopt);
		expect(reach.costSoFar.count(BattlePathfinder::key({ 1, 1 }, 4)) != 0, "pathfinder uses slope");
		expect(reach.costSoFar.count(BattlePathfinder::key({ 2, 1 }, 4)) == 0, "pathfinder blocks height 2");
	}
	{
		BattleProjection projection;
		const ProjectedPoint a = projection.project(0.f, 0.f, 0.f);
		expect(a.x == 0.f && a.y == 0.f, "project origin");
		const ProjectedPoint b = projection.project(1.f, 0.f, 0.f);
		expect(b.x == 32.f && b.y == 16.f, "project +x");
		const ProjectedPoint c = projection.project(0.f, 1.f, 0.f);
		expect(c.x == -32.f && c.y == 16.f, "project +y");
		const ProjectedPoint d = projection.project(0.f, 0.f, 1.f);
		expect(d.y == -16.f, "elevation raises screen y negative");
		const auto roundTrip = projection.unproject(b.x, b.y, 0.f);
		expect(std::abs(roundTrip.first - 1.f) < 0.001f && std::abs(roundTrip.second - 0.f) < 0.001f, "unproject");
		expect(projection.hitTestCell(b.x, b.y, 1.f, 0.f, 0.f), "hitTest center");
		expect(!projection.hitTestCell(b.x + 40.f, b.y, 1.f, 0.f, 0.f), "hitTest outside");
		BattleMapDefinition map;
		map.width = 3;
		map.height = 2;
		map.elevations = { { 0, 0, 1 }, { 0, 0, 1 } };
		const BattleViewRect bounds = projection.boardBounds(map);
		expect(bounds.width > 0.f && bounds.height > 0.f, "bounds positive");
	}
}
}
