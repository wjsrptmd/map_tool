#include "Game.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <filesystem>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>
#include "util/Log.hpp"

namespace maptool
{
	Game::Game() : objects_(maps_.config().tileSize), service_(maps_, characters_)
	{
		maps_.bind(objects_);
	}


	const sf::Texture* Game::TilePictures::get(const MapManger& maps, const std::string& id)
	{
		if (id.empty()) return nullptr;
		const auto found = loaded_.find(id);
		if (found != loaded_.end()) return &found->second;
		sf::Texture texture(maps.tile(id).image);
		texture.setSmooth(true);
		return &loaded_.try_emplace(id, std::move(texture)).first->second;
	}

	sf::Color Game::toSf(Color color)
	{
		return { color.r, color.g, color.b };
	}

	Cell Game::directionStep(KeyAction action)
	{
		switch (action)
		{
		case KeyAction::MoveUp: return { 0, -1 };
		case KeyAction::MoveDown: return { 0, 1 };
		case KeyAction::MoveLeft: return { -1, 0 };
		case KeyAction::MoveRight: return { 1, 0 };
		default: return {};
		}
	}

	void Game::drawTile(sf::RenderTarget& out, const sf::Texture* texture, sf::Vector2f position) const
	{
		const auto& config = maps_.config();
		const float tile = config.tileSize;
		if (texture == nullptr || texture->getSize().x == 0 || texture->getSize().y == 0)
		{
			sf::RectangleShape empty({ tile, tile });
			empty.setPosition(position);
			empty.setFillColor(toSf(config.emptyTile));
			out.draw(empty);
			return;
		}
		sf::Sprite sprite(*texture);
		const auto size = texture->getSize();
		sprite.setScale({ tile / static_cast<float>(size.x), tile / static_cast<float>(size.y) });
		sprite.setPosition(position);
		out.draw(sprite);
	}

	const sf::Texture& Game::spriteTexture(const Animation& animation)
	{
		const auto key = animation.image.generic_string();
		if (const auto found = sprites_.find(key); found != sprites_.end()) return found->second;
		sf::Texture texture(animation.image);
		const auto& sheet = characters_.config();
		texture.setSmooth(sheet.textureSmooth);
		const auto size = texture.getSize();
		const auto width = static_cast<unsigned>(sheet.frameWidth * animation.frames);
		const auto height = static_cast<unsigned>(sheet.frameHeight);
		if (size.x != width || size.y != height)
			maptool::fail(animation.image.generic_string() + " has the wrong size " + std::to_string(size.x) + "x" + std::to_string(size.y)
				+ ", expected " + std::to_string(width) + "x" + std::to_string(height));
		Log::info("loaded sprite " + key + " " + std::to_string(size.x) + "x" + std::to_string(size.y));
		return sprites_.emplace(key, std::move(texture)).first->second;
	}

	namespace
	{
		float objectSortY(int mapY, float tileSize)
		{
			return static_cast<float>(mapY + 1) * tileSize;
		}

		float placedObjectSortY(float topCell, float sortAnchorY, float tileSize)
		{
			return (topCell + sortAnchorY) * tileSize;
		}

		float actorSortY(float visualTileY, float tileSize, float frameHeight, float anchorY)
		{
			return (visualTileY + 0.5f) * tileSize + (frameHeight - anchorY);
		}

		sf::Vector2f designSize(const MapManger& maps)
		{
			const auto& config = maps.config();
			return {
				static_cast<float>(maps.viewColumns()) * config.tileSize + config.margin.x * 2.f,
				static_cast<float>(maps.viewRows()) * config.tileSize + config.margin.y * 2.f
			};
		}

		// Maps the fixed design surface onto the window while keeping tile aspect.
		sf::FloatRect fitViewport(sf::Vector2u target, sf::Vector2f design)
		{
			if (target.x == 0 || target.y == 0 || !(design.x > 0.f) || !(design.y > 0.f))
				return { { 0.f, 0.f }, { 1.f, 1.f } };
			const float scale = std::min(static_cast<float>(target.x) / design.x, static_cast<float>(target.y) / design.y);
			const float width = design.x * scale / static_cast<float>(target.x);
			const float height = design.y * scale / static_cast<float>(target.y);
			return { { (1.f - width) * 0.5f, (1.f - height) * 0.5f }, { width, height } };
		}

		sf::FloatRect tileScissor(sf::FloatRect viewport, sf::Vector2f design, sf::Vector2f margin, float viewW, float viewH)
		{
			const float left = viewport.position.x + (margin.x / design.x) * viewport.size.x;
			const float top = viewport.position.y + (margin.y / design.y) * viewport.size.y;
			const float right = viewport.position.x + ((margin.x + viewW) / design.x) * viewport.size.x;
			const float bottom = viewport.position.y + ((margin.y + viewH) / design.y) * viewport.size.y;
			return { { left, top }, { std::max(0.f, right - left), std::max(0.f, bottom - top) } };
		}

		int nearestCell(float tile)
		{
			return static_cast<int>(std::floor(tile + 0.5f));
		}

		bool rectanglesOverlap(float left, float top, float width, float height, float otherLeft, float otherTop, float otherWidth, float otherHeight)
		{
			return left < otherLeft + otherWidth && left + width > otherLeft
				&& top < otherTop + otherHeight && top + height > otherTop;
		}

		bool objectCoversPlayer(const ObjectInfo& info, Cell position, float tileX, float tileY, float tileSize,
			float frameWidth, float frameHeight, float anchorX, float anchorY, bool isPlayer, bool sameMap)
		{
			if (!isPlayer || !sameMap || !info.occlusion) return false;
			const int localX = nearestCell(tileX) - position.x;
			const int localY = nearestCell(tileY) - position.y;
			if (localX < 0 || localY < 0 || localX >= info.size.x || localY >= info.size.y) return false;
			if (info.occlusion->mask[static_cast<std::size_t>(localY)][static_cast<std::size_t>(localX)] != '1') return false;
			const float playerSort = actorSortY(tileY, tileSize, frameHeight, anchorY);
			const float objectSort = placedObjectSortY(static_cast<float>(position.y), info.sortAnchor.y, tileSize);
			if (!(objectSort > playerSort)) return false;
			const float playerLeft = (tileX + 0.5f) * tileSize - anchorX;
			const float playerTop = (tileY + 0.5f) * tileSize - anchorY;
			const float objectLeft = static_cast<float>(position.x) * tileSize;
			const float objectTop = static_cast<float>(position.y) * tileSize;
			return rectanglesOverlap(playerLeft, playerTop, frameWidth, frameHeight,
				objectLeft, objectTop, static_cast<float>(info.size.x) * tileSize, static_cast<float>(info.size.y) * tileSize);
		}

		float approachOcclusionAlpha(float current, float target, float fadeSpeed, float deltaSeconds)
		{
			const float factor = 1.f - std::exp(-fadeSpeed * deltaSeconds);
			float next = current + (target - current) * factor;
			next = std::clamp(next, 0.f, 255.f);
			if (std::abs(next - target) < 0.05f) next = std::clamp(target, 0.f, 255.f);
			return next;
		}

		bool takeMapChange(int& chapter, int& mapX, int& mapY, int nextChapter, int nextX, int nextY,
			std::unordered_map<std::string, ObjectRenderState>& states)
		{
			if (chapter == nextChapter && mapX == nextX && mapY == nextY) return false;
			states.clear();
			chapter = nextChapter;
			mapX = nextX;
			mapY = nextY;
			return true;
		}

		struct WorldDraw
		{
			float sortY = 0.f;
			int kind = 0;
			int order = 0;
			std::string tie;
			int mapX = 0;
			int mapY = 0;
			float tileX = 0.f;
			float tileY = 0.f;
			int actorIndex = -1;
			int objectIndex = -1;
		};

		bool earlier(const WorldDraw& left, const WorldDraw& right)
		{
			if (left.sortY != right.sortY) return left.sortY < right.sortY;
			if (left.kind != right.kind) return left.kind < right.kind;
			if (left.kind == 0 && left.tie != right.tie) return left.tie < right.tie;
			return left.order < right.order;
		}

		bool spansView(int left, int top, int width, int height, int viewX, int viewY, int viewWidth, int viewHeight)
		{
			const int right = left + width;
			const int bottom = top + height;
			return left < viewX + viewWidth && right > viewX && top < viewY + viewHeight && bottom > viewY;
		}
	}

	void Game::drawActor(sf::RenderTarget& out, const CharacterManager::Actor& actor, float tileX, float tileY, int camX, int camY)
	{
		const auto& config = maps_.config();
		const auto& sheet = characters_.config();
		const auto& body = actor.body;
		const auto& animation = body.animation(body.state, body.direction);
		float along = 0.f;
		const bool sliding = service_.slide(actor.instance, tileX, tileY, along);
		int frame = body.frame();
		if (sliding && !actor.player && animation.frames > 0)
		{
			frame = static_cast<int>(along * static_cast<float>(animation.frames));
			if (frame >= animation.frames) frame = animation.frames - 1;
			if (frame < 0) frame = 0;
		}
		const float tile = config.tileSize;
		const float screenX = std::round(config.margin.x + (tileX + .5f) * tile - static_cast<float>(camX));
		const float screenY = std::round(config.margin.y + (tileY + .5f) * tile - static_cast<float>(camY));
		sf::Sprite sprite(spriteTexture(animation), sf::IntRect({ frame * sheet.frameWidth, 0 }, { sheet.frameWidth, sheet.frameHeight }));
		sprite.setOrigin({ body.anchor.x, body.anchor.y });
		sprite.setPosition({ screenX, screenY });
		out.draw(sprite);
	}

	const sf::Texture& Game::objectTexture(const ObjectInfo& info)
	{
		const auto key = info.image.generic_string();
		if (const auto found = objectTextures_.find(key); found != objectTextures_.end()) return found->second;
		sf::Texture texture(info.image);
		texture.setSmooth(false);
		const auto size = texture.getSize();
		const auto& config = maps_.config();
		const auto expectW = static_cast<unsigned>(std::lround(static_cast<float>(info.size.x) * config.tileSize));
		const auto expectH = static_cast<unsigned>(std::lround(static_cast<float>(info.size.y) * config.tileSize));
		if (size.x != expectW || size.y != expectH)
			maptool::fail(info.image.generic_string() + " is " + std::to_string(size.x) + "x" + std::to_string(size.y)
				+ ", expected " + std::to_string(expectW) + "x" + std::to_string(expectH));
		Log::info("loaded object " + key + " " + std::to_string(size.x) + "x" + std::to_string(size.y));
		return objectTextures_.emplace(key, std::move(texture)).first->second;
	}

	void Game::drawObject(sf::RenderTarget& out, const ObjectInstance& instance, int camX, int camY, std::uint8_t alpha)
	{
		const auto& info = objects_.object(instance.objectId);
		const auto& config = maps_.config();
		sf::Sprite sprite(objectTexture(info));
		sprite.setPosition({
			std::round(config.margin.x + static_cast<float>(instance.position.x) * config.tileSize - static_cast<float>(camX)),
			std::round(config.margin.y + static_cast<float>(instance.position.y) * config.tileSize - static_cast<float>(camY)) });
		sprite.setColor(sf::Color(255, 255, 255, alpha));
		out.draw(sprite);
	}

	void Game::updateObjectFade(float deltaSeconds)
	{
		const int chapter = maps_.currentChapter();
		const int mapX = maps_.currentMapX();
		const int mapY = maps_.currentMapY();
		takeMapChange(fadeChapter_, fadeMapX_, fadeMapY_, chapter, mapX, mapY, objectRenderStates_);
		const auto& sheet = characters_.config();
		const float tile = maps_.config().tileSize;
		const CharacterManager::Actor* player = nullptr;
		float tileX = 0.f;
		float tileY = 0.f;
		for (const auto& actor : characters_.actors())
		{
			if (!actor.player || actor.chapter != chapter || actor.mapX != mapX || actor.mapY != mapY) continue;
			player = &actor;
			tileX = static_cast<float>(actor.x);
			tileY = static_cast<float>(actor.y);
			float along = 0.f;
			service_.slide(actor.instance, tileX, tileY, along);
			break;
		}
		for (const auto& instance : objects_.objects(mapX, mapY))
		{
			const auto& info = objects_.object(instance.objectId);
			if (!info.occlusion) continue;
			const bool fade = player != nullptr && objectCoversPlayer(info, instance.position, tileX, tileY, tile,
				static_cast<float>(sheet.frameWidth), static_cast<float>(sheet.frameHeight),
				player->body.anchor.x, player->body.anchor.y, true, true);
			auto& state = objectRenderStates_[instance.instanceId];
			const float target = fade ? static_cast<float>(info.occlusion->alpha) : 255.f;
			state.alpha = approachOcclusionAlpha(state.alpha, target, info.occlusion->fadeSpeed, deltaSeconds);
		}
	}

