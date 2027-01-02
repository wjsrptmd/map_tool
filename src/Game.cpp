#include "Game.hpp"
#include "battle/BattleCharacterAssets.hpp"
#include "battle/BattleMapPool.hpp"
#include "battle/BattleTraining.hpp"
#include "battle/BattleRules.hpp"
#include "battle/FieldBattle.hpp"
#include "battle/BattleProjection.hpp"
#include "battle/BattleSession.hpp"
#include "battle/BattleSkills.hpp"
#include "field/FieldView.hpp"
#include "render/IsometricProjection.hpp"
#include "model/MapFile.hpp"
#include "model/Localization.hpp"
#include "model/UserSettings.hpp"
#include "ui/WindowPlacement.hpp"
#include "util/Log.hpp"
#include <SFML/Audio/Listener.hpp>
#include <algorithm>
#include <filesystem>
#include <iostream>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>

namespace
{
sf::View battleZoomView(sf::Vector2u windowSize, const maptool::FieldViewConfig& fieldView, float zoom)
{
	const sf::Vector2f design{ fieldView.designWidth, fieldView.designHeight };
	const float safeZoom = zoom > 0.f ? zoom : 1.f;
	sf::View view({ design.x * 0.5f, design.y * 0.5f }, { design.x / safeZoom, design.y / safeZoom });
	view.setViewport(maptool::FieldViewTransform::fitViewport(windowSize, design));
	return view;
}

}

