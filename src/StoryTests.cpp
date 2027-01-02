#include "Game.hpp"
#include "field/FieldView.hpp"
#include "render/FacingResolve.hpp"
#include "battle/BattleResolver.hpp"
#include "battle/BattleRules.hpp"
#include "battle/BattleSkills.hpp"
#include "util/Log.hpp"
#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <cmath>
#include <fstream>
#include <process.h>
#include <set>
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <SFML/OpenGL.hpp>
#include <psapi.h>
#pragma comment(lib, "opengl32.lib")
#pragma comment(lib, "psapi.lib")

namespace maptool
{
// Fixed combat inputs belong to this test alone. Use real character art for presentation.
void Game::testBattleRules(const std::string& lead, const std::string& opponent)
{
	const BattleStats allies{ 20, 0, 8, 2, 0, 0, 5, 4, 0, "test_melee" };
	const BattleStats enemies{ 14, 0, 5, 1, 0, 0, 3, 3, 0, "test_melee" };
	SkillDefinition forwardSpell{ "test_forward", PrimaryStat::Intelligence, 3, 4,
		SkillTarget::Enemy, SkillEffect::Spell, 3, true, {AttackMode::Projectile, .3f, .53f} };
	forwardSpell.launchFromNextCell = true;
	const std::vector<SkillDefinition> skills{
		forwardSpell,
		{ "test_melee", PrimaryStat::None, 0, 1 },
		{ "test_bow", PrimaryStat::None, 0, 3, SkillTarget::Enemy, SkillEffect::Strike, 0, false },
		{ "test_strike", PrimaryStat::Strength, 4, 1 },
		{ "test_extra", PrimaryStat::Strength, 2, 1 },
		{ "test_cover", PrimaryStat::None, 3, 1, SkillTarget::Ally, SkillEffect::Cover },
		{ "test_spell", PrimaryStat::Intelligence, 3, 3, SkillTarget::Enemy, SkillEffect::Spell, 3, false },
		{ "test_cleanse", PrimaryStat::None, 1, 3, SkillTarget::Friendly, SkillEffect::Cleanse },
		{ "test_dispel", PrimaryStat::None, 1, 3, SkillTarget::Enemy, SkillEffect::Dispel },
		{ "test_buff", PrimaryStat::None, 0, 2, SkillTarget::Friendly, SkillEffect::Buff, 0, true,
			{ AttackMode::Instant, 0.f }, false, 0, "boost" },
		{ "test_debuff", PrimaryStat::None, 0, 2, SkillTarget::Enemy, SkillEffect::Debuff, 0, true,
			{ AttackMode::Instant, 0.f }, false, 0, "penalty" },
		{ "test_shield", PrimaryStat::None, 0, 2, SkillTarget::Friendly, SkillEffect::Shield, 3, true, {}, true },
		{ "test_tagged", PrimaryStat::None, 0, 2, SkillTarget::Enemy, SkillEffect::Strike, 0, true,
			{}, false, 0, "fixture" },
		{ "test_status", PrimaryStat::None, 0, 2, SkillTarget::Enemy, SkillEffect::Status, 0, true,
			{ AttackMode::Instant, 0.f }, false, 0, "fixture" },
		{ "test_area", PrimaryStat::None, 3, 2, SkillTarget::Enemy, SkillEffect::Spell, 4, true,
			{ AttackMode::Instant, 0.f }, false, 1 }
	};
	const auto levels = [](const nlohmann::json& level) {
		return nlohmann::json{{"caster", {{"skillLevels", {{"test_spell", level}}}, {"retiredSkills", {"test_area"}}}}};
	};
	for (const auto& invalid : nlohmann::json::array({0, 6, 1.5, "5"}))
	{
		try { withTestCombat(allies, enemies, skills, levels(invalid), [] {}); }
		catch (const std::runtime_error& e)
		{
			if (std::string_view(e.what()).find("characters.caster.skillLevels.test_spell") == std::string_view::npos) throw;
			continue;
		}
		fail("invalid skill level accepted");
	}
	withTestCombat(allies, enemies, skills, levels(5), [&] {
		const std::vector<std::string> remaining{"test_spell", "test_bow"};
		if (restoreEquippedSkills("caster", remaining, {"test_spell","test_area","test_bow"}) != remaining ||
			!restoreEquippedSkills("caster", remaining, {"test_area"}).empty() ||
			restoreEquippedSkills("caster", {"test_area"}, {"test_area"}).empty())
			fail("retired skill migration changed the remaining loadout");
		bool rejected = false;
		try { restoreEquippedSkills("other", remaining, {"test_area"}); }
		catch (const std::runtime_error&) { rejected = true; }
		if (!rejected) fail("skill retirement must be actor specific");
		const auto spell = skillLevelFor("caster", "test_spell");
		if (spell.current != 5 || spell.maximum != 5 || skillLevelFor("caster", "test_area").current != 1
			|| skillLevelFor("other", "test_spell").current != 1 || findSkillDefinition("test_spell")->power != 3)
			fail("skill levels must be independent of other actors, other skills and power");
		menu_.runStatusSelfTest();
		BattleSession::runSelfTests();
		Log::info("battle self-tests passed");
		battle_.runAnimationSelfTests(lead, opponent);
	});
	GrowthRules sample;
	sample.monsterExp = {{"foe",{2,85}}, {"boss",{2,85,true}}, {"none",{2,0}}};
	sample.levelGap = {{2,{90}}, {3,{75}}, {4,{55}}, {5,{35}}, {6,{20}}, {7,{10}}, {10,{100,1}}};
	const int expectedByLevel[] = {85,85,85,77,64,47,30,17,9,9,9,1,1};
	int level = 1;
	for (int expected : expectedByLevel)
		if (sample.experienceForMonster("foe",level++) != expected) fail("incorrect level gap reward");
	if (sample.experienceForMonster("foe",50) != 1 || sample.experienceForMonster("boss",50) != 85
		|| sample.experienceForMonster("none",50) || sample.experienceForMonster("unknown",50))
		fail("incorrect fixed EXP or exemption");
	Log::info("monster level gap reward tests passed");
	const auto& growth = growthRules();
	if (const int first = growth.requiredExperience(1))
	{
		CharacterGrowth split;
		split.gainExperience(first - 1);
		if (split.level != 1 || split.sp || split.exp != first - 1) fail("premature level up");
		split.gainExperience(1);
		if (split.level != 2 || split.sp != growth.pointsPerLevel || split.earnedStatPoints != growth.statPointsPerLevel || split.exp) fail("exact EXP threshold");
		if (const int second = growth.requiredExperience(2))
		{
			const int extra = std::max(0, growth.requiredExperience(3) - 1);
			CharacterGrowth burst;
			burst.gainExperience(std::int64_t(first) + second + extra);
			split.gainExperience(std::int64_t(second) + extra);
			if (split != burst || burst.level != 3 || burst.exp != extra || burst.sp != 2*growth.pointsPerLevel
				|| burst.earnedStatPoints != 2*growth.statPointsPerLevel)
				fail("multiple level ups or EXP carry");
		}
		split.gainExperience(INT64_MAX);
		const auto capped = split;
		split.gainExperience(INT64_MAX);
		if (split != capped || split.level != growth.levelCap || split.exp || split.sp != (split.level-1)*growth.pointsPerLevel
			|| split.earnedStatPoints != (split.level-1)*growth.statPointsPerLevel)
			fail("EXP above level cap");
		Log::info("EXP threshold, carry, multiple levels and level cap tests passed");
	}
}

// Drive the real selection, movement, animation, AI, result and exit paths.
std::map<std::string, int> BattleScene::playTestEncounter(const sf::RenderWindow& window, const UiResources& ui,
	bool expectDefeat, const std::string& preferSkill,
	const std::function<void(OpeningCue)>& show,
	const std::function<void(const std::string&)>& preview)
{
	auto& session = controller_.session();
	KeyManager keys;
	if (controller_.entryRemaining() > 0.f)
	{
		controller_.update(controller_.entryRemaining() * .65f, keys);
		preview("battle_enter");
		controller_.update(controller_.entryRemaining(), keys);
		if (controller_.inputState() == BattleInputState::Animating) fail("battle entry did not finish");
	}
	preview("opening");
	// Capture one real defeat per encounter, including battles where the first spell is nonlethal.
	bool capturedDissolve = false, capturedDefeat = false;
	std::set<BattleUnitId> falling, fallen;
	std::size_t captureMotion = 0;
	getenv_s(&captureMotion, nullptr, 0, "MAP_TOOL_CAPTURE_MOTION");
	int motionFrame = 0;
	const auto finishAction = [&] {
		// Follow the deliberate loss through lethal contact and the session handoff.
		if (expectDefeat)
		{
			while (controller_.inputState() == BattleInputState::Animating)
			{
				if (captureMotion) preview("knockout_" + std::to_string(1000 + motionFrame++));
				controller_.update(.04f, keys);
				for (const auto& v : controller_.presentation().visuals())
				{
					const auto& ally = *session.unit(v.unitId);
					if (ally.team != Team::Player || v.hp > 0) continue;
					const auto* clip = assets_.findAnimation(ally.actorDefinitionId, "collapse", resolveLogicalFacing(v.direction).key);
					if (!clip || clip->loop || clip->frames < 2 || clip->fps <= 0.f) continue;
					if (!v.visible || v.pose != "collapse" || v.alpha != 255.f || v.defeatProgress >= 0.f)
						fail("defeated ally missing collapse " + ally.actorDefinitionId);
					const int frame = animationFrame(*clip, v.elapsed);
					if (ally.turnState == UnitTurnState::Defeated)
					{
						if (frame != clip->frames - 1) fail("fallen ally did not hold the final frame");
						if (fallen.insert(v.unitId).second) preview("fallen_" + std::to_string(v.unitId));
					}
					else if (frame >= clip->frames / 2 && falling.insert(v.unitId).second)
						preview("falling_" + std::to_string(v.unitId));
				}
			}
		}
		else if (!capturedDefeat && enemyDefeatEffect())
		{
			const float step = std::min(1.f / 60.f, enemyDefeatEffect()->duration / 20.f);
			while (controller_.inputState() == BattleInputState::Animating && !capturedDefeat)
			{
				controller_.update(step, keys);
				for (const auto& v : controller_.presentation().visuals())
				{
					if (!v.visible || v.defeatProgress < 0.f) continue;
					if (session.unit(v.unitId)->team != Team::Enemy || v.hp != 0)
						fail("dissolve applied to a living unit or ally");
					if (!capturedDissolve && v.defeatProgress >= .16f)
					{
						preview("dissolve");
						capturedDissolve = true;
					}
					if (v.defeatProgress >= .42f)
					{
						preview("defeat");
						capturedDefeat = true;
						break;
					}
				}
			}
		}
		if (controller_.inputState() == BattleInputState::Animating) controller_.update(10.f, keys);
	};
	if (expectDefeat)
		for (const auto& unit : session.units())
			// This route tests defeat/retry. Keep the 1 HP fixture at 1 even after turn recovery.
			if (unit.team == Team::Player) session.unit(unit.id)->hp = session.unit(unit.id)->base.maxHp = 1;
	const auto opening = controller_.opening();
	const bool guided = !opening.skill.empty();
	// A story battle can share the field terrain without being an NPC contact.
	const bool contact = fieldOrigin() && !encounterEnemyInstanceIds().empty();
	std::map<std::string, int> stats{ {"guidedOpening", guided}, {"heals", 0}, {"preferredCasts", 0},
		{"survivors", 0}, {"partyHp", 0} };
	// The optional field encounters run on a disposable save branch. Exercise stationary use by keyboard.
	if (contact && !expectDefeat && !guided && controller_.inputState()==BattleInputState::FreeCursor)
	{
		const auto& items = session.supplies();
		const auto hp = std::find_if(items.begin(),items.end(),[](const auto& row){ return row.item.stat=="hp"; });
		const auto id = session.activeId();
		auto* actor = session.unit(id);
		if (hp!=items.end() && actor && actor->base.maxHp>1)
		{
			const auto index = static_cast<std::size_t>(hp-items.begin());
			const int remaining = hp->count-1;
			actor->hp = std::max(1,actor->base.maxHp-7);
			controller_.update(0.f,keys); // Sync the HUD with the injected damage before taking input.
			const int amount = hp->recovery(*actor,*actor);
			const int after = actor->hp+amount;
			const auto origin = actor->cell;
			clickCell(origin,true);
			const auto press = [&](KeyAction key) {
				keys.reset();
				keys.handle(sf::Event::KeyPressed{keys.binding(key)});
				controller_.update(.01f,keys);
				keys.reset();
			};
			press(KeyAction::Inventory);
			if (controller_.inputState()!=BattleInputState::ChoosingItem) fail("missing field battle supplies");
			for (std::size_t n=0; n<items.size() && controller_.choiceIndex()!=index; ++n)
				press(controller_.choiceIndex()>index ? KeyAction::MoveUp : KeyAction::MoveDown);
			if (controller_.choiceIndex()!=index) fail("cannot navigate battle item list");
			const auto* before = controller_.presentation().visual(id);
			if (!before || before->hp!=actor->hp) fail("item preview and HP gauge disagree");
			preview("items");
			press(KeyAction::Interact);
			if (!controller_.targetingItem() || controller_.targetUnit()!=actor) fail("missing self item target");
			preview("item_self");
			press(KeyAction::Interact);
			controller_.update(.2f,keys);
			const auto* visual = controller_.presentation().visual(id);
			if (!visual || visual->hitLabel!=HitLabel::ItemHp || visual->hp!=after || visual->popup!=amount)
				fail("wrong field battle HP recovery preview");
			preview("item_hp");
			finishAction();
			actor = session.unit(id);
			if (actor->hp!=after || actor->cell!=origin || actor->turnState!=UnitTurnState::Acted
				|| session.supplies()[index].count!=remaining || actor->defending || session.undoMove())
				fail("stationary item did not spend one action and one supply");
			stats["itemUses"] = 1;
		}
	}
	// Cover the same spell animation and hit tests when the player chooses it freely.
	const auto& firstSkill = guided ? opening.skill : preferSkill;
	const auto* firstSpell = firstSkill.empty() ? nullptr : findSkillDefinition(firstSkill);
	if (guided || (!expectDefeat && firstSpell && firstSpell->effect == SkillEffect::Spell
		&& controller_.inputState() == BattleInputState::FreeCursor && !session.skillTargets(session.activeId(), firstSkill).empty()))
	{
		const auto id = session.activeId();
		const auto actor = *session.unit(id);
		if (!guided) clickCell(actor.cell, true);
		const auto targets = session.skillTargets(id, firstSkill);
		if (guided && controller_.actionAvailable(BattleMenuAction::Item)) fail("item bypassed required opening cast");
		if (targets.empty() || controller_.actionAvailable(BattleMenuAction::Defend) == guided
			|| controller_.canCancelCommand() == guided || (guided && (!controller_.moveTiles().reachable.empty()
				|| controller_.actionAvailable(BattleMenuAction::Attack))))
			fail("wrong command restrictions on first turn");
		const auto target = *session.unit(targets.front());
		const auto slot = std::find(actor.skills.begin(), actor.skills.end(), firstSkill) - actor.skills.begin();
		const auto choose = [&] {
			controller_.selectCommand(BattleMenuAction::Skill);
			preview("skills");
			controller_.selectSkill(static_cast<std::size_t>(slot));
			if (controller_.inputState() != BattleInputState::ChoosingTarget) fail("cannot select opening skill");
		};
		choose();
		preview("target");
		clickCell(std::nullopt, false);
		if (session.unit(id)->skills != actor.skills || session.unit(id)->mp != actor.mp)
			fail("cancel changed opening skill");
		choose();
		// Sample the visible sprite, including pixels above the ground diamond.
		const BattleViewMetrics metrics;
		const auto foot = BattleProjection(metrics).project(float(target.cell.x), float(target.cell.y),
			float(session.board().at(target.cell).elevation));
		const sf::Vector2f origin{ 37.f, 51.f };
		std::optional<sf::Vector2f> pixel;
		for (int y = assets_.sheet().frameHeight; y >= 0 && !pixel; y -= 2)
			for (int x = -assets_.sheet().frameWidth / 2; x < assets_.sheet().frameWidth / 2; x += 2)
			{
				const sf::Vector2f local{ foot.x + x, foot.y - y };
				if (renderer_.unitAt(controller_, local) != target.cell) continue;
				pixel = local + origin;
				break;
			}
		if (!pixel || cellAt(*pixel, origin, metrics) != target.cell) fail("cannot click opening target sprite");
		pressPrimary(*pixel, cellAt(*pixel, origin, metrics));
		releasePrimary();
		const auto& skill = *findSkillDefinition(opening.replacement.empty() ? firstSkill : opening.replacement);
		if (takeOpeningCue() != (guided ? OpeningCue::Cast : OpeningCue::None) || session.unit(id)->skills.at(slot) != skill.id)
			fail("wrong opening skill at cast");
		if (guided) show(OpeningCue::Cast);
		else ++stats["preferredCasts"];
		const auto& playback = controller_.presentation().effect();
		const auto& motion = skill.motion;
		const auto checkPhase = [&](EffectPhase phase, float delta, const char* name) {
			controller_.update(delta, keys);
			if (!playback || playback->motion.visual != motion.visual || playback->source != id
				|| playback->target != target.id || playback->phase != phase
				|| playback->progress < 0.f || playback->progress > 1.f) fail("wrong opening effect phase");
			const auto& caster = *controller_.presentation().visual(id);
			if (phase == EffectPhase::Cast && skill.effect == SkillEffect::Spell &&
				assets_.findAnimation(actor.actorDefinitionId, "battle_cast", caster.direction) &&
				(caster.pose != "battle_cast" || caster.offsetX || caster.offsetY || caster.dashing))
				fail("opening spell must cast in place");
			preview(name);
		};
		if (motion.visual && motion.cast >= 0.f)
		{
			if (const float delay = controller_.presentation().castLead(); delay > 0.f)
			{
				controller_.update(delay * .5f, keys);
				if (playback || controller_.presentation().visual(id)->pose != "battle_cast") fail("opening cast preparation");
				preview("prepare");
				controller_.update(delay * .5f, keys);
			}
			if (motion.cast > 0.f) checkPhase(EffectPhase::Cast, motion.cast * .7f, "charge");
			const float toLaunch = motion.cast * .3f;
			if (motion.mode == AttackMode::Projectile)
			{
				checkPhase(EffectPhase::Flight, toLaunch + motion.travel * .68f, "flight");
				if (controller_.presentation().visual(target.id)->hp != target.hp) fail("damage before impact");
				show(OpeningCue::None);
			}
			const float toImpact = motion.mode == AttackMode::Projectile ? motion.travel * .32f : toLaunch;
			checkPhase(EffectPhase::Impact, toImpact + motion.visual->duration * .21f, "impact");
			checkPhase(EffectPhase::Impact, motion.visual->duration * .45f, "aftermath");
		}
		finishAction();
		if (playback) fail("effect remaining after attack");
		if (takeOpeningCue() != (guided ? OpeningCue::AfterCast : OpeningCue::None) || session.unit(id)->mp != actor.mp - skill.cost
			|| session.unit(target.id)->hp != std::max(0, target.hp - BattleResolver::forecast(session.board(), session.tactics(), actor, target, skill).damage))
			fail("opening spell damage or cost mismatch");
		if (guided) show(OpeningCue::AfterCast);
		stats["openingTargets"] = static_cast<int>(targets.size());
		stats["openingDamage"] = target.hp - session.unit(target.id)->hp;
		stats["openingCost"] = actor.mp - session.unit(id)->mp;
		stats["openingKO"] = session.unit(target.id)->hp == 0;
	}
	bool testedMove = false;
	bool testedStrike = false;
	bool testedSwitch = false;
	bool healed = false;
	for (int i = 0; i < 600 && active(); ++i)
	{
		const auto state = controller_.inputState();
		if (state == BattleInputState::BattleEnded)
		{
			const auto layout = renderer_.hudLayout(controller_, ui);
			sf::View view(ui.canvas * .5f, ui.canvas);
			view.setViewport(FieldViewTransform::fitViewport(window.getSize(), ui.canvas));
			const auto button = window.mapCoordsToPixel(layout.returnButton.getCenter(), view);
			const auto outside = window.mapCoordsToPixel({ 8.f, 8.f }, view);
			const auto click = [&](sf::Vector2i from, sf::Vector2i to) {
				if (!handleHudEvent(sf::Event::MouseButtonPressed{sf::Mouse::Button::Left, from}, window, ui)
					|| !handleHudEvent(sf::Event::MouseButtonReleased{sf::Mouse::Button::Left, to}, window, ui))
					fail("result click reached battlefield");
			};
			const auto checkMisses = [&] {
				const auto time = controller_.rewardTime();
				click(outside, outside);
				click(button, outside);
				click(outside, button);
				const auto panel = window.mapCoordsToPixel((layout.result.size.x > 0.f ? layout.result : layout.phase).getCenter(), view);
				click(panel, panel);
				clickCell(std::nullopt, true);
				clickCell(std::nullopt, false);
				keys.handle(sf::Event::KeyPressed{keys.binding(KeyAction::Cancel)});
				controller_.update(0.f, keys);
				keys.reset();
				if (!active() || controller_.rewardTime() != time) fail("unintended result confirmation");
			};
			if (!expectDefeat)
			{
				if (!session.living(Team::Player))
					fail("party defeated in round " + std::to_string(session.round()) + " on " + session.mapId());
				for (const auto& visual : controller_.presentation().visuals())
					if (visual.visible && session.unit(visual.unitId)->team == Team::Enemy)
						fail("enemy still visible on victory screen " + session.mapId());
				if (!controller_.rewards().empty())
				{
					const auto initialLoot = controller_.victoryLoot();
					float duration = 0.f;
					for (const auto& reward : controller_.rewards())
					{
						const auto& member = *session.unit(reward.unit);
						auto expected = member.growth;
						expected.gainExperience(growthRules().victoryExperience(session.defeatedEnemies(),expected.level));
						const auto start = reward.at(0.f), last = reward.at(60.f);
						if (start.earned || start.exp!=member.growth.exp || last.level!=expected.level || last.exp!=expected.exp
							|| last.earned!=expected.totalExperience()-member.growth.totalExperience()) fail("incorrect EXP result");
						if (!stats.contains("minLevel")) stats["minLevel"] = last.level;
						stats["minLevel"] = std::min(stats["minLevel"], last.level);
						stats["maxLevel"] = std::max(stats["maxLevel"], last.level);
						std::int64_t prior = 0;
						for (int frame=1;frame<=120;++frame)
						{
							const auto now = reward.at(reward.duration*frame/120.f);
							if (now.earned<prior || now.earned>last.earned) fail("EXP counter went backwards");
							prior = now.earned;
						}
						duration = std::max(duration,reward.duration);
					}
					stats["expCountMs"] = static_cast<int>(std::lround(duration * 1000.f));
					if (controller_.countingRewards())
					{
						std::size_t capture = 0;
						getenv_s(&capture,nullptr,0,"MAP_TOOL_CAPTURE_REWARDS");
						if (capture && !contact)
						{
							// Optional deterministic animation frames without changing the real-time clock.
							for (int frame=0; frame<=48; ++frame)
							{
								if (frame>0) controller_.update(duration/48.f,keys);
								preview("reward_"+std::to_string(100+frame));
								if (frame==15) preview("victory_count");
								if (frame==26) preview("victory_level");
							}
						}
						else
						{
							controller_.update(duration*.32f,keys);
							preview("victory_count");
							controller_.update(duration*.23f,keys);
							preview("victory_level");
						}
						checkMisses();
						if (contact) click(button, button);
						else controller_.update(8.f,keys);
						if (!active() || controller_.countingRewards()) fail("victory confirmation skipped results");
					}
					if (controller_.victoryLoot()!=initialLoot) fail("loot changed while counting EXP");
				}
				preview("victory");
			}
			checkMisses();
			if (contact)
			{
				keys.handle(sf::Event::KeyPressed{keys.binding(KeyAction::Interact)});
				controller_.update(0.f, keys);
			}
			else click(button, button);
			if (active()) fail("result confirmation ignored");
			break;
		}
		if (state == BattleInputState::Animating || state == BattleInputState::EnemyThinking)
		{
			if (state == BattleInputState::Animating) finishAction();
			else controller_.update(10.f, keys);
			continue;
		}
		const auto id = session.activeId();
		const auto& actor = *session.unit(id);
		const auto heal = healed ? actor.skills.end() : std::find_if(actor.skills.begin(), actor.skills.end(), [&](const auto& skillId) {
			const auto* skill = findSkillDefinition(skillId);
			return skill && skill->effect == SkillEffect::Heal && !session.skillTargets(id, skillId).empty();
		});
		if (state == BattleInputState::FreeCursor || state == BattleInputState::UnitSelected)
		{
			if (!testedSwitch && session.tactics().teamTurns)
			{
				for (const auto& ally : session.units())
				{
					if (ally.team != Team::Player || ally.id == id || ally.turnState != UnitTurnState::Ready) continue;
					keys.reset();
					keys.handle(sf::Event::KeyPressed{ keys.binding(KeyAction::BattleCommandNext) });
					controller_.update(0.f, keys);
					keys.reset();
					if (session.activeId() == id) fail("cannot cycle allies");
					clickCell(ally.cell, true);
					if (controller_.selected() != ally.id) fail("cannot select alternate ally");
					clickCell(actor.cell, true);
					if (controller_.selected() != id) fail("cannot switch back to the first ally");
					clickCell(std::nullopt, false);
					testedSwitch = true;
					break;
				}
			}
			clickCell(actor.cell, true);
			if (!testedMove && session.tactics().teamTurns && controller_.moveTiles().reachable.size() > 1)
			{
				const auto origin = actor.cell;
				const auto direction = actor.direction;
				const auto& reach = controller_.moveTiles();
				auto dest = reach.reachable.back();
				// Prefer a path through an ally when the encounter offers one.
				for (auto it = reach.reachable.rbegin(); it != reach.reachable.rend(); ++it)
				{
					const auto path = BattlePathfinder::reconstructPath(reach, origin, *it, session.board().width());
					if (std::any_of(path.begin(), path.end(), [&](Cell tile) {
						return tile != origin && session.board().occupant(tile).has_value();
					}))
					{
						dest = *it;
						break;
					}
				}
				hoverCell(dest);
				preview("move");
				clickCell(dest, true);
				controller_.update(10.f, keys);
				if (session.unit(id)->cell != dest) fail("test move did not finish");
				preview("moved");
				controller_.selectCommand(BattleMenuAction::Defend);
				if (controller_.inputState() != BattleInputState::ChoosingFacing) fail("missing facing selection");
				keys.handle(sf::Event::KeyPressed{ keys.binding(KeyAction::MoveUp) });
				controller_.update(0.f, keys);
				keys.reset();
				if (controller_.facing() != Cell{ 0, -1 }) fail("keyboard facing selection");
				preview("facing");
				clickCell(std::nullopt, false);
				if (session.unit(id)->cell != dest) fail("cancel facing undid movement");
				clickCell(std::nullopt, false);
				if (session.unit(id)->cell != origin || session.unit(id)->direction != direction ||
					session.board().occupant(origin) != id || session.board().occupant(dest)) fail("cancel move lost origin");
				testedMove = true;
			}
		}
		else if (state == BattleInputState::ChoosingFacing) clickCell(actor.cell, true);
		else if (expectDefeat) controller_.selectCommand(BattleMenuAction::Defend);
		else if (heal != actor.skills.end())
		{
			const auto ally = *session.unit(session.skillTargets(id, *heal).front());
			const auto& skill = *findSkillDefinition(*heal);
			const int restored = BattleResolver::healing(session.tactics(), actor, ally, skill);
			const auto previousMp = actor.mp;
			controller_.selectCommand(BattleMenuAction::Skill);
			controller_.selectSkill(static_cast<std::size_t>(heal - actor.skills.begin()));
			clickCell(ally.cell, true);
			const auto& motion = skill.motion;
			if (motion.visual && motion.cast > 0.f)
			{
				controller_.update(controller_.presentation().castLead() + motion.cast * .7f, keys);
				const auto& view = controller_.presentation();
				const auto& caster = *view.visual(id);
				if (assets_.findAnimation(actor.actorDefinitionId, "battle_cast", caster.direction) &&
					(caster.pose != "battle_cast" || caster.offsetX || caster.offsetY || caster.dashing))
					fail("healing must cast in place");
				if (view.visual(ally.id)->hp != ally.hp || view.visual(ally.id)->hitLabel == HitLabel::Heal)
					fail("healing before impact");
				preview("heal_charge");
				controller_.update(motion.cast * .3f + motion.travel + motion.visual->duration * .38f, keys);
				const auto& healed = *view.visual(ally.id);
				if (!view.effect() || view.effect()->phase != EffectPhase::Impact || view.effect()->target != ally.id
					|| healed.hitLabel != HitLabel::Heal || healed.popup != restored || healed.hp != ally.hp + restored)
					fail("wrong healing target, effect or amount");
				preview("heal");
			}
			controller_.update(10.f, keys);
			if (session.unit(ally.id)->hp != ally.hp + restored || session.unit(id)->mp != previousMp - skill.cost)
				fail("healing skill did not restore HP");
			healed = true;
			++stats["heals"];
		}
		else if (const auto preferredTargets = !preferSkill.empty() && controller_.skillAvailable(preferSkill)
			? session.skillTargets(id, preferSkill) : std::vector<BattleUnitId>{}; !preferredTargets.empty())
		{
			const auto slot = std::find(actor.skills.begin(), actor.skills.end(), preferSkill);
			const auto* skill = session.usableSkill(id, preferSkill);
			if (!skill || slot == actor.skills.end()) fail("invalid test skill " + preferSkill);
			const int mp = actor.mp;
			const auto target = *session.unit(preferredTargets.front());
			controller_.selectCommand(BattleMenuAction::Skill);
			preview("preferred_skills");
			controller_.selectSkill(static_cast<std::size_t>(slot - actor.skills.begin()));
			clickCell(target.cell, true);
			if (controller_.inputState() != BattleInputState::Animating) fail("cannot cast " + preferSkill);
			const auto& motion = skill->motion;
			if (motion.mode == AttackMode::Instant && motion.visual && skill->effect == SkillEffect::Spell)
			{
				const auto& view = controller_.presentation();
				controller_.update(view.castLead() + motion.cast + motion.visual->duration * .46f, keys);
				if (!view.effect() || view.effect()->phase != EffectPhase::Impact || view.effect()->target != target.id)
					fail("missing instant spell impact " + preferSkill);
				preview("preferred_impact");
				finishAction();
				if (session.unit(id)->mp != mp - skill->cost || session.unit(target.id)->hp >= target.hp)
					fail("instant spell did not damage its target or spend its cost " + preferSkill);
			}
			++stats["preferredCasts"];
		}
		else if (auto targets = session.attackTargets(id); !targets.empty())
		{
			controller_.selectCommand(BattleMenuAction::Attack);
			if (!testedStrike)
			{
				preview("attack");
				testedStrike = true;
			}
			clickCell(session.unit(targets.front())->cell, true);
		}
		else
		{
			int best = INT_MAX;
			Cell destination = actor.cell;
			for (const auto& foe : session.units())
				if (foe.team == Team::Enemy && foe.hp > 0) best = std::min(best, manhattan(actor.cell, foe.cell));
			for (const auto cell : controller_.moveTiles().reachable)
				for (const auto& foe : session.units())
					if (foe.team == Team::Enemy && foe.hp > 0 && manhattan(cell, foe.cell) < best)
					{
						best = manhattan(cell, foe.cell);
						destination = cell;
					}
			if (destination == actor.cell) controller_.selectCommand(BattleMenuAction::Defend);
			else clickCell(destination, true);
		}
	}
	const auto expected = expectDefeat ? BattleController::Outcome::Defeat : BattleController::Outcome::Victory;
	if (active() || outcome() != expected) fail("unexpected story battle outcome on " + session.mapId());
	stats["rounds"] = session.round();
	for (const auto& unit : session.units())
		if (unit.team == Team::Player && unit.hp > 0)
		{
			++stats["survivors"];
			stats["partyHp"] += unit.hp;
		}
	return stats;
}

void FieldController::testSlopePicking() const
{
	const auto& map = maps_.current();
	if (map.slopes.empty()) return;
	const auto camera = currentCamera();
	for (int y = 0; y < map.height; ++y)
		for (int x = 0; x < map.width; ++x)
		{
			const Cell cell{x, y};
			const auto slope = map.slopeAt(cell);
			if (!slope) continue;
			// Sample the foot path near both edges, independently of the drawn mesh.
			for (float s : {-.45f, 0.f, .45f})
			{
				if ((s < 0 && !slope->back) || (s > 0 && !slope->front)) continue;
				const auto p = standingPoint(x + s * slope->axis.x, y + s * slope->axis.y);
				if (designToCell(view_.designFromWorld(p, camera), camera) != cell)
					fail("wrong incline hit on " + map.name + " at " + std::to_string(x) + "," + std::to_string(y));
			}
		}
}

void FieldController::testInteriorView()
{
	if (!interior_) return;
	const auto backdrop = interior_->backdrop;
	const auto previousZoom = cameraZoom();
	// Check the floor and room edges at native scale regardless of the user's zoom.
	setCameraZoom(1.f);
	if (view_.worldDrawScale() != 1.f) fail("room changed the 1x drawing scale");
	const auto size = sf::Vector2u(view_.designSize());
	const auto camera = currentCamera();
	const auto bounds = interior_->cameraBounds();
	const auto play = view_.playArea();
	const auto corner = view_.designFromWorld({ bounds.left, bounds.top }, camera);
	if ((bounds.width <= play.size.x && (corner.x < play.position.x || corner.x + bounds.width > play.position.x + play.size.x))
		|| (bounds.height <= play.size.y && (corner.y < play.position.y || corner.y + bounds.height > play.position.y + play.size.y)))
		fail("room artwork clipped at 1x " + backdrop);
	const auto& map = maps_.current();
	for (int y = 0; y < map.height; ++y)
		for (int x = 0; x < map.width; ++x)
		{
			const Cell cell{ x, y };
			const auto world = standingPoint(float(x), float(y));
			const auto center = view_.designFromWorld(world, camera);
			onMouseMove(sf::Vector2i(center), size);
			if (!pointer_) fail("missed room pointer " + backdrop);
			if (storyAt(*pointer_, cell)) continue;
			const auto hover = hoverTarget(camera);
			if (maps_.walkable(cell))
			{
				if (hover.tile != cell || hover.focus != HoverFocus::Walkable || hover.center != center)
					fail("wrong room floor focus " + backdrop + " at " + std::to_string(x) + "," + std::to_string(y)
						+ (hover.tile ? " selected " + std::to_string(hover.tile->x) + "," + std::to_string(hover.tile->y) : " outside"));
			}
			else if (hover.tile || hover.outline || hover.actor)
			{
				// A raised tread can be in front of a blocked cell on the back wall.
				if (!hover.tile || map.elevationAt(hover.tile->x, hover.tile->y) <= map.elevationAt(x, y))
					fail("focus on blocked room tile " + backdrop);
			}
		}
	onMouseMove({ 60, 60 }, size);
	const auto outside = hoverTarget(camera);
	if (outside.tile || outside.outline || outside.actor) fail("focus outside room");
	clearHover();

	adjustCameraZoomBySteps(-20);
	if (onMouseWheel(-1.f) || cameraZoom() != zoomPresets_.front()) fail("wheel below minimum");
	for (std::size_t i = 0; i < zoomPresets_.size(); ++i)
	{
		const float zoom = zoomPresets_[i];
		if (i && !onMouseWheel(1.f)) fail("wheel failed to zoom inside room");
		if (cameraZoom() != zoom || view_.worldDrawScale() != zoom) fail("room wheel zoom mismatch");
		setInterior({});
		if (cameraZoom() != zoom || view_.worldDrawScale() != zoom) fail("zoom changed on leaving a room");
		setInterior(backdrop);
		if (cameraZoom() != zoom || view_.worldDrawScale() != zoom) fail("zoom changed on entering a room");
	}
	if (onMouseWheel(1.f)) fail("wheel exceeded maximum");
	setInterior(backdrop);
	if (cameraZoom() != zoomPresets_.back()) fail("room zoom lost on refresh");
	const auto tile = service_.playerCell();
	const auto foot = standingPoint(float(tile.x), float(tile.y));
	const auto point = view_.designFromWorld(foot, currentCamera());
	onMouseMove(sf::Vector2i(point), size);
	if (!view_.playArea().contains(point)
		|| !pointer_ || designToCell(*pointer_, currentCamera()) != tile)
		fail("player not visible or selectable after room zoom");
	clearHover();
	for (std::size_t i = zoomPresets_.size() - 1; i > 0; --i)
	{
		onMouseWheel(-1.f);
		if (cameraZoom() != zoomPresets_[i - 1]) fail("wheel skipped a lower zoom preset");
	}
	setCameraZoom(previousZoom);
	if (view_.worldDrawScale() != previousZoom) fail("zoom selection did not apply inside room");
}

void FieldController::testClickFloor(Cell target, const StoryEvent* guard)
{
	const auto camera = currentCamera();
	const auto size = sf::Vector2u(view_.designSize());
	const auto center = view_.designFromWorld(standingPoint(float(target.x), float(target.y)), camera);
	const auto pixel = sf::Vector2i(center);
	onMouseMove(pixel, size);
	const auto hover = hoverTarget(camera);
	if (hover.tile != target || hover.focus != HoverFocus::Walkable || hover.center != center)
		fail("wrong walkable floor focus");
	onMousePress(sf::Mouse::Button::Left, pixel, size);
	clearHover();
	if (approaching_ != guard || clickPath_.empty() || (!guard && clickPath_.back() != target))
		fail("floor click did not select the expected path");
}

// Click visible characters and ground points without relying on a text label.
// Distant events still exercise pathfinding when the test camera cannot see them.
bool FieldController::testInteractionFocus(const StoryEvent& event)
{
	if (event.enterArea && std::find(markers_.begin(), markers_.end(), &event) != markers_.end())
		fail("automatic area exposed an interaction marker " + event.id);
	if (interior_ && event.door() && !event.stepOn)
	{
		const auto tile = event.point.tile;
		auto expected = view_.projection().project(float(tile.x), float(tile.y));
		if (!event.thresholdOffset) fail("missing house threshold alignment " + event.id);
		expected.x += event.thresholdOffset->x;
		expected.y += event.thresholdOffset->y;
		const auto camera = currentCamera();
		const auto center = view_.designFromWorld(expected, camera);
		// Both treads, the floor seam and the center must select the same exit.
		for (const auto sample : {Cell{-69, 62}, Cell{-45, 23}, Cell{-32, 16}, Cell{}})
		{
			const auto point = center + sf::Vector2f(float(sample.x), float(sample.y)) * view_.worldDrawScale();
			onMouseMove(sf::Vector2i(point), sf::Vector2u(view_.designSize()));
			const auto hover = hoverTarget(camera);
			if (!pointer_ || designToCell(*pointer_, camera) != tile || hover.tile != tile
				|| hover.center != center || hover.focus != HoverFocus::Interactable)
				fail("missed house threshold " + event.id);
		}
		for (const auto step : {Cell{-1, 0}, Cell{1, 0}, Cell{0, -1}})
		{
			const auto neighbor = tile + step;
			const auto adjacent = view_.projection().project(float(neighbor.x), float(neighbor.y));
			const auto point = view_.designFromWorld(adjacent, camera);
			if (designToCell(point, camera) != neighbor || storyAt(point, neighbor) == &event)
				fail("exit overlaps adjacent floor " + event.id);
		}
		// Moving a threshold must not leave an invisible second exit on the old grid.
		for (const auto edge : {Cell{-56, 0}, Cell{56, 0}, Cell{0, -28}, Cell{0, 28}})
		{
			const auto dx = edge.x - event.thresholdOffset->x;
			const auto dy = edge.y - event.thresholdOffset->y;
			if (std::abs(dx) + 2 * std::abs(dy) <= 64 || event.insideHitPolygon(float(dx), float(dy))) continue;
			const auto point = center + sf::Vector2f(float(dx), float(dy)) * view_.worldDrawScale();
			if (storyAt(point, designToCell(point, camera)) == &event)
				fail("stale house threshold " + event.id);
		}
		return true;
	}
	const auto* actor = storyActor(event);
	if (!event.focus && !actor) return false;
	auto center = storyFoot(event);
	if (event.focus)
	{
		const auto box = storyBounds(event);
		center = box.position + box.size * .5f;
	}
	else center.y -= 52.f * view_.worldDrawScale();
	if (!view_.playArea().contains(center)) return false;
	onMouseMove(sf::Vector2i(center), sf::Vector2u(view_.designSize()));
	const auto hover = hoverTarget(currentCamera());
	if (hover.tile || hover.outline != (event.focus ? &event : nullptr)
		|| hover.actor != (event.focus ? nullptr : actor))
		fail("wrong interaction outline " + event.id);
	return true;
}

void FieldController::testChestState(const StoryEvent& event, bool opened) const
{
	const bool marker = std::find(markers_.begin(), markers_.end(), &event) != markers_.end();
	const bool active = hotspotAt(storyBounds(event).getCenter()) == &event;
	if (openedChests_.contains(event.chest->instance) != opened || marker == opened || active == opened)
		fail("wrong chest sprite or interaction state " + event.id);
}

bool FieldController::testSignHover(const StoryEvent& event)
{
	if (!event.signHit) return false;
	clearHover();
	if (storySign(event)) fail("post label visible without a pointer " + event.id);
	const auto post = signBounds(event);
	const auto center = post.getCenter();
	if (!view_.playArea().contains(center)) return false;
	const auto size = sf::Vector2u(view_.designSize());
	onMouseMove(sf::Vector2i(center), size);
	const auto tooltip = storySign(event);
	if (!tooltip || tooltip->contains(center) || hotspotAt(center) != &event)
		fail("missing or misplaced post label " + event.id);
	onMouseMove(sf::Vector2i(tooltip->getCenter()), size);
	if (storySign(event)) fail("post label remained after leaving the sign " + event.id);
	onMouseMove(sf::Vector2i(center), size);
	return true;
}

bool FieldController::testApproachStory(const StoryEvent& event)
{
	if (event.signHit)
	{
		const auto center = signBounds(event).getCenter();
		if (view_.playArea().contains(center))
		{
			onMousePress(sf::Mouse::Button::Left, sf::Vector2i(center), sf::Vector2u(view_.designSize()));
			if (approaching_ != &event) fail("post did not select " + event.id);
			clearPlayerInput();
			clearHover();
			Log::info("post click passed " + event.id);
		}
	}
	if (const auto sign = storySign(event); !event.signHit && sign)
	{
		onMousePress(sf::Mouse::Button::Left,sf::Vector2i(sign->getCenter()),sf::Vector2u(view_.designSize()));
		if (approaching_ != &event) fail("sign did not select " + event.id);
		clearPlayerInput();
		clearHover();
		Log::info("clickable sign passed " + event.id);
	}
	if (event.stairs)
	{
		const auto& stairs = *event.stairs;
		const auto checkEndpoint = [&](Cell tile, Cell offset) {
			const auto center = view_.projection().project(float(tile.x), float(tile.y),
				float(maps_.current().elevationAt(tile.x, tile.y)));
			const auto actual = standingPoint(float(tile.x), float(tile.y));
			if (actual.x != center.x + offset.x || actual.y != center.y + offset.y)
				fail("misaligned stair endpoint " + event.id);
		};
		checkEndpoint(stairs.base, stairs.baseOffset);
		checkEndpoint(event.point.tile, stairs.topOffset);
		testClickFloor(event.point.tile);
		return true;
	}
	auto point = storyFoot(event);
	if (event.hit)
	{
		const auto box = storyBounds(event);
		point = box.position + box.size * .5f;
		if (event.door() && !event.hitPolygon.empty())
		{
			sf::Vector2f center{};
			for (const auto vertex : event.hitPolygon)
				center += sf::Vector2f(float(vertex.x), float(vertex.y));
			center /= float(event.hitPolygon.size());
			point = storyFoot(event) + center * view_.worldDrawScale();
			if (!event.insideHitPolygon(center.x, center.y)) fail("invalid door center " + event.id);
			// The corners of a sloping flight can be walkable floor inside its bounding box.
			for (const auto dx : { 1.f, box.size.x - 1.f })
				for (const auto dy : { 1.f, box.size.y - 1.f })
				{
					const auto corner = box.position + sf::Vector2f(dx, dy);
					const auto local = (corner - storyFoot(event)) / view_.worldDrawScale();
					if (!event.insideHitPolygon(local.x, local.y) && hotspotAt(corner) == &event)
						fail("door hit outside polygon " + event.id);
				}
		}
	}
	else if (!event.actor.empty()) point.y -= 52.f * view_.worldDrawScale();
	if (!view_.playArea().contains(point))
	{
		if (!event.boundary()) return approachStory(event);
		clearClickMove();
		clickPath_ = findClickPath(service_.playerCell(), event.point.tile);
		return !clickPath_.empty();
	}
	const auto size = sf::Vector2u(view_.designSize());
	if (interior_)
	{
		onMouseMove(sf::Vector2i(point), size);
		const auto hover = hoverTarget(currentCamera());
		if (!event.actor.empty() && !event.focus)
		{
			if (!hover.actor || hover.actor != storyActor(event) || hover.tile || hover.outline)
				fail("wrong actor focus " + event.id);
		}
		else if (event.door())
		{
			if (hover.tile != storyTile(event) || hover.center != storyFoot(event)
				|| hover.focus != HoverFocus::Interactable || hover.outline) fail("wrong interaction focus " + event.id);
		}
		else if (event.hit && (hover.outline != &event || hover.tile)) fail("wrong furniture focus " + event.id);
	}
	onMousePress(sf::Mouse::Button::Left, sf::Vector2i(point), size);
	clearHover();
	if (event.boundary())
		return maps_.loading() || (!clickPath_.empty() && clickPath_.back() == event.point.tile);
	return approaching_ == &event;
}

void FieldController::testPortraitLine(const StoryLine& line, const StoryState& state)
{
	showStory({line}, state);
	if (!dialogueOpen() || playingAction()) fail("missing portrait line: " + line.text);
	delivery_.reveal();
}

void FieldController::testStorySequence(KeyManager& keys)
{
	using Kind = StoryAction::Kind;
	StoryState state;
	auto& player = characters_.at(service_.player());
	const auto facing = player.direction;
	const auto tile = service_.playerCell();
	StoryLine wait, face, pose, conditional;
	wait.action.emplace().seconds = .25f;
	face.action.emplace().kind = Kind::Face;
	face.action->actor = "player";
	face.action->direction = facing == "left" ? "right" : "left";
	pose.action.emplace().kind = Kind::Pose;
	pose.action->actor = "player";
	pose.action->state = "idle";
	pose.action->seconds = .5f;
	conditional = wait;
	conditional.when = "not-yet";
	StoryLine message{ {}, "story.retry" };
	showStory({ face, wait, conditional, pose, message, wait }, state);
	if (!playingAction() || player.direction != face.action->direction) fail("initial facing/wait");
	keys.reset();
	keys.handle(sf::Event::KeyPressed{keys.binding(KeyAction::Interact)});
	onMousePress(sf::Mouse::Button::Left, {3, 3}, {800, 600});
	update(.375f, keys);
	if (!action_ || action_->step.kind != Kind::Pose || action_->elapsed != .125f)
		fail("automatic step input, condition or frame carry");
	keys.reset();
	update(1.f, keys);
	delivery_.reveal();
	if (!dialogueOpen() || playingAction() || dialogueLastLine_) fail("dialogue must wait for input");
	keys.handle(sf::Event::KeyPressed{keys.binding(KeyAction::Interact)});
	update(.01f, keys);
	if (!playingAction()) fail("trailing action skipped");
	keys.reset();
	update(.25f, keys);
	if (dialogueOpen() || service_.playerCell() != tile) fail("automatic close");
	showStory({wait}, state);
	update(.5f, keys);
	if (dialogueOpen()) fail("silent sequence did not end");
	StoryEvent choice;
	choice.options = { "yes", "no" };
	showStory({message, wait}, state, &choice);
	delivery_.reveal();
	if (!dialogueLastLine_) fail("choice lost behind trailing action");
	keys.handle(sf::Event::KeyPressed{keys.binding(KeyAction::MoveRight)});
	keys.handle(sf::Event::KeyPressed{keys.binding(KeyAction::Interact)});
	update(.01f, keys);
	keys.reset();
	if (!playingAction() || selectedOption() != 1) fail("choice skipped trailing action");
	update(.5f, keys);
	if (dialogueOpen() || selectedOption() != 1) fail("choice not retained after action");

	const float base = cameraZoom();
	const auto before = currentCamera();
	StoryLine focus, fade, restore;
	auto& shot = focus.action.emplace();
	shot.kind = Kind::Camera;
	shot.actor = "player";
	shot.offset = {14, -7};
	shot.seconds = .5f;
	shot.zoom = base == 2.f ? 1.5f : 2.f;
	auto& shade = fade.action.emplace();
	shade.kind = Kind::Screen;
	shade.color = {248, 180, 34, 180};
	shade.seconds = .5f;
	auto& back = restore.action.emplace();
	back.kind = Kind::Camera;
	back.seconds = .25f;
	StoryEvent staged;
	staged.atmosphere.emplace().count = 8;
	showStory({focus, fade, message, restore}, state, &staged);
	update(.25f, keys);
	if (cameraZoom() != base || view_.worldDrawScale() != (base + shot.zoom) * .5f || !shotCamera_)
		fail("camera change leaked into user zoom or missed midpoint");
	update(.5f, keys);
	if (screenColor_[3] != 90 || view_.worldDrawScale() != shot.zoom || !eventAtmosphere_)
		fail("screen fade midpoint or shot hold");
	update(.25f, keys);
	delivery_.reveal();
	if (playingAction() || !dialogueOpen_ || screenColor_ != shade.color) fail("missing shot hold during text");
	advanceDialogue();
	update(.25f, keys);
	const auto restored = [&] {
		const auto now = currentCamera();
		if (dialogueOpen_ || eventAtmosphere_ || shotCamera_ || screenColor_[3] || view_.worldDrawScale() != base
			|| now.centerX != before.centerX || now.centerY != before.centerY || service_.playerCell() != tile)
			fail("shot cleanup did not restore field");
	};
	restored();
	showStory({focus, fade, message}, state);
	update(.625f, keys);
	closeDialogue();
	restored();
	Log::info("camera, screen fade, event atmosphere and interrupted shot restoration passed");
	player.idle(facing);
	Log::info("story action order, input, timing and completion passed");
}

sf::Vector2i FieldMenu::testHitPoint(sf::RenderWindow& window, const std::string& id) const
{
	sf::View view(resources_.canvas * .5f, resources_.canvas);
	view.setViewport(FieldViewTransform::fitViewport(window.getSize(), resources_.canvas));
	if (rootMenu()) view = menuView(window.getSize());
	for (const auto& hit : hits(menuData()))
		if (hit.id == id) return window.mapCoordsToPixel(hit.rect.getCenter(), view);
	fail("missing menu action " + id);
}

void FieldMenu::testShopRows() const
{
	if (screen_ != UiScreen::Shop || !shop_.selling) fail("expected the sell tab");
	std::size_t n = 0;
	for (const auto& offer : shop_.event->shop->stock)
	{
		if (offer.sell == 0 || !bag_.spare(offer.item)) continue;
		if (n >= shop_.offers.size() || shop_.offers[n++] != &offer) fail("incorrect item on sell tab");
	}
	if (n != shop_.offers.size() || (n && shop_.index >= static_cast<int>(n)))
		fail("stale entry on sell tab");
	if (!n)
		for (const auto& hit : hits(menuData()))
			if (hit.id != "back" && hit.id != "shopBuy" && hit.id != "shopSell")
				fail("empty sell tab exposes a trade action");
}

void FieldMenu::testBagClick(sf::RenderWindow& window, const std::string& id)
{
	const auto point = testHitPoint(window,id);
	handleMouse(sf::Event::MouseButtonPressed{ sf::Mouse::Button::Left, point }, window.getSize());
	handleMouse(sf::Event::MouseButtonReleased{ sf::Mouse::Button::Left, point }, window.getSize());
}

void FieldMenu::testTraitOrder(sf::RenderWindow& window, const std::function<void(const std::string&)>& capture)
{
	const auto overview = [&] { return statusDetailLayout(pageRect(UiScreen::Status)); };
	const auto initial = overview();
	if (initial.traits.size()<2) return;
	const auto click = [&](const std::string& id) { testBagClick(window,id); };
	const auto trait = [](const EquippedTrait& slot) { return "trait:"+slot.id; };
	const auto first = trait(initial.traits[0]), second = trait(initial.traits[1]);
	const auto before = partyBattleUnit(*statusMember(),statusFlags_);
	const auto saved = statusMember()->traitOrder;
	const int member = listIndex_;
	const auto& firstId = initial.traits.front().id;
	party_[member].traitOrder = {"obsolete", initial.traits[1].id, initial.traits[1].id};
	const auto repaired = overview();
	if (repaired.traits.size()!=initial.traits.size() || trait(repaired.traits[0])!=second || trait(repaired.traits[1])!=first)
		fail("obsolete or repeated display entries changed trait ownership");
	party_[member].traitOrder = saved;

	click(first);
	if (pinnedHelp_!=first) fail("trait description was not pinned");
	click("traitEdit");
	if (!orderEdit_ || !overview().help.empty() || !overview().statButtons.empty()) fail("trait edit input leaked");
	activate("switchMember");
	activate("stab:1");
	if (member!=listIndex_ || !statusTabIs("stats")) fail("trait edit lost its owner");
	// Additional cards exist only in the uncommitted menu draft.
	auto& cards = orderEdit_->traits;
	if (const auto rules = battleTactics().rules)
		for (const auto& [id,def] : rules->traits.definitions)
		{
			if (cards.size()>=traitsPerPage+1) break;
			if (std::none_of(cards.begin(),cards.end(),[&](const auto& slot){ return slot.id==id; }))
				cards.push_back({id,"story"});
		}
	while (cards.size()<=traitsPerPage) cards.push_back({"test_extra_"+std::to_string(cards.size()),"story"});
	const auto last = trait(cards[traitsPerPage]);
	const auto full = overview();
	if (full.cards.size()!=traitsPerPage || full.cards[traitColumns].position.y<=full.cards[0].position.y ||
		full.cards[traitColumns].position.x!=full.cards[0].position.x || hitId(full.traitPrev.getCenter())=="traitPrev")
		fail("invalid first trait page");
	click("traitNext");
	const auto tail = overview();
	if (tail.firstTrait!=traitsPerPage || tail.cards.front()!=full.cards.front()) fail("trait page changed card geometry");
	click(last);
	capture("status_trait_last");
	click("traitPrev");
	if (orderEdit_->picked!=traitsPerPage) fail("selection lost between trait pages");
	capture("status_trait_position");
	click(first);
	if (trait(cards[0])!=last || trait(cards[1])!=first || trait(cards[2])!=second) fail("trait insertion must shift intermediate cards");
	click(last);
	click("traitNext");
	click(trait(cards[traitsPerPage]));
	if (trait(cards.front())!=first || trait(cards[traitsPerPage])!=last) fail("reverse trait insertion");
	click("traitCancel");
	if (orderEdit_ || traitPage_!=0 || takeTraitOrder() || statusMember()->traitOrder!=saved) fail("cancel changed trait order");

	KeyManager input;
	const auto pointer = testHitPoint(window,first);
	trackPointer(pointer,window.getSize());
	const auto press = [&](KeyAction action) {
		input.reset();
		input.handle(sf::Event::KeyPressed{input.binding(action)});
		updateOpen(input,.05f);
		trackPointer(pointer,window.getSize());
	};
	press(KeyAction::BattleCommandNext);
	press(KeyAction::MoveUp);
	press(KeyAction::Interact);
	if (!orderEdit_ || orderEdit_->cursor!=0) fail("keyboard did not focus the first trait");
	press(KeyAction::MoveRight);
	press(KeyAction::Interact);
	press(KeyAction::MoveLeft);
	press(KeyAction::Interact);
	if (trait(overview().traits.front())!=second || orderEdit_->cursor!=0) fail("keyboard did not move the trait");
	press(KeyAction::BattleCommandNext);
	if (orderEdit_->cursor!=static_cast<int>(orderEdit_->traits.size())) fail("keyboard did not focus Done");
	press(KeyAction::Cancel);
	if (orderEdit_ || !statusDetail_ || takeTraitOrder() || statusMember()->traitOrder!=saved) fail("back committed a trait move");
	trackPointer({-1,-1},window.getSize());
	click("traitEdit");
	click(second);
	click(first);
	capture("status_trait_edit");
	click("traitDone");
	const auto applied = overview();
	if (trait(applied.traits[0])!=second || applied.traits[1].id!=firstId || !traitOrderChange_)
		fail("trait order was not applied");
	const auto after = partyBattleUnit(*statusMember(),statusFlags_);
	if (!std::equal(before.traits.begin(),before.traits.end(),after.traits.begin(),after.traits.end(),
		[](const auto& a,const auto& b){ return a.id==b.id && a.level==b.level && a.source==b.source; }))
		fail("display order changed battle traits");
	capture("status_trait_reordered");
	Log::info("trait display order, paging, cancellation and battle priority checks passed");
}

void FieldMenu::testStatHover(sf::RenderWindow& window, KeyManager& keys, const std::function<void()>& draw)
{
	if (!statusMember()) fail("missing party member in stat hover test");
	const auto overview = [&] { return statusDetailLayout(pageRect(UiScreen::Status)); };
	const auto initial = overview();
	const auto points = statusMember()->availablePoints();
	const int selected = statIndex_;
	sf::View view(resources_.canvas * .5f, resources_.canvas);
	view.setViewport(FieldViewTransform::fitViewport(window.getSize(), resources_.canvas));
	keys.reset();
	const auto hover = [&](sf::FloatRect rect, const std::string& expected) {
		const auto pixel = window.mapCoordsToPixel(rect.getCenter(), view);
		trackPointer(pixel, window.getSize());
		updateOpen(keys, resources_.status.hoverDelay + .01f);
		const auto shown = overview();
		if (hoverId_ != expected) fail("unexpected stat hover target " + expected);
		if (expected.starts_with("combat:"))
		{
			const auto& lines = shown.tipContent.lines;
			if (statusMember()->profile && (lines.empty() || !lines.back().total ||
				std::any_of(lines.begin(), lines.end(), [](const auto& line) { return line.value.empty(); })))
				fail("expected only contribution rows and final total for " + expected);
		}
		else if (expected.starts_with("basic:"))
		{
			const auto& tip = shown.tipContent;
			if (shown.help != expected || shown.tip.position.x < rect.position.x+rect.size.x
				|| !tip.visible || tip.limit() || tip.lines.front().text.empty()
				|| tip.lines.front().text.starts_with("stat.") || !tip.lines.front().value.empty())
				fail("missing or clipped basic stat help " + expected);
			if ((expected == "basic:heart") != (tip.lines.size() == 1 && tip.lines.front().text == "???"))
				fail("only the heart description should be hidden");
		}
		else if (shown.tip.size.x > 0.f || shown.tipContent.visible)
			fail("unexpected tooltip on point button");
		return pixel;
	};
	const auto lastRow = initial.basic.size() - 1;
	const auto captureRow = statusMember()->heartUnlocked ? lastRow : std::min<std::size_t>(1, lastRow);
	for (std::size_t i = 0; i < initial.basic.size(); ++i)
	{
		const auto pixel = hover(initial.basic[i], "basic:" + basicStatId(i));
		if (i == captureRow) draw();
		handleMouse(sf::Event::MouseButtonPressed{sf::Mouse::Button::Left, pixel}, window.getSize());
		handleMouse(sf::Event::MouseButtonReleased{sf::Mouse::Button::Left, pixel}, window.getSize());
		if (points > 0) hover(initial.statButtons.at(i), "spend:" + std::to_string(i));
		if (!pinnedHelp_.empty() || allocation_ || statIndex_ != selected || statusMember()->availablePoints() != points)
			fail("basic stat hover or row click changed selection, pinned help or spent a point");
	}
	trackPointer({-1,-1}, window.getSize());
	if (overview().tipContent.visible) fail("basic stat help remained after pointer exit");
	for (std::size_t i = 0; i < initial.combat.size(); ++i)
		hover(initial.combat[i], "combat:" + resources_.status.combatStats[i]);
	trackPointer({-1,-1}, window.getSize());
	Log::info("stat breakdown, hover and point allocation checks passed");
}

void FieldMenu::testBagHover(sf::RenderWindow& window, KeyManager& keys, const std::function<void()>& draw)
{
	const auto layout = bagLayout();
	const auto before = listIndex_;
	const auto member = bagMember_;
	if (layout.statRows.size()!=resources_.status.combatStats.size()+4) fail("missing inventory stats");
	sf::View view(resources_.canvas*.5f,resources_.canvas);
	view.setViewport(FieldViewTransform::fitViewport(window.getSize(),resources_.canvas));
	keys.reset();
	for (const auto& [id,rect] : layout.statRows)
	{
		const auto pixel = window.mapCoordsToPixel(rect.getCenter(),view);
		trackPointer(pixel,window.getSize());
		if (hoverId_!="bagStat:"+id || helpTime_>0.f) fail("inventory stat hover "+id);
		updateOpen(keys,resources_.status.hoverDelay+.01f);
		if (id==resources_.status.combatStats.front()) draw();
		if (listIndex_!=before || bagMember_!=member || itemRequest_) fail("stat hover changed inventory selection");
	}
	trackPointer({-1,-1},window.getSize());
	if (!hoverId_.empty() || helpTime_>0.f) fail("inventory stat hover persisted");
}

std::vector<std::string> FieldMenu::testMapLabels() const
{
	std::vector<std::string> result;
	for (const auto& place : visitedMap().places) result.push_back(place.label);
	return result;
}

std::vector<std::string> FieldMenu::testWorldMapLabels() const
{
	std::vector<std::string> labels;
	for (const auto i : panorama_.worldMarkers)
		labels.push_back(resources_.worldMap.places.at(i).label);
	return labels;
}

std::array<std::size_t,5> FieldMenu::testMapCache() const
{
	std::size_t bytes = 0;
	for (const auto& [file, texture] : panorama_.textures)
	{
		const auto size = texture.getSize();
		bytes += std::size_t(size.x) * size.y * 4;
	}
	const auto worldSize = panorama_.worldTexture.getSize();
	return {panorama_.textures.size(), bytes, panorama_.uploads, panorama_.rebuilds,
		std::size_t(worldSize.x) * worldSize.y * 4};
}

void FieldMenu::testVisitedMap(sf::RenderWindow& window, KeyManager keys, bool controls, const std::function<void(const std::string&)>& draw)
{
	if (!available() || std::none_of(resources_.menuItems.begin(), resources_.menuItems.end(),
		[](const auto& item) { return item.enabled && item.id == "map"; })) return;
	keys.reset();
	const auto shortcut = keys.binding(KeyAction::Map);
	if (isOpen() || !onShortcut(shortcut, keys) || screen_ != UiScreen::Map) fail("map shortcut");
	const auto& world = field_.world();
	if (resources_.atlases.contains(world.currentChapter()))
	{
		const auto tile = field_.landedTile();
		if (!diagram_.local || !diagram_.cursor ||
			!field_.visitedTiles().contains({world.currentMapX(), world.currentMapY(), tile.x, tile.y}))
			fail("atlas missing last landing");
	}
	else
	{
		const auto at = [&](Cell cell) {
			const auto it = resources_.mapPlaces.find({world.currentChapter(), cell.x, cell.y});
			return it == resources_.mapPlaces.end() ? sf::Vector2i{cell.x, cell.y} : it->second.position;
		};
		std::vector<sf::Vector2i> expected{at({world.currentMapX(), world.currentMapY()})};
		for (const auto& [from, to] : field_.visitedPaths())
			for (const auto map : {from, to})
				if (std::find(expected.begin(), expected.end(), at(map)) == expected.end()) expected.push_back(at(map));
		if (!std::equal(expected.begin(), expected.end(), diagram_.places.begin(), diagram_.places.end(),
			[](const auto point, const auto& place) { return place.position == point; }))
			fail("map showed an undiscovered place or omitted a visit");
	}
	draw("");
	if (resources_.panoramas.contains(world.currentChapter()))
	{
		const auto& layout = resources_.panoramas.at(world.currentChapter());
		const auto& visits = field_.visitedWorldMaps();
		if (!visits.contains({world.currentChapter(), world.currentMapX(), world.currentMapY()}))
			fail("missing world visit on arrival");
		std::vector<std::string> expectedMarkers;
		for (const auto& marker : resources_.worldMap.places)
		{
			if (!marker.chapter) continue;
			bool found = false;
			if (marker.maps.empty())
			{
				for (const auto& visit : visits)
					if (visit[0] == *marker.chapter) found = true;
			}
			for (const auto& xy : marker.maps)
				if (visits.contains({*marker.chapter, xy.x, xy.y})) found = true;
			if (found) expectedMarkers.push_back(marker.label);
		}
		if (testWorldMapLabels() != expectedMarkers || hasWorldMap() != !expectedMarkers.empty())
			fail("world map did not match visited places");
		if (panorama_.sheets.empty() || panorama_.world) fail("map did not open at local scale");
		const auto inside = diagram_.places.front().indoor;
		if (indoorMap() != inside) fail("incorrect indoor map");
		const auto visited = [&](sf::Vector2i position) {
			return std::any_of(diagram_.places.begin(),diagram_.places.end(),
				[&](const auto& place) { return place.position == position; });
		};
		std::set<std::filesystem::path> revealed;
		std::size_t count = 0;
		for (std::size_t i = 0; i < layout.sheets.size(); ++i)
		{
			const auto& layers = layout.sheets[i].layers;
			const auto sheet = std::find_if(panorama_.sheets.begin(),panorama_.sheets.end(),
				[&](const auto& s) { return s.index == i; });
			for (std::size_t j = 0; j < layers.size(); ++j)
			{
				const auto& layer = layers[j];
				const bool actual = visited(layer.site.position);
				const bool expected = actual || (layer.district && visited(*layer.district));
				const bool shown = sheet != panorama_.sheets.end() &&
					std::find(sheet->visible.begin(),sheet->visible.end(),j) != sheet->visible.end();
				if (expected != shown) fail("wrong visibility for " + layer.image.generic_string());
				if (actual) ++count;
				if (shown) revealed.insert(layer.image);
			}
		}
		if (count != diagram_.places.size()) fail("lost a visited place");
		for (const auto& entry : panorama_.textures)
			if (!revealed.contains(entry.first)) fail("panorama retained a hidden image after loading");
		const auto chart = mapChart(pageRect(screen_));
		const auto originalCenter = panorama_.center;
		const auto local = testMapCache();
		std::size_t captureArrow = 0;
		getenv_s(&captureArrow, nullptr, 0, "MAP_TOOL_CAPTURE_ARROW");
		if (!inside && captureArrow > 0)
		{
			const float initial = mapSeconds_;
			for (int i = 0; i < 20; ++i)
			{
				mapSeconds_ = resources_.mapStyle.bobPeriod * i / 20.f;
				draw("_arrow_" + std::to_string(i));
			}
			mapSeconds_ = initial;
			if (testMapCache() != local) fail("moving cursor invalidated the map cache");
		}
		if (!local[0] || !local[1] || (!inside && local[0] != revealed.size())) fail("map texture count");
		if (hasWorldMap())
		{
			testBagClick(window,"mapWorld");
			if (!panorama_.world || indoorMap() || !panorama_.worldTexture.getSize().x)
				fail("world icon did not open image");
			draw("_world");
			const auto texture = panorama_.worldTexture.getNativeHandle();
			keys.reset();
			keys.handle(sf::Event::KeyPressed{keys.binding(KeyAction::BattleCommandNext)});
			updateOpen(keys, .04f);
			keys.reset();
			if (panorama_.world || indoorMap() != inside || panorama_.center != originalCenter) fail("map scale key");
			for (float delta : {-1.f,-1.f,1.f,1.f})
			{
				handleMouse(sf::Event::MouseWheelScrolled{sf::Mouse::Wheel::Vertical,delta,{}},window.getSize());
				if (panorama_.world != (delta < 0.f)) fail("map scale wheel");
			}
			if (texture != panorama_.worldTexture.getNativeHandle()) fail("world map texture reloaded");
		}
		const auto warm = testMapCache();
		if (!std::equal(local.begin(), local.begin()+4, warm.begin())) fail("world map changed local layers");
		if (!inside && panorama_.bounds.size.x * layout.chapterScale > chart.size.x)
		{
			sf::View view(sf::FloatRect{{},resources_.canvas});
			view.setViewport(FieldViewTransform::fitViewport(window.getSize(), resources_.canvas));
			const auto start = window.mapCoordsToPixel(chart.getCenter(),view);
			const float dx = originalCenter.x <= panorama_.bounds.getCenter().x ? -.3f : .3f;
			const auto end = window.mapCoordsToPixel(chart.getCenter()+sf::Vector2f{chart.size.x*dx,0.f},view);
			handleMouse(sf::Event::MouseButtonPressed{sf::Mouse::Button::Left,start},window.getSize());
			handleMouse(sf::Event::MouseMoved{end},window.getSize());
			handleMouse(sf::Event::MouseButtonReleased{sf::Mouse::Button::Left,end},window.getSize());
			if (panorama_.center == originalCenter) fail("map drag");
			panMap({-dx * panorama_.bounds.size.x * layout.chapterScale * 4.f,0.f});
			draw("_pan");
			testBagClick(window,"mapLocal");
			if (panorama_.center != originalCenter) fail("map recenter");
		}
		if (testMapLabels().size() != count || testMapCache() != warm) fail("map browsing changed visits or cache");
		if (!onShortcut(shortcut,keys) || isOpen() || !onShortcut(shortcut,keys) || testMapCache() != warm)
			fail("map cache missed with unchanged visits");
	}
	if (!onShortcut(shortcut, keys) || isOpen()) fail("map shortcut return");
	if (!controls) return;
	keys.handle(sf::Event::KeyPressed{ keys.binding(KeyAction::Cancel) });
	if (!tryOpenFromKeys(keys)) fail("open menu for map");
	keys.reset();
	updateOpen(keys, .4f);
	testBagClick(window, "item:map");
	if (screen_ != UiScreen::Map) fail("map menu click");
	testBagClick(window, "back");
	if (!rootMenu()) fail("map did not return to menu");
	closeLayer();
}

void FieldMenu::testJournal(const std::string& expected, const std::function<void()>& draw)
{
	if (story_.records.empty() || story_.records.front().id != "objective" || story_.records.front().body != expected)
		fail("unexpected journal entry, expected " + expected);
	const auto oldScreen = screen_;
	const auto oldIndex = listIndex_, oldScroll = listScroll_;
	screen_ = UiScreen::Journal;
	listIndex_ = listScroll_ = 0;
	draw();
	for (const auto& hit : hits(menuData()))
		if (hit.id.starts_with("list:")) fail("obsolete journal row is clickable");
	if (story_.records.size() > 1)
	{
		activate("journalNext");
		if (listIndex_ != 1) fail("journal entry not reachable");
		activate("journalPrev");
		if (listIndex_ != 0) fail("journal objective not reachable");
	}
	screen_ = oldScreen;
	listIndex_ = oldIndex;
	listScroll_ = oldScroll;
}

static void testTrades()
{
	const ShopOffer offer{"sample",8,3};
	Inventory bag;
	const auto reject = [&](bool selling, int count) {
		const auto before = bag;
		if (bag.trade({offer,selling,count}) || bag != before) fail("invalid trade changed inventory");
	};
	reject(true,1);
	reject(false,1);
	bag.gold = 16;
	reject(false,0);
	reject(false,-1);
	reject(false,INT32_MAX);
	if (!bag.trade({offer,false,2}) || bag.gold || bag.count(offer.item)!=2) fail("exact-price purchase");
	bag.loadouts["absent"]["slot"] = offer.item;
	reject(true,2);
	if (!bag.trade({offer,true,1}) || bag.gold!=3 || bag.count(offer.item)!=1) fail("sell spare");
	reject(true,1);
	bag.loadouts.clear();
	bag.gold = INT32_MAX - 2;
	reject(true,1);
	--bag.gold;
	if (!bag.trade({offer,true,1}) || bag.gold!=INT32_MAX || bag.counts.contains(offer.item))
		fail("last sale at the gold limit");
	bag.counts[offer.item] = 9998;
	reject(false,2);
	if (!bag.trade({offer,false,1})) fail("last stack slot");
	reject(false,1);

	const ShopOffer freeItem{"trial",0,0};
	bag.gold = 0;
	if (bag.tradeLimit(freeItem,false) != Inventory::stackLimit || !bag.trade({freeItem,false,1})
		|| bag.gold || bag.count(freeItem.item) != 1) fail("free purchase with no gold");
	const auto before = bag;
	if (bag.trade({freeItem,true,1}) || bag.trade({freeItem,false,Inventory::stackLimit})
		|| bag.trade({{"trial",0,1},true,1}) || bag.trade({{"trial",-1,0},false,1})
		|| bag != before) fail("invalid free trade changed inventory");
	Log::info("shop balances, free offers, worn equipment and stack boundaries passed");
}

static void testVictoryLoot(const std::filesystem::path& folder)
{
	// Isolate the drop rules from the campaign's current balance and from combat RNG.
	const auto file = folder / "loot-test.json";
	auto data = nlohmann::json::parse(R"({
		"version":1, "starting":{"lead":{"equip":[],"bag":{},"gold":23},"ally":{"equip":[],"bag":{}}},
		"items":[{"id":"a","icon":"a","stat":"hp","amount":1},{"id":"b","icon":"b","stat":"mp","amount":1}],
		"victoryDrops":{
			"fixed":{"gold":7,"items":{"a":{"count":2,"chancePercent":100},"b":{"count":1,"chancePercent":0}}},
			"money":{"gold":3}, "legacy":{"a":1},
			"roll":{"gold":5,"items":{"b":{"count":1,"chancePercent":37.5}}}
		}
	})");
	const auto load = [&](ItemCatalog& items) {
		std::ofstream(file) << data;
		items.load(file);
	};
	ItemCatalog catalog;
	load(catalog);
	if (catalog.startingGold("lead") != 23 || catalog.startingGold("ally") || catalog.startingGold("missing"))
		fail("incorrect starting gold for leader");
	std::mt19937_64 rng(42);
	const auto start = rng;
	Inventory bag;
	bag.gold = 12;
	const auto fixed = catalog.awardDrops(bag,{"fixed","fixed","money","legacy","none"},rng);
	if (rng!=start || fixed.gold!=17 || bag.gold!=29 || fixed.items.size()!=1 || fixed.items[0].id!="a"
		|| fixed.items[0].count!=5 || bag.count("a")!=5 || bag.count("b")) fail("fixed or legacy loot");
	bag.counts["a"] = 9998;
	bag.gold = INT_MAX-2;
	const auto capped = catalog.awardDrops(bag,{"fixed","fixed"},rng);
	if (capped.gold!=2 || bag.gold!=INT_MAX || capped.items.size()!=1 || capped.items.front().count!=1
		|| bag.count("a")!=9999 || catalog.awardDrops(bag,{"fixed"},rng)!=VictoryLoot{}) fail("loot caps");
	bool seen[3]{};
	for (int i=0;i<128;++i)
	{
		Inventory trial;
		const auto result = catalog.awardDrops(trial,{"roll","roll"},rng);
		const int copies = trial.count("b");
		if (result.gold!=10 || trial.gold!=10 || copies<0 || copies>2 || result.items.size()!=(copies ? 1 : 0)
			|| (copies && result.items.front().count!=copies)) fail("rolled loot totals");
		seen[copies] = true;
	}
	if (!seen[0] || !seen[1] || !seen[2]) fail("no independent per-spawn rolls");
	const auto reject = [&](nlohmann::json& field, nlohmann::json invalid) {
		const auto good = field;
		field = invalid;
		bool failed = false;
		try { SuppressFailLog suppress; load(catalog); }
		catch (const std::exception&) { failed = true; }
		field = good;
		if (!failed) fail("invalid loot setting accepted");
	};
	auto& purse = data["starting"]["lead"]["gold"];
	reject(purse,-1);
	reject(purse,1.5);
	reject(purse,2147483648LL);
	auto& row = data["victoryDrops"]["roll"];
	reject(row["gold"],-1);
	reject(row["gold"],1.5);
	reject(row["gold"],2147483648LL);
	reject(row["items"]["b"]["chancePercent"],-0.1);
	reject(row["items"]["b"]["chancePercent"],101);
	reject(row["items"]["b"]["chancePercent"],"50%");
	reject(row["items"]["b"]["count"],0);
	Log::info("victory loot odds, individual rolls, gold, limits and legacy settings passed");
}

