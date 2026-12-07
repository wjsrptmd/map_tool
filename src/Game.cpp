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
		// Avoid malgun.ttf (Regular): its ClearType-only TrueType hints collapse thin vertical vowel stems
		// to zero width under SFML's grayscale FreeType rasterizer.
		const std::filesystem::path candidates[] = {
			projectDirectory() / "fonts" / "dialogue.ttf",
			projectDirectory() / "fonts" / "dialogue.otf",
			std::filesystem::path("C:/Windows/Fonts/malgunbd.ttf"),
			std::filesystem::path("C:/Windows/Fonts/gulim.ttc") };
		for (const auto& file : candidates)
		{
			if (!std::filesystem::is_regular_file(file)) continue;
			if (!dialogueFont_.openFromFile(file)) continue;
			Log::info("dialogue font " + file.generic_string());
			return;
		}
		maptool::fail("no dialogue font found: put a Korean font at " + candidates[0].generic_string());
	}

	// Starts a conversation with the NPC and shows its first line.
	void Game::openDialogue(int speaker)
	{
		const auto& actor = characters_.actor(speaker);
		dialogueSpeaker_ = speaker;
		service_.faceTowardPlayer(speaker);
		Log::info("dialogue open " + actor.instanceId + " set " + actor.dialogueSetId);
		showDialogueLine();
	}

	// Shows the next line of the running conversation in the dialogue box.
	void Game::showDialogueLine()
	{
		const auto& actor = characters_.actor(dialogueSpeaker_);
		const auto line = dialogues_.next(actor.instanceId, actor.dialogueSetId);
		dialogueLastLine_ = line.last;
		dialogueLine_ = line.text;
		dialogueWrappedSize_ = 0;
		dialogueOpen_ = true;
		dialogueBobSeconds_ = 0.f;
	}

	void Game::closeDialogue()
	{
		if (!dialogueOpen_) return;
		dialogueOpen_ = false;
		dialogueSpeaker_ = -1;
		dialogueLine_.clear();
		dialogueWrapped_.clear();
		dialogueWrappedSize_ = 0;
		Log::info("dialogue close");
	}

	void Game::drawDialogue(sf::RenderTarget& out)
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
		// Next-line marker: a small down triangle that bobs up and down. The last line shows none.
		if (!dialogueLastLine_)
		{
			const float size = static_cast<float>(box.characterSize) * 0.6f;
			const float bob = std::sin(dialogueBobSeconds_ * 2.f * 3.14159265f) * 3.f;
			sf::ConvexShape arrow(3);
			arrow.setPoint(0, { 0.f, 0.f });
			arrow.setPoint(1, { size, 0.f });
			arrow.setPoint(2, { size * 0.5f, size * 0.7f });
			arrow.setFillColor(sf::Color(232, 216, 176));
			arrow.setPosition({ box.rect.position.x + box.rect.size.x - box.padding - size,
				box.rect.position.y + box.rect.size.y - box.padding * 0.5f - size * 0.7f - 6.f + bob });
			out.draw(arrow);
		}

		// Text is drawn in window pixels at its final size and on whole pixels.
		// Scaling it with the design view, or placing it between pixels, blurs thin strokes such as the vertical stroke of Korean vowels.
		const auto target = out.getSize();
		const auto fitted = fitViewport(target, design);
		const float scale = fitted.size.x * static_cast<float>(target.x) / design.x;
		const float originX = fitted.position.x * static_cast<float>(target.x);
		const float originY = fitted.position.y * static_cast<float>(target.y);
		out.setView(sf::View(sf::FloatRect({ 0.f, 0.f }, { static_cast<float>(target.x), static_cast<float>(target.y) })));
		const auto characterSize = static_cast<unsigned>(std::max(1.f, std::round(static_cast<float>(box.characterSize) * scale)));
		if (characterSize != dialogueWrappedSize_)
		{
			dialogueWrapped_ = wrapDialogue(dialogueFont_, characterSize, dialogueLine_, (box.rect.size.x - box.padding * 2.f) * scale);
			dialogueWrappedSize_ = characterSize;
		}
		sf::Text text(dialogueFont_, dialogueWrapped_, characterSize);
		text.setFillColor(sf::Color::White);
		text.setPosition({ std::round(originX + (box.rect.position.x + box.padding) * scale),
			std::round(originY + (box.rect.position.y + box.padding) * scale) });
		out.draw(text);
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
		keys_.load(KeyManager::defaultFile());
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
				if (dialogueOpen_)
				{
					if (dialogueLastLine_) closeDialogue();
					else showDialogueLine();
				}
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
				if (talking) dialogueBobSeconds_ += deltaSeconds;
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

	int Game::run(const GameSettings& settings)
	{
		try
		{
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