	void Game::drawGame(sf::RenderTarget& out)
	{
		const auto& config = maps_.config();
		const float tile = config.tileSize;
		const sf::Vector2f margin{ config.margin.x, config.margin.y };
		float focusX = static_cast<float>(maps_.view().origin.x + maps_.viewColumns() / 2);
		float focusY = static_cast<float>(maps_.view().origin.y + maps_.viewRows() / 2);
		for (const auto& actor : characters_.actors())
		{
			if (!actor.player) continue;
			focusX = static_cast<float>(actor.x);
			focusY = static_cast<float>(actor.y);
			float along = 0.f;
			service_.slide(actor.instance, focusX, focusY, along);
			break;
		}
		const Vec2 origin = camera_.viewOrigin(maps_, focusX, focusY);
		const int camX = static_cast<int>(std::lround(origin.x * tile));
		const int camY = static_cast<int>(std::lround(origin.y * tile));
		const int x0 = static_cast<int>(std::floor(origin.x)) - 1;
		const int y0 = static_cast<int>(std::floor(origin.y)) - 1;
		const sf::View previousView = out.getView();
		const auto design = designSize(maps_);
		const auto target = out.getSize();
		sf::View view({ design.x * 0.5f, design.y * 0.5f }, design);
		const auto viewport = fitViewport(target, design);
		view.setViewport(viewport);
		const float viewW = static_cast<float>(maps_.viewColumns()) * tile;
		const float viewH = static_cast<float>(maps_.viewRows()) * tile;
		const auto scissor = tileScissor(viewport, design, margin, viewW, viewH);
		if (scissor.size.x > 0.f && scissor.size.y > 0.f)
			view.setScissor(scissor);
		out.setView(view);
		const auto& actors = characters_.actors();
		const auto& sheet = characters_.config();
		std::vector<WorldDraw> items;
		items.reserve(static_cast<std::size_t>(maps_.viewRows() + 2) * static_cast<std::size_t>(maps_.viewColumns() + 2) + actors.size());
		for (int row = 0; row < maps_.viewRows() + 2; ++row)
			for (int col = 0; col < maps_.viewColumns() + 2; ++col)
			{
				const int mapX = x0 + col;
				const int mapY = y0 + row;
				const auto& id = maps_.tileAt(mapX, mapY);
				const sf::Vector2f position{ margin.x + mapX * tile - static_cast<float>(camX), margin.y + mapY * tile - static_cast<float>(camY) };
				drawTile(out, pictures_.get(maps_, id), position);
			}
		const auto& mapObjects = objects_.objects(maps_.currentMapX(), maps_.currentMapY());
		const int viewWidth = maps_.viewColumns() + 2;
		const int viewHeight = maps_.viewRows() + 2;
		for (int index = 0; index < static_cast<int>(mapObjects.size()); ++index)
		{
			const auto& instance = mapObjects[static_cast<std::size_t>(index)];
			const auto& info = objects_.object(instance.objectId);
			if (!spansView(instance.position.x, instance.position.y, info.size.x, info.size.y, x0, y0, viewWidth, viewHeight))
				continue;
			WorldDraw item;
			item.sortY = placedObjectSortY(static_cast<float>(instance.position.y), info.sortAnchor.y, tile);
			item.kind = 0;
			item.tie = instance.instanceId;
			item.objectIndex = index;
			items.push_back(item);
		}
		for (int index = 0; index < static_cast<int>(actors.size()); ++index)
		{
			const auto& actor = actors[static_cast<std::size_t>(index)];
			if (actor.chapter != maps_.currentChapter() || actor.mapX != maps_.currentMapX() || actor.mapY != maps_.currentMapY())
				continue;
			float tileX = static_cast<float>(actor.x);
			float tileY = static_cast<float>(actor.y);
			float along = 0.f;
			service_.slide(actor.instance, tileX, tileY, along);
			WorldDraw item;
			item.sortY = actorSortY(tileY, tile, static_cast<float>(sheet.frameHeight), actor.body.anchor.y);
			item.kind = 1;
			item.order = actor.instance;
			item.tileX = tileX;
			item.tileY = tileY;
			item.actorIndex = index;
			items.push_back(item);
		}
		std::stable_sort(items.begin(), items.end(), [](const WorldDraw& left, const WorldDraw& right) { return earlier(left, right); });
		for (const auto& item : items)
		{
			if (item.kind == 0)
			{
				const auto& instance = mapObjects[static_cast<std::size_t>(item.objectIndex)];
				std::uint8_t alpha = 255;
				if (const auto found = objectRenderStates_.find(instance.instanceId); found != objectRenderStates_.end())
					alpha = static_cast<std::uint8_t>(std::lround(std::clamp(found->second.alpha, 0.f, 255.f)));
				drawObject(out, instance, camX, camY, alpha);
				continue;
			}
			drawActor(out, actors[static_cast<std::size_t>(item.actorIndex)], item.tileX, item.tileY, camX, camY);
		}
		out.setView(previousView);
	}

	void Game::drawLoading(sf::RenderTarget& out) const
	{
		const auto size = sf::Vector2f(out.getSize());
		sf::RectangleShape bar({ size.x * 0.35f, 18.f });
		bar.setOrigin(bar.getSize() * 0.5f);
		bar.setPosition(size * 0.5f);
		bar.setFillColor({ 232, 216, 176 });
		out.draw(bar);
	}

	namespace
	{
		struct DialogueBox
		{
			sf::FloatRect rect;
			unsigned characterSize = 0;
			float padding = 0.f;
		};

		// Bottom strip of the tile area, in design coordinates.
		DialogueBox dialogueBox(const MapManger& maps)
		{
			const auto& config = maps.config();
			const float tile = config.tileSize;
			const float viewW = static_cast<float>(maps.viewColumns()) * tile;
			const float viewH = static_cast<float>(maps.viewRows()) * tile;
			const float gap = tile * 0.5f;
			DialogueBox box;
			box.padding = tile * 0.4f;
			box.characterSize = static_cast<unsigned>(std::max(12.f, std::round(tile * 0.5f)));
			const float height = tile * 3.f;
			box.rect = { { config.margin.x + gap, config.margin.y + viewH - height - gap }, { viewW - gap * 2.f, height } };
			return box;
		}

		// Breaks utf8 text into lines no wider than maxWidth. Prefers spaces, falls back to any character.
		sf::String wrapDialogue(const sf::Font& font, unsigned characterSize, const std::string& utf8, float maxWidth)
		{
			const std::u32string source = sf::String::fromUtf8(utf8.begin(), utf8.end()).toUtf32();
			sf::Text probe(font, "", characterSize);
			const auto widthOf = [&](const std::u32string& text) {
				probe.setString(sf::String::fromUtf32(text.begin(), text.end()));
				return probe.getLocalBounds().size.x;
			};
			std::u32string result;
			std::u32string line;
			for (const char32_t c : source)
			{
				if (c == U'\n')
				{
					result += line;
					result.push_back(U'\n');
					line.clear();
					continue;
				}
				line.push_back(c);
				if (line.size() == 1 || widthOf(line) <= maxWidth) continue;
				const auto space = line.find_last_of(U' ');
				if (space != std::u32string::npos && space > 0)
				{
					result += line.substr(0, space);
					result.push_back(U'\n');
					line = line.substr(space + 1);
				}
				else
				{
					line.pop_back();
					result += line;
					result.push_back(U'\n');
					line.assign(1, c);
				}
			}
			result += line;
			return sf::String::fromUtf32(result.begin(), result.end());
		}
	}

	void Game::loadDialogueFont()
	{
		const std::filesystem::path candidates[] = {
			projectDirectory() / "fonts" / "dialogue.ttf",
			std::filesystem::path("C:/Windows/Fonts/malgun.ttf") };
		for (const auto& file : candidates)
		{
			if (!std::filesystem::is_regular_file(file)) continue;
			if (!dialogueFont_.openFromFile(file)) continue;
			Log::info("dialogue font " + file.generic_string());
			return;
		}
		maptool::fail("no dialogue font found: put a Korean font at " + candidates[0].generic_string());
	}

	void Game::openDialogue(int speaker)
	{
		const auto& actor = characters_.actor(speaker);
		const std::string& line = dialogues_.talk(actor.instanceId, actor.dialogueSetId);
		const auto box = dialogueBox(maps_);
		dialogueText_ = wrapDialogue(dialogueFont_, box.characterSize, line, box.rect.size.x - box.padding * 2.f);
		dialogueOpen_ = true;
		Log::info("dialogue open " + actor.instanceId + " set " + actor.dialogueSetId);
	}

	void Game::closeDialogue()
	{
		if (!dialogueOpen_) return;
		dialogueOpen_ = false;
		dialogueText_.clear();
		Log::info("dialogue close");
	}

	void Game::drawDialogue(sf::RenderTarget& out) const
	{
		if (!dialogueOpen_) return;
		const auto design = designSize(maps_);
		const sf::View previousView = out.getView();
		sf::View view({ design.x * 0.5f, design.y * 0.5f }, design);
		view.setViewport(fitViewport(out.getSize(), design));
		out.setView(view);
		const auto box = dialogueBox(maps_);
		sf::RectangleShape panel(box.rect.size);
		panel.setPosition(box.rect.position);
		panel.setFillColor(sf::Color(16, 16, 28, 230));
		panel.setOutlineColor(sf::Color(232, 216, 176));
		panel.setOutlineThickness(3.f);
		out.draw(panel);
		sf::Text text(dialogueFont_, dialogueText_, box.characterSize);
		text.setFillColor(sf::Color::White);
		text.setPosition({ box.rect.position.x + box.padding, box.rect.position.y + box.padding });
		out.draw(text);
		const unsigned hintSize = std::max(10u, box.characterSize * 6u / 10u);
		sf::Text hint(dialogueFont_, "Space", hintSize);
		hint.setFillColor(sf::Color(160, 160, 176));
		const auto hintBounds = hint.getLocalBounds();
		hint.setPosition({ box.rect.position.x + box.rect.size.x - box.padding - hintBounds.size.x - hintBounds.position.x,
			box.rect.position.y + box.rect.size.y - box.padding * 0.5f - static_cast<float>(hintSize) * 1.4f });
		out.draw(hint);
		out.setView(previousView);
	}

	void Game::openChapter(const GameSettings& settings)
	{
		Log::info("open chapter " + std::to_string(settings.chapter)
			+ " map " + std::to_string(settings.startMap.x) + "," + std::to_string(settings.startMap.y)
			+ " character " + settings.characterId);
		objectRenderStates_.clear();
		fadeChapter_ = -1;
		fadeMapX_ = -1;
		fadeMapY_ = -1;
		maps_.loadChapter(settings.chapter);
		objects_.loadChapter(settings.chapter, maps_.chapterMaps());
		maps_.setCurrentMap(settings.startMap.x, settings.startMap.y);
		service_.placePlayer(settings.characterId, settings.chapter, settings.startMap);
		for (const auto& id : service_.dialogueSetIds()) dialogues_.load(id);
	}

