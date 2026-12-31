#include "BattleSession.hpp"
#include "BattleProjection.hpp"
#include "BattleAI.hpp"
#include "BattleResolver.hpp"
#include "BattleRules.hpp"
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
	unit.growth = profile.growth;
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
	profile.attributes.ward = member.ward;
	profile.attributes.investedAgility = member.investedAgility;
	profile.hp = member.hp;
	profile.maxHp = member.maxHp;
	profile.mp = member.mp;
	profile.mpRegen = member.mpRegen;
	profile.maxMp = member.maxMp;
	validateEquippedSkills(member.skills, member.equippedSkills, member.id);
	profile.skills = member.equippedSkills;
	profile.growth = member.growth;
	profile.gear = member.gear;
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
		if (!member.profile || tactics_.rules)
		{
			// Synchronize derived limits without restoring spent HP or MP.
			member.profile = true;
			member.maxHp = unit.base.maxHp;
			member.maxMp = unit.base.maxMp;
		}
		member.hp = unit.hp;
		member.mp = unit.mp;
	}
	if (slot != party.size()) maptool::fail("battle party size mismatch");
}

bool BattleSession::Supply::inRange(Cell origin, Cell destination) const
{
	return std::max(std::abs(origin.x-destination.x), std::abs(origin.y-destination.y)) <= range;
}

int BattleSession::Supply::recovery(const BattleUnit& actor, const BattleUnit& target) const
{
	if (count <= 0 || actor.team != Team::Player || actor.hp <= 0
		|| (actor.turnState != UnitTurnState::Ready && actor.turnState != UnitTurnState::Moved)
		|| target.team != actor.team || target.hp <= 0 || target.turnState == UnitTurnState::Defeated
		|| !inRange(actor.cell, target.cell)) return 0;
	return item.stat == "hp" ? item.recoverable(target.hp, target.base.maxHp)
		: item.recoverable(target.mp, target.base.maxMp);
}

std::vector<BattleUnitId> BattleSession::itemTargets(const BattleUnit& actor, const Supply& row) const
{
	std::vector<BattleUnitId> targets;
	if (row.recovery(actor, actor)) targets.push_back(actor.id);
	for (const auto& ally : units_)
		if (ally.id != actor.id && row.recovery(actor, ally)) targets.push_back(ally.id);
	return targets;
}

void BattleSession::setSupplies(const ItemCatalog& catalog, const Inventory& bag)
{
	supplies_.clear();
	for (const auto& item : catalog.items())
		if (!item.equipment() && bag.count(item.id) > 0)
			supplies_.push_back({item,bag.count(item.id),catalog.battleRange()});
}

void BattleSession::updateInventory(Inventory& bag) const
{
	for (const auto& supply : supplies_)
	{
		if (supply.count > 0) bag.counts[supply.item.id] = supply.count;
		else bag.counts.erase(supply.item.id);
	}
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
	std::uint64_t battleRandomSeed, bool training)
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
	session.random_.seed(battleRandomSeed);
	if (training) session.tactics_.rules.reset();
	if (const auto& rules = session.tactics_.rules)
		session.tactics_.useElements = rules->elements.enabled && !rules->elements.disabledMaps.contains(map.id);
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

	const auto configure = [&](BattleUnit& unit, const BattleParticipant& participant) {
		applyProfile(unit, participant);
		if (const auto& rules = session.tactics_.rules)
		{
			const auto& profile = rules->profile(unit.actorDefinitionId);
			if (!participant.profile && profile.attributes) unit.attributes = *profile.attributes;
			rules->apply(unit);
			rules->traits.equip(unit,participant.traitFlags);
			if (!participant.profile)
			{
				unit.hp = unit.base.maxHp;
				unit.mp = unit.base.maxMp;
			}
		}
		if (participant.profile) applyEquipment(unit.base, participant.profile->gear);
	};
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
		configure(spawned, ally);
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
			session.nextId_++, Team::Enemy, map.enemySpawns[i],
			enemy.enemyStats ? *enemy.enemyStats : battleStatsFor(Team::Enemy, enemy.actorDefinitionId),
			instance, enemy.actorDefinitionId);
		spawned.instanceId = enemy.instanceId;
		spawned.skills = combatSkillsFor(enemy.actorDefinitionId);
		configure(spawned, enemy);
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

void BattleSession::setTrainingRules(std::shared_ptr<const BattleRules> rules, int criticalPercent, bool useElements)
{
	tactics_.rules = std::move(rules);
	tactics_.useElements = useElements && tactics_.rules && tactics_.rules->elements.enabled;
	tactics_.training = tactics_.rules ? TrainingRoll::Natural : TrainingRoll::Hit;
	tactics_.trainingCriticalPercent = criticalPercent;
}

bool BattleSession::roll(int basisPoints)
{
	if (basisPoints <= 0) return false;
	if (basisPoints >= 10000) return true;
	if (basisPoints % 100 == 0) // Preserve seeded replays for whole percentages.
		return std::uniform_int_distribution<int>(1, 100)(random_) <= basisPoints / 100;
	return std::uniform_int_distribution<int>(1, 10000)(random_) <= basisPoints;
}

void BattleSession::beginBattle()
{
	if (phase_ != BattlePhase::Starting) return;
	for (const auto& unit : units_)
		validateEquippedSkills(unit.skills, unit.skills, unit.actorDefinitionId);
	if (tactics_.useElements)
		for (const auto& unit : units_)
			if (!tactics_.rules->elements.chart.contains(unit.element))
				maptool::fail("elements.json missing element for combatant " + unit.actorDefinitionId);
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

namespace
{
void finishStatuses(BattleUnit& unit)
{
	if (unit.shieldTurns > 0 && --unit.shieldTurns == 0) unit.shield = 0;
	for (auto& [tag, status] : unit.statuses) --status.turns;
	std::erase_if(unit.statuses, [](const auto& pair) { return pair.second.turns <= 0; });
}
}

void BattleSession::startNextTurn(CommandResult& result)
{
	// Agility determines the suggested unit within a side. Choosing a different
	// ally never reapplies regeneration or resets an effect.
	const auto refresh = [&](BattleUnit& u) {
		u.coverAlly.reset();
		u.defending = false;
		if (round_ > 1 && u.hp > 0)
		{
			const auto* traits = tactics_.rules ? &tactics_.rules->traits : nullptr;
			const int mp = traits ? traits->recovery(u, true).amount() : std::max(0, u.mpRegen);
			u.mp += std::min(std::max(0, u.base.maxMp - u.mp), mp);
			if (traits)
				u.hp += std::min(std::max(0, u.base.maxHp - u.hp), traits->recovery(u, false).amount());
		}
		// Start-of-turn damage follows regeneration even on a lost turn.
		for (const auto& [tag, effect] : u.statuses)
		{
			if (!effect.damagePerTurn) continue;
			int damage = effect.damagePerTurn;
			bool saved = false;
			if (tactics_.rules && damage >= u.hp && !u.infiniteHp)
			{
				const auto& traits = tactics_.rules->traits;
				const auto guard = traits.evaluate(TraitTrigger::Lethal, u, u, SkillDefinition{});
				if (!guard.ids.empty())
				{
					traits.commit(u, {guard.ids.front()});
					damage = u.hp - 1;
					saved = true;
				}
			}
			if (!u.infiniteHp) u.hp = std::max(0,u.hp-damage);
			result.events.push_back({BattleEventType::Damaged,u.id,u.id,damage,u.cell,false,saved,BattleEvent::StatusResult::Tick,tag});
			if (u.hp > 0) continue;
			u.turnState = UnitTurnState::Defeated;
			board_.clear(u.cell);
			result.events.push_back({BattleEventType::Defeated,u.id,u.id,0,u.cell});
			u.statuses.clear();
			return;
		}
		if (u.skipsTurn())
		{
			// Keep the action pending while a teammate could still wake this unit.
			if (tactics_.teamTurns)
			{
				u.turnState = UnitTurnState::Sleeping;
				return;
			}
			u.turnState = UnitTurnState::Acted;
			u.moveBonus = 0;
			finishStatuses(u);
		}
	};
	const auto pick = [&](std::optional<Team> team) {
		BattleUnit* next = nullptr;
		for (auto& u : units_)
			if (u.turnState == UnitTurnState::Ready && (!team || u.team == *team)
				&& (!next || u.stat(BattleStat::Agility) > next->stat(BattleStat::Agility))) next = &u;
		return next;
	};
	const auto nextRound = [&] {
		++round_;
		for (auto& u : units_)
		{
			u.countersUsed = 0;
			if (tactics_.rules) tactics_.rules->traits.resetRound(u);
		}
	};
	BattleUnit* next = nullptr;
	if (tactics_.teamTurns)
	{
		if (phase_ != BattlePhase::Starting)
			next = pick(phase_ == BattlePhase::PlayerPhase ? Team::Player : Team::Enemy);
		Team side = phase_ == BattlePhase::PlayerPhase ? Team::Enemy : Team::Player;
		bool wrap = phase_ == BattlePhase::EnemyPhase;
		// A whole side may lose its next action. Refresh each side once per visit.
		while (!next)
		{
			for (auto& u : units_)
			{
				if (u.turnState != UnitTurnState::Sleeping) continue;
				u.turnState = UnitTurnState::Acted;
				u.moveBonus = 0;
				finishStatuses(u);
			}
			if (wrap) nextRound();
			for (auto& u : units_)
			{
				if (u.team != side || u.turnState == UnitTurnState::Defeated) continue;
				u.turnState = UnitTurnState::Ready;
				refresh(u);
			}
			checkEnd(result);
			if (phase_ == BattlePhase::Finished) { activeId_ = 0; return; }
			next = pick(side);
			wrap = side == Team::Enemy;
			side = wrap ? Team::Player : Team::Enemy;
		}
	}
	else
	{
		do
		{
			next = pick(std::nullopt);
			if (!next)
			{
				nextRound();
				for (auto& u : units_)
					if (u.turnState != UnitTurnState::Defeated) u.turnState = UnitTurnState::Ready;
				next = pick(std::nullopt);
			}
			refresh(*next);
			checkEnd(result);
			if (phase_ == BattlePhase::Finished) { activeId_ = 0; return; }
		} while (next->turnState != UnitTurnState::Ready);
	}
	activeId_ = next->id;
	const auto phase = next->team == Team::Player ? BattlePhase::PlayerPhase : BattlePhase::EnemyPhase;
	if (phase_ != phase) setPhase(phase, result);
}

std::vector<std::string> BattleSession::defeatedEnemies() const
{
	std::vector<std::string> result;
	for (const auto& u : units_)
		if (u.team == Team::Enemy && u.turnState == UnitTurnState::Defeated)
			result.push_back(u.actorDefinitionId);
	return result;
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
	if (id != activeId_ || u->turnState != UnitTurnState::Ready || u->movement() <= 0) return {};
	const auto ally = [&](BattleUnitId occupant) {
		const auto* other = unit(occupant);
		return other && other->team == u->team;
	};
	const int discount = tactics_.rules ? tactics_.rules->traits.terrainDiscount(*u) : 0;
	return BattlePathfinder::reachable(board_, u->cell, searchBudget.value_or(u->movement()), ally, u->movement(), discount);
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
	const auto* skill = actorSkill(caster->actorDefinitionId, skillId, caster->growth);
	if (!skill || caster->mp < skill->cost) return nullptr;
	if (skillId != caster->base.basicAttack && caster->silenced()) return nullptr;
	if ((skill->effect == SkillEffect::Status || skill->effect == SkillEffect::Buff || skill->effect == SkillEffect::Debuff)
		&& (!tactics_.rules || !tactics_.rules->statuses.contains(skill->statusTag)))
		return nullptr;
	const bool moved = caster->turnState == UnitTurnState::Moved || (from && *from != caster->cell);
	return moved && !skill->canAttackAfterMove ? nullptr : skill;
}

std::vector<BattleUnitId> BattleSession::skillTargets(BattleUnitId id, const std::string& skillId, std::optional<Cell> from) const
{
	const auto* skill = usableSkill(id, skillId, from);
	if (!skill) return {};
	const auto& caster = *unit(id);
	auto targets = BattleTargeting::targetsInRange(board_, units_, caster, *skill, from.value_or(caster.cell));
	if (skill->removesEffects())
		std::erase_if(targets, [&](auto target) { return recipients(caster,*unit(target),*skill).empty(); });
	return targets;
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
		else if constexpr (std::is_same_v<T, ItemCommand>) return executeItem(cmd);
		else if constexpr (std::is_same_v<T, DefendCommand>) return endUnitTurn(cmd.unit, true, cmd.facing);
		else return endUnitTurn(cmd.unit, false);
	}, command);
	if (result.ok) afterCommand(result);
	return result;
}