void BattleScene::testFieldSounds(const std::string& item, const std::string& skill)
{
	using Cue = std::pair<std::filesystem::path,float>;
	std::vector<Cue> expected, heard;
	const auto& bank = battleSounds();
	const auto expectCue = [&](const std::optional<BattleSound>& cue) {
		if (cue && cue->volume > 0.f && effectsVolume_ > 0.f) expected.emplace_back(cue->file,cue->volume);
	};
	if (const auto it = bank.items.find(item); it != bank.items.end()) expectCue(it->second);
	if (const auto it = bank.skills.find(skill); it != bank.skills.end())
	{
		expectCue(it->second.cast);
		if (findSkillDefinition(skill)->motion.travel > 0.f) expectCue(it->second.flight);
		expectCue(it->second.impact);
	}
	const auto record = [&](const BattleSound& cue) { heard.emplace_back(cue.file,cue.volume); };
	fieldSounds_.play(0.f,.01f,record);
	fieldSounds_.play(.01f,120.f,record);
	if (heard != expected) fail("field cue sequence or volume differs from battle " + item + skill);
	updateFieldSounds(.01f / speed_);
	updateFieldSounds(120.f / speed_);
	if (!fieldSounds_.empty()) fail("field recovery sound queued twice");
	if (!heard.empty()) Log::info("field recovery cues matched " + item + skill + " " + std::to_string(heard.size()));
}