	bool Game::checkPlacements(const GameSettings& settings)
	{
		const Cell home{2, 8};
		const int player = service_.player();
		if (service_.playerCell() != home) return false;
		const auto& body = characters_.actor(player).body;
		if (body.id != settings.characterId || body.state != "idle" || body.direction != "right") return false;
		if (!characters_.actor(player).player) return false;

		auto countKeeper = [&]() {
			int npcs = 0;
			for (const auto& actor : characters_.actors())
			{
				if (actor.player)
				{
					if (actor.body.id != settings.characterId) return -1;
					continue;
				}
				++npcs;
				if (actor.instanceId != "ch1_west_gate_keeper_0001" || actor.body.id != "00000002") return -1;
				if (actor.x != 1 || actor.y != 2 || actor.body.state != "idle" || actor.body.direction != "down") return -1;
				if (!actor.collision || actor.interactionId != "ch1_west_gate_keeper") return -1;
				if (actor.chapter != settings.chapter || actor.mapX != settings.startMap.x || actor.mapY != settings.startMap.y) return -1;
			}
			return npcs;
		};
		if (countKeeper() != 1) return false;
		service_.enterMap();
		if (countKeeper() != 1) return false;

		const Cell keeper{1, 2};
		Cell beside{};
		bool besideFound = false;
		const Cell around[] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
		for (const Cell step : around)
		{
			const Cell cell = keeper + step;
			if (!maps_.walkable(cell)) continue;
			beside = cell;
			besideFound = true;
			break;
		}
		if (!besideFound) return false;
		characters_.move(player, beside.x, beside.y);
		service_.movePlayer(keeper - beside);
		if (service_.playerCell() != beside || characters_.at(player).state != "idle") return false;

		maps_.setCurrentMap(settings.startMap.x + 1, settings.startMap.y);
		Cell landing{};
		bool landingFound = false;
		for (int y = 0; y < maps_.current().height && !landingFound; ++y)
			for (int x = 0; x < maps_.current().width && !landingFound; ++x)
				if (maps_.walkable({x, y}))
				{
					landing = {x, y};
					landingFound = true;
				}
		if (!landingFound) return false;
		service_.arrive(landing);
		if (service_.playerCell() != landing) return false;
		for (const auto& actor : characters_.actors())
			if (!actor.player || actor.instanceId == "ch1_west_gate_keeper_0001") return false;
		maps_.setCurrentMap(settings.startMap.x, settings.startMap.y);
		service_.arrive(home);
		characters_.at(player).idle("right");
		if (service_.playerCell() != home || countKeeper() != 1) return false;

		const std::string label = "placement-test";
		auto actorJson = [](const std::string& instance, const std::string& character, int x, int y) {
			return std::string("{\"instanceId\":\"") + instance + "\",\"characterId\":\"" + character
				+ "\",\"position\":{\"x\":" + std::to_string(x) + ",\"y\":" + std::to_string(y)
				+ "},\"direction\":\"down\",\"state\":\"idle\",\"collision\":true,\"enabled\":true,\"interactionId\":\"talk\"}";
		};
		auto document = [&](const std::string& key, const std::string& actors, int x = 2, int y = 8) {
			return std::string("{\"") + key + "\":{\"playerStart\":{\"position\":{\"x\":" + std::to_string(x) + ",\"y\":" + std::to_string(y)
				+ "},\"direction\":\"right\"},\"maps\":[{\"map\":{\"x\":0,\"y\":0},\"actors\":[" + actors + "]}]}}";
		};
		auto rejects = [&](const std::string& json, const std::string& field) {
			try
			{
				service_.validatePlacement(json, label, settings.chapter, settings.startMap, settings.characterId);
				return false;
			}
			catch (const std::exception& error)
			{
				const std::string text = error.what();
				return text.find(label) != std::string::npos && text.find(field) != std::string::npos;
			}
		};
		if (!rejects("{\"chapter01\":{}}", "chapter01 is not a chapter")) return false;
		if (!rejects("{}", "chapter1 is required")) return false;
		if (!rejects(document("chapter1", actorJson("same", settings.characterId, 2, 8) + "," + actorJson("same", "00000002", 3, 8)), "instanceId repeats")) return false;
		if (!rejects(document("chapter1", actorJson("one", "00000099", 3, 8)), "characterId is unknown")) return false;
		if (!rejects(document("chapter1", actorJson("one", "00000002", maps_.current().width, 0)), "is outside the map")) return false;
		bool blocked = false;
		for (int y = 0; y < maps_.current().height && !blocked; ++y)
			for (int x = 0; x < maps_.current().width && !blocked; ++x)
			{
				if (maps_.walkable({x, y})) continue;
				blocked = rejects(document("chapter1", actorJson("one", "00000002", x, y)), "is blocked");
			}
		if (!blocked) return false;
		if (!rejects(document("chapter1", actorJson("one", "00000002", 3, 8) + "," + actorJson("two", "00000002", 3, 8), 2, 8), "overlaps another character")) return false;
		if (maps_.currentChapter() != settings.chapter || maps_.currentMapX() != settings.startMap.x || maps_.currentMapY() != settings.startMap.y)
			return false;
		if (service_.playerCell() != home || countKeeper() != 1) return false;
		return true;
	}

	bool Game::checkKeys()
	{
		KeyManager keys;
		const auto press = [](sf::Keyboard::Key code) {
			sf::Event::KeyPressed pressed;
			pressed.code = code;
			return sf::Event(pressed);
		};
		const auto release = [](sf::Keyboard::Key code) {
			sf::Event::KeyReleased released;
			released.code = code;
			return sf::Event(released);
		};
		using Key = sf::Keyboard::Key;
		if (keys.binding(KeyAction::Interact) != Key::Space || keys.binding(KeyAction::MoveUp) != Key::Up) return false;

		keys.beginFrame();
		if (!keys.handle(press(Key::Space)) || !keys.pressed(KeyAction::Interact) || !keys.held(KeyAction::Interact)) return false;
		keys.beginFrame();
		if (keys.pressed(KeyAction::Interact) || !keys.held(KeyAction::Interact)) return false;
		if (keys.handle(press(Key::Space)) || keys.pressed(KeyAction::Interact)) return false;
		keys.beginFrame();
		if (!keys.handle(release(Key::Space)) || keys.held(KeyAction::Interact) || !keys.released(KeyAction::Interact)) return false;
		if (keys.moving()) return false;

		keys.handle(press(Key::Up));
		keys.handle(press(Key::Left));
		if (keys.moving() != KeyAction::MoveLeft) return false;
		keys.handle(release(Key::Left));
		if (keys.moving() != KeyAction::MoveUp) return false;
		keys.handle(release(Key::Up));
		if (keys.moving()) return false;

		keys.handle(press(Key::Up));
		keys.handle(press(Key::Space));
		keys.handle(sf::Event(sf::Event::FocusLost{}));
		if (keys.held(KeyAction::MoveUp) || keys.held(KeyAction::Interact) || keys.moving()) return false;

		keys.bind(KeyAction::Interact, Key::Enter);
		keys.handle(press(Key::Space));
		if (keys.held(KeyAction::Interact)) return false;
		if (!keys.handle(press(Key::Enter)) || !keys.held(KeyAction::Interact)) return false;
		return true;
	}

	bool Game::checkDialogue()
	{
		const std::string setId = "ch1_west_gate_keeper";
		const std::string keeperId = "ch1_west_gate_keeper_0001";
		const int player = service_.player();
		const Cell home = service_.playerCell();
		const std::string facing = characters_.at(player).direction;
		const CharacterManager::Actor* keeper = nullptr;
		for (const auto& actor : characters_.actors())
			if (actor.instanceId == keeperId) keeper = &actor;
		if (!keeper || keeper->dialogueSetId != setId) return false;
		const int keeperInstance = keeper->instance;
		// This runs before any NPC has been advanced, so the keeper is still on its placed cell.
		float seenX = 0.f;
		float seenY = 0.f;
		float along = 0.f;
		if (service_.slide(keeperInstance, seenX, seenY, along)) return false;
		const Cell keeperCell{ keeper->x, keeper->y };

		const Cell around[] = { { 0, -1 }, { 0, 1 }, { -1, 0 }, { 1, 0 } };
		const char* names[] = { "up", "down", "left", "right" };
		int side = -1;
		for (int i = 0; i < 4 && side < 0; ++i)
			if (maps_.walkable(keeperCell + around[i])) side = i;
		if (side < 0) return false;
		const Cell beside = keeperCell + around[side];
		characters_.move(player, beside.x, beside.y);
		characters_.at(player).idle(names[side ^ 1]);
		const bool facingKeeper = service_.talkTarget() == keeperInstance;
		characters_.at(player).idle(names[side]);
		const bool facingAway = service_.talkTarget() == -1;
		characters_.move(player, home.x, home.y);
		characters_.at(player).idle(facing);
		if (!facingKeeper || !facingAway || service_.playerCell() != home) return false;

		if (!dialogues_.loaded(setId)) return false;
		const std::string speaker = "dialogue-self-test";
		const std::string first = dialogues_.talk(speaker, setId);
		const std::string second = dialogues_.talk(speaker, setId);
		const std::string third = dialogues_.talk(speaker, setId);
		if (first.empty() || second.empty() || third.empty() || first == second || second == third) return false;
		if (dialogues_.upcoming(speaker, setId) != "00001") return false;
		if (dialogues_.talk(speaker, setId) != first) return false;
		if (dialogues_.upcoming("someone-else", setId) != "00001") return false;

		const std::string label = "flow-test";
		const auto rejects = [&](const std::string& json, const std::string& field) {
			try
			{
				DialogueManager::checkFlow(json, label);
				return false;
			}
			catch (const std::exception& error)
			{
				const std::string text = error.what();
				return text.find(label) != std::string::npos && text.find(field) != std::string::npos;
			}
		};
		try
		{
			DialogueManager::checkFlow("{\"version\":1,\"start\":\"00001\",\"nodes\":{\"00001\":{\"file\":\"00001.txt\",\"next\":\"00001\"}}}", label);
		}
		catch (const std::exception&)
		{
			return false;
		}
		if (!rejects("{\"version\":2,\"start\":\"00001\",\"nodes\":{\"00001\":{\"file\":\"00001.txt\"}}}", "flow.version")) return false;
		if (!rejects("{\"version\":1,\"start\":\"00002\",\"nodes\":{\"00001\":{\"file\":\"00001.txt\"}}}", "is not in nodes")) return false;
		if (!rejects("{\"version\":1,\"start\":\"00001\",\"nodes\":{\"00001\":{\"file\":\"1.txt\"}}}", "5 digit")) return false;
		if (!rejects("{\"version\":1,\"start\":\"00001\",\"nodes\":{\"00001\":{\"file\":\"00001.txt\",\"next\":\"00009\"}}}", ".next")) return false;
		if (!rejects("{\"version\":1,\"start\":\"00001\",\"nodes\":{\"00001\":{\"file\":\"00001.txt\",\"choices\":[]}}}", "unknown key choices")) return false;
		return true;
	}