CommandResult BattleSession::executeItem(const ItemCommand& command)
{
	auto* actor = unit(command.unit);
	if (phase_ != BattlePhase::PlayerPhase || !actor) return {false, "cannot use an item in this phase"};
	const auto it = std::find_if(supplies_.begin(),supplies_.end(),[&](const auto& supply) {
		return supply.item.id == command.itemId;
	});
	if (it == supplies_.end()) return {false, "unknown battle item"};
	auto* recipient = unit(command.target);
	if (!recipient) return {false, "unknown item target"};
	const int amount = it->recovery(*actor, *recipient);
	if (amount <= 0) return {false, "item unavailable or pool full"};

	// A successful use spends the user's action, without the protection of Defend.
	auto result = endUnitTurn(actor->id,false);
	if (!result.ok) return result;
	const bool hp = it->item.stat == "hp";
	(hp ? recipient->hp : recipient->mp) += amount;
	--it->count;
	result.itemId = command.itemId;
	result.events.front() = {hp ? BattleEventType::ItemHp : BattleEventType::ItemMp,
		actor->id,recipient->id,amount,recipient->cell};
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

	std::vector<BattleUnitId> ids;
	const auto add = [&](const BattleUnit& recipient) {
		if (!skill.removesEffects() || !BattleResolver::removals(recipient,skill).empty()) ids.push_back(recipient.id);
	};
	add(target);
	if (skill.radius == 0) return ids;
	for (const auto& other : units_)
	{
		if (other.team != target.team || other.id == target.id
			|| (other.id == caster.id && skill.target != SkillTarget::Friendly)
			|| other.turnState == UnitTurnState::Defeated) continue;
		if (manhattan(target.cell, other.cell) <= skill.radius) add(other);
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
	const auto targets = skillTargets(caster->id, skill->id);
	if (std::find(targets.begin(), targets.end(), target->id) == targets.end())
	{
		result.error = "invalid target or out of skill range";
		return result;
	}

	// Spend once the command is accepted. A later miss still keeps the cost.
	caster->mp -= skill->cost;
	result.motion = skill->motion;
	// Aim at the selected cell even if a guard intercepts the hit.
	if (skill->launchFromNextCell)
		result.motion.launchDelta = target->cell - caster->cell;
	result.skillId = skill->id;
	const auto affected = recipients(*caster, *target, *skill);
	// A clean unit may be the center of an area with eligible neighbors.
	auto* primary = skill->removesEffects() ? target : unit(affected.front());
	if (primary != target) primary->coverAlly.reset();
	if (caster != primary) caster->direction = battleDirection(result.motion.launchDelta.value_or(primary->cell - caster->cell));
	result.ok = true;
	const bool offensive = skill->effect == SkillEffect::Strike || skill->effect == SkillEffect::Spell;
	if (skill->removesEffects() && affected.front() != target->id)
		result.events.push_back({BattleEventType::Applied,caster->id,target->id,0,target->cell});
	const bool revised = tactics_.rules && tactics_.rules->revised;
	std::vector<BattleUnitId> replies;
	int counter = 0;
	std::string counterSave;
	// Keep uses unchanged while resolving all recipients, including an area cast.
	std::map<BattleUnitId, std::set<std::string>> activated;
	const auto record = [&](const BattleUnit& owner, const std::vector<std::string>& ids) {
		if (!ids.empty()) activated[owner.id].insert(ids.begin(), ids.end());
	};
	const auto damage = [&](BattleUnit& from, BattleUnit& to, int amount, bool critical, const std::string& save) {
		if (!save.empty()) activated[to.id].insert(save);
		to.defending = false;
		if (!to.infiniteHp) to.hp = std::max(0, to.hp - amount);
		result.events.push_back({ BattleEventType::Damaged, from.id, to.id, amount, to.cell, critical, !save.empty() });
		if (to.hp == 0)
		{
			to.turnState = UnitTurnState::Defeated;
			to.statuses.clear();
			board_.clear(to.cell);
			result.events.push_back({ BattleEventType::Defeated, from.id, to.id, 0, to.cell });
		}
	};

	for (const auto id : affected)
	{
		auto& recipient = *unit(id);
		if (skill->removesEffects())
		{
			using Source = EffectRemoval::Source;
			for (const auto& item : BattleResolver::removals(recipient,*skill))
			{
				switch (item.source)
				{
				case Source::Status:
					if (item.remaining) recipient.statuses.at(item.tag).stacks = item.remaining;
					else recipient.statuses.erase(item.tag);
					break;
				case Source::Empower: recipient.attackBonus = 0; break;
				case Source::Expose: recipient.exposed = 0; break;
				case Source::Haste:
				case Source::Slow: recipient.moveBonus = 0; break;
				}
			}
			if (recipient.turnState == UnitTurnState::Sleeping && !recipient.skipsTurn())
				recipient.turnState = UnitTurnState::Ready;
			const auto outcome = skill->effect == SkillEffect::Cleanse
				? BattleEvent::StatusResult::Cleansed : BattleEvent::StatusResult::Dispelled;
			result.events.push_back({BattleEventType::Applied,caster->id,id,0,recipient.cell,false,false,outcome});
			continue;
		}
		const int distance = manhattan(target->cell, recipient.cell);
		const auto status = BattleResolver::status(tactics_, *caster, recipient, *skill, distance);
		const auto applyStatus = [&](BattleEvent& event) {
			using Outcome = BattleEvent::StatusResult;
			event.statusTag = skill->statusTag;
			if (!status.block.empty())
			{
				activated[id].insert(status.block);
				event.statusResult = Outcome::Blocked;
				return false;
			}
			if (!roll(status.chanceBp))
			{
				event.statusResult = Outcome::Resisted;
				return false;
			}
			event.statusResult = Outcome::Applied;
			// All stacks of a tag share one timer. The casting action never consumes a self buff.
			if (!status.effect.modifiers.empty() || status.effect.skip || status.effect.silence ||
				status.effect.damagePerTurn || status.effect.movePenalty || status.effect.immobilize)
			{
				auto& applied = recipient.statuses[skill->statusTag];
				applied = status.effect;
				if (id == caster->id) ++applied.turns;
			}
			return true;
		};
		if (offensive)
		{
			const auto hit = BattleResolver::forecast(board_, tactics_, *caster, recipient, *skill, false, distance);
			record(*caster, hit.attackTraits);
			if (id == primary->id) result.dash = hit.dash;
			const bool guarded = recipient.defending;
			const bool landed = roll(hit.hitBp);
			if (!landed)
			{
				result.events.push_back({ BattleEventType::Missed, caster->id, recipient.id,
					hit.immune ? 1 : 0, recipient.cell });
			}
			else
			{
				const bool critical = roll(hit.criticalRateBp);
				if (!revised && id == primary->id)
				{
					counter = critical ? hit.criticalCounter : hit.counter;
					counterSave = critical ? hit.criticalCounterSurvival : hit.counterSurvival;
				}
				recipient.exposed = 0;
				recipient.absorb(critical ? hit.criticalAbsorbed : hit.absorbed);
				damage(*caster, recipient, critical ? hit.criticalDamage : hit.damage, critical,
					critical ? hit.criticalSurvival : hit.survival);
			}
			// A harmful status has its own roll, including on an evasion.
			if ((landed || revised) && status.enabled && recipient.hp > 0 && applyStatus(result.events.back())
				&& id == primary->id && status.effect.skip)
			{
				counter = 0;
				counterSave.clear();
			}
			if (hit.canReply && (!landed || guarded) && recipient.hp > 0 && !recipient.skipsTurn())
				replies.push_back(id);
			continue;
		}
		if (status.enabled)
		{
			result.events.push_back({ BattleEventType::Applied, caster->id, id, 0, recipient.cell });
			if (!applyStatus(result.events.back())) continue;
			if (skill->effect != SkillEffect::Slow && skill->effect != SkillEffect::Expose) continue;
		}
		switch (skill->effect)
		{
		case SkillEffect::Shield:
		{
			const int amount = BattleResolver::shield(tactics_, *caster, *skill);
			const int turns = tactics_.rules ? tactics_.rules->skill(*skill).shieldTurns : 0;
			const int duration = turns && id == caster->id ? turns + 1 : turns;
			// Refresh an equal barrier only if this extends its remaining lifetime.
			if (amount > recipient.shield || (amount == recipient.shield && recipient.shieldTurns &&
				(!duration || duration > recipient.shieldTurns)))
			{
				recipient.shield = amount;
				recipient.shieldTurns = duration;
			}
			result.events.push_back({BattleEventType::Applied,caster->id,id,0,recipient.cell});
			continue;
		}
		case SkillEffect::Cover: caster->coverAlly = recipient.id; break;
		case SkillEffect::Heal:
		{
			std::vector<std::string> traits;
			const int amount = BattleResolver::healing(tactics_, *caster, recipient, *skill, &traits);
			record(*caster, traits);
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
		if (!status.enabled && skill->motion.visual)
			result.events.push_back({ BattleEventType::Applied, caster->id, recipient.id, 0, recipient.cell });
	}
	if (offensive) caster->attackBonus = 0;
	// Resolve the whole area before replies. Recheck the attacker's remaining HP
	// and limited survival effects after each reply. A reply never opens another one.
	for (auto id : replies)
	{
		if (caster->hp <= 0) break;
		auto& responder = *unit(id);
		const auto* basic = actorSkill(responder.actorDefinitionId,responder.base.basicAttack,responder.growth);
		if (!basic) continue;
		const auto reply = BattleResolver::forecast(board_,tactics_,responder,*caster,*basic,true);
		if (reply.immune) continue;
		responder.direction = battleDirection(caster->cell - responder.cell);
		responder.attackBonus = caster->exposed = 0;
		caster->absorb(reply.absorbed);
		damage(responder,*caster,reply.damage,false,reply.survival);
		record(responder,reply.attackTraits);
		if (!reply.survival.empty())
		{
			tactics_.rules->traits.commit(*caster,{reply.survival});
			activated[caster->id].erase(reply.survival);
		}
	}
	if (counter || !counterSave.empty())
	{
		++primary->countersUsed;
		primary->direction = battleDirection(caster->cell - primary->cell);
		damage(*primary, *caster, counter, false, counterSave);
	}
	if (tactics_.rules)
		for (const auto& [id, traits] : activated) tactics_.rules->traits.commit(*unit(id), traits);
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
		finishStatuses(*actor);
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
	// With the ally at (+4,+3), moving one tile brings the caster into diagonal range.
	{
		auto battle = makeTestBattle();
		battle.tactics_.teamTurns = true;
		battle.supplies_ = {{{"hp","potion","hp",{},{},8},1}};
		auto& target = *battle.unit(2);
		target.cell = {5,6};
		battle.rebuildOccupancy();
		battle.beginBattle();
		target.hp = 1;
		const auto& actor = *battle.unit(1);
		const int original = actor.hp;
		const auto use = ItemCommand{1,"hp",2};
		expect(!battle.execute(use).ok && battle.execute(MoveCommand{1,{2,3}}).ok, "range uses the moved cell");
		target.hp = 0;
		expect(!battle.execute(use).ok && !battle.execute(ItemCommand{1,"hp",3}).ok
			&& !battle.execute(ItemCommand{1,"hp",99}).ok, "dead, hostile and missing item recipients");
		target.hp = 1;
		expect(battle.itemTargets(actor,battle.supplies_.front()) == std::vector<BattleUnitId>{2}, "diagonal item target");
		const auto result = battle.execute(use);
		expect(result.ok && result.events.front().target==2 && result.events.front().source==1
			&& target.hp==9 && actor.hp==original && actor.turnState==UnitTurnState::Acted
			&& target.turnState==UnitTurnState::Ready && battle.activeId()==2 && !battle.undoMove()
			&& !battle.execute(ItemCommand{2,"hp",2}).ok, "only the giver spends an action and the stack depletes");
		target.hp = 3;
		battle.supplies_[0].count = 1;
		battle.unit(1)->hp = 2;
		expect(battle.execute(ItemCommand{2,"hp",1}).ok && actor.hp==10 && actor.turnState==UnitTurnState::Acted,
			"acted allies can receive items without gaining another turn");
	}
	// Supplies are private to a fight until commit. Invalid actions preserve the move and the stack.
	{
		auto battle = makeTestBattle();
		battle.tactics_.teamTurns = true;
		battle.supplies_ = {
			{{"test_hp","herb","hp",{},{},20},1},
			{{"test_mp","water","mp",{},{},5},2}
		};
		battle.beginBattle();
		auto& first = *battle.unit(1);
		first.base.maxMp = 8;
		first.mp = 5;
		first.hp = first.base.maxHp;
		expect(!battle.execute(ItemCommand{2,"test_mp",2}).ok && !battle.execute(ItemCommand{1,"unknown",1}).ok
			&& !battle.execute(ItemCommand{1,"test_hp",1}).ok && first.turnState == UnitTurnState::Ready,
			"inactive, invalid and full supplies blocked");
		expect(battle.execute(MoveCommand{1,{2,3}}).ok && !battle.execute(ItemCommand{1,"test_hp",1}).ok
			&& battle.undoMove() && battle.execute(MoveCommand{1,{2,3}}).ok,"blocked supply keeps move undo");
		const auto restored = battle.execute(ItemCommand{1,"test_mp",1});
		expect(restored.ok && restored.itemId == "test_mp" && restored.events.front().type == BattleEventType::ItemMp && restored.events.front().value == 3
			&& first.mp == 8 && first.hp == first.base.maxHp && first.cell == Cell{2,3}
			&& !first.defending && first.turnState == UnitTurnState::Acted && !battle.undoMove()
			&& battle.activeId()==2 && !battle.selectAlly(1) && !battle.execute(ItemCommand{1,"test_mp",1}).ok,
			"post-move item commits position and consumes only the user's action");
		auto& second = *battle.unit(2);
		second.hp = second.base.maxHp-4;
		const auto healed = battle.execute(ItemCommand{2,"test_hp",2});
		expect(healed.ok && healed.itemId == "test_hp" && healed.events.front().type==BattleEventType::ItemHp && healed.events.front().value==4
			&& second.hp == second.base.maxHp && battle.phase()==BattlePhase::EnemyPhase
			&& !battle.execute(ItemCommand{battle.activeId(),"test_mp",1}).ok,"last ally item passes turn to enemies");
		Inventory bag;
		bag.counts = {{"test_hp",1},{"test_mp",2},{"gear",1}};
		battle.updateInventory(bag);
		expect(!bag.counts.contains("test_hp") && bag.count("test_mp")==1 && bag.count("gear")==1,
			"item commit preserves equipment and clears depleted stacks");
	}

	// Exercise the actual command boundary as well as cursor/AI target enumeration.
	struct ShotCase { Cell delta; std::optional<Cell> facing; };
	for (const auto& shot : std::vector<ShotCase>{
		{{1,0}, {}}, {{-1,0}, {}}, {{0,1}, {}}, {{0,-1}, {}},
		{{1,1}, Cell{1,0}}, {{1,-1}, Cell{1,0}}, {{-1,1}, Cell{-1,0}}, {{-1,-1}, Cell{-1,0}},
		{{3,2}, {}},
		{{2,0}, Cell{1,0}}, {{-2,0}, Cell{-1,0}}, {{0,4}, Cell{0,1}}, {{0,-2}, Cell{0,-1}},
		{{-1,2}, Cell{0,1}}, {{-2,-2}, Cell{-1,0}}, {{2,-1}, Cell{1,0}} })
	{
		auto session = makeTestBattle();
		session.board_ = BattleBoard(8, 8, 1);
		auto& caster = *session.unit(1);
		caster.cell = {3,3};
		caster.skills = {"test_forward", "test_bow"};
		caster.mp = 6;
		session.unit(2)->cell = {0,0};
		session.unit(3)->cell = caster.cell + shot.delta;
		session.unit(4)->cell = {7,7};
		session.rebuildOccupancy();
		session.beginBattle();
		const auto before = caster.mp;
		const auto hp = session.unit(3)->hp;
		if (manhattan({}, shot.delta) <= 2)
			expect(!session.skillTargets(1, "test_bow").empty(), "ordinary bow keeps short and diagonal targets");
		expect(!session.skillTargets(1, "test_forward").empty() == shot.facing.has_value(), "offset projectile range");
		const auto result = session.execute(SkillCommand{1, 3, "test_forward"});
		expect(result.ok == shot.facing.has_value(), "projectile command matches range");
		if (!shot.facing)
			expect(!result.motion.launchDelta && caster.mp == before && session.unit(3)->hp == hp
				&& caster.turnState == UnitTurnState::Ready, "invalid projectile target preserves MP, HP and turn");
		else
		{
			expect(result.motion.launchDelta == shot.delta && facingStep(caster.direction) == *shot.facing,
				"projectile retains both aim axes independently of sprite facing");
			expect(caster.mp == before - 3, "valid projectile spends MP once");
		}
	}
	{
		auto session = makeTestBattle();
		auto& caster = *session.unit(1);
		caster.skills = { "test_forward" };
		caster.mp = 6;
		session.unit(3)->cell = { 3, 2 };
		session.unit(4)->cell = { 3, 3 };
		session.board_ = BattleBoard(8, 8, 1);
		session.rebuildOccupancy();
		session.beginBattle();
		const Cell destination{ 2, 3 };
		const std::vector<BattleUnitId> legal{ 3 };
		expect(session.skillTargets(1, "test_forward").size() == 2
			&& session.skillTargets(1, "test_forward", destination) == legal, "plan range from destination");
		expect(session.execute(MoveCommand{ 1, destination }).ok
			&& session.skillTargets(1, "test_forward") == legal, "range updates after moving");
		expect(!session.execute(SkillCommand{ 1, 4, "test_forward" }).ok && caster.mp == 6
			&& caster.turnState == UnitTurnState::Moved, "adjacent orthogonal target preserves the moved unit's action");
		const auto shot = session.execute(SkillCommand{ 1, 3, "test_forward" });
		expect(shot.ok && shot.motion.launchDelta == Cell{ 1, -1 } && caster.mp == 3, "cast at an adjacent diagonal after moving");
	}
	{
		auto session = makeTestBattle();
		session.board_ = BattleBoard(8, 8, 1);
		auto& caster = *session.unit(1);
		caster.skills = { "test_forward" };
		caster.mp = 6;
		session.unit(3)->cell = { 4, 4 };
		session.unit(4)->cell = { 3, 4 };
		session.rebuildOccupancy();
		session.beginBattle();
		expect(session.execute(MoveCommand{ 1, { 2, 2 } }).ok, "move before a diagonal cast");
		session.unit(4)->coverAlly = 3;
		const auto shot = session.execute(SkillCommand{ 1, 3, "test_forward" });
		expect(shot.ok && shot.motion.launchDelta == Cell{ 2, 2 } && caster.direction == "right"
			&& !shot.events.empty() && shot.events.front().target == 4, "cover changes the hit but not the selected aim");
	}
	const BattleTactics teams{ true, 20, 40, 15, 3, 50, false };
	{
		auto rules = std::make_shared<BattleRules>();
		rules->elements = BattleElements::parse(nlohmann::json::parse(R"({
			"version":1, "training":true, "sameElement":120,
			"chart":{"a":{"a":75,"b":150},"b":{"a":150},"c":{}},
			"characters":{}, "skills":{"test_spell":"a","test_strike":"b"}
		})"), true);
		rules->traits = BattleTraits::parse(nlohmann::json::parse(R"({
			"version":1, "definitions":{
				"amp":{"trigger":"element","when":{"element":"a"},"effect":{"dealtPercent":80}},
				"shield":{"trigger":"element","when":{"element":"a"},"effect":{"receivedPercent":-70}}
			}
		})"));
		auto battle = makeTestBattle();
		battle.setTrainingRules(rules, 150, true);
		auto& actor = *battle.unit(1);
		auto& target = *battle.unit(3);
		auto& guard = *battle.unit(4);
		actor.element = "a";
		actor.base.magic = 7;
		target.element = "b";
		const auto predict = [&](const std::string& id) {
			const auto& skill = *findSkillDefinition(id);
			const auto recipient = battle.recipients(actor, target, skill).front();
			return BattleResolver::forecast(battle.board_, battle.tactics_, actor, *battle.unit(recipient), skill);
		};
		expect(predict("test_spell").damage == 18 && predict("test_melee").damage == 7, "typed spell and untyped strike");
		auto scaled = *findSkillDefinition("test_spell");
		scaled.damagePercent = 80;
		actor.base.magic = 5;
		const auto reduced = [&] { return BattleResolver::forecast(battle.board_, battle.tactics_, actor, target, scaled); };
		expect(reduced().damage == 12, "round once after resistance, skill multiplier and elements");
		battle.tactics_.useElements = false;
		expect(reduced().damage == 6, "apply skill multiplier even without elemental matchups");
		battle.tactics_.useElements = true;
		actor.base.magic = 7;
		guard.cell = {6, 4};
		guard.element = "a";
		guard.coverAlly = target.id;
		expect(predict("test_spell").damage == 9, "use covering ally's resistance");
		guard.coverAlly.reset();
		actor.traits = {{"amp","personal"}};
		target.traits = {{"shield","personal"}};
		const auto hit = predict("test_spell");
		expect(hit.dealtPercent == 150 && hit.receivedPercent == 50 && hit.damage == 14,
			"separate element trait caps and a single rounding step");
		actor.element = "b";
		target.element = "a";
		expect(predict("test_strike").damage == 13, "typed physical strike ignores traits for another element");
		target.element = "c";
		expect(predict("test_strike").damage == 8, "omitted pair is neutral");
		battle.tactics_.useElements = false;
		expect(predict("test_spell").damage == 10, "disabled map skips element and trait factors");
	}
	{
		auto rules = std::make_shared<BattleRules>(true);
		rules->traits = BattleTraits::parse(nlohmann::json::parse(R"({
			"version":1, "characters":{"test_actor_1":{"personal":"percent"}},
			"definitions":{"percent":{"trigger":"attack",
				"when":{"kind":"magic","usesHeart":false,"moved":false},"effect":{"damagePercent":3},
				"levels":[{"effect":{"damagePercent":6}},{"effect":{"damagePercent":10}},
					{"effect":{"damagePercent":15}},{"effect":{"damagePercent":20},"when":{"moved":null}}]}}
		})"));
		const auto& spell = *findSkillDefinition("test_area");
		auto star = spell;
		star.usesHeart = true;
		int rank = 0;
		for (int percent : {3,6,10,15,20})
		{
			++rank;
			for (bool moved : {false,true})
			{
				auto battle = makeTestBattle();
				battle.tactics_ = teams;
				battle.tactics_.rules = rules;
				auto& actor = *battle.unit(1);
				auto& target = *battle.unit(3);
				actor.skills = {spell.id};
				actor.base.magic = 100 - spell.power;
				actor.mp = actor.base.maxMp = 10;
				if (rank > 1) actor.growth.traits["percent"] = rank - 1;
				rules->traits.equip(actor,{});
				target.cell = {2,3};
				target.hp = target.base.maxHp = 200;
				target.base.resistance = 0;
				battle.rebuildOccupancy();
				battle.beginBattle();
				if (moved) expect(battle.execute(MoveCommand{1,{1,2}}).ok, "move before ranked spell");
				const auto predict = [&](const SkillDefinition& s) {
					return BattleResolver::forecast(battle.board_,battle.tactics_,actor,target,s);
				};
				const int bonus = moved && rank < 5 ? 0 : percent;
				expect(predict(spell).damage == 100 + bonus && predict(star).damage == 100
					&& predict(*findSkillDefinition("test_melee")).traitDamagePercent == 0,
					"ranked damage and movement retain magic and heart filters");
				expect(battle.execute(SkillCommand{1,3,spell.id}).ok && target.hp == 100 - bonus,
					"predicted percent matches a stationary or moved cast");
			}
		}
	}
	// Same triggers as a real pack, independent of its actor IDs and balance.
	{
		auto rules = std::make_shared<BattleRules>();
		auto& traits = rules->traits;
		traits = BattleTraits::parse(nlohmann::json::parse(R"({
			"version":1,
			"definitions":{
				"alpha":{"trigger":"attack","when":{"moved":false,"kind":"magic"},"group":"power","priority":2,
					"effect":{"power":2},"uses":1,"reset":"round"},
				"beta":{"trigger":"attack","group":"power","priority":2,"effect":{"power":3}},
				"gamma":{"trigger":"attack","group":"power","priority":1,"effect":{"power":20}},
				"extra":{"trigger":"attack","effect":{"power":1,"critical":60,"accuracy":40}},
				"save":{"trigger":"lethal","effect":{"survive":true},"uses":1},
				"ward":{"trigger":"status","when":{"status":"fixture"},"effect":{"block":true},"hidden":true}
			},
			"classes":{"job":"alpha","next":"gamma"},
			"races":{"fixture":"alpha"},
			"characters":{"test_actor_1":{"personal":"beta","race":"fixture",
				"story":{"obtained":"extra","second":"gamma","unlock":"ward"}}}
		})"));
		auto battle = makeTestBattle();
		battle.tactics_ = teams;
		battle.tactics_.rules = rules;
		auto& actor = *battle.unit(1);
		{
			auto passive = BattleTraits::parse(nlohmann::json::parse(R"({
				"version":1,"races":{"fox":["mana","entry"],"legacy":"mana"},
				"characters":{"test_actor_1":{"race":"fox","personal":"regen"},"other":{"race":"legacy"}},
				"definitions":{"mana":{"trigger":"turnStart","effect":{"mpPercent":2}},
				"entry":{"trigger":"battleStart","effect":{"animation":"draw_weapon"}},
				"regen":{"trigger":"turnStart","effect":{"hpPercent":5,"mpBoost":50}}}
			})"));
			auto sample = actor;
			passive.equip(sample, {});
			expect(sample.traits.size() == 3 && sample.traits[1].source == "race" && sample.traits[1].origin == "fox"
				&& sample.entryAnimation == "draw_weapon", "multiple racial traits and actor-specific entry");
			sample.base.maxMp = 12;
			sample.base.maxHp = 42;
			expect(passive.recovery(sample,true).amount() == 1 && passive.recovery(sample,false).amount() == 3, "round only after regeneration boost");
			sample.base.maxMp = 100;
			expect(passive.recovery(sample,true).amount() == 3, "boost applies to race recovery");
			sample.actorDefinitionId = "other";
			passive.equip(sample, {});
			expect(sample.traits.size() == 1 && sample.entryAnimation == "battle_enter", "legacy race and default entry");
			expect(passive.recovery(sample,true).amount() == 2, "race recovery alone");
			sample.base.maxMp = 0;
			expect(passive.recovery(sample,true).amount() == 0, "no MP pool");
		}
		actor.classId = "job";
		traits.equip(actor, {});
		expect(actor.traits.size() == 2, "trait deduplication and story lock");
		auto debuff = *findSkillDefinition("test_spell");
		debuff.effect = SkillEffect::Skip;
		debuff.statusTag = "fixture";
		auto& first = *battle.unit(3);
		auto& second = *battle.unit(4);
		expect(BattleResolver::blockedBy(battle.tactics_,first,actor,debuff).empty(), "no retroactive immunity");
		actor.classId = "next";
		traits.equip(actor, {"obtained","second","unlock"});
		expect(actor.traits.size() == 5 && BattleResolver::blockedBy(battle.tactics_,first,actor,debuff) == "ward",
			"story grant independent of class and slot");
		debuff.statusTag = "other";
		expect(BattleResolver::blockedBy(battle.tactics_,first,actor,debuff).empty(), "tag specific immunity");
		actor.skills = {"test_area"};
		actor.mp = actor.base.maxMp = 10;
		first.cell = {2,3};
		second.cell = {2,4};
		battle.rebuildOccupancy();
		battle.beginBattle();
		const auto& area = *findSkillDefinition("test_area");
		const auto predict = [&] { return BattleResolver::forecast(battle.board_,battle.tactics_,actor,first,area); };
		const auto& melee = *findSkillDefinition(actor.base.basicAttack);
		const auto strike = BattleResolver::forecast(battle.board_,battle.tactics_,actor,first,melee);
		expect(strike.criticalRateBp == 4000 && strike.hitBp == 10000, "cap additive traits last");
		expect(predict().damage == 7 && predict().damage == 7, "trait group priority and stable ID tie");
		expect(battle.execute(MoveCommand{1,{1,2}}).ok && predict().damage == 8
			&& battle.undoMove() && predict().damage == 7, "movement cancels focus and undo restores it");
		expect(!battle.execute(SkillCommand{1,2,area.id}).ok && predict().damage == 7, "invalid cast spends no use");
		expect(battle.execute(SkillCommand{1,3,area.id}).ok && first.hp == 7 && second.hp == 7
			&& actor.mp == 7 && predict().damage == 8, "one area use per cast");
		expect(battle.execute(WaitCommand{2}).ok && battle.execute(WaitCommand{3}).ok && battle.execute(WaitCommand{4}).ok
			&& battle.round() == 2 && predict().damage == 7, "refresh once at round start");

		auto duel = makeTestBattle();
		duel.tactics_ = teams;
		duel.tactics_.rules = rules;
		duel.tactics_.training = TrainingRoll::Critical;
		auto& hero = *duel.unit(1);
		auto& foe = *duel.unit(3);
		foe.cell = {2,3};
		hero.hp = foe.hp = 1;
		hero.traits.push_back({"save","personal"});
		foe.traits.push_back({"save","personal"});
		duel.rebuildOccupancy();
		duel.beginBattle();
		const auto result = duel.execute(AttackCommand{1,3});
		expect(result.ok && foe.hp == 1 && hero.hp == 1 && hero.traits[0].used == 1 && foe.traits[0].used == 1
			&& result.events.size() >= 2 && result.events[0].survived && result.events[1].survived
			&& foe.countersUsed == 1, "a lethal counter still counts when survival prevents all damage");
		expect(duel.execute(WaitCommand{2}).ok && duel.execute(WaitCommand{3}).ok && duel.execute(WaitCommand{4}).ok
			&& duel.execute(AttackCommand{1,3}).ok && foe.hp == 0 && hero.hp == 1, "battle limit persists through rounds");
		for (bool team : {false,true})
		{
			auto asleep = makeTestBattle();
			asleep.tactics_.teamTurns = team;
			for (auto& u : asleep.units_)
			{
				u.statuses["fixture"].skip = true;
				u.defending = true;
				u.base.maxMp = 5;
				u.mpRegen = 1;
			}
			asleep.beginBattle();
			expect(asleep.activeId() == 1 && asleep.round() == 2 && asleep.unit(1)->mp == 1
				&& std::all_of(asleep.units_.begin(), asleep.units_.end(), [](const auto& u){return !u.skipsTurn() && !u.defending;}),
				"all units skip exactly one action without locking the turn");
		}
	}
	// Immobilization overrides bonus movement for exactly one opportunity. It does not stun.
	for (bool team : {false,true})
	{
		auto battle = makeTestBattle();
		auto rules = std::make_shared<BattleRules>();
		rules->statuses["fixture"].chance = 100;
		rules->statuses["fixture"].effect.immobilize = true;
		battle.tactics_ = teams;
		battle.tactics_.teamTurns = team;
		battle.tactics_.rules = rules;
		auto& target = *battle.unit(3);
		target.cell = {2,3};
		target.skills = {"test_bow"};
		target.traitMove = 2;
		battle.unit(1)->skills = {"test_status"};
		battle.rebuildOccupancy();
		battle.beginBattle();
		expect(battle.execute(SkillCommand{1,3,"test_status"}).ok && target.movement() == 0
			&& BattleTargeting::canCounter(battle.unit(1)->cell, target, target.hp), "root does not block counters");
		expect(battle.execute(WaitCommand{2}).ok && battle.activeId() == 3
			&& battle.moveReach(3).reachable.empty() && !battle.execute(MoveCommand{3,{2,2}}).ok,
			"root blocks movement including movement bonuses");
		expect(battle.usableSkill(3,"test_melee") && battle.execute(SkillCommand{3,1,"test_bow"}).ok
			&& !target.statuses.contains("fixture") && target.movement() == 5, "root expires after an attack");
	}
	// A duration counts the affected unit's action opportunities, including a skipped one.
	for (bool team : {false,true})
	{
		auto battle = makeTestBattle();
		auto rules = std::make_shared<BattleRules>();
		rules->statuses["fixture"] = {90, {2, 3, 2, false, true}};
		battle.tactics_ = teams;
		battle.tactics_.teamTurns = team;
		battle.tactics_.rules = rules;
		auto& caster = *battle.unit(1);
		auto& target = *battle.unit(3);
		target.cell = {2,3};
		target.skills = {"test_bow"};
		caster.skills = {"test_status"};
		caster.statusModifiers.accuracy = {{"*",5},{"fixture",15}};
		target.statusModifiers.resistance = {{"*",5},{"fixture",5}};
		battle.rebuildOccupancy();
		battle.beginBattle();
		const auto preview = BattleResolver::status(battle.tactics_,caster,target,*findSkillDefinition("test_status"));
		expect(preview.chanceBp == 10000 && preview.accuracy == 20 && preview.resistanceBp == 1000,
			"stack global and specific modifiers before clamping");
		for (int cycle = 0; cycle < 3; ++cycle)
		{
			if (cycle != 2)
				expect(battle.execute(SkillCommand{1,3,"test_status"}).ok && target.statuses.size() == 1
					&& target.statuses.at("fixture").turns == 2, "reapply refreshes one status");
			else expect(battle.execute(WaitCommand{1}).ok, "allow expiry");
			const auto advance = battle.execute(WaitCommand{2});
			expect(advance.ok && battle.activeId() == 3 && target.hp == 14 - 3*(cycle+1)
				&& std::count_if(advance.events.begin(),advance.events.end(),[](const auto& e) {
					return e.statusResult == BattleEvent::StatusResult::Tick;
				}) == 1, "damage once per opportunity");
			expect(target.movement() == 1 && battle.usableSkill(3,"test_melee") && !battle.usableSkill(3,"test_bow")
				&& !battle.execute(SkillCommand{3,1,"test_bow"}).ok, "silence permits basic attack only");
			expect(battle.execute(MoveCommand{3,{2,cycle % 2 ? 3 : 2}}).ok && target.silenced(), "movement does not consume duration");
			expect(battle.execute(WaitCommand{3}).ok && battle.execute(WaitCommand{4}).ok, "complete round");
			if (cycle == 0) expect(target.statuses.at("fixture").turns == 1, "duration after action");
			if (cycle == 2) expect(target.statuses.empty() && target.movement() == 3, "expired status restores movement");
		}
		for (auto& unit : battle.units_)
			if (unit.team == Team::Enemy) unit.statuses["fatal"].damagePerTurn = 100;
		expect(battle.execute(WaitCommand{1}).ok && battle.execute(WaitCommand{2}).ok
			&& battle.phase() == BattlePhase::Finished && !battle.living(Team::Enemy)
			&& !battle.board_.occupant(target.cell), "turn damage can end battle");
	}
	for (bool team : {false,true})
	{
		auto rules = std::make_shared<BattleRules>();
		rules->hit = {70,0,0,0,100};
		rules->critical = {5,0,0,0,100};
		rules->agility = 0;
		auto& boost = rules->statuses["boost"].effect;
		boost.beneficial = true;
		boost.turns = boost.maxStacks = 2;
		boost.modifiers = {{BattleStat::Attack,{2,25}}, {BattleStat::Move,{1}},
			{BattleStat::Accuracy,{7}}, {BattleStat::Critical,{5}}, {BattleStat::StatusResistance,{25}}};
		auto& penalty = rules->statuses["penalty"].effect;
		penalty.turns = 2;
		penalty.modifiers = {{BattleStat::Attack,{0,-50}}, {BattleStat::Defense,{-4}},
			{BattleStat::Magic,{-3}}, {BattleStat::Move,{-10}}};
		auto battle = makeTestBattle();
		battle.tactics_.teamTurns = team;
		battle.tactics_.rules = rules;
		auto& caster = *battle.unit(1);
		auto& foe = *battle.unit(3);
		foe.cell = {2,3};
		foe.base.magic = 6;
		caster.skills = {"test_buff","test_debuff"};
		battle.rebuildOccupancy();
		battle.beginBattle();
		const auto finishRound = [&] {
			expect(battle.execute(WaitCommand{2}).ok && battle.execute(WaitCommand{3}).ok
				&& battle.execute(WaitCommand{4}).ok && battle.activeId() == 1, "advance modifier fixture");
		};
		const auto attack = [&] { return BattleResolver::forecast(battle.board_, battle.tactics_, caster, foe,
			*findSkillDefinition("test_melee")); };
		expect(!battle.execute(SkillCommand{1,3,"test_buff"}).ok && !battle.execute(SkillCommand{1,2,"test_debuff"}).ok,
			"buff and debuff require the correct side");
		for (int n : {1,2,2})
		{
			const auto forecast = BattleResolver::status(battle.tactics_,caster,caster,*findSkillDefinition("test_buff"));
			expect(forecast.chanceBp == 10000 && forecast.effect.stacks == n, "predict guaranteed buff and stack cap");
			expect(battle.execute(SkillCommand{1,1,"test_buff"}).ok && caster.statuses.at("boost").turns == 2
				&& caster.statuses.at("boost").stacks == n && caster.movement() == 4+n && caster.base.attack == 8,
				"self buff keeps full duration without editing original stats");
			const auto hit = attack();
			expect(hit.damage == 7+4*n && hit.hitBp == 7000+700*n && hit.criticalRateBp == 500+500*n,
				"base percentage and flat bonuses stack additively");
			expect(BattleResolver::status(battle.tactics_,foe,caster,*findSkillDefinition("test_debuff")).chanceBp == 10000-2500*n,
				"temporary status resistance affects hostile attempts");
			finishRound();
		}
		expect(battle.execute(MoveCommand{1,{1,2}}).ok && battle.undoMove()
			&& caster.statuses.at("boost").turns == 2, "undo leaves stack timer untouched");
		expect(battle.execute(SkillCommand{1,3,"test_debuff"}).ok && foe.stat(BattleStat::Attack) == 2
			&& foe.stat(BattleStat::Defense) == 0 && foe.movement() == 0, "debuff floors and rounding");
		expect(attack().damage >= foe.hp && attack().counter == 0, "lethal boosted attack prevents counter");
		foe.hp = foe.base.maxHp = 40;
		expect(attack().counter == 1, "weakened survivor counters with reduced attack");
		const auto spell = BattleResolver::forecast(battle.board_,battle.tactics_,foe,caster,*findSkillDefinition("test_spell"));
		expect(spell.damage == 6, "debuff affects magic");
		finishRound();
		expect(battle.execute(WaitCommand{1}).ok && caster.statuses.empty() && caster.movement() == 4,
			"buff expires after two further actions");
		finishRound();
		expect(foe.statuses.empty() && foe.movement() == 3 && attack().damage == 7 && attack().counter == 3,
			"debuff expires without changing permanent stats");
		foe.skills = {"test_buff"};
		expect(battle.execute(WaitCommand{1}).ok && battle.execute(WaitCommand{2}).ok, "reach AI support turn");
		const auto plan = BattleAI::nextCommand(battle);
		expect(plan && std::holds_alternative<SkillCommand>(*plan) && battle.execute(*plan).ok
			&& foe.statuses.at("boost").turns == 2, "AI can strengthen itself");
	}
	// Recovery before a scheduled turn restores that opportunity, never an extra turn.
	for (bool team : {false,true})
	{
		auto battle = makeTestBattle();
		battle.tactics_.teamTurns = team;
		auto& actor = *battle.unit(1);
		auto& ally = *battle.unit(2);
		auto& enemy = *battle.unit(3);
		actor.skills = {"test_cleanse","test_dispel"};
		actor.mp = actor.base.maxMp = 3;
		ally.statuses["rest"].skip = true;
		ally.statuses["harm"].damagePerTurn = 2;
		ally.statuses["blessing"].beneficial = true;
		enemy.cell = {2,3};
		enemy.statuses["fixed"].beneficial = true;
		enemy.statuses["fixed"].removable = false;
		enemy.statuses["penalty"].modifiers[BattleStat::Attack].flat = -1;
		battle.rebuildOccupancy();
		battle.beginBattle();
		expect(!battle.execute(SkillCommand{1,1,"test_cleanse"}).ok && !battle.execute(SkillCommand{1,3,"test_dispel"}).ok
			&& !battle.execute(SkillCommand{1,2,"test_dispel"}).ok && !battle.execute(SkillCommand{1,3,"test_cleanse"}).ok
			&& actor.mp == 3 && battle.activeId() == 1, "empty, protected and wrong-side removals spend nothing");
		auto untreated = battle;
		expect(untreated.execute(WaitCommand{1}).ok && untreated.activeId() == 3
			&& untreated.unit(2)->hp == 14 && untreated.unit(2)->statuses.empty(), "untreated sleep costs one action");
		ally.exposed = 3;
		ally.moveBonus = -2;
		ally.attackBonus = 4;
		expect(battle.execute(SkillCommand{1,2,"test_cleanse"}).ok && actor.mp == 2 && battle.activeId() == 2
			&& ally.hp == (team ? 14 : 16) && ally.statuses.size() == 1 && ally.statuses.contains("blessing")
			&& !ally.exposed && !ally.moveBonus && ally.attackBonus == 4, "cleanse preserves buffs and past damage");
		ally.skills = {"test_dispel"};
		ally.mp = ally.base.maxMp = 2;
		enemy.attackBonus = enemy.moveBonus = enemy.exposed = 2;
		enemy.statuses["temporary"].beneficial = true;
		enemy.statuses["temporary"].stacks = 2;
		expect(battle.execute(SkillCommand{2,3,"test_dispel"}).ok && ally.mp == 1
			&& !enemy.attackBonus && !enemy.moveBonus && enemy.exposed == 2
			&& enemy.statuses.size() == 2 && enemy.statuses.contains("fixed") && enemy.statuses.contains("penalty"),
			"dispel leaves protected and harmful effects intact");
	}
	{
		auto battle = makeTestBattle();
		battle.tactics_ = teams;
		auto& helper = *battle.unit(3);
		helper.skills = {"test_cleanse"};
		helper.mp = helper.base.maxMp = 1;
		battle.unit(4)->statuses["rest"].skip = true;
		battle.beginBattle();
		expect(battle.execute(WaitCommand{1}).ok && battle.execute(WaitCommand{2}).ok, "reach sleeping enemy phase");
		const auto plan = BattleAI::nextCommand(battle);
		expect(plan && std::holds_alternative<SkillCommand>(*plan) && battle.execute(*plan).ok && battle.activeId() == 4
			&& !battle.unit(4)->skipsTurn(), "AI restores a sleeping ally before the side ends");
	}
	// Repeated attacks on one defender share a limit in either turn order.
	for (bool team : {false, true})
	{
		auto battle = makeTestBattle();
		battle.tactics_ = teams;
		battle.tactics_.teamTurns = team;
		auto& hero = *battle.unit(1);
		auto& ally = *battle.unit(2);
		auto& foe = *battle.unit(3);
		auto& other = *battle.unit(4);
		ally.cell = {2, 4};
		foe.cell = {2, 3};
		other.cell = {1, 2};
		foe.hp = foe.base.maxHp = 40;
		battle.rebuildOccupancy();
		battle.beginBattle();
		const auto preview = [&](const BattleUnit& from) {
			return BattleResolver::forecast(battle.board_, battle.tactics_, from, foe, *findSkillDefinition(from.base.basicAttack));
		};
		auto miss = battle;
		miss.setTrainingRoll(TrainingRoll::Miss);
		expect(miss.execute(AttackCommand{1, 3}).ok && !miss.unit(3)->countersUsed, "miss preserves counter");
		miss.setTrainingRoll(TrainingRoll::Hit);
		expect(miss.execute(AttackCommand{2, 3}).ok && miss.unit(2)->hp < ally.hp, "can counter after a miss");

		expect(preview(hero).counterBp == 10000 && battle.execute(AttackCommand{1, 3}).ok
			&& hero.hp < hero.base.maxHp && foe.countersUsed == 1, "first counter consumes one use");
		const auto spent = preview(ally);
		expect(!spent.counterBp && !spent.counter && !spent.criticalCounter
			&& battle.execute(AttackCommand{2, 3}).ok && ally.hp == ally.base.maxHp, "second hit has no counter");
		expect(battle.execute(AttackCommand{3, 1}).ok && hero.countersUsed == 1 && foe.countersUsed == 1,
			"each defender has its own counter, independent of its action");
		expect(battle.execute(AttackCommand{4, 1}).ok && other.hp == other.base.maxHp
			&& battle.round() == 2 && !hero.countersUsed && !foe.countersUsed && preview(hero).counterBp == 10000,
			"counter resets only on a new round");
	}
	// Version 2 must agree across allocation, preview, actual actions and replays.
	{
		auto rules = std::make_shared<BattleRules>(true);
		auto battle = makeTestBattle();
		battle.tactics_ = teams;
		battle.tactics_.rules = rules;
		auto& actor = *battle.unit(1);
		auto& ally = *battle.unit(2);
		auto& enemy = *battle.unit(3);
		ally.cell = {2,4};
		enemy.cell = {2,3};
		enemy.hp = enemy.base.maxHp = 50;
		actor.skills = {"test_spell","test_tagged","test_shield","test_area"};
		actor.mp = actor.base.maxMp = 12;
		battle.rebuildOccupancy();
		battle.beginBattle();
		const auto& basic = *findSkillDefinition("test_melee");
		const auto forecast = [&] {
			return BattleResolver::forecast(battle.board_,battle.tactics_,actor,enemy,basic);
		};
		const auto initial = actor.base;
		auto& profile = rules->characters[actor.actorDefinitionId];
		profile.base = initial;
		profile.attributes = actor.attributes;
		auto raised = actor;
		raised.attributes.strength++;
		raised.attributes.vitality++;
		raised.attributes.endurance++;
		raised.attributes.intelligence++;
		raised.attributes.ward++;
		raised.attributes.willpower++;
		raised.attributes.agility += 9;
		raised.attributes.investedAgility = 9;
		rules->apply(raised);
		expect(raised.hp == actor.hp && raised.mp == actor.mp && raised.base.maxHp == initial.maxHp+10
			&& raised.base.maxMp == initial.maxMp+10 && raised.base.magic == initial.magic+1
			&& raised.base.attack == initial.attack+1 && raised.base.defense == initial.defense+1
			&& raised.base.resistance == initial.resistance+1 && raised.movement() == actor.movement(),
			"starting totals and per-point gains, without free refills or movement from initial agility");
		expect(rules->movementBonus(10)==1 && rules->movementBonus(49)==4
			&& rules->movementBonus(50)==5 && rules->movementBonus(500)==5, "direct AGI thresholds");
		const auto hit = forecast();
		expect(hit.hitBp == 9600 && hit.criticalRateBp == 750 && hit.counterBp == 400
			&& hit.counter == 0 && hit.evadeCounter == 3, "half-point rates, counter only on evade");
		expect(rules->evasionRate.basisPoints(1000,0)==4000 && rules->criticalRate.basisPoints(1000,0)==5000
			&& rules->statusRate.basisPoints(1000,0)==5000 && rules->evasionRate.basisPoints(1000,50)==6000
			&& rules->criticalRate.basisPoints(1000,50)==7000 && rules->statusRate.basisPoints(1000,50)==7000,
			"cap attributes before bonuses and cap the resulting rates again");
		auto direct = battle;
		direct.tactics_.training = TrainingRoll::Hit;
		expect(direct.execute(AttackCommand{1,3}).ok && direct.unit(1)->hp==20 && direct.unit(3)->hp==43,
			"ordinary hits do not provoke a counter");
		auto evade = battle;
		evade.tactics_.training = TrainingRoll::Miss;
		expect(evade.execute(AttackCommand{1,3}).ok && evade.unit(1)->hp==17 && evade.unit(3)->hp==50
			&& evade.execute(AttackCommand{2,3}).ok && evade.unit(2)->hp==12 && evade.unit(3)->hp==50,
			"two evasions in one round cause two non-recursive responses");
		auto guard = battle;
		guard.unit(3)->defending = true;
		guard.unit(3)->base.critical = 100;
		guard.tactics_.training = TrainingRoll::Critical;
		const auto cast = guard.execute(SkillCommand{1,3,"test_spell"});
		expect(cast.ok && guard.unit(1)->hp==17 && !guard.unit(3)->defending
			&& cast.events.size()>=2 && cast.events[1].source==3 && !cast.events[1].critical,
			"guarding against an offensive spell returns a normal basic attack");
		auto absorbed = battle;
		absorbed.unit(3)->defending = true;
		absorbed.unit(1)->shield = 5;
		const auto protectedHit = BattleResolver::forecast(absorbed.board_,absorbed.tactics_,
			*absorbed.unit(1),*absorbed.unit(3),basic);
		expect(protectedHit.counterBp==10000 && protectedHit.counter==0
			&& absorbed.execute(AttackCommand{1,3}).ok && absorbed.unit(1)->hp==20 && absorbed.unit(1)->shield==2,
			"a fully absorbed counter is forecast and consumes shield");
		auto area = battle;
		area.unit(3)->defending = area.unit(4)->defending = true;
		area.unit(4)->cell = {2,2};
		area.unit(4)->base.basicAttack = "test_bow";
		area.rebuildOccupancy();
		expect(area.execute(SkillCommand{1,3,"test_area"}).ok && area.unit(1)->hp==14,
			"each guarding target responds in its own basic range");
		auto shield = battle;
		shield.unit(1)->attributes.heart = 2;
		rules->rolls = false;
		expect(shield.execute(SkillCommand{1,1,"test_shield"}).ok && shield.unit(1)->shield==7
			&& shield.execute(WaitCommand{2}).ok && shield.execute(AttackCommand{3,1}).ok
			&& shield.unit(1)->hp==20 && shield.unit(1)->shield==4, "star shield absorbs damage");
		auto ward = rules->skill(*findSkillDefinition("test_shield"));
		ward.power = 0;
		ward.shieldMagicPercent = 50;
		ward.shieldTurns = 2;
		rules->skills["test_shield"] = ward;
		auto timed = battle;
		auto& protectedUnit = *timed.unit(1);
		protectedUnit.base.magic = 13;
		protectedUnit.attributes.heart = 2;
		expect(timed.execute(SkillCommand{1,1,"test_shield"}).ok && protectedUnit.shield == 11
			&& protectedUnit.shieldTurns == 2, "self shield scales with magic and heart without spending a turn");
		protectedUnit.absorb(5);
		finishStatuses(protectedUnit);
		expect(protectedUnit.shield == 6 && protectedUnit.shieldTurns == 1, "barrier does not refill");
		finishStatuses(protectedUnit);
		expect(!protectedUnit.shield && !protectedUnit.shieldTurns, "barrier expires after two turns");
		auto friendCast = battle;
		friendCast.unit(1)->base.magic = 13;
		friendCast.unit(1)->attributes.heart = 0;
		expect(friendCast.execute(SkillCommand{1,2,"test_shield"}).ok && friendCast.unit(2)->shield == 7
			&& friendCast.unit(2)->shieldTurns == 2, "ally barrier rounds half up");
		friendCast.unit(2)->absorb(7);
		expect(!friendCast.unit(2)->shieldTurns, "depleted shield has no remaining duration");
		rules->skills.erase("test_shield");
		rules->rolls = true;
		rules->statuses["fixture"] = {100, {2,1}};
		enemy.attributes.endurance = 9;
		enemy.attributes.ward = 3;
		const auto& tag = *findSkillDefinition("test_tagged");
		auto spell = tag;
		spell.effect = SkillEffect::Spell;
		expect(BattleResolver::status(battle.tactics_,actor,enemy,tag).chanceBp == 9550
			&& BattleResolver::status(battle.tactics_,actor,enemy,spell).chanceBp == 9850,
			"status resistance selects only the matching defense");
		auto separate = battle;
		separate.unit(3)->attributes.endurance = 0;
		separate.unit(3)->base.evasion = 100;
		bool found = false;
		for (int seed = 1; seed <= 50 && !found; ++seed)
		{
			auto trial = separate;
			trial.random_.seed(seed);
			const auto result = trial.execute(SkillCommand{1,3,"test_tagged"});
			found = result.ok && result.events.front().type == BattleEventType::Missed;
			if (found) expect(trial.unit(3)->statuses.contains("fixture") && trial.unit(1)->hp == 17,
				"an evasion does not cancel a separate status roll");
		}
		expect(found, "sample at least one evasion");
		rules->traits = BattleTraits::parse(nlohmann::json::parse(R"({
			"version":1,"definitions":{"bonus":{"trigger":"passive","effect":{"criticalDamage":90,"basicRange":1,"magic":2,"evasion":6}},
			"regen":{"trigger":"turnStart","effect":{"hpPercent":5,"mpPercent":2}}},
			"races":{"fixture":"regen"},"characters":{"test_actor_1":{"personal":"bonus","race":"fixture"}}})"));
		rules->traits.percentRecovery = true;
		rules->traits.equip(actor,{});
		expect(forecast().criticalDamage == 14, "critical damage multiplier capped at 200 percent");
		enemy.cell = {1,1};
		battle.rebuildOccupancy();
		expect(BattleTargeting::inAttackRange(actor.cell,enemy.cell,basic,actor)
			&& !BattleTargeting::inAttackRange(enemy.cell,actor.cell,basic,enemy), "per-user basic attack range");
		actor.defending = true;
		expect(BattleResolver::forecast(battle.board_,battle.tactics_,enemy,actor,basic).counterBp == 10000,
			"basic range bonus also extends reactions");
		actor.mpRegen=99;
		actor.base.maxHp=41;
		actor.base.maxMp=51;
		expect(rules->traits.recovery(actor,false).amount()==3 && rules->traits.recovery(actor,true).amount()==2,
			"independent health and mana rates, rounded up once");
		actor.attributes.heart=3;
		actor.attributes.willpower=99;
		actor.base.magic=10;
		applyEquipment(actor.base,{{"magic",1}});
		actor.statuses["boost"].modifiers[BattleStat::Magic].flat=1;
		ally.hp=1;
		ally.base.maxHp=80;
		SkillDefinition heal{"heal", PrimaryStat::None, 0, 1, SkillTarget::Ally, SkillEffect::Heal, 6};
		expect(BattleResolver::healing(battle.tactics_,actor,ally,heal)==20, "healing uses final magic, not energy");
		heal.usesHeart=true;
		expect(BattleResolver::healing(battle.tactics_,actor,ally,heal)==26, "star healing adds two per heart");
		spell.statusTag.clear();
		spell.usesHeart=true;
		expect(BattleResolver::forecast(battle.board_,battle.tactics_,actor,enemy,spell).damage==20,
			"star attacks add two per heart");
	}
	// Keep rule fixtures independent of the current campaign pack.
	{
		auto rules = std::make_shared<BattleRules>();
		BattleStats base;
		base.maxHp = 13;
		base.maxMp = 3;
		base.attack = 0;
		base.defense = 1;
		base.magic = 2;
		const auto stats = rules->derive(base, {6, 14, 9, 8, 10, 9, 0});
		expect(stats.maxHp == 40 && stats.maxMp == 12 && stats.attack == 6 && stats.magic == 12
			&& stats.defense == 3 && stats.resistance == 3, "stat conversion");
		auto battle = makeTestBattle();
		battle.tactics_ = teams;
		battle.tactics_.rules = rules;
		auto& actor = *battle.unit(1);
		auto& foe = *battle.unit(3);
		foe.cell = {2, 3};
		foe.hp = 10;
		foe.base.defense = 1;
		foe.attributes.agility = 7;
		battle.rebuildOccupancy();
		battle.beginBattle();
		const auto& melee = *findSkillDefinition(actor.base.basicAttack);
		const auto preview = [&] { return BattleResolver::forecast(battle.board_, battle.tactics_, actor, foe, melee); };
		const auto before = battle.random_;
		const auto normal = preview();
		expect(normal.hitBp == 9300 && normal.criticalRateBp == 500 && normal.killBp == 465 && normal.counterBp == 8835,
			"hit/critical branches include survival");
		foe.defending = true;
		expect(preview().damage == 4 && preview().criticalDamage == 6, "guard rounds after critical");
		auto& target = rules->characters[foe.actorDefinitionId];
		target.evasion = 100;
		target.criticalResistance = 50;
		expect(preview().hitBp == 5000 && preview().criticalRateBp == 0, "lower chance limits");
		target.evasion = -100;
		target.criticalResistance = -100;
		expect(preview().hitBp == 10000 && preview().criticalRateBp == 4000, "upper chance limits");
		target.physicalImmune = true;
		expect(preview().damage == 0 && preview().counterBp == 0 && preview().immune, "immune before damage floor");
		target = {};
		foe.defending = false;
		expect(!battle.execute(AttackCommand{1, 4}).ok && battle.random_ == before, "preview and rejection preserve rolls");
		// Replay actual commands across deterministic seeds, including misses and lethal critical hits.
		int missed = 0, critical = 0;
		for (unsigned seed = 1; seed <= 2000; ++seed)
		{
			auto trial = battle;
			trial.random_.seed(seed);
			auto replay = trial;
			const auto result = trial.execute(AttackCommand{1, 3});
			expect(result.ok && replay.execute(AttackCommand{1, 3}).ok && replay.random_ == trial.random_
				&& replay.unit(3)->hp == trial.unit(3)->hp, "reproducible random action");
			const auto hp = trial.unit(3)->hp;
			if (hp == 10) ++missed;
			else if (!hp) ++critical;
			else expect(hp == 3, "normal strike");
			expect(trial.unit(1)->hp == (hp == 3 ? 17 : 20), "counter on surviving hit only");
		}
		expect(missed > 75 && missed < 210 && critical > 45 && critical < 155, "seeded outcome frequencies");
		actor.hp = 1;
		battle.tactics_.training = TrainingRoll::Hit;
		expect(battle.execute(AttackCommand{1, 3}).ok && actor.hp == 0 && !battle.board_.occupant(actor.cell),
			"counter can defeat caster");
	}
	{
		auto battle = makeTestBattle();
		auto rules = std::make_shared<BattleRules>();
		battle.tactics_ = teams;
		battle.tactics_.rules = rules;
		auto& actor = *battle.unit(1);
		actor.skills = {"test_area"};
		actor.mp = actor.base.maxMp = 10;
		auto& first = *battle.unit(3);
		auto& second = *battle.unit(4);
		first.cell = {2, 3};
		second.cell = {2, 4};
		first.exposed = 1;
		first.defending = true;
		actor.attackBonus = 1;
		auto area = rules->skill(*findSkillDefinition("test_area"));
		area.alwaysHit = false;
		rules->skills["test_area"] = area;
		rules->hit.minimum = 0;
		rules->hit.base = 100;
		first.attributes.agility = 200;
		battle.rebuildOccupancy();
		battle.beginBattle();
		const auto result = battle.execute(SkillCommand{1, 3, "test_area"});
		expect(result.ok && first.hp == 14 && first.exposed && first.defending && second.hp == 9
			&& !actor.attackBonus && actor.mp == 7, "independent area outcomes, one cost, defense retained on miss");
	}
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
		const auto six = nlohmann::json::array({"test_strike","test_cover","test_bow","test_area","test_extra","test_spell"});
		const auto legacy = readSkillLoadout({{"skills", six}}, "legacy");
		expect(legacy.learned.size() == 6 && legacy.equipped.size() == 5, "legacy overflow preserved as reserve");
		const auto loadout = readSkillLoadout({{"learnedSkills",six},{"equippedSkills",{"test_area","test_bow"}}}, "fixture");
		auto example = members.front();
		example.skills = loadout.learned;
		example.equippedSkills = loadout.equipped;
		ally.profile = profileFrom(example);
		auto limited = makeEncounter({ally}, {enemy}, partyTestMap(), 1);
		limited.beginBattle();
		example.equippedSkills.clear();
		expect(limited.unit(1)->skills == loadout.equipped && !limited.usableSkill(1,"test_spell")
			&& limited.usableSkill(1,"test_area") && limited.usableSkill(1,"test_melee"), "frozen loadout, reserves unavailable, basic attack retained");
		for (const auto& invalid : {six, nlohmann::json::array({"test_area","test_area"}), nlohmann::json::array({"test_melee"})})
		{
			bool rejected = false;
			try { readSkillLoadout({{"learnedSkills",six},{"equippedSkills",invalid}}, "fixture"); }
			catch (const std::exception&) { rejected = true; }
			expect(rejected, "invalid equipped skills rejected");
		}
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