namespace maptool
{
Game::Game()
	: objects_(maps_)
	, service_(maps_, characters_)
	, dialogues_(activeLanguage().dialogueFolder, defaultLanguage().dialogueFolder)
	, field_(maps_, objects_, characters_, service_, dialogues_, camera_, dialogueFont_)
	, menu_(field_)
	, battle_(characters_, maps_)
{
	maps_.bind(objects_);
	field_.setStorySound([this](const std::string& cue) { menu_.playSound(cue); });
}

sf::Color Game::toSf(Color color)
{
	return { color.r, color.g, color.b };
}

bool Game::loadDialogueFont()
{
	// Avoid malgun.ttf (Regular): its ClearType-only TrueType hints collapse thin vertical vowel stems
	// to zero width under SFML's grayscale FreeType rasterizer.
	const std::filesystem::path candidates[] = {
		localizedFont(),
		projectDirectory() / "fonts" / "dialogue.ttf",
		projectDirectory() / "fonts" / "dialogue.otf",
		std::filesystem::path("C:/Windows/Fonts/malgunbd.ttf"),
		std::filesystem::path("C:/Windows/Fonts/gulim.ttc") };
	for (const auto& file : candidates)
	{
		std::error_code error;
		if (file.empty() || !std::filesystem::is_regular_file(file, error)) continue;
		if (file == dialogueFontPath_) return true;
		sf::Font next;
		if (!next.openFromFile(file)) continue;
		dialogueFont_ = std::move(next);
		dialogueFontPath_ = file;
		Log::info("dialogue font " + file.generic_string());
		return true;
	}
	return false;
}

std::string Game::windowTitle() const
{
	return localizedText("game.windowTitle", maps_.config().windowTitle) + " - " + settings_.project;
}

void Game::applyLanguage(const Language& language, sf::RenderWindow& window, bool persist)
{
	std::optional<DialogueManager> nextDialogues;
	try
	{
		nextDialogues.emplace(dialogues_.forLanguage(std::string(language.dialogueFolder)));
		if (!switchLanguage(language.code, persist))
		{
			menu_.finishLanguageChange(false, nullptr);
			return;
		}
	}
	catch (const std::exception& error)
	{
		Log::warning(std::string("language change failed: ") + error.what());
		menu_.finishLanguageChange(false, nullptr);
		return;
	}
	dialogues_ = std::move(*nextDialogues);
	if (!loadDialogueFont())
		Log::warning("language updated, keeping the previously loaded font");
	const bool languageFontLoaded = !localizedFont().empty() && dialogueFontPath_ == localizedFont();
	menu_.finishLanguageChange(true, languageFontLoaded ? &dialogueFont_ : nullptr);
	const auto title = windowTitle();
	window.setTitle(sf::String::fromUtf8(title.begin(), title.end()));
}

void Game::openChapter(const GameSettings& settings)
{
	Log::info("open chapter " + std::to_string(settings.chapter)
		+ " map " + std::to_string(settings.startMap.x) + "," + std::to_string(settings.startMap.y)
		+ " character " + settings.characterId);
	maps_.loadChapter(settings.chapter);
	objects_.loadChapter(settings.chapter, maps_.chapterMaps());
	maps_.setCurrentMap(settings.startMap.x, settings.startMap.y);
	service_.placePlayer(settings.characterId, settings.chapter, settings.startMap);
	for (const auto& id : service_.dialogueSetIds()) dialogues_.load(id);
	field_.onChapterOpened();
	story_.load(maps_, objects_, characters_, settings.party);
	audio_.load(projectDirectory(), maps_, story_);
	field_.delivery().load(projectDirectory() / "maps" / "world" / ("chapter" + std::to_string(maps_.currentChapter())), story_);
	state_ = story_.initial;
	catalog_.load(projectDirectory() / "config" / "inventory.json");
	for (const auto& event : story_.events)
		if (event.chest && !event.chest->reward.item.empty())
		{
			const auto& item = event.chest->reward.item;
			if (std::none_of(catalog_.items().begin(), catalog_.items().end(), [&](const auto& def) { return def.id == item; }))
				fail("story.json event " + event.id + " chest: item missing from config/inventory.json: " + item);
		}
	for (const auto& event : story_.events)
		if (event.shop)
			for (const auto& offer : event.shop->stock)
				if (std::none_of(catalog_.items().begin(), catalog_.items().end(), [&](const auto& i){ return i.id == offer.item; }))
					fail("story.json event " + event.id + " shop: item missing from config/inventory.json: " + offer.item);
	bag_ = {};
	bag_.gold = catalog_.startingGold(settings.characterId);
	catalog_.sync(bag_, state_.party);
	characters_.setEquipment(bag_, catalog_);
	settings_.party = state_.party;
	refreshStory();
}

SaveRecord Game::captureSave() const
{
	const auto& player = characters_.actor(service_.player());
	SaveRecord record;
	record.summary.chapter = maps_.currentChapter();
	record.summary.mapName = mapNameKey(record.summary.chapter, maps_.currentMapX(), maps_.currentMapY());
	record.worldMap = { maps_.currentMapX(), maps_.currentMapY() };
	// A walking actor reserves the next cell before its feet have reached it.
	record.tile = service_.lastLandedCell();
	record.characterId = player.body.id;
	record.direction = player.body.direction;
	record.visitedWorldMaps = service_.visitedWorldMaps();
	record.visitedPaths = service_.visitedPaths();
	record.visitedTiles = service_.visitedTiles();
	record.defeated = service_.defeatedHostiles();
	record.defeatedOnMap = service_.defeatedOnMap();
	if (!catalog_.items().empty() || bag_.gold > 0) record.inventory = bag_;
	if (story_.enabled()) record.story = state_.progress;
	else record.fieldAllocations = state_.progress.allocations;
	for (const auto& member : settings_.party)
	{
		const auto base = battleStatsFor(Team::Player, member.id);
		record.party.push_back({ member.id, member.profile ? member.hp : base.maxHp, member.profile ? member.mp : base.maxMp });
		if (member.profile) record.party.back().equippedSkills = member.equippedSkills;
		record.party.back().traitOrder = member.traitOrder;
		record.party.back().growthOrder = member.growthOrder;
		record.party.back().skillOrder = member.skillOrder;
		if (member.profile) record.party.back().growth = member.growth;
	}
	return record;
}

void Game::restoreSave(const SaveRecord& record)
{
	if (story_.enabled() != record.story.has_value() || (record.story && record.summary.chapter != settings_.chapter))
		fail("save and chapter story do not match");
	auto state = record.story ? story_.restoreHistory(*record.story, record.worldMap) : story_.initial;
	std::vector<PartyMember> roster;
	roster.swap(state.party);
	if (record.characterId != settings_.characterId || record.party.size() != roster.size())
		maptool::fail("saved party does not match configured members");
	state.party.reserve(record.party.size());
	std::vector<bool> used(roster.size());
	for (const auto& saved : record.party)
	{
		std::size_t index = 0;
		while (index < roster.size() && (used[index] || roster[index].id != saved.id)) ++index;
		if (index == roster.size() || (record.story && index != state.party.size()))
			maptool::fail("unknown or misplaced saved party member " + saved.id);
		used[index] = true;
		auto member = roster[index];
		if (!member.profile)
		{
			const auto base = battleStatsFor(Team::Player, member.id);
			member.maxHp = base.maxHp;
			member.maxMp = base.maxMp;
			member.profile = saved.growth.has_value() || saved.hp != member.maxHp || saved.mp != member.maxMp;
		}
		if (saved.equippedSkills)
			member.equippedSkills = restoreEquippedSkills(saved.id, member.skills, *saved.equippedSkills);
		member.traitOrder = saved.traitOrder;
		member.growthOrder = saved.growthOrder;
		member.skillOrder = saved.skillOrder;
		if (saved.growth)
		{
			// History reconstructs levels for legacy saves. Never add them to a saved level.
			restoreGrowth(member, *saved.growth, state.flags);
		}
		state.party.push_back(std::move(member));
	}

	// Restore both sources of points before replaying allocations. VIT and WIL can raise the saved limits.
	const auto& allocations = record.story ? record.story->allocations : record.fieldAllocations;
	for (const auto& [id, stat] : allocations)
		if (!state.allocate(id, stat)) fail("invalid saved attribute allocation");
	for (std::size_t i = 0; i < state.party.size(); ++i)
	{
		auto& member = state.party[i];
		const auto& saved = record.party[i];
		if (saved.hp > member.maxHp || saved.mp > member.maxMp || saved.hp < 0 || saved.mp < 0)
			fail("invalid saved HP or MP for " + saved.id);
		member.hp = saved.hp;
		member.mp = saved.mp;
	}

	MapManger maps;
	ObjectManager objects(maps);
	CharacterManager characters;
	CharacterService service(maps, characters);
	DialogueManager dialogues(dialogues_.language(), defaultLanguage().dialogueFolder);
	for (const auto& member : state.party) characters.character(member.id);
	maps.bind(objects);
	maps.loadChapter(record.summary.chapter);
	objects.loadChapter(record.summary.chapter, maps.chapterMaps());
	// A new fixture may enclose or cover former floor tiles.
	// Migrate only the listed positions. All other saves still use the original checks.
	auto arrival = record.tile;
	for (const auto& event : story_.events)
	{
		if (event.displacedTiles.empty() || event.point.map != record.worldMap) continue;
		const auto& displaced = event.displacedTiles;
		if (std::find(displaced.begin(), displaced.end(), arrival) == displaced.end()) continue;
		arrival = event.interactFrom.value_or(event.point.tile);
		break;
	}
	if (arrival == record.tile) service.restorePlayer(record);
	else
	{
		auto relocated = record;
		relocated.tile = arrival;
		service.restorePlayer(relocated);
	}
	for (const auto& id : service.dialogueSetIds()) dialogues.load(id);
	maps.follow(camera_.focus(maps, service.playerCell()));
	std::optional<WorldAudio> restoredAudio;
	std::optional<DialogueDelivery> restoredDialogue;
	if (maps.currentChapter() != maps_.currentChapter())
	{
		restoredAudio.emplace().load(projectDirectory(), maps, story_);
		restoredDialogue.emplace().load(projectDirectory() / "maps" / "world" / ("chapter" + std::to_string(maps.currentChapter())), story_);
	}
	auto bag = record.inventory.value_or(Inventory{});
	catalog_.sync(bag, state.party);
	characters.setEquipment(bag, catalog_);
	auto menuParty = state.party;
	auto party = state.party;

	// Controllers retain references to these managers, so commit at their existing addresses.
	maps_ = std::move(maps);
	objects_ = std::move(objects);
	maps_.bind(objects_);
	characters_ = std::move(characters);
	service_.adoptRestoredState(std::move(service));
	if (restoredAudio) audio_ = std::move(*restoredAudio);
	if (restoredDialogue) field_.delivery() = std::move(*restoredDialogue);
	dialogues_ = std::move(dialogues);
	settings_.party = std::move(party);
	menu_.setParty(std::move(menuParty));
	bag_ = std::move(bag);
	state_ = std::move(state);
	running_ = retry_ = nullptr;
	refreshStory();
	field_.onChapterOpened();
	field_.clearPlayerInput();
	field_.clearHover();
	keys_.reset();
}

void Game::applyPartyEdits()
{
	if (const auto trade = menu_.takeTrade())
	{
		const bool done = bag_.trade(*trade);
		menu_.setInventory(catalog_, bag_);
		menu_.finishTrade(*trade, done);
	}
	if (auto change = menu_.takeTraitOrder())
	{
		auto& member = state_.party.at(change->first);
		member.traitOrder = std::move(change->second);
		settings_.party.at(change->first).traitOrder = member.traitOrder;
	}
	if (auto change = menu_.takeGrowthOrder())
	{
		auto& member = state_.party.at(change->first);
		member.growthOrder = std::move(change->second);
		settings_.party.at(change->first).growthOrder = member.growthOrder;
	}
	if (const auto heal = menu_.takeFieldHeal())
	{
		if (heal->apply(state_.party, state_.flags))
		{
			settings_.party = state_.party;
			menu_.showRecovery(settings_.party, heal->target, heal->skill, heal->caster);
			battle_.queueFieldSkill(heal->skill);
		}
		return;
	}
	if (const auto change = menu_.takeItemRequest())
	{
		const auto& [index, id] = *change;
		if (index < state_.party.size() && catalog_.apply(bag_, state_.party[index], id))
		{
			settings_.party = state_.party;
			if (catalog_.get(id).equipment())
			{
				characters_.setEquipment(bag_, catalog_);
				menu_.setParty(settings_.party);
				menu_.playSound("confirm");
			}
			else
			{
				menu_.showRecovery(settings_.party, index, id);
				battle_.queueFieldItem(id);
			}
			menu_.setInventory(catalog_, bag_);
		}
		return;
	}
	if (auto change = menu_.takeLoadout())
	{
		const auto index = change->member;
		auto& member = state_.party.at(index);
		validateEquippedSkills(member.skills, change->equipped, member.id);
		member.equippedSkills = std::move(change->equipped);
		member.skillOrder = std::move(change->order);
		settings_.party.at(index).equippedSkills = member.equippedSkills;
		settings_.party.at(index).skillOrder = member.skillOrder;
	}
	const auto purchase = menu_.takeUpgrade();
	const auto request = menu_.takeAllocation();
	if (purchase)
	{
		if (!upgrade(state_.party.at(purchase->first), state_.flags, purchase->second)) return;
	}
	else if (!request || !state_.allocate(request->first, request->second)) return;
	settings_.party = state_.party;
	menu_.setParty(settings_.party);
}

bool Game::handleSaveRequest(const SaveRequest& request)
{
	if (!saves_) return false;
	if (request.action == SaveAction::Refresh)
	{
		menu_.setSaveSlots(saves_->slots());
		return false;
	}

	if (mode_ != GameMode::Field || maps_.loading() || field_.dialogueOpen() || running_)
	{
		menu_.finishSaveRequest(request, false);
		return false;
	}
	bool succeeded = false;
	const bool storing = request.action == SaveAction::Store;
	try
	{
		if (storing) saves_->save(request.slot, captureSave(), request.overwrite, request.preserveBackup);
		else restoreSave(saves_->load(request.slot, request.action == SaveAction::LoadBackup));
		succeeded = true;
	}
	catch (const std::exception& error)
	{
		Log::warning(std::string(storing ? "save failed: " : "load failed: ") + error.what());
	}
	if (storing) menu_.setSaveSlots(saves_->slots());
	menu_.finishSaveRequest(request, succeeded);
	return !storing && succeeded;
}

void Game::startContactBattle(const CharacterService::FieldBattleContact& contact)
{
	const auto& enemy = characters_.actor(contact.enemyInstance);
	if (std::none_of(settings_.party.begin(), settings_.party.end(),
		[](const PartyMember& member) { return !member.profile || member.hp > 0; }))
	{
		field_.grantContactGrace(enemy.instanceId);
		return;
	}
	field_.closeDialogue();
	keys_.reset();
	field_.clearPlayerInput();

	const int chapter = maps_.currentChapter();
	const int mapX = maps_.currentMapX();
	const int mapY = maps_.currentMapY();
	const auto enterable = [&](Cell cell)
	{
		if (!maps_.walkable(cell)) return false;
		for (const auto& actor : characters_.actors())
		{
			if (actor.x != cell.x || actor.y != cell.y) continue;
			if (actor.chapter != chapter || actor.mapX != mapX || actor.mapY != mapY) continue;
			if (!actor.player && !actor.collision) continue;
			if (actor.instance == service_.player() || actor.instance == contact.enemyInstance) continue;
			return false;
		}
		return true;
	};

	FieldBattleRequest request;
	request.mapWidth = maps_.current().width;
	request.mapHeight = maps_.current().height;
	request.radius = enemy.body.battleRadius.value_or(settings_.battleRadius);
	request.contact = contact.contact;
	request.ally = contact.ally;
	request.enemy = contact.enemy;
	request.allyCount = static_cast<int>(settings_.party.size());
	request.enemyCount = enemy.party.empty() ? 1 : 0;
	for (const auto& member : enemy.party) request.enemyCount += member.count;
	request.standable = enterable;
	const auto layout = planFieldBattle(request);
	if (!layout)
	{
		Log::error("field battle refused at " + std::to_string(contact.contact.x) + "," + std::to_string(contact.contact.y));
		field_.grantContactGrace(enemy.instanceId);
		return;
	}

	std::vector<BattleParticipant> allies;
	allies.reserve(settings_.party.size());
	for (const auto& member : settings_.party)
	{
		BattleParticipant ally;
		ally.traitFlags = state_.flags;
		ally.actorDefinitionId = member.id;
		if (member.id == settings_.characterId)
			ally.instanceId = characters_.actor(service_.player()).instanceId;
		if (member.profile) ally.profile = BattleSession::profileFrom(member);
		allies.push_back(std::move(ally));
	}
	std::vector<BattleParticipant> enemies{ { enemy.body.id, enemy.instanceId } };
	enemies.reserve(layout->enemyCells.size());
	for (std::size_t i = 0; i < enemy.party.size(); ++i)
	{
		const auto& member = enemy.party[i];
		const int first = i == 0 ? 1 : 0; // The first party member already represents the field actor.
		for (int j = first; j < member.count; ++j)
			enemies.push_back({ member.characterId, {} });
	}
	auto definition = bakeFieldBattle(*layout, maps_, objects_, enterable);
	battle_.startFieldEncounter(allies, enemies, std::move(definition), layout->origin, contact.ally, contact.enemy);
	battle_.usePartyResources(catalog_,bag_);
	mode_ = GameMode::Battle;
	Log::info("contact battle radius " + std::to_string(layout->radius)
		+ " allies " + std::to_string(allies.size())
		+ " enemies " + std::to_string(enemies.size())
		+ " lead " + enemy.instanceId);
}

void Game::refreshStory()
{
	std::vector<BoundaryExit> exits;
	storyMap_ = { maps_.currentMapX(), maps_.currentMapY() };
	std::vector<const StoryEvent*> markers;
	std::vector<const StoryEvent*> floorFeatures;
	std::set<std::string> openedChests;
	std::vector<std::string> followers;
	if (story_.partyFollows)
		for (const auto& member : state_.party)
			if (member.id != settings_.characterId) followers.push_back(member.id);
	field_.setSceneTint(sf::Color::Transparent);
	Atmosphere atmosphere;
	// Map-specific directions do not change the saved objective or quest history.
	auto journal = state_.progress.objective;
	std::string backdrop;
	std::map<std::string, std::string> sceneTiles;
	int index = 0;
	for (const auto& scene : story_.scenes)
	{
		const bool show = scene.map == storyMap_
			&& (scene.when.empty() || state_.flags.contains(scene.when))
			&& (scene.unless.empty() || !state_.flags.contains(scene.unless));
		if (show) for (const auto& [from, to] : scene.tiles) sceneTiles[from] = to;
		if (show && !scene.backdrop.empty()) backdrop = scene.backdrop;
		if (show && !scene.journal.empty() && !state_.progress.objective.empty()) journal = scene.journal;
		if (show && scene.atmosphere) atmosphere = *scene.atmosphere;
		if (show && scene.tint[3])
			field_.setSceneTint({ scene.tint[0], scene.tint[1], scene.tint[2], scene.tint[3] });
		for (const auto& extra : scene.extras)
		{
			ActorSpawn actor;
			actor.instanceId = "scene:" + std::to_string(++index);
			if (show) std::erase(followers, extra.actor);
			actor.direction = extra.direction;
			service_.syncStoryNpc(extra.actor, extra.tile, actor, show);
		}
	}
	for (const auto& event : story_.events)
	{
		if (event.boundary()) continue;
		if (event.chest && event.point.map == storyMap_ && state_.flags.contains(event.id))
			openedChests.insert(event.chest->instance);
		const bool visible = !event.automatic && event.point.map == storyMap_ && state_.available(event);
		if (visible && !event.enterArea) markers.push_back(&event);
		// A stairway is part of the room even before its floor transition is unlocked.
		if ((event.stairs && event.point.map == storyMap_) || (visible && event.thresholdOffset))
			floorFeatures.push_back(&event);
		if (event.actor.empty()) continue;
		// A visible story role takes the place of that party member on the field.
		if (visible || (event.waitHere && state_.available(event))) std::erase(followers, event.actor);
		ActorSpawn actor;
		actor.instanceId = event.actorInstanceId();
		actor.collision = true;
		service_.syncStoryNpc(event.actor, event.point.tile, actor, visible, event.shop || event.interactFrom);
	}
	// Resolve required companions after all waitHere events have removed their actors.
	for (const auto& event : story_.events)
	{
		if (!event.boundary() || event.point.map != storyMap_) continue;
		const bool missing = !event.requiresFollower.empty()
			&& std::find(followers.begin(), followers.end(), event.requiresFollower) == followers.end();
		if (!missing && !state_.available(event)) continue;
		if (missing && event.lines.empty()) continue;
		exits.push_back({event.point.tile, event.boundaryStep, event.destination->map, event.wholeEdge,
			missing ? event.id : std::string{}});
	}
	service_.syncFollowers(followers);
	maps_.setSceneTiles(sceneTiles);
	maps_.setExplicitExits(story_.explicitExits, std::move(exits));
	field_.setInterior(backdrop);
	field_.setMapVisuals(atmosphere, story_.worldFallback);
	field_.setStoryMarkers(std::move(markers), std::move(floorFeatures), std::move(openedChests));
	menu_.setStory(state_, journal);
	menu_.setInventory(catalog_, bag_);
}

float Game::battleZoom() const
{
	const float scale = running_ ? story_.battles.at(running_->battle).zoom : 1.f;
	return field_.cameraZoom() * scale;
}

void Game::drawBattle(sf::RenderTarget& target)
{
	const BattleViewMetrics metrics;
	const auto origin = battle_.frameOrigin(target.getView().getCenter(), metrics, battleZoom());
	const ObjectShadows* shadows = nullptr;
	const auto& settings = field_.shadowSettings();
	if (battle_.fieldOrigin()) shadows = field_.objectShadows();
	else if (settings.hasGroundShadows() && !battle_.mapDefinition().props.empty())
	{
		if (!arenaShadows_ || !arenaShadows_->matches(settings))
			arenaShadows_.emplace(battle_.mapDefinition(), maps_.objectScale(), settings);
		shadows = &*arenaShadows_;
	}
	battle_.draw(target, origin, metrics, menu_.uiResources(), shadows, settings);
	if (battle_.fieldOrigin()) field_.drawBattleLighting(target);
}

std::shared_ptr<const BattleMapDefinition> Game::storyFieldMap(const StoryBattle& battle) const
{
	if (battle.fieldRadius == 0) return {};
	const auto& map = maps_.current();
	const Cell center = service_.playerCell();
	FieldBattleLayout layout;
	layout.enemyCells = field_.approachStops();
	for (const auto& id : battle.allies)
	{
		const auto* actor = id == settings_.characterId ? &characters_.actor(service_.player())
			: characters_.findByInstanceId("follower:" + id);
		if (!actor || actor->chapter != maps_.currentChapter()
			|| actor->mapX != maps_.currentMapX() || actor->mapY != maps_.currentMapY()) break;
		layout.allyCells.push_back({actor->x, actor->y});
	}
	if (layout.allyCells.size() != battle.allies.size() || layout.enemyCells.size() != battle.enemies.size())
	{
		Log::warning("missing field formation, using fallback arena " + battle.arena);
		return {};
	}

	// Crop the terrain around the party, expanding only if an actual landing lies outside.
	layout.radius = std::min(battle.fieldRadius, std::max(map.width, map.height));
	for (const auto* side : { &layout.allyCells, &layout.enemyCells })
		for (const auto tile : *side)
			layout.radius = std::max({layout.radius, std::abs(tile.x - center.x), std::abs(tile.y - center.y)});
	layout.origin = {std::max(0, center.x - layout.radius), std::max(0, center.y - layout.radius)};
	layout.width = std::min(map.width, center.x + layout.radius + 1) - layout.origin.x;
	layout.height = std::min(map.height, center.y + layout.radius + 1) - layout.origin.y;
	auto definition = bakeFieldBattle(layout, maps_, objects_, [&](Cell tile) {
		return service_.standable(tile, service_.player());
	});
	definition.id = battle.arena;

	// Static scene details (such as a pickup's empty hollow) aren't map objects.
	for (const auto& actor : characters_.actors())
	{
		if (!actor.instanceId.starts_with("scene:") || actor.collision || actor.chapter != maps_.currentChapter()
			|| actor.mapX != maps_.currentMapX() || actor.mapY != maps_.currentMapY()) continue;
		const auto tile = Cell{actor.x, actor.y} - layout.origin;
		if (tile.x < 0 || tile.y < 0 || tile.x >= layout.width || tile.y >= layout.height) continue;
		const auto* still = actor.body.findAnimation("idle", "front");
		if (!still || still->frames != 1) continue;
		const auto anchor = still->anchorForFrame(0, actor.body.anchor);
		BattleProp prop;
		prop.image = still->image;
		prop.originX = anchor.x;
		prop.originY = anchor.y;
		prop.footX = prop.sortX = float(tile.x);
		prop.footY = prop.sortY = float(tile.y);
		prop.elevation = float(map.elevationAt(actor.x, actor.y));
		prop.ground = true;
		definition.props.push_back(std::move(prop));
	}
	return std::make_shared<const BattleMapDefinition>(std::move(definition));
}

void Game::startStoryBattle()
{
	const auto& battle = story_.battles.at(running_->battle);
	std::vector<BattleParticipant> allies, enemies;
	for (const auto& id : battle.allies)
	{
		auto member = running_->replay ? story_.profile(id) : settings_.party.at(allies.size());
		if (member.id != id) fail("wrong party for " + running_->id);
		const auto& opening = battle.opening;
		auto& equipped = member.equippedSkills;
		if (id == opening.actor && !opening.skill.empty()
			&& std::find(equipped.begin(), equipped.end(), opening.skill) == equipped.end())
		{
			if (std::find(member.skills.begin(), member.skills.end(), opening.skill) == member.skills.end())
				fail("unlearned opening skill " + opening.skill + " for " + id);
			// A free slot is borrowed only for this battle. Never discard an equipped skill silently.
			if (static_cast<int>(equipped.size()) < maxEquippedSkills()) equipped.push_back(opening.skill);
			else
			{
				const auto slot = menu_.takeOpeningSlot();
				if (!slot)
				{
					menu_.requestOpeningSlot(member, opening.skill);
					keys_.reset();
					mode_ = GameMode::Field;
					return;
				}
				member.replaceEquippedSkill(*slot, opening.skill);
				if (!running_->replay)
				{
					state_.party.at(allies.size()).equippedSkills = equipped;
					settings_.party.at(allies.size()).equippedSkills = equipped;
					state_.party.at(allies.size()).skillOrder = member.skillOrder;
					settings_.party.at(allies.size()).skillOrder = member.skillOrder;
				}
				menu_.setParty(settings_.party);
			}
		}
		BattleParticipant ally{ id, {} };
		if (!running_->replay) ally.traitFlags = state_.flags;
		if (member.profile) ally.profile = BattleSession::profileFrom(member);
		allies.push_back(std::move(ally));
	}
	for (const auto& id : battle.enemies)
	{
		BattleParticipant enemy{ id, {} };
		if (const auto stats = battle.enemyCombat.find(id); stats != battle.enemyCombat.end())
			enemy.enemyStats = stats->second;
		enemies.push_back(std::move(enemy));
	}
	battle_.startEncounterWithSeed(allies, enemies, state_.progress.history.size() + 1, battle.arena, storyFieldMap(battle));
	arenaShadows_.reset();
	// Cast and victory dialogue replace the field choice before the event commits.
	battleOption_ = running_->hasChoice() ? field_.selectedOption() : -1;
	if (!running_->replay) battle_.usePartyResources(catalog_, bag_, running_->grantedItem(battleOption_));
	battle_.setOpening(battle.opening);
	keys_.reset();
	mode_ = GameMode::Battle;
}

void Game::showBattleCue(OpeningCue cue)
{
	if (cue == OpeningCue::None || !running_) return;
	const auto& b = story_.battles.at(running_->battle);
	battle_.cancelPrimary();
	field_.showStory(cue == OpeningCue::Cast ? b.cast : b.afterCast, state_);
}

void Game::finishStoryBattle(bool won)
{
	arenaShadows_.reset();
	keys_.reset();
	field_.clearPlayerInput();
	const auto& battle = story_.battles.at(running_->battle);
	auto actor = running_->actor.empty() ? std::string{} : running_->actorInstanceId();
	if (!won)
	{
		// Keep the pre-encounter snapshot and require a deliberate retry while still in the zone.
		retry_ = running_;
		running_ = nullptr;
		if (!battle.retry.empty()) field_.showStory(battle.retry, state_, nullptr, actor);
	}
	else
	{
		victory_ = true;
		if (!running_->replay)
		{
			battle_.session().updatePartyResources(state_.party);
			battle_.session().updateInventory(bag_);
			// Remove only the defeated event actor before the first victory line. Story rewards still commit afterwards.
			if (!actor.empty() && std::find(battle.enemies.begin(), battle.enemies.end(), running_->actor) != battle.enemies.end())
			{
				service_.syncStoryNpc(running_->actor, running_->point.tile, { .instanceId = actor }, false);
				actor.clear();
			}
			field_.showStory(battle.victory, state_, nullptr, actor);
		}
	}
	mode_ = field_.dialogueOpen() ? GameMode::Dialogue : GameMode::Field;
	if (won && !field_.dialogueOpen()) updateStory();
}

void Game::updateField(float seconds)
{
	const auto from = service_.lastLandedCell();
	field_.update(seconds, keys_);
	const auto to = service_.lastLandedCell();
	if (from == to || maps_.loading()) return;
	// A defeated ambush waits for a new step or an explicit retry.
	if (retry_ && retry_->enterArea) retry_ = nullptr;
	const auto cue = field_.stairSound(from, to);
	if (!cue.empty()) menu_.playSound(cue);
}

void Game::updateAudio(float seconds, float gain, bool focused)
{
	if (maps_.loading()) return;
	const auto& ui = menu_.uiResources();
	audio_.update(maps_.currentMapX(), maps_.currentMapY(), state_.flags,
		running_ ? running_->id : "", mode_ == GameMode::Battle, running_ ? running_->battle : "",
		field_.audioMix(), seconds, gain * ui.musicVolume(), gain * ui.ambienceVolume(), focused);
}

void Game::updateStory()
{
	if (!story_.enabled() || field_.dialogueOpen() || maps_.loading() || mode_ == GameMode::Battle) return;
	if (field_.transitioning() && !field_.readyToEnter()) return;
	if (storyMap_ != Cell{ maps_.currentMapX(), maps_.currentMapY() }) refreshStory();
	bool preserveInput = false;
	const auto begin = [&] {
		victory_ = false;
		retry_ = nullptr;
		Log::info("story start " + running_->id);
		if (!running_->chest && !running_->sound.empty()) menu_.playSound(running_->sound);
		if (running_->door())
		{
			field_.beginDoorFade();
			return;
		}
		// A silent automatic progress update should not interrupt a held key or click path.
		preserveInput = running_->automatic && running_->lines.empty() && running_->battle.empty() && !running_->destination;
		if (!preserveInput)
		{
			keys_.reset();
			field_.showStory(running_->lines, state_, running_);
			if (field_.dialogueOpen()) mode_ = GameMode::Dialogue;
		}
	};
	if (!running_)
	{
		// A blocked exit is a reminder only. Never commit it or follow its destination.
		if (!service_.playerGliding())
		{
			if (const auto exit = maps_.takeBlockedExit(); exit && exit->tile == service_.playerCell())
			{
				const auto event = std::find_if(story_.events.begin(), story_.events.end(),
					[&](const StoryEvent& e) { return e.id == exit->blockedEvent; });
				if (event == story_.events.end()) fail("unknown blocked boundary " + exit->blockedEvent);
				service_.facePlayerToward(exit->tile + exit->outward);
				field_.showStory(event->lines, state_, &*event);
				if (field_.dialogueOpen()) mode_ = GameMode::Dialogue;
				return;
			}
		}
		running_ = field_.storyInteraction(keys_.pressed(KeyAction::Interact));
		for (const auto& e : story_.events)
		{
			if (running_ || !state_.available(e) || e.point.map != storyMap_) continue;
			if (e.enterArea)
			{
				// The destination is reserved before the feet arrive. Finish this step
				// without chaining the next held direction or click-path step.
				if (!e.enterArea->contains(service_.playerCell())) continue;
				if (service_.playerGliding()) service_.stopOnLanding();
				else if (&e != retry_ || keys_.pressed(KeyAction::Interact)) running_ = &e;
				continue;
			}
			const auto d = service_.playerCell() - field_.storyTile(e);
			const bool near = std::abs(d.x) + std::abs(d.y) <= 1;
			if (&e == retry_ && !near) retry_ = nullptr;
			// A blocking encounter starts once the player has landed beside the actor.
			const bool arriving = !e.actor.empty() && !e.battle.empty() && service_.playerGliding();
			if (e.automatic || (e.onEnter && near && !arriving && &e != retry_)) running_ = &e;
		}
		if (!running_) return;
		begin();
		if (running_->door() || field_.dialogueOpen()) return;
	}
	if (!running_->battle.empty() && !victory_)
	{
		startStoryBattle();
		return;
	}
	const bool encounter = !running_->battle.empty();
	const int option = running_->hasChoice() ? (encounter ? battleOption_ : field_.selectedOption()) : -1;
	// Stored balances already include collected loot. Never pay again during history replay.
	if (running_->chest)
	{
		const auto& reward = running_->chest->reward;
		if (!bag_.collect(reward))
		{
			menu_.showPickup(reward, false);
			running_ = nullptr;
			return;
		}
	}
	story_.commit(state_, *running_, option);
	if (encounter && !running_->replay) battle_.commitVictoryLoot(bag_);
	catalog_.sync(bag_, state_.party);
	characters_.setEquipment(bag_, catalog_);
	settings_.party = state_.party;
	menu_.setParty(settings_.party);
	if (const auto& to = running_->destination)
	{
		maps_.setCurrentMap(to->map.x, to->map.y);
		service_.arrive(to->tile);
		if (running_->door())
		{
			characters_.at(service_.player()).idle(running_->doorFacing);
			field_.finishDoorFade();
		}
		maps_.follow(camera_.focus(maps_, to->tile));
	}
	Log::info("story finished " + running_->id);
	// Keep held keys until their release during or after a door transition.
	if (!running_->door() && !preserveInput) keys_.reset();
	const auto* finished = running_;
	running_ = nullptr;
	mode_ = GameMode::Field;
	refreshStory();

	// Only a successful live pickup starts playback. Loading a save displays the resting pose.
	if (finished->chest)
	{
		const float duration = field_.beginOpening(*finished);
		menu_.showPickup(finished->chest->reward, true, duration);
		if (!finished->sound.empty()) menu_.playSound(finished->sound);
	}
	if (finished->shop)
	{
		field_.clearPlayerInput();
		field_.clearHover();
		menu_.openShop(*finished);
		return;
	}

	// Start the next shot after updating scenery, before an idle frame or HUD can appear.
	for (const auto& next : story_.events)
	{
		if (!next.immediate || next.point.map != storyMap_ || !state_.available(next)) continue;
		if (std::find(next.after.begin(), next.after.end(), finished->id) == next.after.end()) continue;
		running_ = &next;
		begin();
		break;
	}
}

void Game::applyFieldBattlePositions()
{
	const auto origin = battle_.fieldOrigin();
	if (!origin) return;
	for (const auto& unit : battle_.session().units())
	{
		if (unit.turnState == UnitTurnState::Defeated || unit.instanceId.empty()) continue;
		for (const auto& actor : characters_.actors())
		{
			if (actor.instanceId != unit.instanceId) continue;
			service_.relocate(actor.instance, *origin + unit.cell);
			break;
		}
	}
}

void Game::returnFromBattle()
{
	if (running_)
	{
		finishStoryBattle(battle_.outcome() == BattleController::Outcome::Victory);
		return;
	}
	battle_.session().updatePartyResources(settings_.party);
	battle_.session().updateInventory(bag_);
	if (battle_.outcome() == BattleController::Outcome::Victory)
	{
		awardVictoryExperience(settings_.party,battle_.session().defeatedEnemies());
		battle_.commitVictoryLoot(bag_);
	}
	menu_.setInventory(catalog_,bag_);
	state_.party = settings_.party;
	menu_.setParty(settings_.party);
	applyFieldBattlePositions();
	const auto& enemyIds = battle_.encounterEnemyInstanceIds();
	if (battle_.outcome() == BattleController::Outcome::Victory)
	{
		for (const auto& enemyId : enemyIds)
			field_.defeatHostile(enemyId);
	}
	else if (!enemyIds.empty())
		field_.grantContactGrace(enemyIds);
	mode_ = GameMode::Field;
	keys_.reset();
	field_.clearPlayerInput();
	Log::info("returned to field from battle");
}

int Game::play(const GameSettings& settings, bool demoSelfTest)
{
	settings_ = settings;
	if (const auto rules = battleTactics().rules)
	{
		for (const auto& [id, slots] : rules->traits.characters)
			if (!characters_.contains(id)) fail("traits.json unknown actor " + id);
		for (const auto& [id, profile] : rules->characters)
			if (!characters_.contains(id)) fail("battle_rules.json unknown actor " + id);
		for (const auto& [id, element] : rules->elements.characters)
			if (!characters_.contains(id)) fail("elements.json unknown actor " + id);
		for (const auto& [id, modifiers] : rules->statusProfiles)
			if (!characters_.contains(id)) fail("status_effects.json unknown actor " + id);
	}
	const auto resources = projectDirectory();
	if (!settings.trainingPreset)
	{
		try
		{
			saves_.emplace(resources);
		}
		catch (const std::exception& error)
		{
			if (demoSelfTest) throw;
			Log::error(std::string("saving and loading disabled: ") + error.what());
		}
	}
	battle_.setSpeed(settings.speed);
	field_.setOcclusionFade(settings.occlusionAlpha, settings.occlusionFadeSpeed);
	if (!settings.trainingPreset)
	{
		openChapter(settings);
		service_.setPlayerSpeed(settings.characterSpeed);
		maps_.follow(camera_.focus(maps_, service_.playerCell()));
	}
	const auto& config = maps_.config();
	const FieldViewConfig fieldView{
		maps_.viewColumns() * config.viewUnit() + config.margin.x * 2.f,
		maps_.viewRows() * config.viewUnit() + config.margin.y * 2.f,
		config.margin.x,
		config.margin.y,
		0.f
	};
	const auto width = static_cast<unsigned>(fieldView.designWidth);
	const auto height = static_cast<unsigned>(fieldView.designHeight);
	const std::string title = settings.trainingPreset ? localizedText("battle.training.title") + " - " + windowTitle() : windowTitle();
	Log::info("window " + std::to_string(width) + "x" + std::to_string(height) + " " + title);
	sf::RenderWindow window(sf::VideoMode({ width, height }), sf::String::fromUtf8(title.begin(), title.end()));
	const bool hidden = demoSelfTest || settings.checkTraining;
	if (hidden) window.setVisible(false);
	placeStartupWindow(window, { width, height }, hidden);
	if (settings.trainingPreset) window.setKeyRepeatEnabled(false);
	window.setFramerateLimit(static_cast<unsigned>(config.framerate));
	if (!loadDialogueFont()) maptool::fail("no dialogue font found in resources/fonts or the Windows font folder");
	menu_.load(dialogueFont_, !localizedFont().empty() && dialogueFontPath_ == localizedFont());
	std::optional<BattleTraining> training;
	if (settings.trainingPreset) training.emplace(characters_, menu_.uiResources(), *settings.trainingPreset);
	if (demoSelfTest || training)
	{
		// Attenuate the final mix even when the menu tests turn every channel up.
		sf::Listener::setGlobalVolume(menu_.uiResources().selfTestVolume);
		Log::info("self-test output volume " + std::to_string(sf::Listener::getGlobalVolume()) + "%");
	}
	battle_.loadAudio(menu_.uiResources());
	field_.configureCameraZoom(menu_.uiResources().cameraZoomPresets, settings.cameraZoom);
	settings_.cameraZoom = field_.cameraZoom();
	Log::info("field cameraZoom " + std::to_string(settings_.cameraZoom));
	if (!demoSelfTest && !training)
	{
		if (settings_.cameraZoom != settings.cameraZoom) UserSettings::saveCameraZoom(resources, settings_.cameraZoom);
		menu_.initializeDisplay(window, resources);
	}
	keys_ = menu_.configureKeyDefaults();
	keys_.load(KeyManager::defaultFile(), !training);
	keys_.reset();
	menu_.setParty(settings_.party);
	field_.closeDialogue();
	field_.setDebugTools(settings.debugMode);
	if (training)
	{
		mode_ = GameMode::Battle;
		training->start(battle_);
		if (settings.checkTraining)
		{
			const auto output = std::filesystem::path("tmp") / "battle-training";
			std::filesystem::create_directories(output);
			training->check(battle_, window, [&](const std::string& name) {
				arenaShadows_.reset();
				window.clear(toSf(config.background));
				window.setView(battleZoomView(window.getSize(), fieldView, battleZoom()));
				drawBattle(window);
				battle_.drawHud(window, menu_.uiResources(), dialogueFont_, keys_);
				training->draw(window, dialogueFont_, battle_);
				sf::Texture image(window.getSize());
				image.update(window);
				if (!image.copyToImage().saveToFile(output / (name + ".png"))) fail("cannot save training preview");
				window.display();
			});
			return 0;
		}
	}
	else
	{
		mode_ = GameMode::Field;
		if (!showTitle(window, demoSelfTest)) return 0;
	}
	if (demoSelfTest)
	{
		SaveService::runSelfTests();
		audio_.testPlayback();
		field_.delivery().test(window, dialogueFont_);
		menu_.runPreviewSelfTest();
		menu_.runLanguageSelfTest();
		ObjectManager::runSelfTests();
		objects_.runFieldMovementTests(maps_, service_);
		maps_.runSlopeTests();
		runFieldBattleTests();
		const auto blockedBefore = objects_.blockedGrid(maps_.currentMapX(), maps_.currentMapY());
		IsometricProjection::runSelfTests();
		BattleCharacterAssets::runSelfTests();
		const auto& lead = settings.characterId;
		const auto& opponent = story_.battles.empty() ? lead : story_.battles.begin()->second.enemies.front();
		testBattleRules(lead, opponent);
		// Exercise the actual maps and combat definitions after restoring the installed game.
		BattleMapPool::runSelfTests(lead, opponent);
		battle_.startEncounterWithSeed({ BattleParticipant{ lead, {} } }, { BattleParticipant{ opponent, {} } }, 1);
		if (!battle_.active()) maptool::fail("battle scene smoke start failed");
		battle_.leave();
		Log::info("battle scene smoke start passed");
		if (objects_.blockedGrid(maps_.currentMapX(), maps_.currentMapY()) != blockedBefore)
			maptool::fail("blocked grid changed during battle");
		Log::info("blocked grid held across battle");
		if (story_.enabled()) testStory(window);
		return 0;
	}
	if (!training) updateStory();
	sf::Clock animation;
	bool ignoreLoadingInput = false;
	while (window.isOpen())
	{
		keys_.beginFrame();
		const bool menuOpenAtStart = menu_.isOpen();
		while (const auto event = window.pollEvent())
		{
			// Releasing a different key must not let a held confirm advance the first line.
			if (!training && event->is<sf::Event::KeyReleased>() && !sf::Keyboard::isKeyPressed(keys_.binding(KeyAction::Interact)))
				window.setKeyRepeatEnabled(true);
			if (event->is<sf::Event::Closed>())
			{
				Log::info("window closed");
				window.close();
			}
			else if (const auto* resized = event->getIf<sf::Event::Resized>())
			{
				if (resized->size.x == 0 || resized->size.y == 0) continue;
				Log::info("window resized " + std::to_string(resized->size.x) + "x" + std::to_string(resized->size.y));
			}
			else if (training && training->handleEvent(*event, window, battle_))
			{
				if (!event->is<sf::Event::MouseMoved>())
				{
					arenaShadows_.reset();
					keys_.reset();
					battle_.cancelPrimary();
				}
				continue;
			}
			else if (event->is<sf::Event::FocusLost>())
			{
				Log::info("focus lost");
				keys_.handle(*event);
				menu_.onFocusLost();
				field_.clearPlayerInput();
				field_.clearHover();
				if (mode_ == GameMode::Battle)
					battle_.cancelPrimary();
			}
			else if (event->is<sf::Event::MouseLeft>())
			{
				menu_.onFocusLost();
				if (mode_ == GameMode::Battle)
					battle_.cancelPrimary();
				field_.clearHover();
			}
			else if (ignoreLoadingInput || field_.transitioning())
			{
				if (event->is<sf::Event::KeyReleased>()) keys_.handle(*event);
				continue;
			}
			else if (mode_ == GameMode::Field && menu_.handleKeyCapture(*event, keys_))
				continue;
			else if (mode_ == GameMode::Battle && field_.dialogueOpen())
			{
				if (const auto* press = event->getIf<sf::Event::MouseButtonPressed>())
					field_.onMousePress(press->button, press->position, window.getSize());
				else keys_.handle(*event);
			}
			else if (mode_ == GameMode::Battle && battle_.handleHudEvent(*event, window, menu_.uiResources()))
				continue;
			else if (mode_ == GameMode::Field && !maps_.loading() && !field_.dialogueOpen() && !menu_.isOpen()
				&& menu_.handleMouse(*event, window.getSize()))
			{
				field_.clearHover();
				if (menu_.isOpen()) field_.clearPlayerInput();
			}
			else if (const auto* key = event->getIf<sf::Event::KeyPressed>())
			{
				const bool fieldIdle = mode_ == GameMode::Field && !field_.dialogueOpen() && !maps_.loading();
				if (fieldIdle)
				{
					menu_.onShortcut(key->code, keys_);
					if (menu_.isOpen())
					{
						field_.clearPlayerInput();
						field_.clearHover();
					}
				}
				keys_.handle(*event);
			}
			else if (const auto* mouse = event->getIf<sf::Event::MouseButtonPressed>())
			{
				const bool fieldIdle = mode_ != GameMode::Battle && !field_.dialogueOpen() && !maps_.loading();
				if (fieldIdle && menu_.isOpen())
					menu_.handleMouse(*event, window.getSize());
				else if (mode_ == GameMode::Battle)
				{
					const BattleViewMetrics metrics;
					const sf::Vector2f center{ fieldView.designWidth * 0.5f, fieldView.designHeight * 0.5f };
					const sf::Vector2f origin = battle_.frameOrigin(center, metrics, battleZoom());
					const sf::View view = battleZoomView(window.getSize(), fieldView, battleZoom());
					const sf::Vector2f world = window.mapPixelToCoords(mouse->position, view);
					if (mouse->button == sf::Mouse::Button::Left)
						battle_.pressPrimary(world, battle_.cellAt(world, origin, metrics));
					else if (mouse->button == sf::Mouse::Button::Right)
						battle_.clickCell(battle_.cellAt(world, origin, metrics), false);
				}
				else
					field_.onMousePress(mouse->button, mouse->position, window.getSize());
			}
			else if (const auto* mouse = event->getIf<sf::Event::MouseButtonReleased>())
			{
				const bool fieldIdle = mode_ != GameMode::Battle && !field_.dialogueOpen() && !maps_.loading();
				if (fieldIdle && menu_.isOpen())
					menu_.handleMouse(*event, window.getSize());
				else if (mode_ == GameMode::Battle && mouse->button == sf::Mouse::Button::Left)
					battle_.releasePrimary();
			}
			else if (const auto* moved = event->getIf<sf::Event::MouseMoved>())
			{
				const bool fieldIdle = mode_ != GameMode::Battle && !field_.dialogueOpen() && !maps_.loading();
				if (fieldIdle && menu_.isOpen())
					menu_.handleMouse(*event, window.getSize());
				else if (mode_ == GameMode::Battle)
				{
					const BattleViewMetrics metrics;
					const sf::Vector2f center{ fieldView.designWidth * 0.5f, fieldView.designHeight * 0.5f };
					const sf::View view = battleZoomView(window.getSize(), fieldView, battleZoom());
					const sf::Vector2f world = window.mapPixelToCoords(moved->position, view);
					if (battle_.panning())
						battle_.dragPrimary(world);
					else
					{
						const sf::Vector2f origin = battle_.frameOrigin(center, metrics, battleZoom());
						battle_.hoverCell(battle_.cellAt(world, origin, metrics));
					}
				}
				else
					field_.onMouseMove(moved->position, window.getSize());
			}
			else if (const auto* wheel = event->getIf<sf::Event::MouseWheelScrolled>())
			{
				const bool fieldIdle = mode_ != GameMode::Battle && !field_.dialogueOpen() && !maps_.loading();
				if (fieldIdle && menu_.isOpen())
					menu_.handleMouse(*event, window.getSize());
				else if (!training && wheel->wheel == sf::Mouse::Wheel::Vertical && field_.onMouseWheel(wheel->delta))
					UserSettings::saveCameraZoom(resources, field_.cameraZoom());
			}
			else
			{
				keys_.handle(*event);
			}
		}
		ignoreLoadingInput = false;
		if (!window.isOpen()) break;

		float deltaSeconds = animation.restart().asSeconds();
		if (deltaSeconds > 0.05f) deltaSeconds = 0.05f;
		if (!menu_.isOpen()) menu_.tickHudNotice(deltaSeconds);
		const auto& sound = menu_.uiResources();
		const float effectsVolume = window.hasFocus() ? sound.effectsVolume() : 0.f;
		field_.delivery().setVolume(effectsVolume);
		battle_.setEffectsVolume(effectsVolume);

		window.clear(toSf(config.background));

		if (mode_ == GameMode::Battle)
		{
			if (field_.dialogueOpen())
				updateField(deltaSeconds);
			else
			{
				battle_.update(deltaSeconds, keys_);
				if (!training) showBattleCue(battle_.takeOpeningCue());
				if (!battle_.active())
				{
					if (training)
					{
						arenaShadows_.reset();
						training->start(battle_);
						keys_.reset();
					}
					else returnFromBattle();
				}
			}
		}

		if (mode_ == GameMode::Battle)
		{
			const sf::View previousView = window.getView();
			window.setView(battleZoomView(window.getSize(), fieldView, battleZoom()));
			drawBattle(window);
			if (field_.dialogueOpen()) field_.drawDialogue(window, menu_.uiResources().fieldStyle);
			else battle_.drawHud(window, menu_.uiResources(), dialogueFont_, keys_);
			if (training) training->draw(window, dialogueFont_, battle_);
			window.setView(previousView);
		}
		else
		{
			const bool fieldIdle = mode_ == GameMode::Field && !field_.dialogueOpen() && !maps_.loading();
			menu_.noteKeys(keys_);
			const bool menuWasOpen = menu_.isOpen();
			if (fieldIdle && menu_.isOpen())
				menu_.updateOpen(keys_, deltaSeconds);
			else if (fieldIdle && menu_.tryOpenFromKeys(keys_))
			{
				field_.clearPlayerInput();
				field_.clearHover();
			}
			applyPartyEdits();
			battle_.updateFieldSounds(deltaSeconds);
			bool restored = false;
			if (const auto request = menu_.takeSaveRequest())
				restored = handleSaveRequest(*request);
			if (menu_.quitRequested())
			{
				Log::info("window closed from field menu");
				window.close();
				break;
			}
			if ((menuOpenAtStart || menuWasOpen) && !menu_.isOpen())
			{
				if (keys_.held(KeyAction::MoveUp) || keys_.held(KeyAction::MoveDown)
					|| keys_.held(KeyAction::MoveLeft) || keys_.held(KeyAction::MoveRight))
					keys_.reset();
			}
			if (!restored && !(fieldIdle && menu_.isOpen()))
			{
				const bool wasTalking = mode_ == GameMode::Dialogue;
				if (!running_ || field_.dialogueOpen() || field_.transitioning()) updateField(deltaSeconds);
				mode_ = field_.dialogueOpen() ? GameMode::Dialogue : GameMode::Field;
				// Closing a defeat notice or regular conversation must not also activate a nearby event.
				if (!wasTalking || running_) updateStory();
				if (mode_ == GameMode::Field && !menu_.isOpen())
				{
					if (const auto contact = field_.pollBattleContact())
						startContactBattle(*contact);
				}
			}
			if (mode_ != GameMode::Battle)
			{
				field_.draw(window, menu_.uiResources().fieldStyle);
				if (!menu_.isOpen() && !field_.dialogueOpen() && !maps_.loading() && !field_.transitioning())
					menu_.drawHud(window, maps_, sf::Mouse::getPosition(window));
				if (fieldIdle && menu_.isOpen())
				{
					if (menu_.rootMenu())
					{
						menu_.draw(window, maps_, characters_, settings_.characterId, keys_, false);
						menu_.trackPointer(sf::Mouse::getPosition(window), window.getSize());
						menu_.drawMenuFocus(window, keys_);
					}
					else
					{
						menu_.trackPointer(sf::Mouse::getPosition(window), window.getSize());
						menu_.draw(window, maps_, characters_, settings_.characterId, keys_);
					}
				}
			}
		}

		if (window.isOpen())
		{
			const auto& ui = menu_.uiResources();
			if (!training && ui.audio) updateAudio(deltaSeconds, 1.f, window.hasFocus());
			else audio_.stop();
		}
		const auto* language = menu_.takeLanguageRequest();
		if (language) menu_.drawLanguageLoading(window);
		window.display();
		menu_.applyDisplayRequest(window);
		if (language)
		{
			applyLanguage(*language, window);
			animation.restart();
			ignoreLoadingInput = true;
		}
		menu_.flushPointerSound();
	}
	audio_.stop();
	return 0;
}

int Game::run(const GameSettings& settings, bool demoSelfTest)
{
	try
	{
		return play(settings, demoSelfTest);
	}
	catch (const std::exception& error)
	{
		try { Log::error(std::string("game stopped: ") + error.what()); }
		catch (...) {}
		std::cerr << error.what() << '\n';
		return 1;
	}
}
}