	bool Game::checkNpcMovement()
	{
		const Cell home = service_.playerCell();
		const int player = service_.player();
		const std::string playerDirection = characters_.at(player).direction;
		if (characters_.movement(characters_.actor(player).body.id) != nullptr) return false;
		const CharacterManager::Actor* found = nullptr;
		for (const auto& actor : characters_.actors())
		{
			if (actor.player) continue;
			const MovementDefinition* move = characters_.movement(actor.body.id);
			if (move && move->route.size() >= 2)
			{
				found = &actor;
				break;
			}
		}
		if (!found)
		{
			const CharacterManager::Actor* wanderer = nullptr;
			for (const auto& actor : characters_.actors())
			{
				if (actor.player) continue;
				const MovementDefinition* move = characters_.movement(actor.body.id);
				if (move && move->radius)
				{
					wanderer = &actor;
					break;
				}
			}
			if (!wanderer) return false;
			const int instance = wanderer->instance;
			const std::string instanceId = wanderer->instanceId;
			const std::string characterId = wanderer->body.id;
			const MovementDefinition definition = *characters_.movement(characterId);
			const float cross = 1.f / definition.speed;
			const float most = definition.wait.value_or(2.f);
			const float attempt = cross > most ? cross : most;
			CharacterService::NpcCourse course;
			if (!service_.npcCourse(instanceId, course) || course.finished || course.position != course.origin)
				return false;
			bool stepped = false;
			std::string facing;
			Cell steppedAt{};
			Cell leftAt{};
			for (int tries = 0; tries < 8 && !stepped; ++tries)
			{
				const int x = characters_.actor(instance).x;
				const int y = characters_.actor(instance).y;
				service_.advanceNpcs(attempt);
				const auto& actor = characters_.actor(instance);
				if (actor.x == x && actor.y == y)
				{
					if (actor.body.state != "idle") return false;
					continue;
				}
				if (std::abs(actor.x - x) + std::abs(actor.y - y) != 1 || actor.body.state != "walk") return false;
				facing = actor.body.direction;
				steppedAt = {actor.x, actor.y};
				leftAt = {x, y};
				stepped = true;
			}
			if (!stepped || service_.playerCell() != home) return false;
			if (!(cross > 0.f)) return false;
			service_.advanceNpcs(cross * 0.5f);
			if (characters_.actor(instance).body.state != "walk" || characters_.actor(instance).x != steppedAt.x) return false;
			float seenX = static_cast<float>(steppedAt.x);
			float seenY = static_cast<float>(steppedAt.y);
			float along = 0.f;
			if (!service_.slide(instanceId, seenX, seenY, along)) return false;
			const float midX = (leftAt.x + steppedAt.x) * 0.5f;
			const float midY = (leftAt.y + steppedAt.y) * 0.5f;
			const float gapX = seenX - midX;
			const float gapY = seenY - midY;
			if (gapX > 0.01f || gapX < -0.01f || gapY > 0.01f || gapY < -0.01f) return false;
			if (along < 0.49f || along > 0.51f) return false;
		}
		else
		{
			const int instance = found->instance;
			const std::string instanceId = found->instanceId;
			const std::string characterId = found->body.id;
			const MovementDefinition definition = *characters_.movement(characterId);
			const float cross = 1.f / definition.speed;
			const float least = definition.wait.value_or(0.5f);
			const float most = definition.wait.value_or(2.f);
			if (!(cross > 0.f)) return false;
			CharacterService::NpcCourse course;
			if (definition.route.size() < 4) return false;
			if (!service_.npcCourse(instanceId, course) || course.finished || course.routeIndex != 0 || course.position != course.origin)
				return false;
			const auto at = [&](std::size_t index) {
				const MovementStep step = definition.route[index];
				return Cell{course.origin.x + step.x, course.origin.y + step.y};
			};
			const MovementStep first = definition.route[1];
			const std::string facing = first.y < 0 ? "up" : first.y > 0 ? "down" : first.x < 0 ? "left" : "right";
			if (least > 0.f)
			{
				service_.advanceNpcs(least * 0.5f);
				if (!service_.npcCourse(instanceId, course) || course.routeIndex != 0 || characters_.actor(instance).x != at(0).x || characters_.actor(instance).y != at(0).y)
					return false;
			}
			if (service_.playerCell() != home) return false;
			service_.advanceNpcs(most > 0.f ? most : cross);
			if (!service_.npcCourse(instanceId, course) || course.routeIndex != 1 || characters_.actor(instance).x != at(1).x || characters_.actor(instance).y != at(1).y)
				return false;
			const auto& body = characters_.actor(instance).body;
			if (body.state != "walk" || body.direction != facing) return false;
			service_.advanceNpcs(cross * 0.5f);
			if (characters_.actor(instance).body.state != "walk" || characters_.actor(instance).x != at(1).x) return false;
			float seenX = static_cast<float>(at(1).x);
			float seenY = static_cast<float>(at(1).y);
			float along = 0.f;
			if (!service_.slide(instanceId, seenX, seenY, along)) return false;
			const float midX = (at(0).x + at(1).x) * 0.5f;
			const float midY = (at(0).y + at(1).y) * 0.5f;
			const float gapX = seenX - midX;
			const float gapY = seenY - midY;
			if (gapX > 0.01f || gapX < -0.01f || gapY > 0.01f || gapY < -0.01f) return false;
			if (along < 0.49f || along > 0.51f) return false;
			service_.advanceNpcs(cross * 0.5f);
			if (least > 0.f)
			{
				if (!service_.npcCourse(instanceId, course) || course.routeIndex != 1 || characters_.actor(instance).x != at(1).x)
					return false;
				if (characters_.actor(instance).body.state != "idle" || characters_.actor(instance).body.direction != facing) return false;
				service_.advanceNpcs(most);
			}
			if (!service_.npcCourse(instanceId, course) || course.routeIndex != 2 || characters_.actor(instance).x != at(2).x || characters_.actor(instance).y != at(2).y)
				return false;
			if (characters_.actor(instance).body.state != "walk") return false;

			if (!service_.standable(at(3), instance)) return false;
			characters_.move(player, at(3).x, at(3).y);
			if (service_.standable(at(3), instance)) return false;
			service_.advanceNpcs(cross);
			if (least > 0.f)
			{
				if (!service_.npcCourse(instanceId, course) || course.routeIndex != 2 || characters_.actor(instance).x != at(2).x)
					return false;
				if (characters_.actor(instance).body.state != "idle") return false;
				service_.advanceNpcs(most);
			}
			if (!service_.npcCourse(instanceId, course) || course.routeIndex != 2 || characters_.actor(instance).x != at(2).x)
				return false;
			if (characters_.actor(instance).body.state != "idle") return false;
			characters_.move(player, home.x, home.y);
			service_.advanceNpcs(most > 0.f ? most : cross);
			if (!service_.npcCourse(instanceId, course) || course.routeIndex != 3 || characters_.actor(instance).x != at(3).x || characters_.actor(instance).y != at(3).y)
				return false;

			bool wall = false;
			for (int y = 0; y < maps_.current().height && !wall; ++y)
				for (int x = 0; x < maps_.current().width && !wall; ++x)
				{
					if (maps_.walkable({x, y})) continue;
					if (service_.standable({x, y}, instance)) return false;
					wall = true;
				}
			if (!wall) return false;
			if (service_.standable({-1, 0}, instance) || service_.standable({maps_.current().width, 0}, instance)) return false;

			CharacterService::NpcCourse saved;
			if (!service_.npcCourse(instanceId, saved)) return false;
			const int mapX = maps_.currentMapX();
			const int mapY = maps_.currentMapY();
			maps_.setCurrentMap(mapX + 1, mapY);
			service_.enterMap();
			for (const auto& actor : characters_.actors())
				if (actor.instanceId == instanceId) return false;
			service_.advanceNpcs(cross + most + 1.f);
			maps_.setCurrentMap(mapX, mapY);
			service_.enterMap();
			CharacterService::NpcCourse returned;
			if (!service_.npcCourse(instanceId, returned) || returned.position != saved.position || returned.routeIndex != saved.routeIndex || returned.finished != saved.finished)
				return false;
			bool restored = false;
			for (const auto& actor : characters_.actors())
			{
				if (actor.instanceId != instanceId) continue;
				restored = actor.x == saved.position.x && actor.y == saved.position.y;
			}
			if (!restored) return false;

			bool loading = false;
			const int width = maps_.current().width;
			const int height = maps_.current().height;
			for (int y = 0; y < height && !loading; ++y)
			{
				if (!maps_.walkable({width - 1, y})) continue;
				characters_.move(player, width - 1, y);
				service_.movePlayer({1, 0});
				loading = maps_.loading();
			}
			for (int x = 0; x < width && !loading; ++x)
			{
				if (!maps_.walkable({x, height - 1})) continue;
				characters_.move(player, x, height - 1);
				service_.movePlayer({0, 1});
				loading = maps_.loading();
			}
			if (!loading) return false;
			CharacterService::NpcCourse frozen;
			if (!service_.npcCourse(instanceId, frozen)) return false;
			service_.advanceNpcs(cross + most + 1.f);
			CharacterService::NpcCourse during;
			if (!service_.npcCourse(instanceId, during) || during.position != frozen.position || during.routeIndex != frozen.routeIndex)
				return false;
			maps_.pollNeighbor();
			maps_.setCurrentMap(mapX, mapY);
			service_.enterMap();
			characters_.move(player, home.x, home.y);
			characters_.at(player).idle(playerDirection);
			if (service_.playerCell() != home || maps_.currentMapX() != mapX || maps_.currentMapY() != mapY) return false;
			if (!service_.npcCourse(instanceId, returned) || returned.position != frozen.position || returned.routeIndex != frozen.routeIndex)
				return false;
		}

		const std::string label = "movement-test";
		const std::string route = "\"route\":[{\"x\":0,\"y\":0},{\"x\":1,\"y\":0}]";
		auto rejects = [&](const std::string& json, const std::string& field) {
			try
			{
				characters_.checkMovement(json, label);
				return false;
			}
			catch (const std::exception& error)
			{
				const std::string text = error.what();
				return text.find(label) != std::string::npos && text.find(field) != std::string::npos;
			}
		};
		if (!rejects("{" + route + ",\"loop\":true}", "move.speed")) return false;
		if (!rejects("{\"speed\":0," + route + ",\"loop\":true}", "move.speed")) return false;
		if (!rejects("{\"speed\":-1," + route + ",\"loop\":true}", "move.speed")) return false;
		if (!rejects("{\"speed\":\"0.8\"," + route + ",\"loop\":true}", "move.speed")) return false;
		if (!rejects("{\"speed\":1,\"type\":\"route\"," + route + ",\"loop\":true}", "unknown key type")) return false;
		if (!rejects("{\"speed\":1,\"intervalMs\":100," + route + ",\"loop\":true}", "unknown key intervalMs")) return false;
		if (!rejects("{\"speed\":1,\"idleChance\":0.5," + route + ",\"loop\":true}", "unknown key idleChance")) return false;
		if (!rejects("{\"speed\":1,\"continuous\":true," + route + ",\"loop\":true}", "unknown key continuous")) return false;
		if (!rejects("{\"speed\":1," + route + ",\"loop\":true,\"extra\":1}", "unknown key extra")) return false;
		if (!rejects("{\"speed\":1," + route + ",\"radius\":1,\"loop\":true}", "both set")) return false;
		if (!rejects("{\"speed\":1}", "route or radius")) return false;
		if (!rejects("{\"speed\":1,\"route\":[{\"x\":1,\"y\":0},{\"x\":2,\"y\":0}],\"loop\":false}", "must be the origin")) return false;
		if (!rejects("{\"speed\":1,\"route\":[{\"x\":0,\"y\":0},{\"x\":2,\"y\":0}],\"loop\":false}", "not adjacent")) return false;
		if (!rejects("{\"speed\":1,\"route\":[{\"x\":0,\"y\":0},{\"x\":1,\"y\":0},{\"x\":2,\"y\":0}],\"loop\":true}", "not a loop")) return false;
		if (!rejects("{\"speed\":1,\"radius\":-1}", "move.radius")) return false;
		if (!rejects("{\"speed\":1,\"wait\":-1," + route + ",\"loop\":true}", "move.wait")) return false;
		if (!rejects("{\"speed\":1,\"wait\":\"1\"," + route + ",\"loop\":true}", "move.wait")) return false;
		try
		{
			characters_.checkMovement("{\"speed\":1,\"route\":[{\"x\":0,\"y\":0},{\"x\":1,\"y\":0},{\"x\":2,\"y\":0}],\"loop\":false}", label);
			characters_.checkMovement("{\"speed\":1,\"wait\":0," + route + ",\"loop\":true}", label);
			characters_.checkMovement("{\"speed\":1,\"wait\":0.5,\"radius\":1}", label);
			characters_.checkMovement("{\"speed\":1,\"radius\":0}", label);
		}
		catch (const std::exception&)
		{
			return false;
		}
		return service_.playerCell() == home;
	}

	bool Game::selfTest(const GameSettings& settings)
	{
		openChapter(settings);
		const Cell player = service_.playerCell();
		if (maps_.projectName() != settings.project) return false;
		if (!maps_.walkable(player)) return false;

		maps_.follow(player);
		if (static_cast<int>(maps_.view().tiles.size()) != maps_.viewRows()
			|| static_cast<int>(maps_.view().tiles.front().size()) != maps_.viewColumns())
			return false;
		const Cell shift = settings.viewShift;
		const auto origin = maps_.view().origin;
		maps_.follow(player + shift);
		if (maps_.view().origin != origin + shift) return false;
		const auto center = maps_.view().tiles[static_cast<std::size_t>(maps_.viewRows() / 2)][static_cast<std::size_t>(maps_.viewColumns() / 2)];
		if (center != maps_.tileAt(player.x + shift.x, player.y + shift.y)) return false;
		maps_.follow(player);

		if (!characters_.contains(settings.characterId)) return false;
		const auto& definition = characters_.character(settings.characterId);
		if (definition.id != settings.characterId || definition.name != characters_.name(settings.characterId)) return false;
		if (characters_.actor(service_.player()).body.id != settings.characterId) return false;
		const auto& animation = definition.animation(definition.defaultState, definition.defaultDirection);
		const auto size = spriteTexture(animation).getSize();
		const auto& sheet = characters_.config();
		if (size.x != static_cast<unsigned>(sheet.frameWidth * animation.frames) || size.y != static_cast<unsigned>(sheet.frameHeight))
			return false;
		if (!checkPlacements(settings) || !checkKeys() || !checkDialogue() || !checkNpcMovement()) return false;

		Animation sample;
		sample.frames = 4;
		sample.fps = 8.f;
		sample.loop = true;
		if (animationFrame(sample, 0.f) != 0 || animationFrame(sample, 0.125f) != 1 || animationFrame(sample, 0.5f) != 0)
			return false;
		sample.loop = false;
		if (animationFrame(sample, 0.5f) != 3) return false;
		sample.fps = 0.f;
		if (animationFrame(sample, 0.5f) != 0) return false;
		sample.fps = 8.f;
		sample.frames = 1;
		if (animationFrame(sample, 0.5f) != 0) return false;

		const int actorId = service_.player();
		const Cell start = service_.playerCell();
		const Cell steps[] = { { 0, -1 }, { 0, 1 }, { -1, 0 }, { 1, 0 } };
		const char* names[] = { "up", "down", "left", "right" };
		for (int i = 0; i < 4; ++i)
		{
			const auto& walk = definition.animation("walk", names[i]);
			const auto& idle = definition.animation("idle", names[i]);
			const float frameTime = 1.f / walk.fps;
			if (animationFrame(walk, frameTime) != 1 || animationFrame(walk, frameTime * static_cast<float>(walk.frames)) != 0)
				return false;
			if (animationFrame(idle, 1.f) != 0) return false;
			characters_.advance(0.4f);
			characters_.at(actorId).walk(names[i]);
			if (characters_.at(actorId).elapsed != 0.f) return false;
			characters_.advance(0.2f);
			characters_.at(actorId).walk(names[i]);
			if (characters_.at(actorId).state != "walk" || characters_.at(actorId).direction != names[i] || characters_.at(actorId).elapsed != 0.2f)
				return false;
			if (!maps_.walkable(start + steps[i])) continue;
			service_.movePlayer(steps[i]);
			if (characters_.at(actorId).state != "walk" || characters_.at(actorId).direction != names[i] || service_.playerCell() != start + steps[i])
				return false;
			service_.stopPlayer();
			if (characters_.at(actorId).state != "idle" || characters_.at(actorId).direction != names[i]) return false;
			service_.movePlayer({ -steps[i].x, -steps[i].y });
			service_.stopPlayer();
			if (service_.playerCell() != start) return false;
		}

		bool blocked = false;
		for (int y = 0; y < maps_.current().height && !blocked; ++y)
			for (int x = 0; x < maps_.current().width && !blocked; ++x)
			{
				if (!maps_.walkable({ x, y })) continue;
				for (int i = 0; i < 4; ++i)
				{
					const Cell next{ x + steps[i].x, y + steps[i].y };
					const bool inside = next.x >= 0 && next.y >= 0 && next.x < maps_.current().width && next.y < maps_.current().height;
					if (!inside || maps_.walkable(next)) continue;
					characters_.move(actorId, x, y);
					service_.movePlayer(steps[i]);
					const auto& blockedActor = characters_.actor(actorId);
					if (blockedActor.body.state != "idle" || blockedActor.body.direction != names[i] || blockedActor.x != x || blockedActor.y != y) return false;
					blocked = true;
					break;
				}
			}
		if (!blocked) return false;
		characters_.move(actorId, start.x, start.y);
		characters_.at(actorId).idle(definition.defaultDirection);
		if (!checkPlayerGlide(actorId, start)) return false;
		if (!checkRenderOrder(actorId, start)) return false;
		if (!checkTerrain(actorId, start)) return false;

		return maps_.currentChapter() == settings.chapter
			&& maps_.currentMapX() == settings.startMap.x
			&& maps_.currentMapY() == settings.startMap.y;
	}