void Game::testStory(sf::RenderWindow& window)
{
	namespace fs = std::filesystem;
	const auto file = projectDirectory() / "maps" / "world" / ("chapter" + std::to_string(settings_.chapter)) / "story_test.json";
	if (!fs::exists(file)) return;
	std::ifstream input(file);
	const auto script = nlohmann::json::parse(input);
	nlohmann::json report = { {"battles", nlohmann::json::array()}, {"routes", nlohmann::json::array()} };
	std::string route = "common";
	// Capture the exact textures used by the two sprite caches. Keep test inventories local.
	std::size_t captureEquipment = 0;
	getenv_s(&captureEquipment, nullptr, 0, "MAP_TOOL_CAPTURE_EQUIPMENT");
	if (script.contains("equipmentChecks") || captureEquipment)
	{
		const auto& actor = characters_.character(settings_.characterId);
		BattleCharacterAssets combat(characters_);
		const auto variants = script.value("equipmentChecks", std::vector<std::vector<std::string>>{{}});
		for (std::size_t i = 0; i < variants.size(); ++i)
		{
			auto outfit = bag_;
			auto member = state_.party.front();
			for (const auto& item : variants[i])
			{
				const auto& def = catalog_.get(item);
				if (!def.equipment() || !catalog_.apply(outfit, member, item)
					|| outfit.equipped(actor.id, def.slot) != item) fail("cannot equip " + item);
			}
			auto restored = nlohmann::json(outfit).get<Inventory>();
			auto party = state_.party;
			catalog_.sync(restored, party);
			if (restored != outfit || party.front().gear != member.gear) fail("equipment round trip");
			characters_.setEquipment(restored, catalog_);
			const auto* portraits = characters_.equippedPortraits(actor.id);
			const auto match = std::find_if(actor.equipmentPortraits.begin(), actor.equipmentPortraits.end(),
				[&](const auto& art) { return restored.equipped(actor.id, catalog_.get(art.item).slot) == art.item; });
			if (match == actor.equipmentPortraits.end())
			{
				if (portraits || characters_.speakerPortraits(actor.name)) fail("stale equipped portrait");
			}
			else if (!portraits || portraits->item != match->item
				|| (!match->inventory.empty() && !portraits->inventory.getSize().x)
				|| (!match->dialogue.empty() && characters_.speakerPortraits(actor.name) != portraits))
				fail("incorrect equipment portraits: " + match->item);
			const auto folder = fs::path("tmp") / "equipment-preview" / std::to_string(i);
			if (captureEquipment) fs::create_directories(folder);
			std::set<std::string> covered;
			for (const auto& [pose, directions] : actor.animations)
				for (const auto& [facing, clip] : directions)
				{
					for (const auto& layer : characters_.activeLayers(clip)) covered.insert(layer.item);
					if (!captureEquipment && clip.equipment.empty()) continue;
					const auto& tex = pose == "idle" || pose == "walk"
						? field_.spriteTexture(clip) : combat.spriteSheet(clip).texture;
					if (!captureEquipment) continue;
					const auto name = pose + "_" + facing + ".png";
					if (fs::path(name).filename() != name) fail("invalid equipment preview name");
					const bool saved = (pose == "idle" || pose == "walk")
						? tex.copyToImage().saveToFile(folder / name)
						: combat.spritePixels(tex).saveToFile(folder / name);
					if (!saved) fail("cannot export equipment preview " + name);
				}
			for (const auto& id : variants[i])
				if (!covered.contains(id)) fail("missing animation layers for " + id);
		}
		characters_.setEquipment(bag_, catalog_);
		Log::info("verified equipment variants: " + std::to_string(variants.size()));
	}
	const auto folder = fs::temp_directory_path() / ("story-test-" + std::to_string(_getpid())
		+ "-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
	if (!fs::create_directory(folder)) fail("cannot isolate story saves");
	struct Cleanup { fs::path dir; ~Cleanup() { std::error_code ec; fs::remove_all(dir, ec); } } cleanup{ folder };
	testTrades();
	testVictoryLoot(folder);
	if (bag_.gold != catalog_.startingGold(settings_.characterId)) fail("incorrect new-game balance");
	Log::info("new game starting gold for " + settings_.characterId + ": " + std::to_string(bag_.gold));
	menu_.runSettingsSelfTest(window, folder / "resources");
	field_.testStorySequence(keys_);
	fs::create_directories(folder / "resources" / "config");
	fs::copy_file(profileDirectory(projectDirectory() / "config") / "save_config.json", folder / "resources" / "config" / "save_config.json");
	SaveService slots(folder / "resources");
	bool testLoadMenu = menu_.available() && fs::exists(projectDirectory() / "ui" / "title.png");
	const auto checkFollowers = [&] {
		if (!story_.partyFollows || maps_.loading() || field_.playingAction() || field_.followerOnCue()) return;
		Cell ahead = service_.playerCell();
		bool first = true;
		for (const auto& member : state_.party)
		{
			if (member.id == settings_.characterId) continue;
			const auto& actors = characters_.actors();
			if (std::any_of(story_.events.begin(), story_.events.end(), [&](const auto& event) {
				return event.waitHere && event.actor == member.id && state_.available(event) && event.point.map != storyMap_;
			}))
			{
				if (characters_.findByInstanceId("follower:" + member.id)) fail("waiting companion still follows " + member.id);
				continue;
			}
			if (std::count_if(actors.begin(), actors.end(), [&](const auto& a) { return a.body.id == member.id; }) != 1)
				fail("missing or duplicate companion " + member.id);
			const auto* actor = characters_.findByInstanceId("follower:" + member.id);
			if (!actor) continue; // A story interaction can place a party member on a fixed tile.
			const Cell tile{actor->x, actor->y};
			if (actor->collision || !maps_.walkable(tile) || manhattan(ahead, tile) != 1)
				fail("invalid follower placement " + member.id);
			if (service_.playerGliding())
			{
				float x, y, progress, lead;
				if ((first && tile != service_.lastLandedCell()) || actor->body.state != "walk"
					|| !service_.slide(service_.player(), x, y, lead) || !service_.slide(actor->instance, x, y, progress)
					|| progress != lead) fail("follower missed a step " + member.id);
			}
			else if (actor->body.state != "idle") fail("follower did not stop " + member.id);
			ahead = tile;
			first = false;
		}
	};
	const auto roundTrip = [&] {
		const auto before = state_.flags;
		const auto previous = captureSave();
		slots.save(1, captureSave(), true);
		if (testLoadMenu)
		{
			// Drive the title's read-only slot list with an isolated on-disk story save.
			auto userSaves = std::move(saves_);
			saves_.emplace(folder / "resources");
			menu_.openLoadOnly();
			const auto refresh = menu_.takeSaveRequest();
			if (!refresh || refresh->action != SaveAction::Refresh) fail("missing title slot refresh");
			handleSaveRequest(*refresh);
			keys_.reset();
			keys_.handle(sf::Event::KeyPressed{ keys_.binding(KeyAction::Interact) });
			menu_.updateOpen(keys_, 0.f);
			const auto load = menu_.takeSaveRequest();
			if (!load || load->action != SaveAction::Load || load->slot != 1 || !handleSaveRequest(*load) || menu_.isOpen())
				fail("could not resume story from the title");
			saves_ = std::move(userSaves);
			menu_.tickHudNotice(3.f);
			testLoadMenu = false;
			Log::info("title story resume passed");
		}
		else restoreSave(SaveService(folder / "resources").load(1, false));
		checkFollowers();
		if (service_.visitedTiles() != previous.visitedTiles) fail("tile history did not round-trip");
		if (service_.visitedPaths() != previous.visitedPaths) fail("visited paths did not round-trip");
		if (service_.visitedWorldMaps() != previous.visitedWorldMaps) fail("world visits did not round-trip");
		if (captureSave().inventory != previous.inventory || before != state_.flags || state_.progress.objective != previous.story->objective
			|| state_.progress.allocations != previous.story->allocations
			|| storyMap_ != previous.worldMap || service_.playerCell() != previous.tile
			|| !std::equal(settings_.party.begin(), settings_.party.end(), previous.party.begin(), previous.party.end(),
				[](const auto& actual, const auto& saved) {
					return actual.id == saved.id && actual.hp == saved.hp && actual.mp == saved.mp
						&& actual.traitOrder == saved.traitOrder && actual.growthOrder == saved.growthOrder
						&& actual.skillOrder == saved.skillOrder
						&& (!saved.growth || *saved.growth == actual.growth)
						&& (!saved.equippedSkills || *saved.equippedSkills == actual.equippedSkills);
				})) fail("story save did not round-trip");
	};
	const auto checkSpeaker = [&](const StoryEvent& e, const std::string& fixedFacing = {}) {
		const auto* npc = characters_.findByInstanceId(e.actorInstanceId());
		const auto tile = field_.storyTile(e);
		const auto d = service_.playerCell() - tile;
		const auto facing = d.x > 0 ? "right" : d.x < 0 ? "left" : d.y > 0 ? "down" : "up";
		const bool inReach = e.interactFrom ? service_.playerCell() == *e.interactFrom : manhattan(service_.playerCell(), tile) == 1;
		if (!npc || npc->body.state != "idle" || !inReach
			|| npc->body.direction != (fixedFacing.empty() ? facing : fixedFacing))
			fail("unexpected speaker pose " + e.id);
	};
	std::size_t captureMotion = 0;
	getenv_s(&captureMotion, nullptr, 0, "MAP_TOOL_CAPTURE_MOTION");
	std::size_t captureOpenings = 0;
	getenv_s(&captureOpenings, nullptr, 0, "MAP_TOOL_CAPTURE_OPENINGS");
	const auto fieldPixels = [&] {
		sf::Texture picture(window.getSize());
		picture.update(window);
		return picture.copyToImage();
	};
	const auto fieldPreview = [&](const std::string& name) {
		const auto dir = projectDirectory().parent_path() / "tmp" / "story-preview";
		fs::create_directories(dir);
		auto image = fieldPixels();
		if (!image.saveToFile(dir / (name + ".png"))) fail("cannot save story preview");
		return image;
	};
	const auto checkShadows = [&](const std::string& name, const auto& draw) {
		const auto original = field_.shadowSettings();
		const ShadowSettings disabled{ false, false, false, false };
		const auto render = [&](ShadowSettings settings, const char* suffix) {
			field_.shadowSettings() = settings;
			window.clear();
			draw();
			return fieldPreview(name + suffix);
		};
		const auto unshaded = render(disabled, "_no_shadows");
		const auto bytes = unshaded.getSize().x * unshaded.getSize().y * 4;
		const auto check = [&](bool ShadowSettings::*member, const char* suffix) {
			auto isolated = disabled;
			isolated.*member = true;
			const auto frame = render(isolated, suffix);
			if (std::equal(frame.getPixelsPtr(), frame.getPixelsPtr() + bytes, unshaded.getPixelsPtr()))
				fail("shadow effect did not change the frame: " + name + suffix);
		};
		check(&ShadowSettings::cast, "_cast_only");
		check(&ShadowSettings::blob, "_blob_only");
		check(&ShadowSettings::contact, "_contact_only");
		check(&ShadowSettings::ambient, "_ao_only");
		field_.shadowSettings() = original;
	};
	bool capturedStatus = false;
	const auto spendPoint = [&](const std::string& recipient, const std::string& stat) {
		const auto member = std::find_if(settings_.party.begin(), settings_.party.end(),
			[&](const auto& entry) { return entry.id == recipient; });
		if (member == settings_.party.end()) fail("missing growth recipient " + recipient);
		const auto index = static_cast<std::size_t>(member - settings_.party.begin());
		const auto before = *member;
		auto expected = state_;
		if (!expected.allocate(recipient, stat)) fail("invalid test allocation " + recipient + " " + stat);
		const auto press = [&](KeyAction action) {
			keys_.reset();
			keys_.handle(sf::Event::KeyPressed{ keys_.binding(action) });
			menu_.updateOpen(keys_, .05f);
			keys_.reset();
		};
		if (!menu_.onShortcut(keys_.binding(KeyAction::Status), keys_)) fail("status shortcut failed");
		for (std::size_t i = 0; i < index; ++i) press(KeyAction::MoveDown);
		press(KeyAction::Interact);
		const auto captureStatus = [&](const std::string& name) {
			window.clear();
			field_.draw(window, menu_.uiResources().fieldStyle);
			menu_.draw(window, maps_, characters_, settings_.characterId, keys_);
			fieldPreview(name);
		};
		if (!capturedStatus && settings_.party.size() == 2)
		{
			const auto& style = menu_.uiResources().status;
			if (style.tabs.size() > 1 && style.tabs[0].id == "stats" && style.tabs[1].id == "skills")
			{
				press(KeyAction::MoveRight);
				captureStatus("status_element");
				if (before.equippedSkills.size() == 2)
				{
					const auto moveSlot = [&](KeyAction direction) {
						press(KeyAction::BattleCommandNext);
						press(KeyAction::Interact);
						press(direction);
						press(KeyAction::Interact);
						press(KeyAction::BattleCommandNext);
						press(KeyAction::Interact);
						applyPartyEdits();
					};
					moveSlot(KeyAction::MoveDown);
					auto reordered = before.equippedSkills;
					std::swap(reordered[0],reordered[1]);
					if (captureSave().party.at(index).equippedSkills != reordered) fail("status skill order not saved");
					roundTrip();
					if (settings_.party.at(index).equippedSkills != reordered) fail("skill order lost on restore");
					press(KeyAction::Interact);
					applyPartyEdits();
					captureStatus("status_reserve");
					if (settings_.party.at(index).equippedSkills.size() + 1 != before.equippedSkills.size())
						fail("unequip not applied");
					press(KeyAction::Interact);
					applyPartyEdits();
					moveSlot(KeyAction::MoveUp);
					if (settings_.party.at(index).equippedSkills != before.equippedSkills || state_.party.at(index).skills != before.skills)
						fail("restoring equipped order changed learned skills");
				}
				if (script.contains("loadoutCheck"))
				{
					// Exercise a full list using a menu-only fixture. Never grant test skills to the party.
					auto preview = settings_.party;
					const auto fixture = readSkillLoadout({{"learnedSkills",script.at("loadoutCheck")}}, "loadoutCheck");
					preview[index].skills = fixture.learned;
					preview[index].equippedSkills = fixture.equipped;
					preview[index].skillOrder.clear();
					menu_.setParty(preview);
					for (std::size_t i = 0; i < fixture.learned.size(); ++i) press(KeyAction::MoveUp);
					captureStatus("status_loadout");
					if (fixture.equipped.size()>1)
					{
						const auto click = [&](const std::string& id) { menu_.testBagClick(window,id); };
						click("skillEdit");
						click("skill:0");
						click("skill:1");
						click("traitCancel");
						if (menu_.takeLoadout()) fail("skill order cancel leaked");
						press(KeyAction::BattleCommandNext);
						press(KeyAction::Interact);
						press(KeyAction::MoveDown);
						press(KeyAction::Interact);
						press(KeyAction::Cancel);
						if (menu_.takeLoadout()) fail("skill order Escape leaked");
						click("skillEdit");
						for (std::size_t i=1;i<fixture.equipped.size();++i) press(KeyAction::MoveDown);
						click("skill:"+std::to_string(fixture.equipped.size()-1));
						captureStatus("status_skill_order_picked");
						for (std::size_t i=1;i<fixture.equipped.size();++i) press(KeyAction::MoveUp);
						click("skill:0");
						captureStatus("status_skill_order_moved");
						click("traitDone");
						auto expected = fixture.equipped;
						std::rotate(expected.begin(),expected.end()-1,expected.end());
						const auto change = menu_.takeLoadout();
						if (!change || change->member!=index || change->equipped!=expected ||
							change->order.size()!=fixture.learned.size() || change->order.front()!=expected.front() ||
							menu_.takeGrowthOrder() || menu_.takeTraitOrder()) fail("independent skill order");
						captureStatus("status_skill_order_applied");
						menu_.setParty(preview);
						Log::info("skill list order, cancellation and battle slots passed");
					}
					for (std::size_t i = 0; i < fixture.equipped.size(); ++i) press(KeyAction::MoveDown);
					press(KeyAction::Interact);
					captureStatus("status_swap");
					press(KeyAction::Cancel);
					if (menu_.takeLoadout()) fail("preview committed an unconfirmed swap");
					menu_.setParty(settings_.party);
				}
				press(KeyAction::MoveLeft);
			}
			const auto shortcut = KeyManager::keyFromName(style.switchKey);
			if (!shortcut || !menu_.onShortcut(*shortcut, keys_)) fail("status member shortcut");
			captureStatus("status_overview");
			const auto other = 1-index;
			const auto orderBefore = settings_.party[index].traitOrder;
			menu_.testTraitOrder(window,captureStatus);
			applyPartyEdits();
			const auto orderAfter = settings_.party[other].traitOrder;
			if (!orderAfter.empty())
			{
				roundTrip();
				if (state_.party[other].traitOrder!=orderAfter || state_.party[index].traitOrder!=orderBefore)
					fail("per-member trait order lost on load");
				captureStatus("status_trait_loaded");
			}
			menu_.testStatHover(window, keys_, [&] { captureStatus("status_basic_hover"); });
			auto spent = settings_.party;
			for (auto& entry : spent) entry.allocatedPoints += static_cast<int>(entry.availablePoints());
			menu_.setParty(spent);
			menu_.testStatHover(window, keys_, [&] { captureStatus("status_basic_no_points"); });
			menu_.setParty(settings_.party);
			press(KeyAction::BattleCommandNext);
			for (const auto& id : style.combatStats)
			{
				if (id == "attack" || id == "resistance" || id == "mpRegen") captureStatus("status_" + id);
				press(KeyAction::MoveDown);
			}
			captureStatus("status_trait");
			press(KeyAction::Cancel);
			for (std::size_t i = 1; i < style.tabs.size(); ++i) press(KeyAction::MoveLeft);
			for (std::size_t i = 0; i < style.tabs.size(); ++i)
			{
				if (i) press(KeyAction::MoveRight);
				const auto& tab = style.tabs[i];
				if (tab.id == "skills" || tab.id == "gear") captureStatus("status_" + tab.id);
			}
			for (std::size_t i = style.tabs.size(); i > 1 && style.tabs[i-1].id != "stats"; --i)
				press(KeyAction::MoveLeft);
			if (!menu_.onShortcut(*shortcut, keys_)) fail("return to growth recipient");
			capturedStatus = true;
		}
		if (stat == "heart")
		{
			menu_.testStatHover(window, keys_, [&] { captureStatus("status_heart_hover"); });
			press(KeyAction::MoveUp);
		}
		else
		{
			const auto& stats = menu_.uiResources().status.stats;
			const auto row = std::find_if(stats.begin(), stats.end(), [&](const auto& s) { return s.id == stat; });
			if (row == stats.end()) fail("status tab missing " + stat);
			for (auto i = stats.begin(); i != row; ++i) press(KeyAction::MoveDown);
		}
		captureStatus("allocate_" + stat);
		press(KeyAction::Interact);
		applyPartyEdits();
		press(KeyAction::Cancel);
		press(KeyAction::Cancel);
		if (menu_.isOpen() || state_.progress.allocations.empty()
			|| state_.progress.allocations.back() != FieldMenu::Allocation{ before.id, stat })
			fail("status point selection failed " + stat);
		roundTrip();
		const auto& after = settings_.party.at(index);
		const auto& wanted = expected.party.at(index);
		if (after.id != wanted.id || after.availablePoints() != wanted.availablePoints() || after.heartUnlocked != wanted.heartUnlocked
			|| after.heart != wanted.heart || after.strength != wanted.strength || after.agility != wanted.agility
			|| after.endurance != wanted.endurance || after.vitality != wanted.vitality
			|| after.ward != wanted.ward || after.investedAgility != wanted.investedAgility
			|| after.intelligence != wanted.intelligence || after.willpower != wanted.willpower)
			fail("attribute allocation not preserved " + stat);
		if (stat == "heart")
		{
			for (const auto& id : after.skills)
			{
				const auto* skill = findSkillDefinition(id);
				if (!skill || !skill->usesHeart) continue;
				BattleUnit caster, target;
				caster.attributes = BattleSession::profileFrom(after).attributes;
				const int damage = BattleResolver::skillDamage(caster, target, *skill);
				caster.attributes = BattleSession::profileFrom(before).attributes;
				if (damage != 1 + BattleResolver::skillDamage(caster, target, *skill))
					fail("heart bonus missing from " + id);
			}
		}
		Log::info("attribute allocation and reload passed " + stat);
	};
	const auto checkInventory = [&](const nlohmann::json& test) {
		const auto snapshot = captureSave();
		const auto gear = test.at("equipped").get<std::vector<std::vector<std::string>>>();
		const auto heal = test.at("heal").get<std::string>();
		const auto mana = test.at("mana").get<std::string>();
		const auto spare = test.at("spare").get<std::string>();
		if (!snapshot.inventory || gear.size() != state_.party.size() || gear.size() < 2) fail("missing starting kits");
		const auto hero = state_.party[0].id, ally = state_.party[1].id;
		// This check can run after a victory. Only a fresh bag should match the starting kit.
		Inventory starting;
		auto initialParty = state_.party;
		catalog_.sync(starting,initialParty);
		// Exhaust a stack, clear all slots and rejoin. Neither the supplies nor the gear should reset.
		auto trial = bag_;
		auto checkGold = nlohmann::json(trial);
		checkGold.erase("gold");
		if (checkGold.get<Inventory>().gold!=0) fail("pre-gold save");
		checkGold["gold"] = -1;
		bool invalidGold = false;
		try { (void)checkGold.get<Inventory>(); } catch (const std::runtime_error&) { invalidGold=true; }
		if (!invalidGold) fail("negative gold accepted");
		auto roster = state_.party;
		trial.counts.at(heal) = 1;
		roster.front().hp = 1;
		if (!catalog_.apply(trial,roster.front(),heal) || trial.counts.contains(heal)
			|| catalog_.apply(trial,roster.front(),heal)) fail("last copy of item not consumed");
		for (const auto& id : gear[1])
			if (!catalog_.apply(trial,roster[1],id)) fail("unequip before rejoining");
		if (!roster[1].gear.empty()) fail("unequipped bonuses still applied");
		// A spare item for a different slot must not replace the same-slot swap check.
		for (const auto& id : gear[1])
		{
			const auto& def = catalog_.get(id);
			const auto old = trial.equipped(hero,def.slot);
			if (!def.owner.empty() || old.empty() || id == old) continue;
			auto swapBag = trial;
			auto owner = roster[0];
			if (!catalog_.apply(swapBag,owner,id) || swapBag.equipped(hero,def.slot)!=id
				|| !catalog_.apply(swapBag,owner,old) || swapBag!=trial || owner.gear!=roster[0].gear)
				fail("equipment swap or bonus restoration failed");
		}
		const auto detached = trial;
		roster.resize(1);
		catalog_.sync(trial,roster);
		roster.push_back(state_.party[1]);
		catalog_.sync(trial,roster);
		if (trial!=detached || !roster[1].gear.empty()) fail("rejoined companion received duplicate kit");
		for (std::size_t i=0; i<gear.size(); ++i)
			for (const auto& id : gear[i])
				if (starting.equipped(state_.party[i].id,catalog_.get(id).slot)!=id || starting.count(id)!=1)
					fail("incorrect starting equipment " + id);
		for (const auto& [id, count] : test.at("supplies").items())
			if (starting.count(id)!=count) fail("incorrect starting supplies " + id);
		const auto draw = [&](const std::string& name) {
			window.clear();
			field_.draw(window, menu_.uiResources().fieldStyle);
			menu_.draw(window, maps_, characters_, settings_.characterId, keys_);
			fieldPreview(name);
		};
		const auto press = [&](KeyAction key) {
			keys_.reset();
			keys_.handle(sf::Event::KeyPressed{keys_.binding(key)});
			menu_.updateOpen(keys_,.05f);
			applyPartyEdits();
			keys_.reset();
		};
		const auto open = [&](KeyAction key) {
			keys_.reset();
			if (!menu_.onShortcut(keys_.binding(key), keys_)) fail("missing inventory shortcut");
		};
		const auto cycle = [&] {
			const auto key = KeyManager::keyFromName(menu_.uiResources().status.switchKey);
			if (!key || !menu_.onShortcut(*key,keys_)) fail("inventory member change");
		};
		const auto click = [&](const std::string& id) { menu_.testBagClick(window,id); applyPartyEdits(); };
		auto legacy = snapshot;
		legacy.inventory->gold = 0;
		restoreSave(legacy);
		if (bag_.gold != 0) fail("repaid starting gold to an empty purse");
		legacy.inventory.reset();
		restoreSave(legacy);
		if (bag_ != starting || bag_.gold != 0) fail("legacy save missing kit or reapplied gold or drops");
		restoreSave(snapshot);
		if (bag_ != *snapshot.inventory) fail("saved inventory changed after victory");
		auto& first = state_.party.front();
		first.hp = first.maxHp-7;
		first.mp = first.maxMp-2;
		state_.party[1].hp = state_.party[1].maxHp;
		state_.party[1].mp = state_.party[1].maxMp;
		settings_.party = state_.party;
		menu_.setParty(settings_.party);
		keys_.reset();
		keys_.handle(sf::Event::KeyPressed{keys_.binding(KeyAction::Cancel)});
		if (!menu_.tryOpenFromKeys(keys_)) fail("cannot open field menu");
		keys_.reset();
		menu_.updateOpen(keys_,.5f);
		draw("menu");
		press(KeyAction::Cancel);
		open(KeyAction::Inventory);
		draw("inventory_items");
		const auto beforeDouble = bag_;
		click("list:0");
		click("list:0");
		if (beforeDouble!=bag_ || first.hp==first.maxHp) fail("double click consumed a supply");
		const auto hoverTarget = [&](int index) {
			menu_.trackPointer(menu_.testHitPoint(window,"detail:"+std::to_string(index)),window.getSize());
		};
		click("bagMember"); // The displayed member is full. The other member can still use the stack.
		press(KeyAction::Interact);
		hoverTarget(1);
		draw("inventory_hp_disabled");
		click("detail:1");
		press(KeyAction::Cancel);
		battle_.testFieldSounds();
		if (bag_ != *snapshot.inventory || first.hp!=first.maxHp-7) fail("full or cancelled HP item");
		click("action");
		hoverTarget(0);
		draw("inventory_hp_target");
		click("detail:0");
		battle_.testFieldSounds(heal);
		if (settings_.party.front().hp != first.maxHp || bag_.count(heal)!=snapshot.inventory->count(heal)-1)
			fail("incorrect inventory healing");
		menu_.updateOpen(keys_,.32f);
		draw("inventory_hp_apply");
		menu_.updateOpen(keys_,1.5f);
		click("detail:0");
		battle_.testFieldSounds();
		if (bag_.count(heal)!=snapshot.inventory->count(heal)-1) fail("reused item on full HP");
		click("pageBack");
		cycle();
		press(KeyAction::MoveRight);
		press(KeyAction::Interact);
		draw("inventory_mp_target");
		press(KeyAction::MoveDown);
		draw("inventory_mp_disabled");
		press(KeyAction::Interact);
		battle_.testFieldSounds();
		if (bag_.count(mana)!=snapshot.inventory->count(mana) || first.mp!=first.maxMp-2)
			fail("wasted full MP item");
		press(KeyAction::MoveUp);
		press(KeyAction::Interact);
		battle_.testFieldSounds(mana);
		if (settings_.party.front().mp!=first.maxMp || bag_.count(mana)!=snapshot.inventory->count(mana)-1)
			fail("incorrect inventory mana");
		menu_.updateOpen(keys_,.32f);
		draw("inventory_mp_apply");
		press(KeyAction::Cancel);
		if (first.mp!=first.maxMp || bag_.count(mana)!=snapshot.inventory->count(mana)-1)
			fail("exit during animation changed the recovery");
		const auto& tabs = menu_.uiResources().inventory.tabs;
		const auto tab = [&](const std::string& key) {
			const auto found = std::find_if(tabs.begin(),tabs.end(),[&](const auto& t){return t.id==key;});
			if (found==tabs.end()) fail("missing inventory tab "+key);
			click("tab:"+std::to_string(found-tabs.begin()));
		};
		press(KeyAction::BattleCommandNext);
		click("bagForward");
		const auto supplies = bag_;
		tab(catalog_.get(gear.front().front()).slot);
		click("list:0");
		click("list:0");
		press(KeyAction::Interact);
		if (supplies!=bag_) fail("wrong owner equipped restricted item");
		tab("all");
		click("slot:"+catalog_.get(gear[1].front()).slot);
		draw("inventory_slot");
		tab("keyItem");
		draw("inventory_story");
		const auto important = state_.items;
		press(KeyAction::Interact);
		if (important!=state_.items || supplies!=bag_) fail("key item consumed");
		click("bagBack");
		tab("all");
		press(KeyAction::Cancel);
		open(KeyAction::Inventory);
		draw("inventory_luna");
		const auto staff = gear.front().front();
		const auto weapon = catalog_.get(staff).slot;
		click("slot:"+weapon);
		if (bag_!=supplies) fail("selecting gear changed the loadout");
		draw("inventory_worn");
		menu_.testBagHover(window,keys_,[&]{ draw("inventory_help"); });
		press(KeyAction::Interact);
		if (!bag_.equipped(hero,weapon).empty() || bag_.count(staff)!=1) fail("unequip lost item");
		press(KeyAction::Interact);
		if (bag_!=supplies) fail("re-equip changed stack");
		cycle();
		tab("all");
		draw("inventory_naru");
		const auto& shoes = catalog_.get(spare);
		const auto& slot = shoes.slot;
		if (shoes.previousSlot.empty() || !supplies.equipped(ally,slot).empty())
			fail("expected a distinct empty slot for the spare gear");
		const auto oldItem = supplies.equipped(ally,shoes.previousSlot);
		if (oldItem.empty()) fail("expected occupied former slot");
		const auto actualGear = state_.party[1].gear;
		auto expectedGear = actualGear;
		expectedGear[shoes.stat] += shoes.amount;
		tab(slot);
		draw("inventory_compare");
		if (state_.party[1].gear!=actualGear) fail("preview mutated actual gear bonuses");
		click("list:0");
		if (bag_!=supplies) fail("single click equipped gear");
		click("list:0");
		if (state_.party[1].gear!=expectedGear || bag_.equipped(ally,slot)!=spare
			|| bag_.equipped(ally,shoes.previousSlot)!=oldItem
			|| bag_.counts!=supplies.counts || catalog_.apply(bag_,first,spare))
			fail("double click, independent slots or single copy ownership");
		const auto wearing = bag_;
		draw("inventory_equipped");
		click("slot:"+slot);
		if (bag_!=wearing) fail("single slot click removed gear");
		click("slot:"+slot);
		if (bag_!=supplies || state_.party[1].gear!=actualGear) fail("double click did not clear equipped slot");
		click("action");
		click("list:0");
		draw("inventory_remove");
		tab(slot);
		click("list:0");
		click("list:0");
		if (bag_!=supplies) fail("double click did not remove gear in grid");
		click("action");
		if (bag_!=wearing) fail("re-equip from button changed loadout");

		auto oldBag = wearing;
		oldBag.loadouts.at(ally).erase(slot);
		oldBag.loadouts.at(ally).at(shoes.previousSlot) = spare;
		auto copy = state_.party;
		catalog_.sync(oldBag,copy);
		catalog_.sync(oldBag,copy);
		if (oldBag.equipped(ally,slot)!=spare || !oldBag.equipped(ally,shoes.previousSlot).empty()
			|| oldBag.counts!=wearing.counts) fail("former equipment slot was not migrated exactly once");
		auto collision = wearing;
		collision.loadouts.at(ally).at(shoes.previousSlot)=spare;
		++collision.counts.at(spare);
		bool duplicateAccepted = true;
		try { SuppressFailLog suppress; catalog_.sync(collision,copy); }
		catch (const std::exception&) { duplicateAccepted = false; }
		if (duplicateAccepted) fail("ambiguous legacy loadout accepted");
		press(KeyAction::Cancel);
		bag_.gold = 1503;
		roundTrip();
		if (bag_.gold!=1503 || bag_.equipped(ally,slot)!=spare || bag_.counts!=supplies.counts)
			fail("lost saved gold, gear or regained supplies");
		auto malformed = captureSave();
		malformed.inventory->counts.erase(spare);
		bool rejected = false;
		try { SuppressFailLog suppress; restoreSave(malformed); }
		catch (const std::exception&) { rejected = true; }
		if (!rejected || bag_.equipped(ally,slot)!=spare) fail("invalid bag replaced current party");
		// Use two copies without leaving the picker, then try a third on a still-injured member.
		bag_.counts[heal] = 2;
		state_.party[0].hp = state_.party[0].maxHp - 1;
		state_.party[1].hp = 1;
		settings_.party = state_.party;
		menu_.setParty(settings_.party);
		menu_.setInventory(catalog_,bag_);
		open(KeyAction::Inventory);
		tab("consumable");
		click("list:0");
		click("action");
		click("detail:0");
		click("detail:1");
		if (bag_.count(heal)!=1 || state_.party[1].hp!=1) fail("duplicate item during animation");
		menu_.updateOpen(keys_,1.5f);
		click("detail:1");
		battle_.testFieldSounds(heal);
		const int hpAfter = state_.party[1].hp;
		if (bag_.count(heal)!=0 || hpAfter<=1) fail("last copy not applied to second target");
		menu_.updateOpen(keys_,2.f);
		hoverTarget(1);
		draw("inventory_hp_empty");
		click("detail:1");
		battle_.testFieldSounds();
		if (state_.party[1].hp!=hpAfter || bag_.count(heal)!=0) fail("consumed from empty stack");
		click("pageBack");
		draw("inventory_after_last");
		tab("all");
		press(KeyAction::Cancel);
		restoreSave(snapshot);
		if (test.contains("tryEquipment"))
		{
			const auto items = test.at("tryEquipment").get<std::vector<std::string>>();
			open(KeyAction::Inventory);
			click("bagBack"); // The preceding equipment test left the second member selected.
			const auto equipFromMenu = [&](const std::string& id) {
				const auto& slot = catalog_.get(id).slot;
				tab(slot);
				int row = 0;
				for (const auto& def : catalog_.items())
				{
					if (def.id == id) break;
					if (def.slot == slot && bag_.count(def.id)) ++row;
				}
				const auto target = "list:" + std::to_string(row);
				click(target);
				click(target);
				if (bag_.equipped(hero,slot) != id) fail("inventory equipment swap " + id);
			};
			for (const auto& id : items) equipFromMenu(id);
			draw("inventory_outfit");
			tab("all");
			press(KeyAction::Cancel);
			const auto checkAppearance = [&] {
				std::set<std::string> active;
				for (const auto& [pose, directions] : characters_.actor(service_.player()).body.animations)
					for (const auto& [facing, clip] : directions)
						for (const auto& layer : characters_.activeLayers(clip)) active.insert(layer.item);
				for (const auto& id : items)
					if (!active.contains(id)) fail("outfit not applied to player: " + id);
				for (const auto& art : characters_.character(hero).equipmentPortraits)
				{
					if (std::find(items.begin(), items.end(), art.item) == items.end()) continue;
					const auto* equipped = characters_.equippedPortraits(hero);
					if (!equipped || equipped->item != art.item) fail("portrait not restored: " + art.item);
				}
			};
			checkAppearance();
			roundTrip();
			checkAppearance();
			draw("outfit_restored");
			if (captureEquipment && script.contains("portraitChecks"))
			{
				const auto body = characters_.character(hero);
				const auto lines = script.at("portraitChecks").get<std::vector<std::string>>();
				const auto captureFaces = [&](const std::string& tag) {
					for (std::size_t n = 0; n < lines.size(); ++n)
					{
						field_.testPortraitLine({body.name, lines[n]}, state_);
						draw("portrait_" + tag + "_" + std::to_string(n));
						field_.closeDialogue();
					}
				};
				restoreSave(snapshot);
				captureFaces("base");
				for (std::size_t i = 0; i < body.equipmentPortraits.size(); ++i)
				{
					const auto& id = body.equipmentPortraits[i].item;
					if (!bag_.count(id)) continue;
					const auto tag = std::to_string(i);
					open(KeyAction::Inventory);
					if (bag_.equipped(hero,catalog_.get(id).slot) != id) equipFromMenu(id);
					draw("portrait_bag_" + tag);
					tab("all");
					press(KeyAction::Cancel);
					captureFaces(tag);
				}
			}
			restoreSave(snapshot);
			Log::info("equipment UI swap and saved appearance passed");
		}
		Log::info("inventory kits, keyboard, double click, HP/MP picker, empty stack, slots and legacy save tests passed");
	};

	const auto checkRewards = [&](Inventory remaining, const std::string& keyItem) {
		// Derive the expected balance from the displayed result, without rolling a second time.
		const auto& loot = battle_.victoryLoot();
		if (loot.gold < 0 || loot.gold > INT_MAX-remaining.gold) fail("invalid gold shown");
		remaining.gold += loot.gold;
		std::set<std::string> seen;
		bool keyShown = false;
		for (const auto& item : loot.items)
		{
			if (item.key)
			{
				if (keyShown || item.id!=keyItem || item.count!=1) fail("incorrect story item shown");
				keyShown = true;
				continue;
			}
			if (!seen.insert(item.id).second || item.icon!=catalog_.get(item.id).icon
				|| item.count<=0 || item.count>9999-remaining.count(item.id)) fail("incorrect loot stack shown");
			remaining.counts[item.id] += item.count;
		}
		if (keyShown!=!keyItem.empty()) fail("missing story item on victory screen");
		return remaining;
	};

	// Play optional encounters on a branch of the current save. Keep their EXP and damage out of route checks.
	const auto checkContacts = [&](const nlohmann::json& step) {
		const auto& contacts = step.at("contacts");
		const auto checkpoint = captureSave();
		for (const auto& test : contacts)
		{
			const auto name = test.at("instance").get<std::string>();
			const auto* actor = characters_.findByInstanceId(name);
			if (!actor || !CharacterService::isEnemy(*actor) || !actor->body.respawnOnMapReentry)
				fail("missing respawning field enemy " + name);
			const auto direction = CharacterService::directionStep(test.at("approach").get<std::string>());
			const Cell target{ actor->x, actor->y };
			const auto from = target - direction;
			if (!service_.standable(from, service_.player()) || !maps_.canStep(from, target))
				fail("blocked field encounter approach " + name);
			service_.relocate(service_.player(), from);
			maps_.follow(camera_.focus(maps_, from));
			keys_.reset();
			updateField(.3f);
			window.clear();
			field_.draw(window, menu_.uiResources().fieldStyle);
			fieldPreview(name + "_field");
			service_.advancePlayer(.05f, direction);
			const auto contact = field_.pollBattleContact();
			if (!contact || contact->enemyInstance != actor->instance) fail("missing contact " + name);
			startContactBattle(*contact);
			const auto& foes = battle_.session().units();
			for (const auto& member : state_.party)
			{
				if (member.gear.empty()) continue;
				const auto actual = std::find_if(foes.begin(),foes.end(),[&](const auto& unit) {
					return unit.team == Team::Player && unit.actorDefinitionId == member.id;
				});
				auto base = battleStatsFor(Team::Player,member.id);
				if (const auto rules = battleTactics().rules)
					if (const auto& profile = rules->profile(member.id); profile.base)
					{
						const int move = base.move;
						base = rules->derive(*profile.base,rules->contributions(member.id,BattleSession::profileFrom(member).attributes));
						base.move = move + rules->movementBonus(member.investedAgility);
					}
				for (const auto& [stat, amount] : member.gear)
					if (actual == foes.end() || equipmentStat(actual->base,stat)!=equipmentStat(base,stat)+amount)
						fail("missing battle equipment bonus " + member.id + " " + stat);
			}
			const int expected = test.at("enemies").get<int>();
			if (mode_ != GameMode::Battle || !battle_.fieldOrigin() || !battle_.active()
				|| std::count_if(foes.begin(), foes.end(), [](const auto& u) { return u.team == Team::Enemy; }) != expected
				|| std::any_of(foes.begin(), foes.end(), [&](const auto& u) {
					return u.team == Team::Enemy && u.actorDefinitionId != actor->body.id;
				})) fail("unexpected field party " + name);
			const auto previousView = window.getView();
			auto view = previousView;
			view.zoom(1.f / battleZoom());
			window.setView(view);
			const auto originalBag = bag_;
			const auto stats = battle_.playTestEncounter(window, menu_.uiResources(), false, {}, [](OpeningCue) { fail("unexpected opening dialogue"); },
				[&](const std::string& phase) {
					if (phase != "opening" && !phase.starts_with("item") && !phase.starts_with("victory")) return;
					window.clear();
					drawBattle(window);
					battle_.drawHud(window, menu_.uiResources(), dialogueFont_, keys_);
					fieldPreview(name + "_" + (phase=="opening" ? "battle" : phase));
				});
			window.setView(previousView);
			auto remaining = originalBag;
			battle_.session().updateInventory(remaining);
			if (bag_!=originalBag || (stats.contains("itemUses") && remaining==bag_))
				fail("field battle supplies not isolated");
			remaining = checkRewards(remaining,{});
			returnFromBattle();
			if (bag_!=remaining) fail("field items do not match victory screen " + name);
			if (field_.dialogueOpen() || characters_.hasInstanceId(name) || !service_.defeatedOnMap().contains(name))
				fail("field enemy still visible after victory " + name);
			roundTrip();
			if (bag_!=remaining) fail("field battle supplies lost across save and load");
			if (stats.contains("itemUses")) Log::info("field HP item and saved inventory passed " + name);
			if (characters_.hasInstanceId(name)) fail("premature field respawn " + name);
			Log::info("field encounter and saved defeat passed " + name + " enemies " + std::to_string(expected));
		}
		// Check sight lines and roads with the field encounters cleared, before restoring the save.
		for (const auto& shot : step.value("fieldPreviews", nlohmann::json::array()))
		{
			const auto& pos = shot.at("at");
			const Cell tile{ pos.at(0).get<int>(), pos.at(1).get<int>() };
			if (!service_.standable(tile, service_.player())) fail("invalid field preview");
			characters_.at(service_.player()).idle(shot.at("facing").get<std::string>());
			service_.relocate(service_.player(), tile);
			maps_.follow(camera_.focus(maps_, tile));
			keys_.reset();
			updateField(.3f);
			window.clear();
			field_.draw(window, menu_.uiResources().fieldStyle);
			menu_.drawHud(window, maps_, {});
			fieldPreview(shot.at("name").get<std::string>());
		}
		service_.arrive(checkpoint.tile);
		refreshStory();
		for (const auto& test : contacts)
			if (!characters_.hasInstanceId(test.at("instance").get<std::string>())) fail("missing respawn on map reentry");
		restoreSave(checkpoint);
		Log::info("field respawn on map reentry passed");
	};
	// Optional, identical map-only workload for comparing packs. No PNG readback,
	// display throttling or field draw is included in the timed samples.
	size_t measureMap = 0;
	getenv_s(&measureMap, nullptr, 0, "MAP_TOOL_MAP_BENCHMARK");
	nlohmann::json mapSamples = nlohmann::json::array();
	const auto benchmarkMap = [&](const std::string& name) {
		using Clock = std::chrono::steady_clock;
		const auto elapsed = [](auto start) {
			return std::chrono::duration<double, std::milli>(Clock::now() - start).count();
		};
		const auto memory = [] {
			PROCESS_MEMORY_COUNTERS_EX p{};
			if (!GetProcessMemoryInfo(GetCurrentProcess(), reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&p), sizeof(p)))
				fail("map benchmark memory");
			return nlohmann::json{{"privateBytes", p.PrivateUsage}, {"workingSet", p.WorkingSetSize}};
		};
		const auto cpu = [] {
			FILETIME created{}, exited{}, kernel{}, user{};
			if (!GetProcessTimes(GetCurrentProcess(), &created, &exited, &kernel, &user))
				fail("map benchmark CPU");
			auto ticks = [](FILETIME t) { return (std::uint64_t(t.dwHighDateTime) << 32) | t.dwLowDateTime; };
			return (ticks(kernel) + ticks(user)) / 10000.0;
		};
		auto keys = keys_;
		keys.reset();
		const auto toggle = [&] {
			if (!menu_.onShortcut(keys.binding(KeyAction::Map), keys)) fail("map benchmark shortcut");
		};
		const auto frame = [&] {
			menu_.draw(window, maps_, characters_, settings_.characterId, keys);
			glFinish();
		};
		constexpr int frames = 24;
		window.clear();
		glFinish();
		nlohmann::json sample{{"name", name}, {"route", route}, {"before", memory()},
			{"size", {window.getSize().x, window.getSize().y}}, {"framesPerBatch", frames}};
		auto start = Clock::now();
		toggle();
		frame();
		sample["openMs"] = elapsed(start);
		sample["opened"] = memory();
		for (int i = 0; i < 8; ++i) frame();
		const double before = cpu();
		for (int batch = 0; batch < 5; ++batch)
		{
			start = Clock::now();
			for (int i = 0; i < frames; ++i) frame();
			sample["msPerDraw"].push_back(elapsed(start) / frames);
		}
		sample["cpuMs"] = cpu() - before;
		sample["warm"] = memory();
		toggle();
		start = Clock::now();
		toggle();
		frame();
		sample["reopenMs"] = elapsed(start);
		toggle();
		if (menu_.isOpen()) fail("map benchmark close");
		const auto [textures, rgba, uploads, rebuilds, worldRgba] = menu_.testMapCache();
		sample["textureCount"] = textures;
		sample["rgbaBytes"] = rgba;
		sample["worldRgbaBytes"] = worldRgba;
		sample["textureUploads"] = uploads;
		sample["layoutRebuilds"] = rebuilds;
		sample["places"] = menu_.testMapLabels().size();
		mapSamples.push_back(std::move(sample));
		const auto dir = projectDirectory().parent_path() / "tmp" / "story-preview";
		fs::create_directories(dir);
		if (!(std::ofstream(dir / "map_benchmark.json") << mapSamples.dump(2))) fail("map benchmark output");
	};
	const auto mapPreview = [&](const std::string& name, bool controls = false) {
		if (measureMap) benchmarkMap(name);
		menu_.testVisitedMap(window, keys_, controls, [&](const std::string& suffix) {
			window.clear();
			field_.draw(window, menu_.uiResources().fieldStyle);
			menu_.draw(window, maps_, characters_, settings_.characterId, keys_);
			fieldPreview(name + suffix);
			window.display();
		});
		report["worldMaps"][name] = menu_.testWorldMapLabels();
	};
	const auto checkShop = [&](const StoryEvent& event, bool exercise) {
		if (!menu_.isOpen()) fail("merchant did not open shop " + event.id);
		if (event.interactFrom && service_.playerCell() != *event.interactFrom)
			fail("wrong side of the shop counter " + event.id);
		const auto press = [&](KeyAction action) {
			keys_.reset();
			keys_.handle(sf::Event::KeyPressed{keys_.binding(action)});
			menu_.updateOpen(keys_,0.f);
			applyPartyEdits();
			keys_.reset();
		};
		const auto click = [&](const std::string& id) {
			menu_.testBagClick(window,id);
			applyPartyEdits();
		};
		const auto capture = [&](const std::string& name) {
			window.clear();
			field_.draw(window,menu_.uiResources().fieldStyle);
			menu_.draw(window,maps_,characters_,settings_.characterId,keys_);
			fieldPreview(name);
			window.display();
		};
		if (!exercise)
		{
			click("back");
			if (menu_.isOpen()) fail("shop did not close");
			return;
		}
		const auto original = bag_;
		const auto& offer = event.shop->stock.front();
		// Use an isolated test balance so this also works before the first victory.
		if (offer.buy > INT32_MAX/8) fail("checkShop needs an affordable first item");
		bag_.gold = 0;
		menu_.setInventory(catalog_,bag_);
		click("shopAction");
		if (bag_.gold || bag_.counts!=original.counts) fail("unfunded purchase");
		capture("shop_empty_purse");
		// Walk the whole list once, returning to the first paid item for the usual checks.
		int freePurchases = 0;
		for (const auto& entry : event.shop->stock)
		{
			if (entry.buy == 0)
			{
				if (!freePurchases) capture("shop_free");
				click("shopAction");
				click("shopAccept");
				if (bag_.gold || bag_.count(entry.item) != original.count(entry.item) + 1)
					fail("free shop purchase " + entry.item);
				++freePurchases;
			}
			press(KeyAction::MoveDown);
		}
		Log::info("shop purchases at zero gold: " + std::to_string(freePurchases));
		bag_.gold = 8*offer.buy;
		menu_.setInventory(catalog_,bag_);
		const auto start = bag_;
		press(KeyAction::MoveDown);
		press(KeyAction::MoveUp);
		click("shopMax");
		press(KeyAction::Interact);
		press(KeyAction::Cancel);
		if (!menu_.isOpen() || bag_!=start) fail("cancelled purchase");
		click("shopRow:0");
		press(KeyAction::MoveRight);
		capture("shop_buy");
		click("shopAction");
		capture("shop_confirm");
		if (bag_!=start) fail("purchase before confirmation");
		click("shopAccept");
		if (bag_.gold!=start.gold-2*offer.buy || bag_.count(offer.item)!=start.count(offer.item)+2)
			fail("shop purchase totals");
		capture("shop_bought");
		click("shopSell");
		menu_.testShopRows();
		press(KeyAction::BattleCommandNext);
		press(KeyAction::BattleCommandNext);
		capture("shop_sell");
		press(KeyAction::Interact);
		capture("shop_sell_confirm");
		press(KeyAction::Interact);
		if (bag_.gold!=start.gold-2*offer.buy+offer.sell || bag_.count(offer.item)!=start.count(offer.item)+1)
			fail("shop sale totals");
		menu_.testShopRows();
		const auto& def = catalog_.get(offer.item);
		if (!def.equipment())
		{
			auto member = state_.party.front();
			auto trial = bag_;
			auto& value = def.stat == "hp" ? member.hp : member.mp;
			const int cap = def.stat == "hp" ? member.maxHp : member.maxMp;
			value = def.stat == "hp" ? 1 : 0;
			const int expected = std::min(cap, value + def.amount);
			if (cap > value && (!catalog_.apply(trial,member,def.id) || value != expected
				|| trial.count(def.id) != bag_.count(def.id)-1))
				fail("purchased consumable did not restore its stat");
		}
		const auto traded = bag_;
		bag_ = {};
		bag_.counts[offer.item] = 1;
		for (const auto& entry : event.shop->stock)
		{
			const auto& gear = catalog_.get(entry.item);
			if (!gear.equipment() || gear.id == offer.item) continue;
			bag_.loadouts["absent"][gear.slot] = gear.id;
			bag_.counts[gear.id] = 1;
			break;
		}
		menu_.setInventory(catalog_,bag_);
		menu_.testShopRows();
		click("shopAction");
		click("shopAccept");
		if (bag_.gold != offer.sell || bag_.count(offer.item)) fail("last sale");
		menu_.testShopRows();
		capture("shop_sell_empty");
		press(KeyAction::MoveDown);
		press(KeyAction::Interact);
		press(KeyAction::Interact);
		if (bag_.gold != offer.sell || bag_.count(offer.item)) fail("empty sell list changed balance");
		click("shopBuy");
		bag_ = traded;
		menu_.setInventory(catalog_,bag_);
		Log::info("sell tab, equipped copies, final sale and consumable checks passed " + event.id);
		press(KeyAction::Cancel);
		if (menu_.isOpen()) fail("shop should close directly to the field");
		roundTrip();
		const auto purchased = captureSave();
		auto previous = purchased;
		for (const auto tile : event.displacedTiles)
		{
			previous.tile = tile;
			restoreSave(previous);
			if (service_.playerCell() != *event.interactFrom || bag_.gold != purchased.inventory->gold)
				fail("old shop floor position was not restored at the counter " + event.id);
		}
		const auto merchant = std::find_if(story_.events.begin(), story_.events.end(), [&](const auto& e) {
			return e.point.map == event.point.map && e.actor == event.shop->merchant && state_.available(e);
		});
		if (merchant == story_.events.end() || (event.actor.empty() && (merchant->shop || merchant->signOffset)))
			fail("missing independent merchant conversation " + event.id);
		previous.tile = event.point.tile;
		restoreSave(previous);
		if (service_.playerCell() == previous.tile)
		{
			if (manhattan(field_.storyTile(*merchant), previous.tile) != 1)
				fail("merchant did not move beside the saved player");
		}
		else if (service_.playerCell() != event.interactFrom || field_.storyTile(*merchant) != merchant->point.tile)
			fail("player and merchant on the wrong side of the counter");
		restoreSave(purchased);
		bag_ = original;
		menu_.setInventory(catalog_,bag_);
		Log::info("shop purchase, cancellation, sale and save round-trip passed " + event.id);
	};
	bool clickedWalker = false;
	const auto play = [&](const nlohmann::json& steps) {
		for (const auto& step : steps)
		{
			const auto id = step.at("id").get<std::string>();
			const bool reminder = step.value("blockedDialogue", false);
			auto expectedPaths = service_.visitedPaths();
			const auto found = std::find_if(story_.events.begin(), story_.events.end(), [&](const auto& e) { return e.id == id; });
			if (found == story_.events.end() || (!reminder && !state_.available(*found)) || found->point.map != storyMap_)
				fail("unavailable story event " + id);
			if (reminder && (!found->boundary() || found->requiresFollower.empty() || found->lines.empty()))
				fail("missing boundary reminder " + id);
			const auto* it = &*found;
			std::optional<Inventory> afterChest;
			if (step.value("checkDisplaced", false))
			{
				const auto saved = captureSave();
				auto former = saved;
				if (it->displacedTiles.empty()) fail("no former fixture positions " + id);
				for (const auto tile : it->displacedTiles)
				{
					former.tile = tile;
					restoreSave(former);
					if (service_.playerCell() != it->interactFrom.value_or(it->point.tile) || captureSave().inventory != saved.inventory)
						fail("invalid restoration at a moved fixture " + id);
				}
				restoreSave(saved);
			}
			if (it->chest)
			{
				field_.testChestState(*it, false);
				const auto& loot = it->chest->reward;
				afterChest = bag_;
				auto full = bag_;
				if (loot.item.empty())
				{
					afterChest->gold += loot.amount;
					full.gold = INT_MAX - loot.amount + 1;
				}
				else
				{
					afterChest->counts[loot.item] += loot.amount;
					full.counts[loot.item] = Inventory::stackLimit - loot.amount + 1;
				}
				const auto original = full;
				if (full.collect(loot) || full != original) fail("partial or overflowing chest reward " + id);
			}
			std::optional<StoryEvent> crossing;
			if (step.contains("edgeOffset"))
			{
				if (!it->wholeEdge) fail("expected whole edge " + id);
				crossing = *it;
				it = &*crossing;
				const int offset = step.at("edgeOffset");
				for (auto* tile : { &crossing->point.tile, &crossing->destination->tile })
				{
					if (it->boundaryStep.x == 0) tile->x = offset;
					else tile->y = offset;
				}
				if (!maps_.walkable(it->point.tile)) fail("blocked test source " + id);
				if (step.value("blocked", false))
				{
					if (maps_.boundaryExit(it->point.tile, it->boundaryStep)
						|| maps_.beginNeighbor(it->point.tile + it->boundaryStep))
						fail("blocked landing accepted " + id);
					Log::info("blocked landing rejected " + id + " offset " + std::to_string(offset));
					continue;
				}
			}
			const auto restFacing = step.value("restFacing", "");
			const auto checkRest = [&] {
				if (restFacing.empty()) return;
				const auto* resident = characters_.findByInstanceId(it->actorInstanceId());
				if (!resident || resident->body.movement || field_.storyTile(*it) != it->point.tile
					|| resident->body.state != "idle" || resident->body.direction != restFacing)
					fail("unexpected resident position or resting pose " + id);
			};
			checkRest();
			const auto* npc = characters_.findByInstanceId(it->actorInstanceId());
			const bool walkingTest = !clickedWalker && it->repeat && npc && npc->body.movement;
			if (walkingTest)
			{
				// The actor already occupies its next tile but is still drawn near the old one.
				float x, y, along;
				for (int tick = 0; tick < 120; ++tick)
				{
					service_.advanceNpcs(.05f);
					if (service_.slide(npc->instance, x, y, along) && along >= .15f && along <= .4f)
					{
						clickedWalker = true;
						break;
					}
				}
				if (!clickedWalker) fail("could not click walking resident " + id);
				window.clear();
				field_.draw(window, menu_.uiResources().fieldStyle);
				fieldPreview("resident_walk");
			}
			const bool walkDoor = step.contains("walkDoor");
			const bool hold = (walkDoor || reminder) && step.value("hold", false);
			const auto approachMode = step.value("approach", "");
			const bool walkAcross = approachMode == "walk";
			const bool keyboard = walkAcross || walkDoor || step.contains("talkFrom") || step.value("keyboard", false);
			KeyAction key = KeyAction::Interact;
			std::optional<Cell> firstStep, areaLanding;
			if (step.contains("enterPath"))
			{
				const auto path = step.at("enterPath").get<std::array<std::array<int, 2>, 3>>();
				const Cell start{path[0][0],path[0][1]}, target{path[1][0],path[1][1]};
				areaLanding = Cell{path[2][0],path[2][1]};
				if (!it->enterArea || it->enterArea->contains(start) || !it->enterArea->contains(*areaLanding)
					|| !service_.standable(start, service_.player())) fail("invalid entry path " + id);
				service_.relocate(service_.player(), start);
				keys_.reset();
				updateField(0.f);
				updateStory();
				if (running_ || field_.dialogueOpen()) fail("area started before entry " + id);
				if (step.value("preview", false))
				{
					window.clear();
					field_.draw(window, menu_.uiResources().fieldStyle);
					fieldPreview(id + "_trail");
				}
				if (walkAcross)
				{
					const auto d = target - start;
					if ((!d.x) == (!d.y)) fail("walk test needs a straight path " + id);
					key = d.x < 0 ? KeyAction::MoveLeft : d.x > 0 ? KeyAction::MoveRight
						: d.y < 0 ? KeyAction::MoveUp : KeyAction::MoveDown;
				}
				else if (approachMode == "click") field_.testClickFloor(target);
				else fail("missing entry path input " + id);
			}
			if (step.contains("crossing"))
			{
				const auto span = step.at("crossing").get<std::array<std::array<int, 2>, 2>>();
				const Cell first{ span[0][0], span[0][1] }, last{ span[1][0], span[1][1] };
				const Cell dir = last - first;
				if (!it->onEnter || !npc || !it->lines.empty() || it->battle.empty() || it->point.tile != last
					|| manhattan(first, last) != 1 || !maps_.canStep(first, last) || !maps_.canStep(last, first))
					fail("invalid guarded crossing " + id);
				firstStep = first;
				const auto& map = maps_.current();
				for (int i = 0; i < (dir.x ? map.height : map.width); ++i)
				{
					const Cell tile = dir.x ? Cell{first.x, i} : Cell{i, first.y};
					if (tile != first && (maps_.walkable(tile) || maps_.walkable(tile + dir)))
						fail("open water beside crossing " + id);
				}
				if (walkAcross || approachMode == "click")
				{
					service_.relocate(service_.player(), first - dir);
					keys_.reset();
					updateField(0.f);
					if (walkAcross)
						key = dir.x > 0 ? KeyAction::MoveRight : dir.x < 0 ? KeyAction::MoveLeft
							: dir.y > 0 ? KeyAction::MoveDown : KeyAction::MoveUp;
					else field_.testClickFloor(last + dir, it);
				}
			}
			if (step.contains("talkFrom"))
			{
				const auto side = CharacterService::directionStep(step.at("talkFrom").get<std::string>());
				const auto here = field_.storyTile(*it) + side;
				if (!npc || side == Cell{} || !service_.standable(here, service_.player()))
					fail("blocked conversation approach " + id);
				service_.relocate(service_.player(), here);
			}
			else if (walkDoor || (keyboard && it->boundary()))
			{
				if (walkDoor && !it->door()) fail("expected door " + id);
				const Cell out = walkDoor ? CharacterService::directionStep(step.at("walkDoor").get<std::string>()) : it->boundaryStep;
				const auto keyFor = [](Cell d) {
					return d.x < 0 ? KeyAction::MoveLeft : d.x > 0 ? KeyAction::MoveRight
						: d.y < 0 ? KeyAction::MoveUp : KeyAction::MoveDown;
				};
				const bool sideways = step.value("sideways", false);
				const Cell approach = sideways ? Cell{out.y, -out.x} : out;
				const auto inside = it->point.tile - approach;
				if (out == Cell{} || !service_.standable(inside, service_.player())) fail("blocked exit approach " + id);
				if (step.value("fromLanding", false))
				{
					const auto landing = it->stairs ? it->point.tile : inside;
					if (service_.playerCell() != landing || field_.storyInteraction(false))
						fail("expected a safe landing at " + id);
				}
				else service_.relocate(service_.player(), inside);
				const auto singleStep = [&](Cell d, Cell goal) {
					keys_.reset();
					keys_.handle(sf::Event::KeyPressed{ keys_.binding(keyFor(d)) });
					for (int tick = 0; tick < 60; ++tick)
					{
						updateField(.05f);
						updateStory();
						if (running_ || field_.transitioning() || maps_.loading()) fail("early door transfer " + id);
						keys_.reset();
						if (!service_.playerGliding()) break;
					}
					if (service_.playerGliding() || service_.playerCell() != goal) fail("missed door approach " + id);
				};
				if (step.contains("captureClimb"))
				{
					if (!it->stairs || out != Cell{0, -1}) fail("missing climb " + id);
					const Cell base = it->stairs->base;
					const Cell top = it->point.tile;
					const auto& sound = it->stairs->stepSound;
					const auto& map = maps_.current();
					if (base.y <= inside.y || map.elevationAt(base.x, base.y) != 0)
						fail("missing intermediate step " + id);
					if (step.value("fromLanding", false))
					{
						for (Cell from = top; from != base; from = from - out)
							singleStep({0, 1}, from - out);
					}
					else service_.relocate(service_.player(), base);
					for (Cell from = base; from != top; from = from + out)
					{
						const Cell to = from + out;
						if (map.elevationAt(to.x, to.y) != base.y - to.y) fail("wrong stair heights " + id);
						if (!sound.empty() && (field_.stairSound(from, to) != (to == top ? "" : sound)
							|| field_.stairSound(to, from) != sound)) fail("wrong stair footstep cue " + id);
						if (to != top) singleStep(out, to);
					}
					if (!field_.stairSound(inside, inside).empty() || !field_.stairSound(base - out, base).empty())
						fail("unexpected stair footstep cue " + id);
					window.clear();
					field_.draw(window, menu_.uiResources().fieldStyle);
					fieldPreview(step.at("captureClimb").get<std::string>());
					for (Cell from = inside; from != base; from = from - out)
						singleStep({0, 1}, from - out);
				}
				// A boundary can be approached sideways without leaving the map.
				if (sideways) singleStep(approach, it->point.tile);
				key = keyFor(out);
			}
			if (step.value("clickStairs", false))
			{
				if (!it->stairs) fail("expected staircase " + id);
				const auto base = it->stairs->base;
				const auto clickStep = [&](Cell target) {
					field_.testClickFloor(target);
					keys_.reset();
					for (int tick = 0; tick < 60; ++tick)
					{
						updateField(.05f);
						updateStory();
						if (running_ || field_.transitioning()) fail("stair click skipped a step " + id);
						if (service_.playerCell() == target && !service_.playerGliding()) break;
					}
					if (service_.playerCell() != target || service_.playerGliding()) fail("missed clicked step " + id);
				};
				const int top = it->point.tile.y;
				clickStep(base);
				for (int y = base.y - 1; y > top; --y) clickStep({base.x, y});
				for (int y = top + 2; y <= base.y; ++y) clickStep({base.x, y});
				for (int y = base.y - 1; y > top; --y) clickStep({base.x, y});
				Log::info("individual stair clicks passed " + id);
			}
			if (field_.testSignHover(*it))
			{
				window.clear();
				field_.draw(window, menu_.uiResources().fieldStyle);
				fieldPreview("sign_" + id);
				field_.clearHover();
				Log::info("post hover and leave passed " + id);
			}
			if (field_.testInteractionFocus(*it))
			{
				window.clear();
				field_.draw(window, menu_.uiResources().fieldStyle);
				const auto focused = fieldPreview("focus_" + id);
				field_.clearHover();
				// A valid hit can still be invisible if the backdrop is painted over the border.
				window.clear();
				field_.draw(window, menu_.uiResources().fieldStyle);
				const auto plain = fieldPixels();
				const auto bytes = focused.getSize().x * focused.getSize().y * 4;
				if (std::equal(focused.getPixelsPtr(), focused.getPixelsPtr() + bytes, plain.getPixelsPtr()))
					fail("invisible interaction outline " + id);
			}
			if (!keyboard && approachMode != "click" && !it->automatic && !field_.testApproachStory(*it)) fail("no route to " + id);
			// A repeatable boundary can immediately start a one-time event on the destination map.
			const auto arrival = step.value("arrival", "");
			auto expectedFlags = state_.flags;
			if (!arrival.empty() && (!it->boundary() || !expectedFlags.insert(arrival).second))
				fail("invalid arrival event " + arrival);
			bool lose = step.value("lose", false);
			const auto partyBeforeBattle = state_.party;
			std::optional<Inventory> expectedBag;
			bool ended = false;
			bool entryCaptured = false;
			int followFrames = 0;
			std::size_t dialogueNumber = 0;
			bool spoke = false;
			std::size_t dialogueTick = 0;
			int actionTick = 0, incomingTicks = 0;
			int sceneFrame = 0;
			const bool recordScene = captureMotion && step.contains("captureScene");
			const auto saveSceneFrame = [&] {
				window.clear();
				field_.draw(window, menu_.uiResources().fieldStyle);
				fieldPreview(id + "_scene_" + std::to_string(1000 + sceneFrame++));
			};
			const int incoming = step.value("incoming", 0);
			bool midStep = step.value("saveDuringStep", false);
			const auto beforeStep = midStep ? std::optional{captureSave()} : std::nullopt;
			const auto encounterOrigin = service_.playerCell();
			std::vector<Cell> entranceTiles, landingTiles;
			for (int tick = 0; tick < 600; ++tick)
			{
				updateAudio(.05f, 0.f, true);
				if ((hold || (areaLanding && walkAcross && !entryCaptured)) && tick > 0) keys_.beginFrame();
				else keys_.reset();
				if (keyboard && tick == 0) keys_.handle(sf::Event::KeyPressed{ keys_.binding(key) });
				if (mode_ == GameMode::Battle)
				{
					if (incoming)
					{
						if (incomingTicks < 2 || characters_.findByInstanceId("approach:0")
							|| service_.playerCell() != encounterOrigin || dialogueNumber != 0)
							fail("battle did not follow the silent field approach " + id);
						const auto& spec = story_.battles.at(it->battle);
						if (spec.fieldRadius)
						{
							const auto origin = battle_.fieldOrigin();
							const auto& board = battle_.mapDefinition();
							if (!origin || board.id != spec.arena || !board.fieldMovement || landingTiles.size() != spec.enemies.size())
								fail("story battle lost its field map " + id);
							std::size_t enemy = 0;
							for (const auto& unit : battle_.session().units())
							{
								const Cell tile = *origin + unit.cell;
								if (unit.team == Team::Enemy)
								{
									if (tile != landingTiles.at(enemy++)) fail("enemy moved during battle handoff " + id);
								}
								else
								{
									const auto* ally = unit.actorDefinitionId == settings_.characterId ? &characters_.actor(service_.player())
										: characters_.findByInstanceId("follower:" + unit.actorDefinitionId);
									if (!ally || tile != Cell{ally->x, ally->y}) fail("ally moved during battle handoff " + id);
								}
								if (board.tiles[unit.cell.y][unit.cell.x] != maps_.current().tiles[tile.y][tile.x])
									fail("terrain changed under a story battle unit " + id);
							}
							if (enemy != landingTiles.size()) fail("missing enemy after field approach " + id);
							Log::info("field formation preserved " + id + " board " + std::to_string(board.width) + "x"
								+ std::to_string(board.height) + " enemies " + std::to_string(enemy));
						}
						incomingTicks = 0;
						entranceTiles.clear();
						landingTiles.clear();
					}
					if (firstStep && (service_.playerGliding() || service_.playerCell() != *firstStep || field_.dialogueOpen()))
						fail("battle did not begin on entering the crossing " + id);
					const auto previousView = window.getView();
					auto view = previousView;
					view.zoom(1.f / battleZoom());
					window.setView(view);
					const auto& props = battle_.mapDefinition().props;
					const bool previewShadows = !lose && step.value("preview", false)
						&& std::any_of(props.begin(), props.end(), [](const auto& prop) { return prop.castShadow; });
					if (previewShadows) checkShadows(id, [&] { drawBattle(window); });
					window.clear();
					drawBattle(window);
					if (previewShadows) fieldPreview(id + "_shadows");
					battle_.drawHud(window, menu_.uiResources(), dialogueFont_, keys_);
					const auto snapshot = [&](const std::string& name, bool knockout = false) {
						if ((lose && !knockout) || !step.value("preview", false)) return;
						const auto dir = projectDirectory().parent_path() / "tmp" / "story-preview";
						fs::create_directories(dir);
						sf::Texture frame(window.getSize());
						frame.update(window);
						if (!frame.copyToImage().saveToFile(dir / (name + ".png"))) fail("battle preview failed");
					};
					snapshot(id + "_battle_start");
					window.display();
					const auto preferred = step.value("preferSkill", "");
					const auto beforeItems = bag_;
					const auto stats = battle_.playTestEncounter(window, menu_.uiResources(), lose, preferred, [&](OpeningCue cue) {
						showBattleCue(cue);
						do
						{
							updateAudio(.05f, 0.f, true);
							window.clear();
							drawBattle(window);
							field_.drawDialogue(window, menu_.uiResources().fieldStyle);
							if (cue == OpeningCue::None) snapshot(id);
							else if (cue == OpeningCue::Cast && field_.dialogueOpen()) snapshot(id + "_cast");
							if (field_.dialogueOpen())
							{
								keys_.reset();
								keys_.handle(sf::Event::KeyPressed{ keys_.binding(KeyAction::Interact) });
								updateField(.05f);
							}
						} while (field_.dialogueOpen());
					}, [&](const std::string& name) {
						// Refresh sprite hit testing after entry even when captures are disabled.
						const bool knockout = name.starts_with("falling_") || name.starts_with("fallen_") || name.starts_with("knockout_");
						if (name != "opening" && ((lose && !knockout) || !step.value("preview", false))) return;
						window.clear();
						drawBattle(window);
						battle_.drawHud(window, menu_.uiResources(), dialogueFont_, keys_);
						snapshot(id + "_" + name, knockout);
					});
					const nlohmann::json entry = { {"route", route}, {"event", id}, {"defeat", lose},
						{"preferSkill", preferred}, {"stats", stats} };
					report["battles"].push_back(entry);
					Log::info("story encounter " + entry.dump());
					// Deliberate losses test retry only, never the balance of a normal run.
					if (!lose && step.contains("balance"))
					{
						const auto& limits = step.at("balance");
						if (!limits.is_object()) fail("expected balance ranges for " + id);
						for (const auto& [name, range] : limits.items())
						{
							if (!stats.contains(name) || !range.is_array() || range.size() != 2
								|| !range[0].is_number_integer() || !range[1].is_number_integer()
								|| stats.at(name) < range[0] || stats.at(name) > range[1])
								fail("story balance " + id + " " + name + " expected " + range.dump() + " got " + entry.dump());
						}
					}
					window.setView(previousView);
					if (bag_!=beforeItems) fail("item granted before battle confirmation " + id);
					if (lose || it->replay)
					{
						if (battle_.victoryLoot()!=VictoryLoot{}) fail("loot on loss or replay " + id);
					}
					else
					{
						auto remaining = beforeItems;
						battle_.session().updateInventory(remaining);
						expectedBag = checkRewards(remaining,it->grantedItem(step.value("option",0)));
					}
					returnFromBattle();
					if ((lose || it->replay) && bag_!=beforeItems) fail("bag changed on loss or replay " + id);
					const auto& encounter = story_.battles.at(it->battle);
					if ((lose ? encounter.retry : encounter.victory).empty() && field_.dialogueOpen())
						fail("unexpected battle dialogue " + id);
					// Check the first frame back on the field, before closing any victory or retry dialogue.
					if (firstStep && characters_.hasInstanceId(it->actorInstanceId()) != lose)
						fail("wrong crossing guard visibility on battle return " + id);
					if (!lose && step.value("preview", false))
					{
						window.clear();
						field_.draw(window, menu_.uiResources().fieldStyle);
						fieldPreview(id + "_victory_field");
					}
					if (lose)
					{
						for (std::size_t i = 0; i < partyBeforeBattle.size(); ++i)
							if (state_.party.at(i).growth != partyBeforeBattle[i].growth) fail("growth on defeat " + id);
						if (field_.dialogueOpen()) field_.closeDialogue();
						else
						{
							updateStory();
							if (running_ || mode_ == GameMode::Battle) fail("automatic retry after defeat " + id);
						}
						if (state_.flags != expectedFlags) fail("unexpected progress on defeat " + id);
						if (areaLanding)
						{
							keys_.reset();
							updateStory();
							if (running_ || field_.dialogueOpen()) fail("automatic area retry while idle " + id);
							const auto path = step.at("enterPath").get<std::array<std::array<int, 2>, 3>>();
							field_.testClickFloor({path[1][0], path[1][1]});
						}
						else if (!it->automatic && !field_.testApproachStory(*it)) fail("cannot retry " + id);
						lose = false;
						continue;
					}
				}
				else
				{
					if (field_.playingAction())
					{
						if (incoming && characters_.findByInstanceId("approach:0"))
						{
							const auto& enemies = story_.battles.at(it->battle).enemies;
							if (incoming != static_cast<int>(enemies.size())) fail("wrong incoming count " + id);
							std::vector<Cell> tiles;
							for (int i = 0; i < incoming; ++i)
							{
								const auto* actor = characters_.findByInstanceId("approach:" + std::to_string(i));
								if (!actor || actor->body.id != enemies[i]) fail("wrong incoming actor " + id);
								const Cell tile{actor->x, actor->y};
								if (!maps_.walkable(tile) || tile == encounterOrigin
									|| std::find(tiles.begin(), tiles.end(), tile) != tiles.end())
									fail("invalid enemy approach tile " + id);
								tiles.push_back(tile);
							}
							landingTiles = tiles;
							if (++incomingTicks == 1) entranceTiles = tiles;
							if (incomingTicks == 44)
								for (int i = 0; i < incoming; ++i)
									if (manhattan(tiles[i], encounterOrigin) >= manhattan(entranceTiles[i], encounterOrigin))
										fail("enemy did not approach " + id);
							if (step.value("preview", false) && !lose && (incomingTicks == 26 || incomingTicks == 44))
							{
								window.clear();
								field_.draw(window, menu_.uiResources().fieldStyle);
								fieldPreview(id + (incomingTicks == 26 ? "_approach" : "_surround"));
							}
						}
						// Pressing confirm while a command plays must not advance the next line.
						keys_.handle(sf::Event::KeyPressed{ keys_.binding(KeyAction::Interact) });
						++actionTick;
						std::string shot;
						if (actionTick == 3) shot = id + "_action_" + std::to_string(dialogueNumber);
						if (recordScene) saveSceneFrame();
						const bool sample = dialogueNumber == step.value("captureBefore", 0u) && step.contains("captureAction");
						if (sample) shot = step.at("captureAction").value(std::to_string(actionTick), shot);
						const bool record = captureMotion && sample && !recordScene;
						if (record || !shot.empty())
						{
							window.clear();
							field_.draw(window, menu_.uiResources().fieldStyle);
							if (!shot.empty()) fieldPreview(shot);
							if (record) fieldPreview(id + "_motion_" + std::to_string(1000 + actionTick));
						}
					}
					else if (field_.dialogueOpen())
					{
						actionTick = 0;
						// A capture-only extra dwell keeps live typing, portraits and particles in sync.
						if (recordScene)
						{
							const auto hold = step.at("captureScene").at(dialogueNumber).get<int>();
							for (int i = 0; i < 300 && (field_.delivery().typing() || i < hold); ++i)
							{
								saveSceneFrame();
								updateField(.05f);
							}
						}
						if (const auto shots = step.find("captureTyping"); shots != step.end() && field_.delivery().typing())
						{
							if (const auto shot = shots->find(std::to_string(dialogueNumber)); shot != shots->end())
							{
								field_.delivery().update(.22f);
								window.clear();
								field_.draw(window, menu_.uiResources().fieldStyle);
								fieldPreview(shot->get<std::string>());
							}
						}
						if (field_.delivery().typing())
						{
							field_.onMousePress(sf::Mouse::Button::Left, {3, 3}, window.getSize());
							if (!field_.dialogueOpen() || field_.delivery().typing() || field_.playingAction())
								fail("confirm skipped a line while revealing text " + id);
						}
						// Let pickup and memory effects reach their final pose before taking a preview.
						const bool previewLine = step.contains("captureLine") && dialogueNumber == step.at("captureLine");
						if (step.contains("captureLine") && field_.blackingOut()) updateField(2.05f);
						if (it->hasChoice() || previewLine || field_.showingCard()) updateField(.75f);
						window.clear();
						field_.draw(window, menu_.uiResources().fieldStyle);
						if (it->hasChoice()) fieldPreview("choice_" + id);
						if (previewLine) fieldPreview("memory_" + id);
						if (const auto shots = step.find("captureDialogue"); shots != step.end())
						{
							const auto shot = shots->find(std::to_string(dialogueNumber));
							if (shot != shots->end()) fieldPreview(shot->get<std::string>());
						}
						if (it->hasChoice() && step.value("option", 0) == 1)
							keys_.handle(sf::Event::KeyPressed{ keys_.binding(KeyAction::MoveRight) });
						keys_.handle(sf::Event::KeyPressed{ keys_.binding(KeyAction::Interact) });
						++dialogueNumber;
					}
					updateField(.05f);
					mode_ = field_.dialogueOpen() ? GameMode::Dialogue : GameMode::Field;
					updateStory();
				}
				checkFollowers();
				if (midStep && service_.playerGliding() && !maps_.loading())
				{
					slots.save(1, captureSave(), true);
					const auto saved = slots.load(1, false);
					if (service_.playerCell() == saved.tile || saved.tile != beforeStep->tile
						|| saved.visitedTiles != beforeStep->visitedTiles || saved.visitedPaths != beforeStep->visitedPaths)
						fail("saved a reserved destination as visited before landing " + id);
					midStep = false;
					Log::info("mid-step save kept the last landing " + id);
				}
				if (reminder)
				{
					if (running_ || maps_.loading() || storyMap_ != it->point.map || state_.flags != expectedFlags
						|| (field_.dialogueOpen() && service_.playerGliding()))
						fail("blocked boundary started travel or interrupted a step " + id);
					if (!dialogueNumber || field_.dialogueOpen()) continue;
					if (service_.playerCell() != it->point.tile || dialogueNumber != it->lines.size())
						fail("wrong boundary reminder or landing " + id);
					Log::info("blocked boundary dialogue passed " + id + (keyboard ? " keyboard" : " click"));
					ended = true;
					break;
				}
				if (areaLanding && !entryCaptured && running_ == it)
				{
					if (service_.playerGliding() || service_.playerCell() != *areaLanding)
						fail("automatic event missed its landing " + id);
					Log::info("automatic area entry " + id + " " + approachMode + " at "
						+ std::to_string(areaLanding->x) + "," + std::to_string(areaLanding->y));
					entryCaptured = true;
				}
				if (firstStep && !entryCaptured && service_.playerCell() == *firstStep
					&& service_.playerGliding() && step.value("preview", false))
				{
					// Keep the last moving frame before landing triggers the encounter.
					window.clear();
					field_.draw(window, menu_.uiResources().fieldStyle);
					fieldPreview(id + "_boarding");
				}
				if (firstStep && !entryCaptured && mode_ == GameMode::Battle)
				{
					Log::info("crossing battle started on landing " + id + " " + approachMode);
					if (step.value("preview", false))
					{
						window.clear();
						field_.draw(window, menu_.uiResources().fieldStyle);
						fieldPreview(id + "_entry");
					}
					entryCaptured = true;
				}
				if (step.contains("captureFollow") && service_.playerGliding() && ++followFrames == 8)
				{
					window.clear();
					field_.draw(window, menu_.uiResources().fieldStyle);
					const auto name = step.at("captureFollow").get<std::string>();
					const auto together = fieldPreview(name);
					checkShadows(name, [&] { field_.draw(window, menu_.uiResources().fieldStyle); });
					const auto bytes = together.getSize().x * together.getSize().y * 4;
					field_.setShowFollowers(false);
					checkFollowers();
					window.clear();
					field_.draw(window, menu_.uiResources().fieldStyle);
					const auto solo = fieldPreview(name + "_solo");
					field_.setShowFollowers(true);
					if (std::equal(together.getPixelsPtr(), together.getPixelsPtr() + bytes, solo.getPixelsPtr()))
						fail("follower visibility had no effect on the field");
				}
				if (step.contains("immediatePose") && state_.flags.contains(id))
				{
					const auto& player = characters_.actor(service_.player()).body;
					if (!running_ || !running_->immediate || !field_.playingAction()
						|| player.state != step.at("immediatePose").get<std::string>() || player.elapsed != 0.f)
						fail("first field frame did not start the requested pose after " + id);
					Log::info("immediate field pose " + player.state + " after " + id);
					ended = true;
					break;
				}
				if (running_ && running_ != it && !(running_->automatic && running_->id == arrival))
					fail("unexpected event " + running_->id + " on route to " + id);
				if (running_ && it->stepOn)
				{
					if (service_.playerGliding() || service_.playerCell() != it->point.tile)
						fail("floor exit activated before arrival " + id);
					if (step.contains("captureEntry") && !entryCaptured)
					{
						window.clear();
						field_.draw(window, menu_.uiResources().fieldStyle);
						fieldPreview(step.at("captureEntry").get<std::string>());
						entryCaptured = true;
					}
				}
				if (running_ == &*it && field_.dialogueOpen() && !field_.playingAction() && !it->actor.empty() && !it->onEnter)
				{
					const auto* speaker = characters_.findByInstanceId(it->actorInstanceId());
					if (!speaker || !field_.directedActor(speaker->instance))
						checkSpeaker(*it, step.value("fixed", false) ? restFacing : "");
					if (!spoke && (walkingTest || (!restFacing.empty() && step.contains("capture"))))
					{
						window.clear();
						field_.draw(window, menu_.uiResources().fieldStyle);
						fieldPreview(walkingTest ? "resident_talk" : "talk_" + id);
					}
					spoke = true;
				}
				if (running_ == &*it && field_.dialogueOpen() && it->actor.empty()) spoke = true;
				if (it->disguise.has_value() && field_.dialogueOpen() && !field_.playingAction() && ++dialogueTick == 3)
				{
					window.clear();
					field_.draw(window, menu_.uiResources().fieldStyle);
					fieldPreview("disguise_" + id);
				}
				const bool repeated = it->repeat && (!it->shop || menu_.isOpen()) && !field_.dialogueOpen() && !service_.playerGliding() && !field_.transitioning()
					&& (it->destination ? storyMap_ == it->destination->map && service_.playerCell() == it->destination->tile
						: (it->lines.empty() || spoke)
							&& (it->interactFrom ? service_.playerCell() == *it->interactFrom
								: manhattan(service_.playerCell(), field_.storyTile(*it)) <= 1));
				if (!running_ && (state_.flags.contains(id) || repeated))
				{
					ended = true;
					break;
				}
			}
			if (it->shop) checkShop(*it,step.value("checkShop",false));
			if (midStep) fail("missing in-motion save test " + id);
			if (!ended || lose || (it->repeat && expectedFlags != state_.flags)) fail("story step did not finish " + id);
			if (!it->battle.empty())
			{
				if (expectedBag)
				{
					auto roster = state_.party;
					catalog_.sync(*expectedBag,roster);
					if (bag_!=*expectedBag) fail("story items do not match victory screen " + id);
				}
				const auto& opening = story_.battles.at(it->battle).opening;
				if (!opening.replacement.empty() && !it->replay)
				{
					CharacterGrowth trial;
					trial.skills[opening.skill] = 1;
					const int paid = growthRules().upgradeCost(1);
					trial.skillCosts[opening.skill] = {paid};
					trial.replaceSkill(opening.actor, opening.skill, opening.replacement);
					const bool inherits = skillGrowthLimit(opening.replacement) > skillLevelFor(opening.actor, opening.replacement).current;
					if (trial.skills.contains(opening.skill) || trial.spentRanks(false,opening.replacement) != int(inherits)
						|| trial.sp != (inherits ? 0 : paid)) fail("story rank inheritance " + id);
				}
				const auto& rules = growthRules();
				std::int64_t cap = 0;
				for (int level = 1; level < rules.levelCap; ++level) cap += rules.requiredExperience(level);
				for (std::size_t i = 0; i < partyBeforeBattle.size(); ++i)
				{
					const auto& before = partyBeforeBattle[i];
					const auto& after = settings_.party.at(i).growth;
					std::int64_t reward = 0;
					if (before.profile && !it->replay && !it->repeat)
						for (const auto& monster : story_.battles.at(it->battle).enemies)
							reward += rules.experienceForMonster(monster, before.growth.level);
					const auto expected = std::min(cap, before.growth.totalExperience() + reward);
					if (after.totalExperience() != expected) fail("wrong victory EXP " + id);
					if (after.sp != before.growth.sp + (after.level-before.growth.level)*rules.pointsPerLevel)
						fail("wrong victory SP " + id);
					if (after.earnedStatPoints != before.growth.earnedStatPoints + (after.level-before.growth.level)*rules.statPointsPerLevel)
						fail("wrong level stat points " + id);
				}
			}
			if (state_.available(*it)) checkRest();
			else if (!restFacing.empty() && characters_.findByInstanceId(it->actorInstanceId()))
				fail("completed resident event still occupies its tile " + id);
			if (it->boundary())
			{
				const auto d = it->boundaryStep;
				const auto facing = d.x > 0 ? "right" : d.x < 0 ? "left" : d.y > 0 ? "down" : "up";
				if (characters_.actor(service_.player()).body.direction != facing)
					fail("wrong facing across boundary " + id);
			}
			if (it->door() && characters_.actor(service_.player()).body.direction != it->doorFacing)
				fail("wrong facing after door " + id);
			if (hold)
			{
				// An OS key repeat must not move the player past the landing.
				if (!keys_.held(key)) fail("door lost held direction " + id);
				keys_.beginFrame();
				keys_.handle(sf::Event::KeyPressed{ keys_.binding(key) });
				updateField(.05f);
				updateStory();
				if (running_ || field_.dialogueOpen() || service_.playerGliding()
					|| service_.playerCell() != (reminder ? it->point.tile : it->destination->tile))
					fail("held direction repeated an exit " + id);
				keys_.handle(sf::Event::KeyReleased{ keys_.binding(key) });
				updateField(0.f);
			}
			if (!reminder && it->destination && it->point.map != it->destination->map)
			{
				const std::pair path{ it->point.map, it->destination->map };
				const std::pair reverse{ path.second, path.first };
				if (std::find(expectedPaths.begin(), expectedPaths.end(), path) == expectedPaths.end()
					&& std::find(expectedPaths.begin(), expectedPaths.end(), reverse) == expectedPaths.end())
					expectedPaths.push_back(path);
			}
			if (service_.visitedPaths() != expectedPaths) fail("wrong map discovery after " + id);
			if (walkDoor) Log::info("directional door test passed " + id);
			if (it->door()) field_.testInteriorView();
			if (it->boundary()) field_.testSlopePicking();
			if (firstStep && (!entryCaptured || characters_.findByInstanceId(it->actorInstanceId())
				|| !service_.standable(it->point.tile, service_.player())))
				fail("crossing did not open after victory " + id);
			if (firstStep && step.value("preview", false))
			{
				// Capture both lips mid-stride. At rest the actor and deck can tie in depth,
				// hiding a draw-order regression that only affects the moving feet.
				const Cell across = it->point.tile - *firstStep;
				const auto stride = [&](Cell dir, const char* shot = nullptr) {
					if (!service_.stepInStory(dir, .25f)) fail("blocked crossing after victory " + id);
					if (shot)
					{
						service_.advancePlayer(.20f, {});
						checkFollowers();
						window.clear();
						field_.draw(window, menu_.uiResources().fieldStyle);
						fieldPreview(id + shot);
					}
					service_.advancePlayer(.25f, {});
				};
				const Cell back = *firstStep - it->point.tile;
				stride(across, "_follower");
				stride(across);
				stride(back, "_return");
				stride(back);
				stride(back);
				stride(across, "_approach");
				if (service_.playerCell() != *firstStep) fail("crossing did not round-trip " + id);
			}
			if (afterChest)
			{
				if (bag_ != *afterChest || state_.available(*it)) fail("incorrect reward " + id);
				field_.testChestState(*it, true);
				const auto& opening = objects_.object(it->focus->object).opening;
				if (opening)
				{
					// Normally save mid-swing. When requested, also render each real animation frame.
					const auto& instance = it->chest->instance;
					const int steps = captureOpenings ? opening->frames : opening->frames / 2;
					for (int frame = 0; frame < steps; ++frame)
					{
						if (field_.openingFrame(instance) != frame) fail("opening frame mismatch " + id);
						if (captureOpenings)
						{
							window.clear();
							field_.draw(window, menu_.uiResources().fieldStyle);
							menu_.drawHud(window, maps_, {});
							fieldPreview(id + "_open_" + std::to_string(1000 + frame));
						}
						// Sample just inside each frame, including non-integral time steps.
						const float dt = (frame == 0 ? 1.25f : 1.f) / opening->fps;
						field_.update(dt, keys_);
						menu_.tickHudNotice(dt);
					}
					if ((field_.openingFrame(instance) < 0) != (steps == opening->frames))
						fail("incorrect opening duration " + id);
					// Complete the notice timer on the mid-swing save path as well.
					if (steps < opening->frames)
						menu_.tickHudNotice(static_cast<float>(opening->frames - steps) / opening->fps);
				}
			}
			if (step.value("save", false)) roundTrip();
			if (step.value("unchangedSkills", false))
			{
				if (settings_.party.size() != partyBeforeBattle.size()) fail("unexpected party change " + id);
				for (std::size_t k = 0; k < settings_.party.size(); ++k)
				{
					const auto& was = partyBeforeBattle[k];
					const auto& now = settings_.party[k];
					if (now.skills != was.skills || now.equippedSkills != was.equippedSkills || now.storyPoints != was.storyPoints)
						fail("unexpected skill or points after " + id);
				}
			}
			if (step.contains("learn"))
			{
				const auto& grant = step.at("learn");
				const auto owner = grant.at("member").get<std::string>();
				const auto learned = grant.at("skill").get<std::string>();
				const auto match = [&](const auto& member) { return member.id == owner; };
				const auto before = std::find_if(partyBeforeBattle.begin(),partyBeforeBattle.end(),match);
				const auto after = std::find_if(settings_.party.begin(),settings_.party.end(),match);
				if (before == partyBeforeBattle.end() || after == settings_.party.end()) fail("skill recipient " + id);
				auto skills = before->skills;
				auto slots = before->equippedSkills;
				if (std::find(skills.begin(),skills.end(),learned) == skills.end())
				{
					skills.push_back(learned);
					if (slots.size() < maxEquippedSkills()) slots.push_back(learned);
				}
				if (after->skills != skills || after->equippedSkills != slots || after->storyPoints != before->storyPoints + it->points)
					fail("incorrect story skill or points " + id);
				Log::info("checked learned skill and loadout " + learned + " after " + id);
			}
			for (const auto& event : story_.events)
				if (event.chest && event.point.map == storyMap_)
					field_.testChestState(event, state_.flags.contains(event.id));
			if (afterChest)
			{
				if (step.value("save", false) && field_.openingFrame(it->chest->instance) >= 0)
					fail("opening animation replayed on restore " + id);
				if (field_.storyInteraction(true) == it || bag_ != *afterChest || state_.available(*it))
					fail("chest still collectible after restore " + id);
				const auto& loot = it->chest->reward;
				Log::info("chest collection, capacity and restore passed " + id + " "
					+ (loot.item.empty() ? "gold" : loot.item) + " +" + std::to_string(loot.amount)
					+ " balance " + std::to_string(loot.item.empty() ? bag_.gold : bag_.count(loot.item)));
			}
			for (const bool open : {true, false})
				for (const auto& xy : step.value(open ? "walkable" : "impassable", std::vector<std::array<int,2>>{}))
					if (maps_.walkable({xy[0], xy[1]}) != open) fail("wrong terrain after " + id);
			if (step.contains("mapCheck"))
			{
				const auto& check = step.at("mapCheck");
				const auto labels = menu_.testMapLabels();
				if (check.contains("count") && check.at("count").get<std::size_t>() != labels.size())
					fail("unexpected location count after " + id + ": " + std::to_string(labels.size()));
				for (const bool seen : {true, false})
					for (const auto& label : check.value(seen ? "seen" : "hidden", std::vector<std::string>{}))
						if ((std::find(labels.begin(), labels.end(), label) != labels.end()) != seen)
							fail("unexpected visibility of " + label + " after " + id);
				if (check.contains("capture")) mapPreview(check.at("capture").get<std::string>());
			}
			if (step.contains("inventory")) checkInventory(step.at("inventory"));
			if (step.contains("contacts")) checkContacts(step);
			for (const bool wanted : { true, false })
			{
				const auto field = wanted ? "available" : "unavailable";
				for (const auto& name : step.value(field, std::vector<std::string>{}))
				{
					const auto event = std::find_if(story_.events.begin(), story_.events.end(), [&](const auto& e) { return e.id == name; });
					if (event == story_.events.end() || state_.available(*event) != wanted)
						fail("expected " + name + " " + field + " after " + id);
				}
			}
			if (step.contains("allocate")) spendPoint(it->growthMember, step.at("allocate").get<std::string>());
			if (it->unlockHeart && std::none_of(settings_.party.begin(), settings_.party.end(),
				[&](const auto& m) { return m.id == it->growthMember && m.heartUnlocked; }))
				fail("heart did not unlock for " + it->growthMember);
			if (it->hasChoice() && state_.progress.history.back().option != step.value("option", 0))
				fail("wrong choice " + id);
			if (it->boundary() && step.contains("capture"))
			{
				// Capture after any foliage in front of the landing has faded.
				keys_.reset();
				updateField(.25f);
			}
			window.clear();
			field_.draw(window, menu_.uiResources().fieldStyle);
			if (!field_.dialogueOpen()) menu_.drawHud(window, maps_, {});
			if (step.contains("capture")) fieldPreview(step.at("capture").get<std::string>());
			if (afterChest) menu_.tickHudNotice(3.f);
			if (step.value("preview", false)) fieldPreview(std::to_string(state_.progress.history.size()));
			if (step.contains("journal"))
				menu_.testJournal(step.at("journal").get<std::string>(), [&] {
					if (!step.contains("captureJournal")) return;
					menu_.draw(window, maps_, characters_, settings_.characterId, keys_);
					fieldPreview(step.at("captureJournal").get<std::string>());
				});
			window.display();
		}
	};
	field_.testInteriorView();
	if (!service_.visitedPaths().empty()) fail("preloaded map counted as visited");
	play(script.at("common"));
	mapPreview("map_start", true);
	const auto branch = captureSave();
	// Exercise keyboard interaction from each accessible side before the residents move.
	for (const auto& e : story_.events)
	{
		const auto* npc = characters_.findByInstanceId(e.actorInstanceId());
		if (!npc || !npc->body.movement || !e.repeat) continue;
		for (const Cell step : { Cell{0, -1}, Cell{1, 0}, Cell{0, 1}, Cell{-1, 0} })
		{
			const auto here = field_.storyTile(e) + step;
			if (!service_.standable(here, service_.player())) continue;
			service_.relocate(service_.player(), here);
			if (field_.storyInteraction(true) != &e) fail("keyboard interaction missed " + e.id);
			checkSpeaker(e);
		}
	}
	service_.relocate(service_.player(), branch.tile);
	std::map<int, Cell> origins;
	for (const auto& a : characters_.actors())
		if ((a.instanceId.starts_with("story:") || a.instanceId.starts_with("scene:"))
			&& a.body.movement && a.body.movement->radius && *a.body.movement->radius > 0)
			origins.emplace(a.instance, Cell{a.x, a.y});
	std::set<int> moved;
	for (int tick = 0; tick < 240 && !origins.empty(); ++tick)
	{
		service_.advanceNpcs(.05f);
		for (const auto& [instance, origin] : origins)
		{
			const auto& npc = characters_.actor(instance);
			const int range = manhattan(origin, {npc.x, npc.y});
			if (range > *npc.body.movement->radius) fail("resident outside range " + npc.instanceId);
			if (range > 0) moved.insert(instance);
		}
	}
	if (moved.size() != origins.size()) fail("resident never walked");
	Log::info("resident range and facing self-tests passed for " + std::to_string(moved.size()) + " residents");
	for (const auto& test : script.at("branches"))
	{
		route = test.value("name", std::to_string(report["routes"].size() + 1));
		restoreSave(branch);
		if (service_.visitedTiles() != branch.visitedTiles) fail("tile history leaked between saves");
		if (service_.visitedPaths() != branch.visitedPaths) fail("map leaked between saves");
		if (service_.visitedWorldMaps() != branch.visitedWorldMaps) fail("world visits leaked between saves");
		play(test.at("steps"));
		roundTrip();
		mapPreview("map_route_" + std::to_string(report["routes"].size() + 1));
		if (test.contains("items") && state_.items != test.at("items").get<std::vector<std::string>>())
			fail("wrong story items after reload");
		if (test.contains("skills"))
			for (std::size_t i = 0; i < settings_.party.size(); ++i)
				if (settings_.party[i].skills != test.at("skills").at(i).get<std::vector<std::string>>())
					fail("wrong skills after reload");
		const auto expected = test.at("party").get<std::vector<std::string>>();
		if (!std::equal(expected.begin(), expected.end(), settings_.party.begin(), settings_.party.end(),
			[](const auto& id, const auto& member) { return id == member.id; })) fail("wrong departure roster");
		report["routes"].push_back({ {"name", route}, {"steps", test.at("steps").size()},
			{"objective", state_.progress.objective}, {"items", state_.items}, {"events", state_.progress.history.size()},
			{"landings", service_.visitedTiles().size()}, {"places", menu_.testMapLabels().size()} });
	}
	// Exercise the installed resources with a temporary high-level party, outside the balance checks.
	const auto snapshot = captureSave();
	const auto& tabs = menu_.uiResources().status.tabs;
	// Exercise the same selection, MP cost, HP cap and save path as the field menu.
	const auto skillTab = std::find_if(tabs.begin(),tabs.end(),[](const auto& tab){ return tab.id=="skills"; });
	for (std::size_t i=0; i<state_.party.size() && skillTab!=tabs.end(); ++i)
	{
		auto& caster = state_.party[i];
		if (!caster.profile || caster.maxHp < 2) continue;
		const auto& skills = caster.equippedSkills;
		const auto healing = std::find_if(skills.begin(),skills.end(),[&](const auto& id) {
			const auto* def = actorSkill(caster.id,id,caster.growth);
			return def && def->effect==SkillEffect::Heal && def->cost<=caster.maxMp;
		});
		if (healing == skills.end()) continue;
		const auto* def = actorSkill(caster.id,*healing,caster.growth);
		const auto j = (i+1)%state_.party.size();
		auto& ally = state_.party[j];
		if (!ally.profile || ally.maxHp<2) continue;
		FieldHeal use{i,*healing,j};
		const auto unit = partyBattleUnit(caster,state_.flags);
		if (unit.movement() != unit.base.move + unit.traitMove) fail("passive movement missing");
		ally.hp = ally.maxHp;
		caster.mp = caster.maxMp;
		if (use.apply(state_.party,state_.flags) || caster.mp!=caster.maxMp) fail("healed full HP");
		ally.hp = 0;
		if (use.apply(state_.party,state_.flags) || caster.mp!=caster.maxMp) fail("revived with a healing skill");
		ally.hp = 1;
		if (def->cost)
		{
			caster.mp = def->cost-1;
			if (use.apply(state_.party,state_.flags) || caster.mp!=def->cost-1 || ally.hp!=1)
				fail("field healing ignored MP");
		}
		caster.mp = caster.maxMp;
		caster.hp = caster.maxHp - 1;
		if (!FieldHeal{i,*healing,i}.apply(state_.party,state_.flags) ||
			caster.hp!=caster.maxHp || caster.mp!=caster.maxMp-def->cost) fail("field self heal");
		caster.mp = caster.maxMp;
		const int missing = std::min(11,use.amount(state_.party,state_.flags));
		ally.hp = ally.maxHp - missing;
		const int hpBefore = ally.hp;
		// Stay above half HP so the first-aid bonus does not change between setup and cast.
		caster.hp = caster.maxHp - std::min(16,(caster.maxHp-1)/2);
		const int selfGain = FieldHeal{i,*healing,i}.amount(state_.party,state_.flags);
		caster.hp = caster.maxHp - selfGain;
		settings_.party = state_.party;
		menu_.setParty(settings_.party);
		const int gain = use.amount(state_.party,state_.flags);
		const auto click = [&](const std::string& id) {
			menu_.trackPointer(menu_.testHitPoint(window,id),window.getSize());
			menu_.testBagClick(window,id);
			applyPartyEdits();
		};
		const auto preview = [&](const std::string& name) {
			window.clear();
			field_.draw(window,menu_.uiResources().fieldStyle);
			menu_.draw(window,maps_,characters_,settings_.characterId,keys_);
			fieldPreview(name);
		};
		if (!menu_.onShortcut(keys_.binding(KeyAction::Status),keys_)) fail("field heal status shortcut");
		menu_.trackPointer(menu_.testHitPoint(window,"detail:"+std::to_string(i)),window.getSize());
		preview("party_hover");
		menu_.trackPointer({0,0},window.getSize());
		preview("party_leave");
		click("detail:"+std::to_string(i));
		click("stab:"+std::to_string(skillTab-tabs.begin()));
		click("skill:"+std::to_string(healing-skills.begin()));
		if (menu_.testHitPoint(window,"fieldUse").x >= menu_.testHitPoint(window,"equip").x)
			fail("field use must precede equip");
		preview("field_heal_skill");
		click("fieldUse");
		preview("field_heal_target");
		menu_.trackPointer(menu_.testHitPoint(window,"detail:"+std::to_string(j)),window.getSize());
		preview("field_heal_hover");
		menu_.trackPointer({0,0},window.getSize());
		preview("field_heal_leave");
		click("pageBack");
		battle_.testFieldSounds();
		if (caster.mp!=caster.maxMp || ally.hp!=hpBefore) fail("cancelled field heal spent resources");
		bool remapped = false;
		for (int key=0; key<static_cast<int>(KeyAction::Count); ++key)
			remapped |= keys_.binding(static_cast<KeyAction>(key))==sf::Keyboard::Key::H;
		if (remapped) click("fieldUse");
		else if (!menu_.onShortcut(sf::Keyboard::Key::H,keys_)) fail("field heal shortcut");
		click("detail:"+std::to_string(j));
		battle_.testFieldSounds({},*healing);
		if (gain<=0 || caster.mp!=caster.maxMp-def->cost || ally.hp!=hpBefore+gain || ally.hp!=ally.maxHp
			|| settings_.party[i].mp!=caster.mp || settings_.party[j].hp!=ally.hp)
			fail("field heal target, cost or preview");
		keys_.reset();
		menu_.updateOpen(keys_,0.32f);
		preview("field_heal_apply");
		click("detail:"+std::to_string(i));
		battle_.testFieldSounds();
		if (caster.mp!=caster.maxMp-def->cost || caster.hp!=caster.maxHp-selfGain)
			fail("second heal accepted during animation");
		menu_.updateOpen(keys_,1.5f);
		menu_.trackPointer(menu_.testHitPoint(window,"detail:"+std::to_string(j)),window.getSize());
		preview("field_heal_complete");
		if (caster.mp>=def->cost && selfGain>0)
		{
			click("detail:"+std::to_string(i));
			battle_.testFieldSounds({},*healing);
			if (caster.hp!=caster.maxHp || caster.mp!=caster.maxMp-2*def->cost)
				fail("could not self heal in the same picker");
			menu_.updateOpen(keys_,0.32f);
			preview("field_heal_self");
			menu_.trackPointer({0,0},window.getSize());
			menu_.updateOpen(keys_,3.f);
			preview("field_heal_full");
			click("detail:"+std::to_string(j));
			click("detail:"+std::to_string(i));
			battle_.testFieldSounds();
			if (caster.mp!=caster.maxMp-2*def->cost || ally.hp!=ally.maxHp || caster.hp!=caster.maxHp)
				fail("reselecting full allies spent MP");
		}
		click("pageBack");
		click("toList");
		click("pageBack");
		if (menu_.isOpen()) fail("field healing did not close");
		roundTrip();
		restoreSave(snapshot);
		Log::info("field healing: retained picker, sequential heals, full, KO, insufficient MP, cancel, save passed");
		break;
	}
	for (const auto& retired : story_.events)
	{
		if (!retired.historyOnly) continue;
		auto old = state_.progress;
		const auto step = std::find_if(old.history.begin(),old.history.end(),[&](const auto& entry) {
			return !retired.after.empty() && entry.id == retired.after.back();
		});
		if (step == old.history.end()) continue;
		if (state_.flags.contains(retired.id)) fail("retired event fired during play " + retired.id);
		old.history.erase(step + 1,old.history.end());
		old.history.push_back({retired.id,-1});
		// An optional event without its own objective retains the previous one.
		old.objective.clear();
		for (const auto& item : old.history)
			for (const auto& event : story_.events)
				if (event.id == item.id && !event.objective.empty()) old.objective = event.objective;
		const auto restored = story_.restoreHistory(old,retired.point.map);
		if (!restored.flags.contains(retired.id) || restored.available(retired)) fail("retired event restore");
		if (!retired.growthMember.empty() && !restored.flags.contains(retired.growthUnless))
		{
			const auto owner = std::find_if(restored.party.begin(),restored.party.end(),[&](const auto& member) {
				return member.id == retired.growthMember;
			});
			if (owner == restored.party.end() || owner->storyPoints < retired.points
				|| (!retired.learnSkill.empty() && std::count(owner->skills.begin(),owner->skills.end(),retired.learnSkill) != 1))
				fail("retired reward restore " + retired.id);
		}
		Log::info("retired story history restored: " + retired.id);
	}
	const auto growthTab = std::find_if(tabs.begin(), tabs.end(), [](const auto& tab) { return tab.id == "growth"; });
	if (!state_.party.empty() && growthTab != tabs.end())
	{
		auto& lead = state_.party.front();
		for (int step = 0; step < 2; ++step)
			lead.growth.gainExperience(growthRules().requiredExperience(lead.growth.level));
		auto options = growthOptions(lead,state_.flags);
		const auto press = [&](KeyAction action) {
			keys_.reset();
			keys_.handle(sf::Event::KeyPressed{ keys_.binding(action) });
			menu_.updateOpen(keys_, .05f);
			keys_.reset();
		};
		const auto preview = [&](const std::string& name) {
			window.clear();
			field_.draw(window,menu_.uiResources().fieldStyle);
			menu_.draw(window,maps_,characters_,settings_.characterId,keys_);
			fieldPreview(name);
		};
		settings_.party = state_.party;
		menu_.setParty(settings_.party);
		if (!menu_.onShortcut(keys_.binding(KeyAction::Status),keys_)) fail("growth shortcut");
		preview("growth_list");
		// The status list remembers the previous caster, who may not be the leader.
		menu_.testBagClick(window,"detail:0");
		for (auto it = tabs.begin(); it != growthTab; ++it) press(KeyAction::MoveRight);
		if (options.size()>1)
		{
			const auto click = [&](const std::string& id) { menu_.testBagClick(window,id); };
			const auto before = state_.party;
			// An edit must not consume SP even when the current row is upgradeable.
			press(KeyAction::BattleCommandNext);
			press(KeyAction::Interact);
			press(KeyAction::MoveDown);
			press(KeyAction::Interact);
			press(KeyAction::Cancel);
			if (menu_.takeUpgrade() || menu_.takeGrowthOrder()) fail("growth edit cancel committed a purchase or order");

			auto noPoints = before;
			noPoints.front().growth.sp = 0;
			menu_.setParty(noPoints);
			preview("growth_order_zero");
			click("growthEdit");
			click("skill:0");
			click("skill:1");
			click("traitCancel");
			if (menu_.takeGrowthOrder()) fail("growth order cancel button committed a change");

			// Move the final entry ahead of the first, even if it starts below the fold.
			click("growthEdit");
			for (std::size_t i=1; i<options.size(); ++i) press(KeyAction::MoveDown);
			click("skill:"+std::to_string(options.size()-1));
			preview("growth_order_picked");
			for (std::size_t i=1; i<options.size(); ++i) press(KeyAction::MoveUp);
			click("skill:0");
			preview("growth_order_moved");
			click("traitDone");
			applyPartyEdits();
			std::rotate(options.begin(),options.end()-1,options.end());
			std::vector<std::string> expected;
			for (const auto& option : options) expected.push_back((option.trait ? "trait:" : "skill:")+option.id);
			if (lead.growthOrder != expected || settings_.party.front().growthOrder != expected)
				fail("growth list did not shift the intermediate entries");
			for (std::size_t i=0; i<before.size(); ++i)
			{
				const auto& m = state_.party[i];
				if (m.growth!=before[i].growth || m.traitOrder!=before[i].traitOrder || m.skills!=before[i].skills ||
					m.equippedSkills!=before[i].equippedSkills || (i && m.growthOrder!=before[i].growthOrder))
					fail("growth order changed an unrelated member, trait, skill slot or SP");
			}
			menu_.setParty(settings_.party);
			preview("growth_order_applied");
			Log::info("independent growth order, zero SP, keyboard and mouse checks passed");
		}
		bool skill = false, trait = false;
		for (const auto& item : options)
		{
			auto& tested = item.trait ? trait : skill;
			if (!tested && item.canUpgrade(lead.growth))
			{
				preview(item.trait ? "growth_trait" : "growth_skill");
				const int balance = lead.growth.sp;
				press(KeyAction::Interact);
				applyPartyEdits();
				if (lead.growth.sp != balance - item.cost() ||
					lead.growth.spentRanks(item.trait,item.id) != 1 || upgrade(lead,state_.flags,item))
					fail("growth selection or duplicate purchase " + item.id);
				tested = true;
			}
			press(KeyAction::MoveDown);
		}
		press(KeyAction::Cancel);
		press(KeyAction::Cancel);
		roundTrip();
		// Spend level points on each companion and save at the raised HP and MP limits.
		for (auto& m : state_.party)
		{
			if (!m.profile || m.availablePoints() < 2) continue;
			const int hp = m.hp, mp = m.mp;
			if (!state_.allocate(m.id,"vit") || !state_.allocate(m.id,"wil")) fail("level allocation");
			if (const auto rules = battleTactics().rules; rules && rules->revised)
			{
				if (m.availablePoints() >= 2 && (!state_.allocate(m.id,"ward") || !state_.allocate(m.id,"agi")))
					fail("ward or agility allocation");
				if (m.hp != hp || m.mp != mp) fail("stat allocation refilled a pool");
			}
			m.hp = m.maxHp;
			m.mp = m.maxMp;
		}
		settings_.party = state_.party;
		const auto allocated = settings_.party;
		roundTrip();
		for (std::size_t i = 0; i < allocated.size(); ++i)
		{
			const auto& a = allocated[i];
			const auto& b = settings_.party[i];
			if (a.availablePoints() != b.availablePoints() || a.vitality != b.vitality || a.willpower != b.willpower
				|| a.ward != b.ward || a.investedAgility != b.investedAgility
				|| a.maxHp != b.maxHp || a.maxMp != b.maxMp) fail("stat points or limits changed on reload");
		}
		for (auto member : state_.party)
		{
			member.growth.gainExperience(INT64_MAX);
			const auto atCap = member.growth;
			member.growth.gainExperience(1);
			if (atCap != member.growth) fail("SP awarded above level cap");
			member.equippedSkills.clear();
			for (const auto& item : growthOptions(member,state_.flags))
			{
				auto next = item;
				while (next.canUpgrade(member.growth))
				{
					auto shortByOne = member;
					shortByOne.growth.sp = next.cost() - 1;
					const auto unchanged = shortByOne.growth;
					if (upgrade(shortByOne,state_.flags,next) || shortByOne.growth != unchanged)
						fail("underfunded upgrade " + item.id);
					const int before = member.growth.sp;
					if (!upgrade(member,state_.flags,next) || member.growth.sp != before - growthRules().upgradeCost(next.level))
						fail("growth upgrade " + item.id);
					++next.level;
				}
				if (upgrade(member,state_.flags,next)) fail("growth limit " + item.id);
				validateGrowth(member,state_.flags);
				if (BattleSession::profileFrom(member).growth != member.growth) fail("battle growth copy");
			}
			// Re-equip upgraded reserve skills, then enter an actual session with a fresh opponent.
			if (member.skills.empty()) continue;
			member.equippedSkills = {member.skills.front()};
			member.hp = member.maxHp;
			member.mp = member.maxMp;
			BattleMapDefinition arena;
			arena.id = "growth";
			arena.width = 2;
			arena.height = 1;
			arena.elevations = {{0,0}};
			arena.playerSpawns = {{0,0}};
			arena.enemySpawns = {{1,0}};
			auto battle = BattleSession::makeEncounter({{member.id,{},BattleSession::profileFrom(member),state_.flags}},
				{{member.id,{}}},arena,42);
			battle.beginBattle();
			const auto& caster = battle.units().front();
			const auto& foe = battle.units().back();
			if (caster.growth != member.growth || foe.growth != CharacterGrowth{}) fail("battle growth isolation");
			for (const auto& slot : caster.traits)
				if (slot.level != 1 + member.growth.spentRanks(true,slot.id)) fail("missing trait upgrade " + slot.id);
			const auto& id = member.skills.front();
			const auto* ranked = actorSkill(member.id,id,member.growth);
			if (battle.activeId() == caster.id && caster.mp >= ranked->cost && battle.usableSkill(caster.id,id) != ranked)
				fail("battle lost skill upgrade " + id);
			if (const auto rules = battle.tactics().rules)
			{
				const auto base = rules->skill(*findSkillDefinition(id));
				if (rules->skill(*ranked).power != base.power + ranked->powerBonus) fail("rank power mismatch " + id);
			}
		}
		if (const auto rules = battleTactics().rules)
		{
			auto old = snapshot;
			auto expected = snapshot;
			bool migrated = false;
			for (std::size_t i = 0; i < old.party.size(); ++i)
			{
				auto& saved = old.party[i];
				if (!saved.growth) continue;
				for (const auto& [id, prices] : rules->traits.slots(saved.id).retiredTraits)
				{
					const auto active = growthOptions(state_.party[i],state_.flags);
					if (std::any_of(active.begin(),active.end(),[&](const auto& item) {
						return item.trait && item.id == id;
					})) continue;
					auto& expectedGrowth = *expected.party[i].growth;
					expectedGrowth.gainLevels(growthRules().levelCap);
					int cost = 0, steps = 0;
					for (int price : prices)
					{
						if (price > expectedGrowth.sp - cost) break;
						cost += price;
						++steps;
					}
					if (!steps) continue;
					saved.growth = expectedGrowth;
					saved.growth->sp -= cost;
					saved.growth->traits[id] = steps;
					migrated = true;
					break;
				}
			}
			if (migrated)
			{
				restoreSave(old);
				roundTrip();
				for (std::size_t i = 0; i < expected.party.size(); ++i)
					if (expected.party[i].growth && expected.party[i].growth != state_.party[i].growth)
						fail("retired trait refund changed on reload");
				Log::info("retired trait refunds and repeat save passed");
			}
		}
		auto legacy = snapshot;
		for (auto& saved : legacy.party) saved.growth.reset();
		legacy.visitedWorldMaps.clear();
		restoreSave(legacy);
		if (service_.visitedWorldMaps() != snapshot.visitedWorldMaps)
			fail("legacy world visits not restored from completed crossings");
		legacy.visitedPaths.clear();
		legacy.visitedTiles.clear();
		restoreSave(legacy);
		if (!service_.visitedPaths().empty() || service_.visitedTiles().size() > 1 || service_.visitedWorldMaps().size() != 1)
			fail("discovered geography from legacy story flags");
		mapPreview("map_legacy");
		for (std::size_t i=0; i<legacy.party.size(); ++i)
			if (snapshot.party[i].growth && snapshot.party[i].growth != state_.party[i].growth)
				fail("legacy growth reconstruction");
		restoreSave(snapshot);
		Log::info("growth menu, shared points, rank caps and save tests passed");
	}
	const auto reject = [&](const SaveRecord& bad) {
		const auto before = state_.flags;
		bool rejected = false;
		try { SuppressFailLog suppress; restoreSave(bad); }
		catch (const std::exception&) { rejected = true; }
		if (!rejected || state_.flags != before || settings_.party.front().hp == INT_MAX)
			fail("accepted corrupt story save");
	};
	auto bad = captureSave();
	bad.party.front().growth.emplace().exp = -1;
	reject(bad);
	bad = captureSave();
	bad.party.front().growth = CharacterGrowth{};
	bad.party.front().growth->traits["unowned"] = 1;
	reject(bad);
	bad = captureSave();
	bad.party.front().hp = INT_MAX;
	reject(bad);
	bad = captureSave();
	bad.party.back().id = "unknown-member";
	reject(bad);
	bad = captureSave();
	bad.story->allocations.emplace_back(bad.party.front().id, "invalid_stat");
	reject(bad);
	bad = captureSave();
	if (bad.story->history.empty()) bad.story->history.push_back({ "", -1 });
	else bad.story->history.push_back(bad.story->history.front());
	reject(bad);
	const auto reportDir = projectDirectory().parent_path() / "tmp" / "story-preview";
	fs::create_directories(reportDir);
	std::ofstream summary(reportDir / "playtest.json");
	if (!(summary << report.dump(2) << std::endl)) fail("cannot write story playtest report");
	Log::info("story route, combat, retry, choices and save self-tests passed");
}
}