	bool Game::checkTerrain(int actorId, Cell start)
	{
		struct Restore
		{
			Game* game;
			int mapX;
			int mapY;
			int actor;
			Cell cell;
			~Restore()
			{
				if (game->maps_.loading()) game->maps_.pollNeighbor();
				game->maps_.setCurrentMap(mapX, mapY);
				game->characters_.move(actor, cell.x, cell.y);
				game->characters_.at(actor).idle(game->characters_.character(game->characters_.actor(actor).body.id).defaultDirection);
				game->service_.stopPlayer();
			}
		} restore{ this, maps_.currentMapX(), maps_.currentMapY(), actorId, start };

		if (maps_.chapterMaps().empty() || maps_.placedSlopeCount() <= 0) return false;
		const auto& north = maps_.slope("00000001");
		const auto& south = maps_.slope("00000002");
		if (north.name.empty() || south.name.empty() || north.size != Cell{ 2, 3 } || south.size != Cell{ 2, 3 }) return false;
		if (north.lowerEdge != SlopeLowerEdge::Bottom || south.lowerEdge != SlopeLowerEdge::Top) return false;

		const std::string slopeLabel = "slope_info.json";
		const std::string slopeTiles = "[[\"00000008\",\"00000009\"],[\"00000010\",\"00000011\"],[\"00000012\",\"00000013\"]]";
		const std::string slope = std::string("{\"id\":\"00000001\",\"name\":\"north\",\"size\":{\"x\":2,\"y\":3},\"lowerEdge\":\"bottom\",\"tiles\":") + slopeTiles + "}";
		auto rejectsSlope = [&](const std::string& text, const std::string& field) {
			try
			{
				maps_.checkSlope(text, slopeLabel);
				return false;
			}
			catch (const std::exception& error)
			{
				const std::string message = error.what();
				return message.find(slopeLabel) != std::string::npos && message.find(field) != std::string::npos;
			}
		};
		auto rejectsSlopes = [&](const std::string& text, const std::string& field) {
			try
			{
				maps_.checkSlopes(text, slopeLabel);
				return false;
			}
			catch (const std::exception& error)
			{
				const std::string message = error.what();
				return message.find(slopeLabel) != std::string::npos && message.find(field) != std::string::npos;
			}
		};
		try { maps_.checkSlope(slope, slopeLabel); }
		catch (const std::exception&) { return false; }
		try { maps_.checkSlopes(std::string("{\"slopes\":[") + slope + "]}", slopeLabel); }
		catch (const std::exception&) { return false; }
		if (!rejectsSlopes(std::string("{\"slopes\":[") + slope + "," + slope + "]}", "repeats slope")) return false;
		if (!rejectsSlopes(std::string("{\"slopes\":[") + slope + "],\"extra\":1}", "unknown key extra")) return false;
		if (!rejectsSlope("{\"id\":\"00000001\",\"size\":{\"x\":2,\"y\":3},\"lowerEdge\":\"bottom\",\"tiles\":" + slopeTiles + "}", "needs name")) return false;
		if (!rejectsSlope("{\"id\":\"00000001\",\"name\":\"north\",\"size\":{\"x\":2,\"y\":2},\"lowerEdge\":\"bottom\",\"tiles\":" + slopeTiles + "}", "size must be 2x3")) return false;
		if (!rejectsSlope("{\"id\":\"00000001\",\"name\":\"north\",\"size\":{\"x\":2,\"y\":3},\"lowerEdge\":\"left\",\"tiles\":" + slopeTiles + "}", "lowerEdge")) return false;
		if (!rejectsSlope("{\"id\":\"00000001\",\"name\":\"north\",\"size\":{\"x\":2,\"y\":3},\"lowerEdge\":\"right\",\"tiles\":" + slopeTiles + "}", "lowerEdge")) return false;
		if (!rejectsSlope("{\"id\":\"00000001\",\"name\":\"north\",\"size\":{\"x\":2,\"y\":3},\"lowerEdge\":\"north\",\"tiles\":" + slopeTiles + "}", "lowerEdge")) return false;
		if (!rejectsSlope("{\"id\":\"00000001\",\"name\":\"north\",\"size\":{\"x\":2,\"y\":3},\"lowerEdge\":\"bottom\",\"elevationDelta\":1,\"tiles\":" + slopeTiles + "}", "unknown key elevationDelta")) return false;
		if (!rejectsSlope("{\"id\":\"00000001\",\"name\":\"north\",\"size\":{\"x\":2,\"y\":3},\"lowerEdge\":\"bottom\",\"tiles\":[[\"00000008\",\"00000009\"]]}", "rows")) return false;
		if (!rejectsSlope("{\"id\":\"00000001\",\"name\":\"north\",\"size\":{\"x\":2,\"y\":3},\"lowerEdge\":\"bottom\",\"tiles\":[[\"00000008\"],[\"00000010\"],[\"00000012\"]]}", "columns")) return false;
		if (!rejectsSlope("{\"id\":\"00000001\",\"name\":\"north\",\"size\":{\"x\":2,\"y\":3},\"lowerEdge\":\"bottom\",\"tiles\":[[\"00000999\",\"00000009\"],[\"00000010\",\"00000011\"],[\"00000012\",\"00000013\"]]}", "unknown tile")) return false;
		if (!rejectsSlope("{\"id\":\"00000001\",\"name\":\"north\",\"size\":{\"x\":2,\"y\":3},\"lowerEdge\":\"bottom\",\"tiles\":[[\"00000005\",\"00000009\"],[\"00000010\",\"00000011\"],[\"00000012\",\"00000013\"]]}", "cannot be entered")) return false;

		const MapBounds* fixtureMap = nullptr;
		const TerrainData* fixtureTerrain = nullptr;
		const SlopeInstance* fixtureSlope = nullptr;
		for (const auto& bounds : maps_.chapterMaps())
		{
			const auto* terrain = maps_.terrainAt(bounds.x, bounds.y);
			if (terrain != nullptr && !terrain->slopes.empty())
			{
				fixtureMap = &bounds;
				fixtureTerrain = terrain;
				fixtureSlope = &terrain->slopes.front();
				break;
			}
		}
		if (fixtureMap == nullptr || fixtureTerrain == nullptr || fixtureSlope == nullptr) return false;
		const auto& fixtureShape = maps_.slope(fixtureSlope->slopeId);
		auto mapExists = [&](int mapX, int mapY) {
			return std::any_of(maps_.chapterMaps().begin(), maps_.chapterMaps().end(), [&](const MapBounds& bounds) {
				return bounds.x == mapX && bounds.y == mapY;
			});
		};
		auto positionJson = [](Cell position) {
			return std::string("{\"x\":") + std::to_string(position.x) + ",\"y\":" + std::to_string(position.y) + "}";
		};
		auto slopeObjectJson = [&](const std::string& instanceId, const std::string& slopeId, Cell position, const std::string& extra = {}) {
			return std::string("{\"instanceId\":\"") + instanceId + "\",\"slopeId\":\"" + slopeId
				+ "\",\"position\":" + positionJson(position) + extra + "}";
		};
		auto placementDocument = [&](int mapX, int mapY, const std::string& slopes) {
			return std::string("{\"chapter") + std::to_string(maps_.currentChapter())
				+ "\":{\"maps\":[{\"map\":{\"x\":" + std::to_string(mapX) + ",\"y\":" + std::to_string(mapY)
				+ "},\"slopes\":[" + slopes + "]}]}}";
		};

		const std::string placementLabel = "slope_placements.json";
		auto rejectsPlacement = [&](const std::string& text, const std::string& field) {
			try
			{
				maps_.checkSlopePlacements(text, placementLabel);
				return false;
			}
			catch (const std::exception& error)
			{
				const std::string message = error.what();
				return message.find(placementLabel) != std::string::npos && message.find(field) != std::string::npos;
			}
		};
		const std::string slopeObject = slopeObjectJson("a", fixtureSlope->slopeId, fixtureSlope->position);
		const std::string validMap = placementDocument(fixtureMap->x, fixtureMap->y, slopeObject);
		try { maps_.checkSlopePlacements(validMap, placementLabel); }
		catch (const std::exception&) { return false; }
		if (!rejectsPlacement("{}", "chapter" + std::to_string(maps_.currentChapter()) + " is required")) return false;
		if (!rejectsPlacement(placementDocument(fixtureMap->x, fixtureMap->y, slopeObject + "," + slopeObject), "repeats instance")) return false;
		if (!rejectsPlacement(placementDocument(fixtureMap->x, fixtureMap->y,
			slopeObjectJson("a", "00000999", fixtureSlope->position)), "unknown slope")) return false;
		if (!rejectsPlacement(placementDocument(fixtureMap->x, fixtureMap->y,
			slopeObjectJson("a", fixtureSlope->slopeId, { fixtureMap->width, fixtureMap->height })), "outside the map")) return false;
		Cell missingMap{};
		while (mapExists(missingMap.x, missingMap.y)) ++missingMap.x;
		if (!rejectsPlacement(placementDocument(missingMap.x, missingMap.y, {}), "not in the chapter")) return false;
		if (!rejectsPlacement(placementDocument(fixtureMap->x, fixtureMap->y, slopeObject + ","
			+ slopeObjectJson("b", fixtureSlope->slopeId, fixtureSlope->position)), "overlaps")) return false;
		Cell touching = fixtureSlope->position + Cell{ fixtureShape.size.x, 0 };
		if (touching.x + fixtureShape.size.x > fixtureMap->width)
			touching = fixtureSlope->position - Cell{ fixtureShape.size.x, 0 };
		if (!rejectsPlacement(placementDocument(fixtureMap->x, fixtureMap->y, slopeObject + ","
			+ slopeObjectJson("b", fixtureSlope->slopeId, touching)), "touches")) return false;
		if (!rejectsPlacement(placementDocument(fixtureMap->x, fixtureMap->y,
			slopeObjectJson("a", fixtureSlope->slopeId, fixtureSlope->position, ",\"lowerElevation\":0")), "unknown key lowerElevation")) return false;
		Cell mismatchedTiles{};
		bool mismatchFound = false;
		maps_.setCurrentMap(fixtureMap->x, fixtureMap->y);
		for (int y = 0; y + fixtureShape.size.y <= fixtureMap->height && !mismatchFound; ++y)
			for (int x = 0; x + fixtureShape.size.x <= fixtureMap->width && !mismatchFound; ++x)
			{
				bool matches = true;
				for (int localY = 0; localY < fixtureShape.size.y && matches; ++localY)
					for (int localX = 0; localX < fixtureShape.size.x; ++localX)
						if (maps_.current().tiles[static_cast<std::size_t>(y + localY)][static_cast<std::size_t>(x + localX)]
							!= fixtureShape.tiles[static_cast<std::size_t>(localY)][static_cast<std::size_t>(localX)])
						{
							matches = false;
							break;
						}
				if (!matches)
				{
					mismatchedTiles = { x, y };
					mismatchFound = true;
				}
			}
		if (!mismatchFound || !rejectsPlacement(placementDocument(fixtureMap->x, fixtureMap->y,
			slopeObjectJson("bad-tiles", fixtureSlope->slopeId, mismatchedTiles)), "tiles do not match")) return false;

		constexpr Cell Up{ 0, -1 };
		constexpr Cell Down{ 0, 1 };
		constexpr Cell Left{ -1, 0 };
		constexpr Cell Right{ 1, 0 };
		constexpr std::array<Cell, 4> Steps{ Right, Left, Down, Up };
		auto walkSteps = [&](int mapX, int mapY, Cell from, Cell step, int count) {
			maps_.setCurrentMap(mapX, mapY);
			characters_.move(actorId, from.x, from.y);
			service_.stopPlayer();
			for (int i = 0; i < count; ++i)
			{
				const Cell before = service_.playerCell();
				if (!maps_.canStep(before, before + step)) return false;
				service_.movePlayer(step);
				if (service_.playerCell() != before + step) return false;
			}
			return true;
		};
		int testedSlopes = 0;
		bool testedSlopeSide = false;
		for (const auto& bounds : maps_.chapterMaps())
		{
			const auto* terrain = maps_.terrainAt(bounds.x, bounds.y);
			if (terrain == nullptr || terrain->width != bounds.width || terrain->height != bounds.height) return false;
			for (const auto& placed : terrain->slopes)
			{
				const auto& shape = maps_.slope(placed.slopeId);
				const Cell topInside = placed.position;
				const Cell topOutside = topInside + Up;
				const Cell bottomInside = placed.position + Cell{ 0, shape.size.y - 1 };
				const Cell bottomOutside = bottomInside + Down;

				const int passageSteps = shape.size.y + 1;
				if (!walkSteps(bounds.x, bounds.y, topOutside, Down, passageSteps)) return false;
				if (service_.playerCell() != bottomOutside) return false;
				if (!walkSteps(bounds.x, bounds.y, bottomOutside, Up, passageSteps)) return false;
				if (service_.playerCell() != topOutside) return false;

				if (shape.size.x > 1)
				{
					const Cell middleLeft = placed.position + Cell{ 0, shape.size.y / 2 };
					const Cell middleRight = middleLeft + Right;
					maps_.setCurrentMap(bounds.x, bounds.y);
					if (!maps_.canStep(middleLeft, middleRight)) return false;
					characters_.move(actorId, middleLeft.x, middleLeft.y);
					service_.stopPlayer();
					service_.movePlayer(Right);
					if (service_.playerCell() != middleRight || characters_.at(actorId).state != "walk") return false;
				}

				maps_.setCurrentMap(bounds.x, bounds.y);
				for (int localY = 0; localY < shape.size.y; ++localY)
					for (const Cell side : { Left, Right })
					{
						const int localX = side == Left ? 0 : shape.size.x - 1;
						const Cell inside = placed.position + Cell{ localX, localY };
						const Cell outside = inside + side;
						if (outside.x < 0 || outside.y < 0 || outside.x >= bounds.width || outside.y >= bounds.height) continue;
						if (!maps_.walkable(inside) || !maps_.walkable(outside)) continue;
						if (!maps_.canStep(inside, outside) || !maps_.canStep(outside, inside)) return false;
						characters_.move(actorId, inside.x, inside.y);
						service_.stopPlayer();
						service_.movePlayer(side);
						if (service_.playerCell() != outside || characters_.at(actorId).state != "walk") return false;
						service_.stopPlayer();
						service_.movePlayer({ -side.x, -side.y });
						if (service_.playerCell() != inside) return false;
						testedSlopeSide = true;
					}
				++testedSlopes;
			}
		}
		if (testedSlopes <= 0 || testedSlopes != maps_.placedSlopeCount() || !testedSlopeSide) return false;

		bool cliff = false;
		bool objectBlocked = false;
		bool walkableStep = false;
		for (const auto& bounds : maps_.chapterMaps())
		{
			maps_.setCurrentMap(bounds.x, bounds.y);
			for (int y = 0; y < maps_.current().height; ++y)
				for (int x = 0; x < maps_.current().width; ++x)
				{
					const Cell cell{ x, y };
					if (!maps_.walkable(cell)) continue;
					for (const Cell step : Steps)
					{
						const Cell next = cell + step;
						if (next.x < 0 || next.y < 0 || next.x >= maps_.current().width || next.y >= maps_.current().height) continue;
						const auto& tile = maps_.tileAt(next.x, next.y);
						if (tile.empty()) continue;
						if (!maps_.tile(tile).canEnter)
						{
							if (maps_.canStep(cell, next)) return false;
							cliff = true;
						}
						else if (!maps_.walkable(next))
						{
							if (maps_.canStep(cell, next)) return false;
							objectBlocked = true;
						}
						else if (maps_.canStep(cell, next))
							walkableStep = true;
					}
				}
		}
		if (!cliff || !objectBlocked || !walkableStep) return false;

		bool openedBoundary = false;
		bool blockedBoundary = false;
		for (const auto& bounds : maps_.chapterMaps())
		{
			const int targetX = bounds.x + Right.x;
			if (!mapExists(targetX, bounds.y)) continue;
			for (int y = 0; y < bounds.height; ++y)
			{
				maps_.setCurrentMap(bounds.x, bounds.y);
				const bool opened = maps_.beginNeighbor({ bounds.width, y });
				if (!opened)
				{
					if (maps_.loading()) maps_.pollNeighbor();
					blockedBoundary = true;
					continue;
				}
				const auto arrived = maps_.pollNeighbor();
				if (!arrived || arrived->x != 0 || arrived->y != y
					|| maps_.currentMapX() != targetX || maps_.currentMapY() != bounds.y) return false;
				openedBoundary = true;
			}
		}
		if (!openedBoundary || !blockedBoundary || maps_.loading()) return false;
		return true;
	}

	bool Game::checkRenderOrder(int actorId, Cell start)
	{
		if (!maps_.tile("00000001").canEnter || !maps_.tile("00000002").canEnter) return false;
		if (maps_.tile("00000005").canEnter || maps_.tile("00000007").canEnter) return false;
		const std::string label = "maps/map_info.json";
		auto rejects = [&](const std::string& text, const std::string& field)
		{
			try
			{
				maps_.checkTile(text, label);
				return false;
			}
			catch (const std::exception& error)
			{
				const std::string message = error.what();
				return message.find(label) != std::string::npos && message.find(field) != std::string::npos;
			}
		};
		if (!rejects("{\"id\":\"00000001\",\"name\":\"grass\",\"image\":\"images/grass.png\",\"canEnter\":true,\"renderLayer\":\"ground\"}", "unknown key renderLayer"))
			return false;
		try
		{
			maps_.checkGroundTiles({ { "00000006" } }, "0_0.map");
			return false;
		}
		catch (const std::exception& error)
		{
			const std::string message = error.what();
			if (message.find("0_0.map") == std::string::npos || message.find("unknown tile") == std::string::npos || message.find("00000006") == std::string::npos)
				return false;
		}
		try
		{
			maps_.checkGroundTiles({ { "00000001", "00000002" }, { "00000005", "00000007" } }, "0_0.map");
		}
		catch (const std::exception&)
		{
			return false;
		}
		try
		{
			maps_.checkTile("{\"id\":\"00000001\",\"name\":\"grass\",\"image\":\"images/grass.png\",\"canEnter\":true}", label);
			maps_.checkTile("{\"id\":\"00000005\",\"name\":\"water\",\"image\":\"images/water.png\",\"canEnter\":false}", label);
		}
		catch (const std::exception&)
		{
			return false;
		}
		const std::string objectLabel = "object_info.json";
		auto rejectObject = [&](const std::string& text, const std::string& field)
		{
			try
			{
				objects_.checkObject(text, objectLabel);
				return false;
			}
			catch (const std::exception& error)
			{
				const std::string message = error.what();
				return message.find(objectLabel) != std::string::npos && message.find(field) != std::string::npos;
			}
		};
		const std::string sample = "{\"id\":\"00000099\",\"name\":\"box\",\"image\":\"images/objects/rock.png\",\"size\":{\"x\":1,\"y\":1},\"sortAnchor\":{\"x\":0.5,\"y\":1},\"collision\":[\"1\"]}";
		if (!rejectObject("{\"id\":\"00000099\",\"image\":\"images/objects/rock.png\",\"size\":{\"x\":1,\"y\":1},\"sortAnchor\":{\"x\":0.5,\"y\":1},\"collision\":[\"1\"]}", "needs name"))
			return false;
		if (!rejectObject(sample.substr(0, sample.size() - 1) + ",\"extra\":1}", "unknown key extra")) return false;
		if (!rejectObject("{\"id\":\"00000099\",\"name\":\"box\",\"image\":\"images/objects/rock.png\",\"size\":{\"x\":0,\"y\":1},\"sortAnchor\":{\"x\":0.5,\"y\":1},\"collision\":[\"1\"]}", "must be positive"))
			return false;
		if (!rejectObject("{\"id\":\"00000099\",\"name\":\"box\",\"image\":\"images/objects/rock.png\",\"size\":{\"x\":1,\"y\":1},\"sortAnchor\":{\"x\":\"left\",\"y\":1},\"collision\":[\"1\"]}", "must be a number"))
			return false;
		if (!rejectObject("{\"id\":\"00000099\",\"name\":\"box\",\"image\":\"images/objects/rock.png\",\"size\":{\"x\":1,\"y\":1},\"sortAnchor\":{\"x\":0.5,\"y\":1},\"collision\":[\"1\",\"1\"]}", "rows"))
			return false;
		if (!rejectObject("{\"id\":\"00000099\",\"name\":\"box\",\"image\":\"images/objects/rock.png\",\"size\":{\"x\":1,\"y\":1},\"sortAnchor\":{\"x\":0.5,\"y\":1},\"collision\":[\"11\"]}", "columns"))
			return false;
		if (!rejectObject("{\"id\":\"00000099\",\"name\":\"box\",\"image\":\"images/objects/rock.png\",\"size\":{\"x\":1,\"y\":1},\"sortAnchor\":{\"x\":0.5,\"y\":1},\"collision\":[\"2\"]}", "invalid cell"))
			return false;
		const std::string faded = "{\"id\":\"00000099\",\"name\":\"box\",\"image\":\"images/objects/rock.png\",\"size\":{\"x\":1,\"y\":1},\"sortAnchor\":{\"x\":0.5,\"y\":1},\"collision\":[\"1\"],\"occlusion\":{\"alpha\":160,\"fadeSpeed\":8,\"mask\":[\"1\"]}}";
		try
		{
			objects_.checkObject(faded, objectLabel);
		}
		catch (const std::exception&)
		{
			return false;
		}
		if (!rejectObject("{\"id\":\"00000099\",\"name\":\"box\",\"image\":\"images/objects/rock.png\",\"size\":{\"x\":1,\"y\":1},\"sortAnchor\":{\"x\":0.5,\"y\":1},\"collision\":[\"1\"],\"occlusion\":{\"alpha\":160,\"fadeSpeed\":8,\"mask\":[\"1\"],\"extra\":1}}", "unknown key extra"))
			return false;
		if (!rejectObject("{\"id\":\"00000099\",\"name\":\"box\",\"image\":\"images/objects/rock.png\",\"size\":{\"x\":1,\"y\":1},\"sortAnchor\":{\"x\":0.5,\"y\":1},\"collision\":[\"1\"],\"occlusion\":{\"fadeSpeed\":8,\"mask\":[\"1\"]}}", "occlusion alpha"))
			return false;
		if (!rejectObject("{\"id\":\"00000099\",\"name\":\"box\",\"image\":\"images/objects/rock.png\",\"size\":{\"x\":1,\"y\":1},\"sortAnchor\":{\"x\":0.5,\"y\":1},\"collision\":[\"1\"],\"occlusion\":{\"alpha\":160,\"mask\":[\"1\"]}}", "fadeSpeed"))
			return false;
		if (!rejectObject("{\"id\":\"00000099\",\"name\":\"box\",\"image\":\"images/objects/rock.png\",\"size\":{\"x\":1,\"y\":1},\"sortAnchor\":{\"x\":0.5,\"y\":1},\"collision\":[\"1\"],\"occlusion\":{\"alpha\":160,\"fadeSpeed\":8}}", "needs mask"))
			return false;
		if (!rejectObject("{\"id\":\"00000099\",\"name\":\"box\",\"image\":\"images/objects/rock.png\",\"size\":{\"x\":1,\"y\":1},\"sortAnchor\":{\"x\":0.5,\"y\":1},\"collision\":[\"1\"],\"occlusion\":{\"alpha\":\"160\",\"fadeSpeed\":8,\"mask\":[\"1\"]}}", "must be an integer"))
			return false;
		if (!rejectObject("{\"id\":\"00000099\",\"name\":\"box\",\"image\":\"images/objects/rock.png\",\"size\":{\"x\":1,\"y\":1},\"sortAnchor\":{\"x\":0.5,\"y\":1},\"collision\":[\"1\"],\"occlusion\":{\"alpha\":160.5,\"fadeSpeed\":8,\"mask\":[\"1\"]}}", "must be an integer"))
			return false;
		if (!rejectObject("{\"id\":\"00000099\",\"name\":\"box\",\"image\":\"images/objects/rock.png\",\"size\":{\"x\":1,\"y\":1},\"sortAnchor\":{\"x\":0.5,\"y\":1},\"collision\":[\"1\"],\"occlusion\":{\"alpha\":0,\"fadeSpeed\":8,\"mask\":[\"1\"]}}", "from 1 to 254"))
			return false;
		if (!rejectObject("{\"id\":\"00000099\",\"name\":\"box\",\"image\":\"images/objects/rock.png\",\"size\":{\"x\":1,\"y\":1},\"sortAnchor\":{\"x\":0.5,\"y\":1},\"collision\":[\"1\"],\"occlusion\":{\"alpha\":255,\"fadeSpeed\":8,\"mask\":[\"1\"]}}", "from 1 to 254"))
			return false;
		if (!rejectObject("{\"id\":\"00000099\",\"name\":\"box\",\"image\":\"images/objects/rock.png\",\"size\":{\"x\":1,\"y\":1},\"sortAnchor\":{\"x\":0.5,\"y\":1},\"collision\":[\"1\"],\"occlusion\":{\"alpha\":256,\"fadeSpeed\":8,\"mask\":[\"1\"]}}", "from 1 to 254"))
			return false;
		if (!rejectObject("{\"id\":\"00000099\",\"name\":\"box\",\"image\":\"images/objects/rock.png\",\"size\":{\"x\":1,\"y\":1},\"sortAnchor\":{\"x\":0.5,\"y\":1},\"collision\":[\"1\"],\"occlusion\":{\"alpha\":160,\"fadeSpeed\":0,\"mask\":[\"1\"]}}", "must be positive"))
			return false;
		if (!rejectObject("{\"id\":\"00000099\",\"name\":\"box\",\"image\":\"images/objects/rock.png\",\"size\":{\"x\":1,\"y\":1},\"sortAnchor\":{\"x\":0.5,\"y\":1},\"collision\":[\"1\"],\"occlusion\":{\"alpha\":160,\"fadeSpeed\":-1,\"mask\":[\"1\"]}}", "must be positive"))
			return false;
		if (!rejectObject("{\"id\":\"00000099\",\"name\":\"box\",\"image\":\"images/objects/rock.png\",\"size\":{\"x\":1,\"y\":1},\"sortAnchor\":{\"x\":0.5,\"y\":1},\"collision\":[\"1\"],\"occlusion\":{\"alpha\":160,\"fadeSpeed\":1e999,\"mask\":[\"1\"]}}", "number overflow"))
			return false;
		if (!rejectObject("{\"id\":\"00000099\",\"name\":\"box\",\"image\":\"images/objects/rock.png\",\"size\":{\"x\":1,\"y\":1},\"sortAnchor\":{\"x\":0.5,\"y\":1},\"collision\":[\"1\"],\"occlusion\":{\"alpha\":160,\"fadeSpeed\":NaN,\"mask\":[\"1\"]}}", "parse error"))
			return false;
		if (!rejectObject("{\"id\":\"00000099\",\"name\":\"box\",\"image\":\"images/objects/rock.png\",\"size\":{\"x\":1,\"y\":1},\"sortAnchor\":{\"x\":0.5,\"y\":1},\"collision\":[\"1\"],\"occlusion\":{\"alpha\":160,\"fadeSpeed\":8,\"mask\":[\"1\",\"1\"]}}", "rows"))
			return false;
		if (!rejectObject("{\"id\":\"00000099\",\"name\":\"box\",\"image\":\"images/objects/rock.png\",\"size\":{\"x\":1,\"y\":1},\"sortAnchor\":{\"x\":0.5,\"y\":1},\"collision\":[\"1\"],\"occlusion\":{\"alpha\":160,\"fadeSpeed\":8,\"mask\":[\"11\"]}}", "columns"))
			return false;
		if (!rejectObject("{\"id\":\"00000099\",\"name\":\"box\",\"image\":\"images/objects/rock.png\",\"size\":{\"x\":1,\"y\":1},\"sortAnchor\":{\"x\":0.5,\"y\":1},\"collision\":[\"1\"],\"occlusion\":{\"alpha\":160,\"fadeSpeed\":8,\"mask\":[\"2\"]}}", "invalid cell"))
			return false;
		if (!rejectObject("{\"id\":\"00000099\",\"name\":\"box\",\"image\":\"images/objects/rock.png\",\"size\":{\"x\":1,\"y\":1},\"sortAnchor\":{\"x\":0.5,\"y\":1},\"collision\":[\"1\"],\"occlusion\":{\"alpha\":160,\"fadeSpeed\":8,\"mask\":[\"0\"]}}", "no covered cell"))
			return false;
		try
		{
			objects_.checkObject(sample, objectLabel);
			objects_.checkImageSize("00000001", 48, 48, { 1, 1 }, 48.f);
		}
		catch (const std::exception&)
		{
			return false;
		}
		try
		{
			objects_.checkImageSize("00000006", 48, 48, { 6, 7 }, 48.f);
			return false;
		}
		catch (const std::exception& error)
		{
			const std::string message = error.what();
			if (message.find("00000006") == std::string::npos || message.find("expected") == std::string::npos) return false;
		}
		try
		{
			objects_.resolveImage("../maps/map_info.json");
			return false;
		}
		catch (const std::exception& error)
		{
			const std::string message = error.what();
			if (message.find("path must stay inside objects") == std::string::npos) return false;
		}
		try
		{
			objects_.resolveImage("images/rock.png");
		}
		catch (const std::exception&)
		{
			return false;
		}
		auto rejectObjects = [&](const std::string& text, const std::string& field)
		{
			try
			{
				objects_.checkObjects(text, objectLabel);
				return false;
			}
			catch (const std::exception& error)
			{
				const std::string message = error.what();
				return message.find(objectLabel) != std::string::npos && message.find(field) != std::string::npos;
			}
		};
		if (!rejectObjects("{\"objects\":[" + sample + "," + sample + "]}", "repeats object")) return false;
		if (!rejectObjects("{\"objects\":[" + sample + "],\"extra\":1}", "unknown key extra")) return false;
		const std::string placementLabel = "object_placements.json";
		auto rejectPlacement = [&](const std::string& text, int chapter, const std::string& field)
		{
			try
			{
				objects_.checkPlacements(text, placementLabel, chapter);
				return false;
			}
			catch (const std::exception& error)
			{
				const std::string message = error.what();
				return message.find(placementLabel) != std::string::npos && message.find(field) != std::string::npos;
			}
		};
		const std::string placed = "{\"chapter1\":{\"maps\":[{\"map\":{\"x\":0,\"y\":0},\"objects\":[{\"instanceId\":\"a\",\"objectId\":\"00000001\",\"position\":{\"x\":0,\"y\":0}}]}]}}";
		try
		{
			objects_.checkPlacements(placed, placementLabel, 1);
		}
		catch (const std::exception&)
		{
			return false;
		}
		if (!rejectPlacement("{\"chapter1\":{\"maps\":[]}}", 2, "missing chapter2")) return false;
		if (!rejectPlacement("{\"chapter1\":{\"maps\":[{\"map\":{\"x\":0,\"y\":0},\"objects\":[{\"instanceId\":\"a\",\"objectId\":\"00000001\",\"position\":{\"x\":0,\"y\":0}},{\"instanceId\":\"a\",\"objectId\":\"00000001\",\"position\":{\"x\":1,\"y\":0}}]}]}}", 1, "repeats instance"))
			return false;
		if (!rejectPlacement("{\"chapter1\":{\"maps\":[{\"map\":{\"x\":0,\"y\":0},\"objects\":[{\"instanceId\":\"a\",\"objectId\":\"00000999\",\"position\":{\"x\":0,\"y\":0}}]}]}}", 1, "unknown object"))
			return false;
		if (!rejectPlacement("{\"chapter1\":{\"maps\":[{\"map\":{\"x\":9,\"y\":9},\"objects\":[]}]}}", 1, "file not found")) return false;
		if (!rejectPlacement("{\"chapter1\":{\"maps\":[{\"map\":{\"x\":0,\"y\":0},\"objects\":[{\"instanceId\":\"a\",\"objectId\":\"00000001\",\"position\":{\"x\":40,\"y\":0}}]}]}}", 1, "outside map"))
			return false;
		if (maps_.walkable({ 37, 1 })) return false;
		const Cell ancient{ 17, 9 };
		int ancientCount = 0;
		const ObjectInstance* ancientInstance = nullptr;
		for (const auto& instance : objects_.objects(maps_.currentMapX(), maps_.currentMapY()))
		{
			if (instance.objectId != "00000006") continue;
			++ancientCount;
			ancientInstance = &instance;
		}
		if (ancientCount != 1 || ancientInstance == nullptr || ancientInstance->position != ancient) return false;
		for (int row = 0; row < 6; ++row)
			for (int column = 0; column < 6; ++column)
				if (!maps_.walkable({ ancient.x + column, ancient.y + row })) return false;
		for (int column = 0; column < 6; ++column)
			if (maps_.walkable({ ancient.x + column, ancient.y + 6 })) return false;
		if (!spansView(0, -6, 6, 7, 0, 0, 27, 15) || spansView(0, -7, 6, 7, 0, 0, 27, 15)) return false;
		const int savedMapX = maps_.currentMapX();
		const int savedMapY = maps_.currentMapY();
		maps_.setCurrentMap(3, 0);
		bool sawWater = false;
		for (int y = 0; y < maps_.current().height && !sawWater; ++y)
			for (int x = 0; x < maps_.current().width; ++x)
				if (maps_.tileAt(x, y) == "00000005")
				{
					if (maps_.walkable({ x, y })) return false;
					sawWater = true;
					break;
				}
		maps_.setCurrentMap(0, 1);
		const bool openedBlockedLanding = maps_.beginNeighbor({ 15, -1 });
		maps_.setCurrentMap(savedMapX, savedMapY);
		if (!sawWater || openedBlockedLanding) return false;

		const auto& sheet = characters_.config();
		const auto& body = characters_.actor(actorId).body;
		const float tile = maps_.config().tileSize;
		const float frameHeight = static_cast<float>(sheet.frameHeight);
		const float feet = frameHeight - body.anchor.y;
		if (!(feet > 0.f)) return false;
		const float above = actorSortY(4.f, tile, frameHeight, body.anchor.y);
		const float baseline = objectSortY(5, tile);
		const float below = actorSortY(6.f, tile, frameHeight, body.anchor.y);
		if (!(above < baseline && below > baseline)) return false;
		const auto& ancientInfo = objects_.object("00000006");
		if (!ancientInfo.occlusion || ancientInfo.occlusion->alpha != 160 || std::abs(ancientInfo.occlusion->fadeSpeed - 8.f) > 0.001f) return false;
		if (ancientInfo.occlusion->mask.size() != 7 || ancientInfo.occlusion->mask.front() != "111111" || ancientInfo.occlusion->mask.back() != "000000")
			return false;
		const auto& bigTree = objects_.object("00000004");
		if (!bigTree.occlusion || bigTree.occlusion->mask.size() != 2 || bigTree.occlusion->mask[0] != "11" || bigTree.occlusion->mask[1] != "00")
			return false;
		if (objects_.object("00000001").occlusion || objects_.object("00000002").occlusion || objects_.object("00000003").occlusion || objects_.object("00000005").occlusion)
			return false;
		const float frameWidth = static_cast<float>(sheet.frameWidth);
		auto covers = [&](const ObjectInfo& info, Cell position, float tileX, float tileY, float anchorX, float anchorY, bool isPlayer, bool sameMap)
		{
			return objectCoversPlayer(info, position, tileX, tileY, tile, frameWidth, frameHeight, anchorX, anchorY, isPlayer, sameMap);
		};
		if (nearestCell(3.49f) != 3 || nearestCell(3.5f) != 4 || nearestCell(3.49f) != nearestCell(3.49f)) return false;
		const float underX = static_cast<float>(ancient.x);
		const float underY = static_cast<float>(ancient.y);
		if (!covers(bigTree, Cell{ 0, 0 }, 0.f, 0.f, body.anchor.x, body.anchor.y, true, true)) return false;
		if (covers(bigTree, Cell{ 0, 0 }, 0.f, 1.f, body.anchor.x, body.anchor.y, true, true)) return false;
		if (!covers(ancientInfo, ancient, underX, underY, body.anchor.x, body.anchor.y, true, true)) return false;
		if (covers(ancientInfo, ancient, underX, static_cast<float>(ancient.y + 6), body.anchor.x, body.anchor.y, true, true)) return false;
		if (covers(ancientInfo, ancient, 0.f, 0.f, body.anchor.x, body.anchor.y, true, true)) return false;
		if (covers(ancientInfo, ancient, underX, underY, body.anchor.x, body.anchor.y, false, true)) return false;
		if (covers(ancientInfo, ancient, underX, underY, body.anchor.x, body.anchor.y, true, false)) return false;
		if (covers(ancientInfo, ancient, underX, underY, 100000.f, body.anchor.y, true, true)) return false;
		ObjectInfo behind = ancientInfo;
		behind.sortAnchor.y = 0.f;
		behind.occlusion = ancientInfo.occlusion;
		behind.size = { 1, 1 };
		behind.occlusion->mask = { "1" };
		if (covers(behind, Cell{ 0, 0 }, 0.f, 0.f, body.anchor.x, body.anchor.y, true, true)) return false;
		if (covers(objects_.object("00000002"), Cell{ 37, 1 }, 37.f, 1.f, body.anchor.x, body.anchor.y, true, true)) return false;
		std::unordered_map<std::string, ObjectRenderState> fades;
		fades["tree-a"].alpha = 255.f;
		fades["tree-b"].alpha = 255.f;
		fades["tree-a"].alpha = approachOcclusionAlpha(fades["tree-a"].alpha, 160.f, 8.f, 0.1f);
		if (!(fades["tree-a"].alpha < 255.f && fades["tree-a"].alpha > 160.f && fades["tree-b"].alpha == 255.f)) return false;
		const float restored = approachOcclusionAlpha(fades["tree-a"].alpha, 255.f, 8.f, 0.1f);
		if (!(restored > fades["tree-a"].alpha && restored <= 255.f)) return false;
		if (approachOcclusionAlpha(0.f, -40.f, 8.f, 5.f) != 0.f || approachOcclusionAlpha(255.f, 400.f, 8.f, 5.f) != 255.f) return false;
		auto runFade = [](float dt, int steps)
		{
			float alpha = 255.f;
			for (int i = 0; i < steps; ++i) alpha = approachOcclusionAlpha(alpha, 160.f, 8.f, dt);
			return alpha;
		};
		if (std::abs(runFade(1.f / 30.f, 8) - runFade(1.f / 60.f, 16)) > 0.01f) return false;
		fades["left-behind"].alpha = 80.f;
		int heldChapter = 1;
		int heldX = 0;
		int heldY = 0;
		if (!takeMapChange(heldChapter, heldX, heldY, 1, 1, 0, fades) || fades.contains("left-behind")) return false;
		if (takeMapChange(heldChapter, heldX, heldY, 1, 1, 0, fades)) return false;
		const float treeSort = placedObjectSortY(static_cast<float>(ancient.y), ancientInfo.sortAnchor.y, tile);
		const float behindTree = actorSortY(static_cast<float>(ancient.y), tile, frameHeight, body.anchor.y);
		const float inFrontOfTree = actorSortY(static_cast<float>(ancient.y) + ancientInfo.sortAnchor.y, tile, frameHeight, body.anchor.y);
		if (!(behindTree < treeSort && inFrontOfTree > treeSort)) return false;
		WorldDraw firstObject;
		firstObject.sortY = treeSort;
		firstObject.kind = 0;
		firstObject.tie = "a";
		WorldDraw secondObject = firstObject;
		secondObject.tie = "b";
		if (!earlier(firstObject, secondObject)) return false;
		if (std::abs(above - ((4.f + 0.5f) * tile + feet)) > 0.001f) return false;
		WorldDraw objectDraw;
		objectDraw.sortY = baseline;
		objectDraw.kind = 0;
		objectDraw.order = 3;
		WorldDraw actorDraw;
		actorDraw.sortY = baseline;
		actorDraw.kind = 1;
		actorDraw.order = 9;
		if (!earlier(objectDraw, actorDraw)) return false;
		WorldDraw firstActor = actorDraw;
		firstActor.order = 2;
		WorldDraw secondActor = actorDraw;
		secondActor.order = 9;
		if (!earlier(firstActor, secondActor) || earlier(secondActor, firstActor)) return false;

		Cell step{ 0, 1 };
		if (!service_.standable(start + step, actorId)) step = { 0, -1 };
		if (!service_.standable(start + step, actorId)) return false;
		service_.setPlayerSpeed(4.f);
		service_.advancePlayer(0.f, step);
		service_.advancePlayer(0.125f, {});
		float seenX = 0.f;
		float seenY = 0.f;
		float along = 0.f;
		const bool sliding = service_.slide(actorId, seenX, seenY, along);
		const float visual = actorSortY(seenY, tile, frameHeight, body.anchor.y);
		const float logical = actorSortY(static_cast<float>(service_.playerCell().y), tile, frameHeight, body.anchor.y);
		const bool sortedByVisual = sliding && std::abs(along - 0.5f) < 0.02f && std::abs(seenY - static_cast<float>(service_.playerCell().y)) > 0.2f
			&& std::abs(visual - logical) > 0.2f;
		service_.setPlayerSpeed(0.f);
		service_.stopPlayer();
		characters_.move(actorId, start.x, start.y);
		characters_.at(actorId).idle(characters_.at(actorId).defaultDirection);
		return sortedByVisual && service_.playerCell() == start;
	}

	bool Game::checkPlayerGlide(int actorId, Cell start)
	{
		const Cell steps[] = { { 0, -1 }, { 0, 1 }, { -1, 0 }, { 1, 0 } };
		const char* names[] = { "up", "down", "left", "right" };
		int forward = -1;
		for (int i = 0; i < 4; ++i)
		{
			if (service_.standable(start + steps[i], actorId) && service_.standable(start + steps[i] + steps[i], actorId))
			{
				forward = i;
				break;
			}
		}
		if (forward < 0) return false;
		const Cell step = steps[forward];
		const float tileTime = 0.25f;
		auto restore = [&]()
		{
			service_.setPlayerSpeed(0.f);
			service_.stopPlayer();
			characters_.move(actorId, start.x, start.y);
			service_.setPlayerSpeed(4.f);
		};
		service_.setPlayerSpeed(4.f);
		float seenX = 0.f;
		float seenY = 0.f;
		float along = 1.f;

		service_.advancePlayer(0.f, step);
		if (service_.playerCell() != start + step) return false;
		if (!service_.slide(actorId, seenX, seenY, along) || along > 0.001f) return false;
		if (std::abs(seenX - static_cast<float>(start.x)) > 0.001f || std::abs(seenY - static_cast<float>(start.y)) > 0.001f) return false;
		service_.advancePlayer(tileTime * 0.5f, {});
		if (service_.playerCell() != start + step || characters_.at(actorId).frame() != 0) return false;
		if (!service_.slide(actorId, seenX, seenY, along) || std::abs(along - 0.5f) > 0.02f) return false;
		if (std::abs(seenX - (static_cast<float>(start.x) + step.x * 0.5f)) > 0.02f) return false;
		if (std::abs(seenY - (static_cast<float>(start.y) + step.y * 0.5f)) > 0.02f) return false;
		service_.advancePlayer(tileTime * 0.5f, {});
		if (service_.slide(actorId, seenX, seenY, along)) return false;
		if (service_.playerCell() != start + step) return false;
		if (characters_.at(actorId).state != "idle" || characters_.at(actorId).direction != names[forward]) return false;
		restore();
		if (service_.playerCell() != start) return false;

		service_.advancePlayer(0.f, step);
		service_.advancePlayer(0.24f, {});
		if (!service_.slide(actorId, seenX, seenY, along) || along < 0.9f || along > 0.99f) return false;
		service_.advancePlayer(0.02f, {});
		if (service_.slide(actorId, seenX, seenY, along)) return false;
		if (service_.playerCell() != start + step || characters_.at(actorId).state != "idle") return false;
		restore();

		service_.advancePlayer(1.f, step);
		if (service_.playerCell() != start + step || service_.slide(actorId, seenX, seenY, along)) return false;
		restore();

		int turn = -1;
		for (int i = 0; i < 4; ++i)
		{
			if (i == forward) continue;
			if (service_.standable(start + step + steps[i], actorId))
			{
				turn = i;
				break;
			}
		}
		if (turn < 0) return false;
		service_.advancePlayer(0.f, step);
		service_.advancePlayer(0.05f, steps[turn]);
		service_.advancePlayer(tileTime, {});
		if (service_.playerCell() != start + step + steps[turn]) return false;
		if (!service_.slide(actorId, seenX, seenY, along) || along > 0.001f) return false;
		if (characters_.at(actorId).state != "walk" || characters_.at(actorId).direction != names[turn]) return false;
		restore();

		service_.advancePlayer(0.f, step);
		characters_.advance(0.2f);
		const float elapsed = characters_.at(actorId).elapsed;
		if (characters_.at(actorId).state != "walk" || elapsed != 0.2f) return false;
		service_.advancePlayer(tileTime, step);
		if (characters_.at(actorId).state != "walk" || characters_.at(actorId).elapsed != elapsed) return false;
		if (service_.playerCell() != start + step + step) return false;
		if (!service_.slide(actorId, seenX, seenY, along) || along > 0.001f) return false;
		restore();

		bool blocked = false;
		const auto& map = maps_.current();
		for (int y = 0; y < map.height && !blocked; ++y)
			for (int x = 0; x < map.width && !blocked; ++x)
				for (int i = 0; i < 4; ++i)
				{
					const Cell next{ x + steps[i].x, y + steps[i].y };
					const bool inside = next.x >= 0 && next.y >= 0 && next.x < map.width && next.y < map.height;
					if (!inside || maps_.walkable(next)) continue;
					characters_.move(actorId, x, y);
					service_.advancePlayer(0.f, steps[i]);
					const auto& body = characters_.at(actorId);
					if (body.state != "idle" || body.direction != names[i] || service_.playerCell() != Cell{ x, y }) return false;
					if (service_.slide(actorId, seenX, seenY, along)) return false;
					blocked = true;
					break;
				}
		if (!blocked) return false;

		const Vec2 still = camera_.viewOrigin(maps_, 20.f, 12.f);
		const Cell snapped = camera_.focus(maps_, { 20, 12 });
		if (std::abs(still.x - static_cast<float>(snapped.x - maps_.viewColumns() / 2)) > 0.001f) return false;
		if (std::abs(still.y - static_cast<float>(snapped.y - maps_.viewRows() / 2)) > 0.001f) return false;
		const Vec2 half = camera_.viewOrigin(maps_, 20.5f, 12.f);
		if (std::abs((half.x - still.x) - 0.5f) > 0.01f) return false;
		const Vec2 low = camera_.viewOrigin(maps_, -5.f, -5.f);
		const Vec2 high = camera_.viewOrigin(maps_, 1000.f, 1000.f);
		if (low.x < -0.001f || low.y < -0.001f) return false;
		if (high.x > map.width - maps_.viewColumns() + 0.001f || high.y > map.height - maps_.viewRows() + 0.001f) return false;

		service_.setPlayerSpeed(0.f);
		service_.stopPlayer();
		characters_.move(actorId, start.x, start.y);
		characters_.at(actorId).idle(characters_.at(actorId).defaultDirection);
		return service_.playerCell() == start;
	}

	int Game::play(const GameSettings& settings)
	{
		openChapter(settings);
		service_.setPlayerSpeed(settings.speed);
		maps_.follow(camera_.focus(maps_, service_.playerCell()));
		const auto& config = maps_.config();
		const auto width = static_cast<unsigned>(maps_.viewColumns() * config.tileSize + config.margin.x * 2);
		const auto height = static_cast<unsigned>(maps_.viewRows() * config.tileSize + config.margin.y * 2);
		const std::string title = config.windowTitle + " - " + maps_.projectName();
		Log::info("window " + std::to_string(width) + "x" + std::to_string(height) + " " + title);
		sf::RenderWindow window(sf::VideoMode({ width, height }), sf::String::fromUtf8(title.begin(), title.end()));
		window.setFramerateLimit(static_cast<unsigned>(config.framerate));
		loadDialogueFont();
		keys_.reset();
		closeDialogue();
		sf::Clock animation;
		while (window.isOpen())
		{
			keys_.beginFrame();
			while (const auto event = window.pollEvent())
			{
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
				else if (event->is<sf::Event::FocusLost>())
				{
					Log::info("focus lost");
					keys_.handle(*event);
					service_.clearPlayerInput();
				}
				else
				{
					keys_.handle(*event);
				}
			}
			if (keys_.pressed(KeyAction::Interact))
			{
				if (dialogueOpen_) closeDialogue();
				else if (!maps_.loading())
				{
					const int speaker = service_.talkTarget();
					if (speaker >= 0) openDialogue(speaker);
				}
			}
			if (auto arrived = maps_.pollNeighbor())
			{
				Log::info("neighbor landing " + std::to_string(arrived->x) + "," + std::to_string(arrived->y));
				service_.arrive(*arrived);
				maps_.follow(camera_.focus(maps_, service_.playerCell()));
			}
			window.clear(toSf(config.background));
			if (maps_.loading())
			{
				animation.restart();
				drawLoading(window);
			}
			else
			{
				float deltaSeconds = animation.restart().asSeconds();
				if (deltaSeconds > 0.05f) deltaSeconds = 0.05f;
				const bool talking = dialogueOpen_;
				const Cell desired = !talking && keys_.moving() ? directionStep(*keys_.moving()) : Cell{};
				service_.advancePlayer(deltaSeconds, desired);
				if (!talking) service_.advanceNpcs(deltaSeconds);
				characters_.advance(deltaSeconds);
				updateObjectFade(deltaSeconds);
				drawGame(window);
				drawDialogue(window);
			}
			window.display();
		}
		return 0;
	}

	int Game::run(const GameSettings& settings, bool selfTest)
	{
		try
		{
			if (selfTest)
			{
				const bool passed = this->selfTest(settings);
				if (passed) Log::info("self-test passed");
				else Log::error("self-test failed");
				return passed ? 0 : 1;
			}
			return play(settings);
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
