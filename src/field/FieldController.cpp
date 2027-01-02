#include "FieldController.hpp"
#include "../render/ArtPalette.hpp"
#include "../model/Localization.hpp"
#include "../ui/FieldUiStyle.hpp"
#include "../model/MapFile.hpp"
#include "../render/FacingResolve.hpp"
#include "../render/CharacterFrame.hpp"
#include "../util/Log.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <filesystem>
#include <limits>
#include <queue>
#include <span>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace maptool
{
	FieldController::FieldController(
		MapManger& maps,
		ObjectManager& objects,
		CharacterManager& characters,
		CharacterService& service,
		DialogueManager& dialogues,
		Camera& camera,
		sf::Font& dialogueFont)
		: maps_(maps)
		, objects_(objects)
		, characters_(characters)
		, service_(service)
		, dialogues_(dialogues)
		, camera_(camera)
		, dialogueFont_(dialogueFont)
		, view_(FieldViewConfig{
			maps.config().viewColumns * maps.config().viewUnit() + maps.config().margin.x * 2.f,
			maps.config().viewRows * maps.config().viewUnit() + maps.config().margin.y * 2.f,
			maps.config().margin.x,
			maps.config().margin.y,
			0.f })
	{
	}

	void FieldController::onChapterOpened()
	{
		resetShot();
		atmosphereSeconds_ = 0.0;
		openings_.clear();
		objectRenderStates_.clear();
		shadows_.reset();
		focusOutlines_.clear();
		actorFocus_ = {};
		fadeChapter_ = -1;
		fadeMapX_ = -1;
		fadeMapY_ = -1;
		ignoreHeldMove_ = false;
		doorFadeOut_ = false;
		doorOpacity_ = 0.f;
	}

	// Compute once per backdrop. Padding should neither shrink the world nor cause camera movement.
	static IsoRect roomArtwork(const sf::Image& pixels, sf::Vector2f size)
	{
		const auto dims = pixels.getSize();
		const auto* rgba = pixels.getPixelsPtr();
		unsigned left = dims.x, top = dims.y, right = 0, bottom = 0;
		for (unsigned y = 0; y < dims.y; ++y)
			for (unsigned x = 0; x < dims.x; ++x)
			{
				if (!rgba[4 * (std::size_t(y) * dims.x + x) + 3]) continue;
				left = std::min(left, x);
				top = std::min(top, y);
				right = std::max(right, x + 1);
				bottom = y + 1;
			}
		if (!right) return { 0.f, 0.f, size.x, size.y };
		const float sx = size.x / dims.x, sy = size.y / dims.y;
		return { left * sx, top * sy, (right - left) * sx, (bottom - top) * sy };
	}

	IsoRect FieldController::Interior::cameraBounds() const
	{
		return { bounds.left + artwork.left, bounds.top + artwork.top, artwork.width, artwork.height };
	}

	bool FieldController::Interior::contains(IsoPoint point) const
	{
		const float x = point.x - bounds.left, y = point.y - bounds.top;
		return x >= 0.f && y >= 0.f && x < bounds.width && y < bounds.height
			&& pixels.getPixel({ static_cast<unsigned>(x * (pixels.getSize().x / bounds.width)),
				static_cast<unsigned>(y * (pixels.getSize().y / bounds.height)) }).a != 0;
	}

	void FieldController::setInterior(const std::string& backdrop)
	{
		if (backdrop.empty())
		{
			interior_.reset();
			return;
		}
		const auto& instances = objects_.objects(maps_.currentMapX(), maps_.currentMapY());
		const auto found = std::find_if(instances.begin(), instances.end(),
			[&](const auto& item) { return item.objectId == backdrop; });
		if (found == instances.end()) fail("missing room backdrop " + backdrop);
		const auto& info = objects_.object(backdrop);
		const auto& part = info.renderParts.front();
		const sf::Vector2f size{ static_cast<float>(info.imageWidth), static_cast<float>(info.imageHeight) };
		if (!interior_ || interior_->backdrop != backdrop)
		{
			auto pixels = objectTexture(part.image).copyToImage();
			// Keep the full image for pointer tests, including steps beyond the tile grid.
			interior_ = Interior{ backdrop, 0, {}, roomArtwork(pixels, size), std::move(pixels) };
		}
		const float x = found->position.x + info.sortAnchor.x;
		const float y = found->position.y + info.sortAnchor.y;
		const auto foot = view_.projection().project(x, y, maps_.current().surfaceHeight(x, y));
		interior_->backdropIndex = static_cast<int>(found - instances.begin());
		interior_->bounds = { foot.x - part.visualAnchor.pixelX, foot.y - part.visualAnchor.pixelY, size.x, size.y };
	}

	void FieldController::beginDoorFade()
	{
		clearPlayerInput();
		clearHover();
		doorFadeOut_ = true;
		doorOpacity_ = 0.f;
	}

	void FieldController::finishDoorFade()
	{
		doorFadeOut_ = false;
		ignoreHeldMove_ = true;
	}

	void FieldController::configureCameraZoom(const std::vector<float>& presets, float savedZoom)
	{
		if (presets.empty()) failArgument("camera zoom requires at least one preset");
		zoomPresets_ = presets;
		setCameraZoom(savedZoom);
	}

	void FieldController::setCameraZoom(float zoom)
	{
		// Old configs may contain intermediate values from continuous wheel zoom.
		const float nearest = std::ranges::min(zoomPresets_, {}, [zoom](float value) { return std::abs(value - zoom); });
		view_.setCameraZoom(nearest);
	}

	void FieldController::setOcclusionFade(std::uint8_t alpha, float fadeSpeed)
	{
		occlusionAlpha_ = alpha;
		occlusionFadeSpeed_ = fadeSpeed;
	}

	void FieldController::setDebugTools(bool enabled)
	{
		debugTools_ = enabled;
		if (!debugTools_) objectDebug_ = false;
	}

	void FieldController::adjustCameraZoomBySteps(int steps)
	{
		if (steps == 0) return;
		const auto current = std::ranges::find(zoomPresets_, cameraZoom()) - zoomPresets_.begin();
		const auto index = std::clamp<std::ptrdiff_t>(current + steps, 0, std::ssize(zoomPresets_) - 1);
		const float next = zoomPresets_[index];
		if (next == cameraZoom()) return;
		view_.setCameraZoom(next);
		Log::info("field cameraZoom " + std::to_string(next));
	}

	void FieldController::clearPlayerInput()
	{
		clearClickMove();
		service_.clearPlayerInput();
	}

	void FieldController::clearClickPath()
	{
		clickPath_.clear();
	}

	void FieldController::clearClickFollow()
	{
		clickFollow_.reset();
	}

	void FieldController::clearClickMove()
	{
		approaching_ = nullptr;
		clearClickPath();
		clearClickFollow();
	}

	void FieldController::clearHover()
	{
		pointer_.reset();
	}

	std::optional<CharacterService::FieldBattleContact> FieldController::pollBattleContact()
	{
		return service_.pollBattleContact();
	}

	void FieldController::defeatHostile(const std::string& instanceId)
	{
		service_.defeatHostile(instanceId);
	}

	void FieldController::grantContactGrace(const std::string& instanceId)
	{
		service_.grantContactGrace(instanceId);
	}

	void FieldController::grantContactGrace(const std::vector<std::string>& instanceIds)
	{
		service_.grantContactGrace(instanceIds);
	}


	const FieldController::TilePictures::Picture& FieldController::TilePictures::get(const MapManger& maps, const std::string& id) const
	{
		const auto found = loaded_.find(id);
		if (found != loaded_.end()) return found->second;
		const sf::Image pixels(maps.tile(id).image);
		Picture picture{ sf::Texture(pixels) };
		// A 2:1 diamond has two pixels in its top row. Measure any extra painted
		// margin there so a separately sorted tile doesn't erase its neighbor's shade.
		const auto size = pixels.getSize();
		if (size.x == size.y * 2)
		{
			const unsigned middle = size.x / 2;
			unsigned span = 1;
			while (span < middle / 4 && pixels.getPixel({ middle + span, 0 }).a >= 128
				&& pixels.getPixel({ middle - span - 1, 0 }).a >= 128) ++span;
			if (span < middle / 4) picture.coverage += float(span - 1) / middle;
		}
		return loaded_.try_emplace(id, std::move(picture)).first->second;
	}

	sf::Color FieldController::toSf(Color color)
	{
		return { color.r, color.g, color.b };
	}

	Cell FieldController::directionStep(KeyAction action)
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

	void FieldController::drawDiamondTile(sf::RenderTarget& out, const std::string& tileId, sf::Vector2f center) const
	{
		const auto& metrics = view_.projection().metrics();
		const sf::Vector2f tileScale = view_.tileDrawScale();
		if (tileId.empty())
		{
			sf::ConvexShape diamond(4);
			diamond.setPoint(0, { 0.f, -metrics.tileHeight * 0.5f });
			diamond.setPoint(1, { metrics.tileWidth * 0.5f, 0.f });
			diamond.setPoint(2, { 0.f, metrics.tileHeight * 0.5f });
			diamond.setPoint(3, { -metrics.tileWidth * 0.5f, 0.f });
			diamond.setPosition(center);
			diamond.setScale(tileScale);
			diamond.setFillColor(toSf(maps_.config().emptyTile));
			out.draw(diamond);
			return;
		}

		const auto& texture = pictures_.get(maps_, tileId).texture;
		const auto size = texture.getSize();
		const auto expectW = static_cast<unsigned>(std::lround(metrics.tileWidth));
		const auto expectH = static_cast<unsigned>(std::lround(metrics.tileHeight));
		const unsigned density = expectW ? size.x / expectW : 0;
		if (!density || size.x % expectW || size.y / density < expectH || size.y % density)
			maptool::fail("field iso tile " + tileId + " is " + std::to_string(size.x) + "x" + std::to_string(size.y)
				+ ", expected a positive integral multiple of " + std::to_string(expectW) + "x" + std::to_string(expectH) + " or taller"
				+ " (do not squash orthogonal tiles)");
		sf::Sprite sprite(texture);
		// Tall one-cell sprites (for example triangular-prism ramps) keep their
		// ground contact at the diamond's bottom point instead of being squashed.
		sprite.setOrigin({ size.x * 0.5f,
			static_cast<float>(size.y) - metrics.tileHeight * 0.5f * density });
		sprite.setScale(tileScale / static_cast<float>(density));
		sprite.setPosition(center);
		out.draw(sprite);
	}

	const ObjectShadows* FieldController::objectShadows()
	{
		auto settings = shadowSettings_;
		if (interior_) settings.cast = false;
		if (!settings.hasGroundShadows()) return nullptr;
		const int backdrop = interior_ ? interior_->backdropIndex : -1;
		if (!shadows_ || !shadows_->matches(maps_, settings, backdrop))
			shadows_.emplace(maps_, objects_, view_.projection(), settings, backdrop);
		return &*shadows_;
	}

	static void appendQuad(sf::VertexArray& batch, const sf::Vertex (&quad)[4])
	{
		for (int i : { 0, 1, 2, 2, 1, 3 }) batch.append(quad[i]);
	}

	// Two half-tiles meet at the actor's foot. Share their projected edges with
	// the shadow, mouse picking and hover passes, including the ends of a ramp.
	struct SlopeMesh
	{
		struct Point
		{
			sf::Vector2f offset;
			float height;
			sf::Vector2f projected;
		};
		std::array<Point, 6> points;

		SlopeMesh(const TileSlope& slope, const IsometricProjection& projection)
		{
			for (int i = 0; i < 6; ++i)
			{
				const float along = (i / 2 - 1) * .5f;
				const float across = i % 2 - .5f;
				const float height = (i < 2 ? slope.back : i >= 4 ? slope.front : 0) * .5f;
				const float x = slope.axis.x ? along : across;
				const float y = slope.axis.y ? along : across;
				const auto p = projection.project(x, y, height);
				points[i] = { {x, y}, height, {p.x, p.y} };
			}
		}

		// Distance to the outside of the tile in grid units. At a bend, a tip
		// of the adjoining incline can project onto the middle of this one.
		float inset(sf::Vector2f relative) const
		{
			for (int start : {0, 2})
			{
				const auto origin = points[start].projected;
				const auto u = points[start + 1].projected - origin;
				const auto v = points[start + 2].projected - origin;
				const auto r = relative - origin;
				const float a = r.cross(v) / u.cross(v);
				const float b = u.cross(r) / u.cross(v);
				if (a >= 0 && a <= 1 && b >= 0 && b <= 1)
					return std::min({a, 1.f - a, .5f * (start ? 1.f - b : b)});
			}
			return -1.f;
		}

		void draw(sf::RenderTarget& out, sf::Vector2f center, float zoom, sf::Color color,
			const sf::Texture* texture = nullptr, const ObjectShadows* shadows = nullptr,
			Cell cell = {}, float level = 0.f) const
		{
			sf::Vertex strip[6];
			for (int i = 0; i < 6; ++i)
			{
				const auto& p = points[i];
				const auto [x, y] = p.offset;
				auto& vertex = strip[i];
				vertex.position = center + p.projected * zoom;
				vertex.color = color;
				if (shadows)
					vertex.texCoords = shadows->sample(cell.x + x, cell.y + y, level + p.height);
				else if (texture)
				{
					// Sample just inside the opaque diamond, clear of its transparent rim.
					const auto size = texture->getSize();
					vertex.texCoords = { (.5f + (x - y) * .48f) * size.x, (.5f + (x + y) * .48f) * size.y };
				}
			}
			out.draw(strip, 6, sf::PrimitiveType::TriangleStrip, texture);
		}
	};

	sf::Vector2f FieldController::drawTerrainCell(sf::RenderTarget& out, Cell cell, const FieldCameraState& camera,
		sf::VertexArray* floorShading)
	{
		const auto& map = maps_.current();
		const auto& projection = view_.projection();
		const auto& metrics = projection.metrics();
		const int level = map.elevationAt(cell.x, cell.y);
		const auto center = view_.designFromWorld(projection.project(float(cell.x), float(cell.y), float(level)), camera);
		const float zoom = view_.worldDrawScale();
		const float halfW = metrics.tileWidth * 0.5f * zoom;
		const float halfH = metrics.tileHeight * 0.5f * zoom;
		// An elevated plateau need not expose its full altitude as a wall at the map border.
		const int leftDrop = level - (cell.y + 1 == map.height ? map.minElevation : map.elevationAt(cell.x, cell.y + 1));
		const int rightDrop = level - (cell.x + 1 == map.width ? map.minElevation : map.elevationAt(cell.x + 1, cell.y));
		if (leftDrop > 0 || rightDrop > 0)
		{
			const auto& style = maps_.config().cliff;
			if (!cliffStrip_)
				cliffStrip_.emplace(style.image);
			const auto size = cliffStrip_->getSize();
			const auto panels = size.y ? size.x / size.y : 0;
			if (!panels || size.x % size.y != 0) maptool::fail("cliff strip must contain square material samples");
			const sf::Vector2f front{center.x, center.y + halfH};
			const auto face = [&](sf::Vector2f a, sf::Vector2f b, int drop, int sample, sf::Color shade)
			{
				if (drop <= 0) return;
				const float u = float((sample % panels) * size.y);
				const float span = float(size.y);
				const sf::Vector2f down{0.f, drop * metrics.elevationStep * zoom};
				const sf::Vertex strip[] = {
					{a, shade, {u, 0.f}}, {b, shade, {u + span, 0.f}},
					{a + down, shade, {u, span}}, {b + down, shade, {u + span, span}}
				};
				sf::RenderStates states;
				states.texture = &*cliffStrip_;
				out.draw(strip, 4, sf::PrimitiveType::TriangleStrip, states);
			};
			face({center.x - halfW, center.y}, front, leftDrop, cell.x, toSf(style.leftTint));
			face(front, {center.x + halfW, center.y}, rightDrop, map.height - cell.y, toSf(style.rightTint));
		}
		drawDiamondTile(out, maps_.tileAt(cell.x, cell.y), {std::round(center.x), std::round(center.y)});
		if (map.maxElevation == 0) return center;

		// Overlapping floor sprites must all be in place before their shading.
		// Depth-sorted rises keep their shading at the same depth as their tile.
		const auto shade = [&](const sf::Vertex (&quad)[4]) {
			if (floorShading) appendQuad(*floorShading, quad);
			else out.draw(quad, 4, sf::PrimitiveType::TriangleStrip);
		};
		const sf::Vector2f back{center.x, center.y - halfH};
		const sf::Vector2f left{center.x - halfW, center.y};
		const sf::Vector2f right{center.x + halfW, center.y};
		if (level > map.minElevation)
		{
			const sf::Color light{249, 232, 142, static_cast<std::uint8_t>(std::min(36, 12 * (level - map.minElevation)))};
			const sf::Vertex turf[] = {{back, light}, {left, light}, {right, light}, {{center.x, center.y + halfH}, light}};
			shade(turf);
		}

		shadeBank(back, left, map.elevationAt(cell.x - 1, cell.y) - level, shadowSettings_, shade);
		shadeBank(back, right, map.elevationAt(cell.x, cell.y - 1) - level, shadowSettings_, shade);
		return center;
	}

	std::string FieldController::stairSound(Cell from, Cell to) const
	{
		if (!interior_ || from.x != to.x || std::abs(from.y - to.y) != 1) return {};
		for (const auto* event : floorFeatures_)
		{
			if (!event->stairs) continue;
			const auto top = event->point.tile;
			const auto& stairs = *event->stairs;
			// Arrival on the top tread already has its own transition sound.
			if (to.x == top.x && to.y > top.y && to.y <= stairs.base.y
				&& from.y >= top.y && from.y <= stairs.base.y) return stairs.stepSound;
		}
		return {};
	}

	IsoPoint FieldController::standingPoint(float x, float y) const
	{
		const float height = maps_.current().surfaceHeight(x, y);
		auto point = view_.projection().project(x, y, height);
		if (!interior_) return point;
		for (const auto* event : floorFeatures_)
		{
			const auto tile = event->point.tile;
			if (event->stairs)
			{
				const auto& stairs = *event->stairs;
				if (x == tile.x && y >= tile.y && y <= stairs.base.y)
				{
					const float t = (stairs.base.y - y) / float(stairs.base.y - tile.y);
					point.x += std::lerp(float(stairs.baseOffset.x), float(stairs.topOffset.x), t);
					point.y += std::lerp(float(stairs.baseOffset.y), float(stairs.topOffset.y), t);
					break;
				}
			}
			// Approach the painted threshold or first tread from any adjacent floor cell.
			if (!event->thresholdOffset && !event->stairs) continue;
			const Cell anchor = event->stairs ? event->stairs->base : tile;
			const Cell offset = event->stairs ? event->stairs->baseOffset : *event->thresholdOffset;
			const float weight = 1.f - std::abs(x - anchor.x) - std::abs(y - anchor.y);
			if (weight <= 0.f) continue;
			point.x += weight * offset.x;
			point.y += weight * offset.y;
			break;
		}
		return point;
	}

	FieldCameraState FieldController::currentCamera() const
	{
		if (shotCamera_) return *shotCamera_;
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
		if (interior_)
		{
			const auto focus = standingPoint(focusX, focusY);
			return view_.clampCamera({ focus.x, focus.y }, interior_->cameraBounds());
		}
		return camera_.viewCamera(view_, maps_, focusX, focusY, maps_.current().surfaceHeight(focusX, focusY));
	}

	const sf::Texture& FieldController::spriteTexture(const Animation& animation)
	{
		const auto key = animation.equipmentKey.empty() ? animation.image.generic_string() : animation.equipmentKey;
		const auto& layers = characters_.activeLayers(animation);
		if (const auto found = sprites_.find(key); found != sprites_.end())
		{
			if (found->second.layers == layers) return found->second.texture;
			if (actorFocus_.source == &found->second.texture) actorFocus_ = {};
		}
		sf::Texture texture(characterImage(animation.image, layers));
		const auto& sheet = characters_.config();
		texture.setSmooth(sheet.textureSmooth);
		const auto size = texture.getSize();
		Log::info("loaded sprite " + key + " " + std::to_string(size.x) + "x" + std::to_string(size.y));
		return sprites_.insert_or_assign(key, SpriteSheet{std::move(texture), layers}).first->second.texture;
	}

	namespace
	{
		sf::FloatRect playScissor(sf::FloatRect viewport, sf::Vector2f design, const FieldViewConfig& config)
		{
			const float left = viewport.position.x + (config.marginX / design.x) * viewport.size.x;
			const float top = viewport.position.y + (config.marginY / design.y) * viewport.size.y;
			const float right = viewport.position.x + ((design.x - config.marginX) / design.x) * viewport.size.x;
			const float bottom = viewport.position.y
				+ ((design.y - config.marginY - config.uiBottom) / design.y) * viewport.size.y;
			return { { left, top }, { std::max(0.f, right - left), std::max(0.f, bottom - top) } };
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
			float sortX = 0.f;
			int kind = 0;
			int order = 0;
			std::string id;
			int mapX = 0;
			int mapY = 0;
			float tileX = 0.f;
			float tileY = 0.f;
			int actorIndex = -1;
			int objectIndex = -1;
			int partIndex = 0;
		};

		std::string objectFadeKey(const std::string& instanceId, int partIndex)
		{
			return instanceId + "#" + std::to_string(partIndex);
		}

		bool earlier(const WorldDraw& left, const WorldDraw& right)
		{
			return earlierWorldDraw(
				{ left.sortY, left.sortX, left.kind, left.id, left.order },
				{ right.sortY, right.sortX, right.kind, right.id, right.order });
		}

		bool spansView(int left, int top, int width, int height, int viewX, int viewY, int viewWidth, int viewHeight)
		{
			const int right = left + width;
			const int bottom = top + height;
			return left < viewX + viewWidth && right > viewX && top < viewY + viewHeight && bottom > viewY;
		}
	}

	const Animation* FieldController::disguiseFor(const CharacterManager::Actor& actor) const
	{
		if (actor.player || revealedActor_ == actor.instanceId) return nullptr;
		for (const auto* e : markers_)
			if (e->disguise && e->actorInstanceId() == actor.instanceId) return &*e->disguise;
		return nullptr;
	}

	void FieldController::drawActor(sf::RenderTarget& out, const CharacterManager::Actor& actor, float tileX, float tileY,
		const FieldCameraState& camera, bool focused)
	{
		const auto* disguise = disguiseFor(actor);
		const auto& sheet = characters_.config();
		const auto& body = actor.body;
		const ResolvedFacing facing = resolveLogicalFacing(body.direction);
		const std::string& pose = body.state;
		if (!body.findAnimation(pose, facing.key))
			maptool::fail("character " + body.id + " missing diagonal pose " + pose + "/" + facing.key
				+ " (expected sprites/" + pose + "/{front,back}.png)");
		const auto& animation = disguise ? *disguise : body.animation(pose, facing.key);
		float along = 0.f;
		const bool sliding = actorSlide(actor.instance, tileX, tileY, along);
		const bool assisting = action_ && action_->helper == actor.instance;
		int frame = animationFrame(animation, body.elapsed);
		const bool bounding = sliding && action_ && action_->step.kind == StoryAction::Kind::Approach
			&& std::any_of(action_->incoming.begin(), action_->incoming.end(),
				[&](const auto& a) { return a.instance == actor.instance && along > 0.f && along < 1.f; });
		if (bounding && animation.frames > 0)
		{
			// Match the crouch of the idle cycle to push-off and landing.
			frame = (animation.frames / 2 + static_cast<int>(along * animation.frames)) % animation.frames;
		}
		else if (sliding && animation.frames > 0 &&
			((assisting && pose == "walk") || (!assisting && !actor.player && actor.body.movement)))
		{
			frame = static_cast<int>(along * static_cast<float>(animation.frames));
			if (frame >= animation.frames) frame = animation.frames - 1;
			if (frame < 0) frame = 0;
		}
		const IsoPoint foot = standingPoint(tileX, tileY);
		const sf::Vector2f screen = view_.designFromWorld(foot, camera);
		const float screenX = std::round(screen.x);
		const float screenY = std::round(screen.y);
		const float zoom = view_.worldDrawScale();
		const auto& texture = spriteTexture(animation);
		const CharacterFrame layout(sheet, animation, texture.getSize());
		sf::Sprite sprite(texture, layout.rect(frame));
		sprite.setOrigin(layout.origin(animation.anchorForFrame(frame, body.anchor)));
		sprite.setScale(layout.scale(!disguise && facing.mirrored, zoom));
		sprite.setPosition({ screenX, screenY });
		float lift = assisting ? action_->helperLift : 0.f;
		if (bounding || (action_ && action_->actor == actor.instance && action_->step.kind == StoryAction::Kind::Hop))
		{
			const float t = bounding ? along : action_->elapsed / action_->step.seconds;
			lift = 4.f * t * (1.f - t) * action_->step.height;
		}
		if (lift > 0.f) sprite.move({ 0.f, -std::round(lift * zoom) });
		if (dialogueEffect_ == "pickup" && actor.instanceId == dialogueActor_)
		{
			// Keep collision until the choice is committed, but lift the item off its tile immediately.
			const float t = dialogueBobSeconds_ / .36f;
			if (t >= 1.f) return;
			const auto player = service_.playerCell();
			const auto hand = view_.designFromWorld(standingPoint(float(player.x), float(player.y)), camera)
				- sf::Vector2f(0.f, 40.f * zoom);
			auto lifted = screen + (hand - screen) * (t * t);
			lifted.y -= 46.f * zoom * 4.f * t * (1.f - t);
			sprite.setPosition({ std::round(lifted.x), std::round(lifted.y) });
			sprite.setColor({ 255, 255, 255, static_cast<std::uint8_t>(255.f * std::min(1.f, 3.f * (1.f - t))) });
		}
		else if (shadowSettings_.blob && !disguise)
		{
			const float strength = std::clamp(1.f - lift / 100.f, .42f, 1.f);
			const float radius = blobShadowRadius(body.collisionRadius);
			drawBlobShadow(out, { screenX, screenY }, radius * zoom * std::sqrt(strength), strength);
		}
		out.draw(sprite);
		// Draw open eyes between blinks too, since the body sheet can include baked-in blinks.
		if (animation.blink) out.draw(layout.blinkSprite(sprite, *animation.blink, body.elapsed));
		if (focused)
		{
			if (actorFocus_.source != &texture)
				actorFocus_ = { &texture, texture.copyToImage(), {} };
			auto& frames = actorFocus_.frames;
			auto found = frames.find(frame);
			if (found == frames.end())
				found = frames.emplace(frame, makeFocusOutline(actorFocus_.pixels, sprite.getTextureRect(), layout.scaleFactor)).first;
			drawFocus(out, sprite, found->second);
		}

		const float alert = assisting ? action_->helperAlert : service_.alertMarkRemaining(actor.instanceId);
		if (alert > 0.f)
		{
			const unsigned size = 18;
			sf::Text bang(dialogueFont_, "!", size);
			bang.setFillColor(sf::Color(255, 220, 48));
			bang.setOutlineColor(sf::Color(20, 20, 20));
			bang.setOutlineThickness(2.f);
			const auto bounds = bang.getLocalBounds();
			const float pop = std::min(1.f, alert / 0.2f) * zoom * 2.f;
			const float bob = std::sin(alert * 10.f) * 6.f * zoom;
			bang.setScale({ pop, pop });
			bang.setPosition({
				std::round(screenX - (bounds.size.x * 0.5f + bounds.position.x) * pop),
				std::round(screenY - (body.anchor.y + 12.f + lift) * zoom - bob - (bounds.size.y + bounds.position.y) * pop)
			});
			out.draw(bang);
		}
	}

	const sf::Texture& FieldController::objectTexture(const std::filesystem::path& image)
	{
		const auto key = image.generic_string();
		if (const auto found = objectTextures_.find(key); found != objectTextures_.end()) return found->second;
		sf::Texture texture(image);
		texture.setSmooth(false);
		const auto size = texture.getSize();
		if (size.x == 0 || size.y == 0)
			maptool::fail(key + " is empty");
		Log::info("loaded object " + key + " " + std::to_string(size.x) + "x" + std::to_string(size.y));
		return objectTextures_.emplace(key, std::move(texture)).first->second;
	}

	// Only sample the displayed frame. Adjacent poses in the same sheet must not leak into the mask.
	FieldController::FocusOutline FieldController::makeFocusOutline(const sf::Image& pixels, sf::IntRect frame,
		int scale, const StoryEvent* event)
	{
		std::span<const Cell> path;
		if (event) path = event->focus->path;
		const auto size = frame.size;
		sf::Vector2i low{}, high = size;
		if (!path.empty())
		{
			low = size;
			high = {};
			for (const auto p : path)
			{
				if (p.x < 0 || p.y < 0 || p.x > size.x / scale || p.y > size.y / scale)
					fail("focus path outside object " + event->id);
				low.x = std::min(low.x, p.x * scale);
				low.y = std::min(low.y, p.y * scale);
				high.x = std::max(high.x, p.x * scale);
				high.y = std::max(high.y, p.y * scale);
			}
		}
		const int pad = 3 * scale;
		const int w = high.x - low.x + 2 * pad, h = high.y - low.y + 2 * pad;
		std::vector<std::uint8_t> mask(w * h);
		if (path.empty())
		{
			for (int y = 0; y < size.y; ++y)
				for (int x = 0; x < size.x; ++x)
				{
					const auto pixel = frame.position + sf::Vector2i(x, y);
					mask[(y + pad) * w + x + pad] = pixels.getPixel(sf::Vector2u(pixel)).a >= 128;
				}
		}
		else
		{
			// Even-odd scanline fill also works for concave objects such as the telescope.
			std::vector<int> edges;
			for (int y = pad; y < h - pad; ++y)
			{
				edges.clear();
				const float row = (y - pad + low.y + .5f) / scale;
				auto a = path.back();
				for (const auto b : path)
				{
					if ((a.y > row) != (b.y > row))
					{
						const float x = a.x + (row - a.y) * (b.x - a.x) / (b.y - a.y);
						edges.push_back(int(std::round(x * scale)) - low.x + pad);
					}
					a = b;
				}
				std::sort(edges.begin(), edges.end());
				for (std::size_t i = 1; i < edges.size(); i += 2)
					std::fill(mask.begin() + y * w + edges[i - 1], mask.begin() + y * w + edges[i], 1);
			}
		}

		// Leave the subject untouched and draw only on the outside of its silhouette.
		sf::Image border({ unsigned(w), unsigned(h) }, sf::Color::Transparent);
		for (int y = pad; y < h - pad; ++y)
			for (int x = pad; x < w - pad; ++x)
			{
				const int i = y * w + x;
				if (!mask[i] || (mask[i - 1] && mask[i + 1] && mask[i - w] && mask[i + w])) continue;
				for (int dy = -pad; dy <= pad; ++dy)
					for (int dx = -pad; dx <= pad; ++dx)
					{
						const int d = dx * dx + dy * dy;
						if (d > 5 * scale * scale || mask[i + dy * w + dx]) continue;
						border.setPixel({ unsigned(x + dx), unsigned(y + dy) }, sf::Color::White);
					}
			}
		return { sf::Texture(border), sf::Vector2f(float(low.x - pad), float(low.y - pad)) };
	}

	void FieldController::drawFocus(sf::RenderTarget& out, const sf::Sprite& sprite, const FocusOutline& border)
	{
		sf::Sprite outline(border.texture);
		outline.setOrigin(sprite.getOrigin() - border.offset);
		outline.setPosition(sprite.getPosition());
		outline.setScale(sprite.getScale());
		out.draw(outline);
	}

	bool FieldController::ensureOcclusionShader()
	{
		if (occlusionShader_) return true;
		if (occlusionShaderFailed_) return false;
		if (!sf::Shader::isAvailable())
		{
			occlusionShaderFailed_ = true;
			Log::warning("object occlusion shader is unavailable");
			return false;
		}
		// gl_TexCoord is normalized. The circle is measured in texture pixels around the body.
		const std::string_view source = R"glsl(
uniform sampler2D texture;
uniform vec2 textureSize;
uniform vec2 playerPixel;
uniform vec2 centerOffset;
uniform float radius;
uniform float edge;

void main()
{
    vec2 pixel = gl_TexCoord[0].xy * textureSize;
    vec4 tex = texture2D(texture, gl_TexCoord[0].xy);
    vec2 delta = pixel - (playerPixel + centerOffset);
    float cover = 1.0 - smoothstep(radius - edge, radius, length(delta));
    gl_FragColor = vec4(tex.rgb, tex.a * mix(1.0, gl_Color.a, cover));
}
)glsl";
		sf::Shader shader;
		if (!shader.loadFromMemory(source, sf::Shader::Type::Fragment))
		{
			occlusionShaderFailed_ = true;
			Log::warning("object occlusion shader failed to load");
			return false;
		}
		shader.setUniform("texture", sf::Shader::CurrentTexture);
		occlusionShader_ = std::move(shader);
		return true;
	}

	void FieldController::drawObject(sf::RenderTarget& out, const ObjectInstance& instance, const std::filesystem::path& image, const FieldCameraState& camera,
		std::uint8_t alpha, const std::optional<IsoPoint>& playerFoot, const StoryEvent* focus)
	{
		const auto& info = objects_.object(instance.objectId);
		// Every part is placed on the shared foot. Draw order uses that part's own sort point.
		const float footCellX = static_cast<float>(instance.position.x) + info.sortAnchor.x;
		const float footCellY = static_cast<float>(instance.position.y) + info.sortAnchor.y;
		const IsoPoint foot = view_.projection().project(footCellX, footCellY, maps_.current().surfaceHeight(footCellX, footCellY));
		const sf::Vector2f screen = view_.designFromWorld(foot, camera);
		const int frame = info.opening && image == info.openImage ? openingFrame(instance.instanceId) : -1;
		const sf::Texture& texture = objectTexture(frame >= 0 ? info.opening->sheet : image);
		sf::Sprite sprite(texture);
		if (frame >= 0)
		{
			const auto& sheet = *info.opening;
			const int width = static_cast<int>(texture.getSize().x) / sheet.columns;
			const int height = static_cast<int>(texture.getSize().y) / (sheet.frames / sheet.columns);
			sprite.setTextureRect({ { frame % sheet.columns * width, frame / sheet.columns * height }, { width, height } });
		}
		const float scale = static_cast<float>(maps_.objectScale());
		const float zoom = view_.worldDrawScale() / scale;
		sprite.setOrigin({ info.visualAnchor.pixelX * scale, info.visualAnchor.pixelY * scale });
		sprite.setScale({ zoom, zoom });
		sprite.setPosition({ std::round(screen.x), std::round(screen.y) });
		sprite.setColor(sf::Color(255, 255, 255, alpha));
		// Fade around the torso in world pixels.
		constexpr float circleRadius = 96.f;
		constexpr float circleEdge = 24.f;
		constexpr float circleCenterUp = 60.f;
		const bool localFade = alpha < 255 && playerFoot && ensureOcclusionShader();
		if (localFade)
		{
			const sf::Vector2f playerPixel{
				info.visualAnchor.pixelX + (playerFoot->x - foot.x),
				info.visualAnchor.pixelY + (playerFoot->y - foot.y)
			};
			sf::Shader& shader = *occlusionShader_;
			shader.setUniform("textureSize", sf::Vector2f(texture.getSize()) / scale);
			shader.setUniform("playerPixel", playerPixel);
			shader.setUniform("centerOffset", sf::Vector2f{ 0.f, -circleCenterUp });
			shader.setUniform("radius", circleRadius);
			shader.setUniform("edge", circleEdge);
			sf::RenderStates states;
			states.shader = &shader;
			out.draw(sprite, states);
		}
		else out.draw(sprite);
		if (focus)
		{
			auto found = focusOutlines_.find(focus->id);
			if (found == focusOutlines_.end())
			{
				const auto pixels = focus->focus->path.empty() ? texture.copyToImage() : sf::Image{};
				found = focusOutlines_.emplace(focus->id,
					makeFocusOutline(pixels, sprite.getTextureRect(), maps_.objectScale(), focus)).first;
			}
			drawFocus(out, sprite, found->second);
		}
	}

	void FieldController::drawObjectDebug(sf::RenderTarget& out, const FieldCameraState& camera) const
	{
		const auto design = view_.designSize();
		const auto& metrics = view_.projection().metrics();
		const float zoom = view_.worldDrawScale();
		const auto& instances = objects_.objects(maps_.currentMapX(), maps_.currentMapY());
		const auto cellCenter = [&](float cellX, float cellY)
		{
			const IsoPoint world = view_.projection().project(cellX, cellY, maps_.current().surfaceHeight(cellX, cellY));
			const sf::Vector2f screen = view_.designFromWorld(world, camera);
			return sf::Vector2f{ std::round(screen.x), std::round(screen.y) };
		};
		const auto diamond = [&](sf::Vector2f center, sf::Color fill, sf::Color outline, float thickness, float scale)
		{
			sf::ConvexShape shape(4);
			shape.setPoint(0, { 0.f, -metrics.tileHeight * 0.5f });
			shape.setPoint(1, { metrics.tileWidth * 0.5f, 0.f });
			shape.setPoint(2, { 0.f, metrics.tileHeight * 0.5f });
			shape.setPoint(3, { -metrics.tileWidth * 0.5f, 0.f });
			shape.setPosition(center);
			shape.setScale({ zoom * scale, zoom * scale });
			shape.setFillColor(fill);
			shape.setOutlineColor(outline);
			shape.setOutlineThickness(thickness * 2.f);
			out.draw(shape);
		};
		const auto dot = [&](float cellX, float cellY, sf::Color color, float radius)
		{
			sf::CircleShape mark(radius);
			mark.setOrigin({ radius, radius });
			mark.setPosition(cellCenter(cellX, cellY));
			mark.setScale({ zoom * 2.f, zoom * 2.f });
			mark.setFillColor(color);
			out.draw(mark);
		};

		for (const auto& instance : instances)
		{
			const auto& info = objects_.object(instance.objectId);
			const ObjectFront front = objectFrontSample(instance, info, view_.projection());
			const float footX = static_cast<float>(instance.position.x) + info.sortAnchor.x;
			const float footY = static_cast<float>(instance.position.y) + info.sortAnchor.y;
			const sf::Vector2f footScreen = cellCenter(footX, footY);
			if (footScreen.x < -design.x || footScreen.y < -design.y
				|| footScreen.x > design.x * 2.f || footScreen.y > design.y * 2.f)
				continue;

			for (int localY = 0; localY < info.size.y; ++localY)
			{
				for (int localX = 0; localX < info.size.x; ++localX)
				{
					const Cell world{ instance.position.x + localX, instance.position.y + localY };
					const sf::Vector2f at = cellCenter(static_cast<float>(world.x), static_cast<float>(world.y));
					const bool solid = info.collision[static_cast<std::size_t>(localY)][static_cast<std::size_t>(localX)] == '1';
					if (solid)
						diamond(at, sf::Color(220, 40, 40, 90), sf::Color(220, 40, 40, 210), 1.5f, 1.f);
					else
						diamond(at, sf::Color(0, 0, 0, 0), sf::Color(80, 220, 90, 170), 1.f, 1.f);
					diamond(at, sf::Color(0, 0, 0, 0), sf::Color(255, 255, 255, 220), 1.f, 1.f);
					if (front.fromCollision && front.cell == world)
						diamond(at, sf::Color(0, 0, 0, 0), sf::Color(255, 140, 0, 230), 2.5f, 1.f);
				}
			}
			dot(static_cast<float>(instance.position.x), static_cast<float>(instance.position.y), sf::Color::White, 3.f);
			dot(footX, footY, sf::Color(255, 220, 40), 4.f);
			if (front.fromCollision)
				dot(static_cast<float>(front.cell.x), static_cast<float>(front.cell.y), sf::Color(255, 140, 0), 3.5f);
			if (info.authoredParts)
			{
				const sf::Color partColors[] = {
					sf::Color(80, 210, 255),
					sf::Color(255, 90, 190),
					sf::Color(90, 230, 120),
					sf::Color(255, 160, 60)
				};
				for (int partIndex = 0; partIndex < static_cast<int>(info.renderParts.size()); ++partIndex)
				{
					const auto& part = info.renderParts[static_cast<std::size_t>(partIndex)];
					const float sortX = static_cast<float>(instance.position.x) + part.sortAnchor.x;
					const float sortY = static_cast<float>(instance.position.y) + part.sortAnchor.y;
					const sf::Color color = partColors[partIndex % 4];
					dot(sortX, sortY, color, 5.f);
					const sf::Vector2f at = cellCenter(sortX, sortY);
					sf::Text partLabel(dialogueFont_, instance.objectId + " " + part.name, 10);
					partLabel.setFillColor(color);
					partLabel.setOutlineColor(sf::Color(0, 0, 0, 220));
					partLabel.setOutlineThickness(1.f);
					partLabel.setScale({ zoom * 2.f, zoom * 2.f });
					partLabel.setPosition({
						std::round(at.x + 16.f * zoom),
						std::round(at.y + static_cast<float>(partIndex) * 24.f * zoom)
					});
					out.draw(partLabel);
				}
			}
			sf::Text label(dialogueFont_, instance.objectId + " " + instance.instanceId, 11);
			label.setFillColor(sf::Color(255, 255, 255, 230));
			label.setOutlineColor(sf::Color(0, 0, 0, 210));
			label.setOutlineThickness(1.f);
			label.setScale({ zoom * 2.f, zoom * 2.f });
			label.setPosition({ std::round(footScreen.x + 12.f * zoom), std::round(footScreen.y - 28.f * zoom) });
			out.draw(label);
		}
	}

	void FieldController::updateObjectFade(float deltaSeconds)
	{
		const int chapter = maps_.currentChapter();
		const int mapX = maps_.currentMapX();
		const int mapY = maps_.currentMapY();
		takeMapChange(fadeChapter_, fadeMapX_, fadeMapY_, chapter, mapX, mapY, objectRenderStates_);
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
		const float playerFootY = player
			? view_.projection().project(tileX, tileY, 0.f).y
			: 0.f;
		for (const auto& instance : objects_.objects(mapX, mapY))
		{
			const auto& info = objects_.object(instance.objectId);
			for (int partIndex = 0; partIndex < static_cast<int>(info.renderParts.size()); ++partIndex)
			{
				const auto& part = info.renderParts[static_cast<std::size_t>(partIndex)];
				if (part.ground || !part.isOcclusion) continue;
				const float partSortY = objectPartSortPoint(info, instance, partIndex, view_.projection()).y;
				const float objectLevel = maps_.current().surfaceHeight(instance.position.x + info.sortAnchor.x,
					instance.position.y + info.sortAnchor.y);
				const float relativeY = (objectLevel - maps_.current().surfaceHeight(tileX, tileY)) * view_.projection().metrics().elevationStep;
				const bool fade = player != nullptr && objectPartHidesPlayer(
					info, partIndex, instance.position, tileX, tileY, playerFootY, partSortY, view_.projection(), relativeY);
				auto& state = objectRenderStates_[objectFadeKey(instance.instanceId, partIndex)];
				const float target = fade ? static_cast<float>(occlusionAlpha_) : 255.f;
				state.alpha = approachOcclusionAlpha(state.alpha, target, occlusionFadeSpeed_, deltaSeconds);
			}
		}
	}

	void FieldController::drawWorld(sf::RenderTarget& out, const FieldCameraState& camera, const HoverTarget& hover, const FieldUiStyle& style)
	{
		ensureOcclusionShader();
		const sf::View previousView = out.getView();
		const auto design = view_.designSize();
		const auto target = out.getSize();
		sf::View view({ design.x * 0.5f, design.y * 0.5f }, design);
		const auto viewport = FieldViewTransform::fitViewport(target, design);
		view.setViewport(viewport);
		const auto scissor = playScissor(viewport, design, view_.config());
		if (scissor.size.x > 0.f && scissor.size.y > 0.f)
			view.setScissor(scissor);
		out.setView(view);

		const auto& map = maps_.current();
		const auto& actors = characters_.actors();
		std::vector<WorldDraw> items;
		items.reserve(static_cast<std::size_t>(map.width * map.height) + actors.size());

		const auto& mapObjects = objects_.objects(maps_.currentMapX(), maps_.currentMapY());
		const auto* shadows = objectShadows();
		const auto& metrics = view_.projection().metrics();
		const auto halfTile = sf::Vector2f{ metrics.tileWidth, metrics.tileHeight } * (.5f * view_.worldDrawScale());
		sf::VertexArray floorShading(sf::PrimitiveType::Triangles);
		sf::VertexArray groundShadows(sf::PrimitiveType::Triangles);
		const auto drawCell = [&](Cell cell, bool raisedEdge) {
			const auto center = interior_ ? view_.designFromWorld(view_.projection().project(float(cell.x),
				float(cell.y), float(map.elevationAt(cell.x, cell.y))), camera)
				: drawTerrainCell(out, cell, camera, raisedEdge ? nullptr : &floorShading);
			if (!shadows || center.x < -halfTile.x || center.x > design.x + halfTile.x
				|| center.y < -halfTile.y || center.y > design.y + halfTile.y) return;
			sf::Vertex surface[4];
			const float level = float(map.elevationAt(cell.x, cell.y));
			if (raisedEdge)
			{
				// A depth-sorted edge must match its own snapped, slightly overlapping tile.
				const auto half = sf::Vector2f{ metrics.tileWidth, metrics.tileHeight }.componentWiseMul(view_.tileDrawScale()) * .5f;
				const auto& id = maps_.tileAt(cell.x, cell.y);
				const float coverage = id.empty() ? 1.f : pictures_.get(maps_, id).coverage;
				shadows->tile(surface, cell.x, cell.y, level, { std::round(center.x), std::round(center.y) }, half, coverage);
				out.draw(surface, 4, sf::PrimitiveType::TriangleStrip, &shadows->texture());
				return;
			}
			shadows->tile(surface, cell.x, cell.y, level, center, halfTile);
			appendQuad(groundShadows, surface);
		};
		// Draw at the selected layer's depth so a passing character can cover the outline.
		const auto focusFor = [&](const ObjectInstance& instance, const ObjectRenderPart& part) -> const StoryEvent* {
			if (!hover.outline || !hover.outline->focus) return nullptr;
			if (hover.outline->chest && hover.outline->chest->instance != instance.instanceId) return nullptr;
			const auto& focus = *hover.outline->focus;
			return focus.object == instance.objectId && (focus.part.empty() || focus.part == part.name)
				? hover.outline : nullptr;
		};
		bool hoverOnFloor = hover.tile.has_value();
		std::vector<std::pair<Cell, TileSlope>> inclines;
		if (interior_)
		{
			sf::RectangleShape voidArea(design);
			voidArea.setFillColor({ 22, 15, 20 });
			out.draw(voidArea);
			const auto& room = mapObjects.at(interior_->backdropIndex);
			const auto& part = objects_.object(room.objectId).renderParts.front();
			drawObject(out, room, part.image, camera, 255, std::nullopt, focusFor(room, part));
			if (shadows)
				for (int y = 0; y < map.height; ++y)
					for (int x = 0; x < map.width; ++x) drawCell({ x, y }, false);
		}
		// Draw terraces from low to high so the overlap of a lower tile cannot
		// paint over the foot of the cliff where its shadow begins.
		std::vector<std::vector<Cell>> terraces(map.maxElevation);
		for (int mapY = 0; !interior_ && mapY < map.height; ++mapY)
		{
			for (int mapX = 0; mapX < map.width; ++mapX)
			{
				// Only a rise can cover something on lower ground behind it. Draw flat
				// terrace tops with the floor so they cannot cut through a multipart wall.
				const int level = map.elevationAt(mapX, mapY);
				if (const auto slope = map.slopeAt({mapX, mapY}))
					inclines.emplace_back(Cell{mapX, mapY}, *slope);
				else if (level > map.minElevation && (level > map.elevationAt(mapX - 1, mapY) || level > map.elevationAt(mapX, mapY - 1)))
				{
					WorldDraw tile;
					tile.kind = -1;
					tile.mapX = mapX;
					tile.mapY = mapY;
					const auto base = view_.projection().project(float(mapX), float(mapY));
					tile.sortX = base.x;
					tile.sortY = base.y - view_.projection().metrics().tileHeight * 0.25f;
					items.push_back(tile);
					if (hover.tile == Cell{ mapX, mapY }) hoverOnFloor = false;
					continue;
				}
				if (level == 0) drawCell({mapX, mapY}, false);
				else terraces[level - 1].push_back({mapX, mapY});
			}
		}
		for (const auto& terrace : terraces)
			for (Cell cell : terrace) drawCell(cell, false);
		if (floorShading.getVertexCount()) out.draw(floorShading);
		if (groundShadows.getVertexCount()) out.draw(groundShadows, &shadows->texture());

		// Cover the step face only where the pack marks a continuous ramp.
		for (const auto& [cell, slope] : inclines)
		{
			const auto& texture = pictures_.get(maps_, maps_.tileAt(cell.x, cell.y)).texture;
			const float level = float(map.elevationAt(cell.x, cell.y));
			const auto center = view_.designFromWorld(view_.projection().project(float(cell.x), float(cell.y), level), camera);
			const SlopeMesh mesh(slope, view_.projection());
			mesh.draw(out, center, view_.worldDrawScale(), sf::Color::White, &texture);
			const float rise = level - map.minElevation;
			if (rise > 0.f)
				mesh.draw(out, center, view_.worldDrawScale(), {249, 232, 142, static_cast<std::uint8_t>(std::min(36.f, 12.f * rise))});
			if (shadows)
				mesh.draw(out, center, view_.worldDrawScale(), sf::Color::White, &shadows->texture(), shadows, cell, level);
		}

		std::optional<IsoPoint> playerFoot;
		for (int index = 0; index < static_cast<int>(mapObjects.size()); ++index)
		{
			if (interior_ && interior_->backdropIndex == index) continue;
			const auto& instance = mapObjects[static_cast<std::size_t>(index)];
			const auto& info = objects_.object(instance.objectId);
			if (!info.groundImage.empty())
				drawObject(out, instance, info.groundImage, camera, 255, std::nullopt);
			const int partCount = static_cast<int>(info.renderParts.size());
			for (int partIndex = 0; partIndex < partCount; ++partIndex)
			{
				// A foot can overlap the deck before its interpolated depth reaches the first tile.
				const auto& part = info.renderParts[partIndex];
				if (part.ground)
				{
					drawObject(out, instance, part.image, camera, 255, std::nullopt, focusFor(instance, part));
					continue;
				}
				const IsoPoint sort = objectPartSortPoint(info, instance, partIndex, view_.projection());
				WorldDraw item;
				item.sortY = sort.y;
				item.sortX = sort.x;
				item.kind = 0;
				item.id = instance.instanceId;
				item.objectIndex = index;
				item.partIndex = partIndex;
				item.order = partIndex;
				items.push_back(item);
			}
		}
		// Raised indoor steps are painted by a floor object rather than a terrain tile.
		const bool raisedFloor = interior_ && hover.tile && map.elevationAt(hover.tile->x, hover.tile->y) > 0;
		if (hoverOnFloor && !raisedFloor) drawHoverTile(out, hover, style);
		for (int index = 0; index < static_cast<int>(actors.size()); ++index)
		{
			const auto& actor = actors[static_cast<std::size_t>(index)];
			if (actor.chapter != maps_.currentChapter() || actor.mapX != maps_.currentMapX() || actor.mapY != maps_.currentMapY())
				continue;
			if (!showFollowers_ && service_.isFollower(actor.instance)) continue;
			float tileX = static_cast<float>(actor.x);
			float tileY = static_cast<float>(actor.y);
			float along = 0.f;
			actorSlide(actor.instance, tileX, tileY, along);
			const IsoPoint foot = view_.projection().project(tileX, tileY, 0.f);
			if (actor.player)
				playerFoot = standingPoint(tileX, tileY);
			WorldDraw item;
			// A hint under furniture belongs on the floor until the speaker comes into view.
			item.sortY = disguiseFor(actor) ? std::numeric_limits<float>::lowest() : foot.y;
			item.sortX = foot.x;
			item.kind = 1;
			item.id = actor.instanceId;
			item.order = actor.instance;
			item.tileX = tileX;
			item.tileY = tileY;
			item.actorIndex = index;
			items.push_back(item);
		}
		std::stable_sort(items.begin(), items.end(), [](const WorldDraw& left, const WorldDraw& right) { return earlier(left, right); });
		for (const auto& item : items)
		{
			if (item.kind == -1)
			{
				const Cell cell{item.mapX, item.mapY};
				drawCell(cell, true);
				if (hover.tile == cell) drawHoverTile(out, hover, style);
				continue;
			}
			if (item.kind == 0)
			{
				const auto& instance = mapObjects[static_cast<std::size_t>(item.objectIndex)];
				std::uint8_t alpha = 255;
				const auto fade = objectRenderStates_.find(objectFadeKey(instance.instanceId, item.partIndex));
				if (fade != objectRenderStates_.end())
					alpha = static_cast<std::uint8_t>(std::lround(std::clamp(fade->second.alpha, 0.f, 255.f)));
				const auto& info = objects_.object(instance.objectId);
				const auto& part = info.renderParts.at(item.partIndex);
				const bool opened = !info.openImage.empty() && openedChests_.contains(instance.instanceId);
				drawObject(out, instance, opened ? info.openImage : part.image, camera, alpha, playerFoot, focusFor(instance, part));
				if (raisedFloor && item.partIndex == 0)
				{
					const auto local = *hover.tile - instance.position;
					const auto size = info.size;
					if (local.x >= 0 && local.y >= 0 && local.x < size.x && local.y < size.y)
						drawHoverTile(out, hover, style);
				}
				continue;
			}
			const auto& actor = actors[static_cast<std::size_t>(item.actorIndex)];
			drawActor(out, actor, item.tileX, item.tileY, camera, hover.actor == &actor);
		}
		if (sceneTint_.a && playerFoot)
		{
			const auto center = view_.designFromWorld(*playerFoot, camera);
			auto light = sceneTint_;
			light.a /= 4;
			sf::VertexArray shade(sf::PrimitiveType::TriangleFan, 34);
			sf::VertexArray border(sf::PrimitiveType::TriangleStrip, 66);
			shade[0] = { center, light };
			for (int i = 0; i <= 32; ++i)
			{
				const float angle = i * 6.2831853f / 32.f;
				const sf::Vector2f ray{ std::cos(angle), std::sin(angle) };
				shade[i + 1] = { center + ray * 640.f, sceneTint_ };
				border[2 * i] = shade[i + 1];
				border[2 * i + 1] = { center + ray * (design.x + design.y), sceneTint_ };
			}
			out.draw(border);
			out.draw(shade);
		}
		drawAtmosphere(out, camera, eventAtmosphere_ ? *eventAtmosphere_ : mapAtmosphere_);
		if (action_ && action_->step.kind == StoryAction::Kind::Light) drawStoryLight(out, camera);
		if (dialogueEffect_ == "threads" && !dialogueActor_.empty())
		{
			if (const auto* subject = characters_.findByInstanceId(dialogueActor_))
			{
				const float scale = view_.worldDrawScale();
				const auto center = view_.designFromWorld(standingPoint(float(subject->x), float(subject->y)), camera)
					- sf::Vector2f(0.f, 57.f * scale);
				const float reach = std::min(1.f, dialogueBobSeconds_ * 1.6f);
				sf::RectangleShape shade(design);
				shade.setFillColor({ 21, 12, 51, 154 });
				out.draw(shade);
				for (float side : { -1.f, 1.f })
				{
					const sf::Color core = side < 0 ? sf::Color(255, 232, 137) : sf::Color(21, 9, 36);
					const sf::Color glow = side < 0 ? sf::Color(255, 172, 46, 90) : sf::Color(174, 112, 213, 98);
					sf::VertexArray thread(sf::PrimitiveType::TriangleStrip, 130);
					for (float width : { 5.f, 1.5f })
					{
						for (int i = 0; i <= 64; ++i)
						{
							const float u = 1.f - reach * i / 64.f;
							const float curl = std::sin(12.f * u - dialogueBobSeconds_ * 4.f);
							const auto p = center + sf::Vector2f(225.f * u, u * (34.f + 14.f * curl)) * (side * scale);
							const sf::Vector2f dy{ 0.f, width * scale };
							const auto color = width > 2.f ? glow : core;
							thread[2 * i] = { p - dy, color };
							thread[2 * i + 1] = { p + dy, color };
						}
						out.draw(thread);
					}
				}
				if (reach == 1.f) drawUiStar(out, center, 10.f * scale, { 255, 242, 179 });
			}
		}
		if (playerFoot && (dialogueEffect_ == "stars" || dialogueEffect_ == "healing"))
		{
			const bool stars = dialogueEffect_ == "stars";
			const auto center = view_.designFromWorld(*playerFoot, camera)
				- sf::Vector2f(0.f, 48.f * view_.worldDrawScale());
			const auto color = stars ? sf::Color(255, 218, 99) : sf::Color(152, 255, 217);
			const float t = dialogueBobSeconds_;
			for (int i = 0; i < 6; ++i)
			{
				const float phase = t * 1.8f + i * 1.04719755f;
				const auto p = center + sf::Vector2f(std::cos(phase) * 50.f,
					stars ? std::sin(phase) * 26.f : 30.f - std::fmod(phase * 12.f, 76.f)) * view_.worldDrawScale();
				sf::CircleShape light(11.f, 12);
				light.setOrigin({ 11.f, 11.f });
				light.setPosition(p);
				light.setFillColor({ color.r, color.g, color.b, 46 });
				out.draw(light);
				drawUiStar(out, p, 5.f + 2.f * std::cos(phase * 2.f), color);
			}
		}
		if (objectDebug_) drawObjectDebug(out, camera);
		out.setView(previousView);
	}

	void FieldController::drawLoading(sf::RenderTarget& out, const FieldUiStyle& style) const
	{
		const auto& view = out.getView();
		const auto center = view.getCenter();
		const float span = view.getSize().x * 0.1f;
		const float radius = style.starRadius;
		for (float side : { -1.f, 1.f })
		{
			sf::RectangleShape line({ span, style.window.stroke });
			line.setOrigin(line.getSize() * 0.5f);
			line.setPosition(center + sf::Vector2f{ side * (span * 0.5f + radius), 0.f });
			line.setFillColor(style.rule);
			out.draw(line);
			if (style.gem.showAccent)
				drawUiGem(out, style.gem, center + sf::Vector2f{ side * (span + radius), 0.f }, style.cornerRadius, style.gem.accent);
		}
		drawUiStar(out, center, radius, style.window.trim);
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
		DialogueBox dialogueBox(const MapManger& maps, const FieldUiStyle::Dialogue& style)
		{
			const auto& config = maps.config();
			const float tile = config.viewUnit();
			const float viewW = static_cast<float>(maps.viewColumns()) * tile;
			const float viewH = static_cast<float>(maps.viewRows()) * tile;
			const float gap = std::min(tile * style.gapTiles, std::min(viewW, viewH) * 0.2f);
			DialogueBox box;
			box.padding = tile * style.paddingTiles;
			box.characterSize = static_cast<unsigned>(std::max(12.f, std::round(tile * style.textTiles)));
			const float height = std::min(tile * style.heightTiles, viewH - gap * 2.f);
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

	void FieldController::setDialogueSpeaker(const std::string& nameKey)
	{
		dialogueSpeakerKey_ = nameKey;
		const auto name = nameKey.empty() ? std::string{} : localizedText(nameKey);
		dialogueName_ = sf::String::fromUtf8(name.begin(), name.end());
	}

	// Starts a conversation with the NPC and shows its first line.
	void FieldController::openDialogue(int speaker)
	{
		option_ = -1;
		clearClickMove();
		service_.clearPlayerInput();
		const auto& actor = characters_.actor(speaker);
		dialogueSpeaker_ = speaker;
		dialogueActor_ = actor.instanceId;
		setDialogueSpeaker("character." + actor.body.id + ".name");
		service_.faceTowardPlayer(speaker);
		Log::info("dialogue open " + actor.instanceId + " set " + actor.dialogueSetId);
		showDialogueLine();
	}

	bool FieldController::onStairs(const StoryEvent& event, IsoPoint world) const
	{
		if (!event.stairs) return false;
		const Cell top = event.point.tile;
		const auto landing = standingPoint(float(top.x), float(top.y));
		return event.insideHitPolygon(world.x - landing.x, world.y - landing.y);
	}

	bool FieldController::insideRoom(IsoPoint world) const
	{
		// The top of an open flight can extend past the opaque backdrop.
		return interior_->contains(world) || std::any_of(floorFeatures_.begin(), floorFeatures_.end(),
			[&](const auto* event) { return onStairs(*event, world); });
	}

	std::optional<Cell> FieldController::designToCell(sf::Vector2f point, const FieldCameraState& camera) const
	{
		const IsoPoint world = view_.worldFromDesign(point, camera);
		const IsoPoint approx = view_.projection().unproject(world.x, world.y, 0.f);
		const auto& map = maps_.current();

		std::optional<Cell> best;
		float bestDepth = -std::numeric_limits<float>::infinity();
		const auto& projection = view_.projection();
		// Painted doorsteps and stair landings can extend beyond their grid cells.
		if (interior_)
		{
			for (const auto* event : floorFeatures_)
			{
				if (event->thresholdOffset)
				{
					const auto tile = event->point.tile;
					const auto offset = *event->thresholdOffset;
					const float x = world.x - offset.x, y = world.y - offset.y;
					if (projection.containsDiamond(x, y, float(tile.x), float(tile.y))) return tile;
					const auto base = projection.project(float(tile.x), float(tile.y));
					if (event->insideHitPolygon(x - base.x, y - base.y)) return tile;
					// The uncovered edge of the original diamond belongs to the neighboring floor.
					if (projection.containsDiamond(world, float(tile.x), float(tile.y)))
					{
						const auto floor = projection.unproject(x, y, 0.f);
						const Cell neighbor{int(std::round(floor.x)), int(std::round(floor.y))};
						if (!maps_.walkable(neighbor)) return std::nullopt;
						return neighbor;
					}
				}
				if (!onStairs(*event, world)) continue;
				const Cell top = event->point.tile;
				float closest = std::numeric_limits<float>::infinity();
				for (int y = top.y; y <= event->stairs->base.y; ++y)
				{
					const auto center = standingPoint(float(top.x), float(y));
					const float distance = std::abs(approx.y - projection.unproject(center.x, center.y, 0.f).y);
					if (distance >= closest) continue;
					closest = distance;
					best = Cell{top.x, y};
				}
				return best;
			}
		}
		const auto high = projection.unproject(world.x, world.y, float(map.maxElevation));
		const int firstX = std::max(0, int(std::ceil(approx.x - 0.5f)));
		const int firstY = std::max(0, int(std::ceil(approx.y - 0.5f)));
		const int lastX = std::min(map.width - 1, int(std::floor(high.x + 0.5f)));
		const int lastY = std::min(map.height - 1, int(std::floor(high.y + 0.5f)));
		float bestInset = -1.f;
		for (int y = firstY; y <= lastY; ++y)
		{
			for (int x = firstX; x <= lastX; ++x)
			{
				const Cell cell{x, y};
				if (const auto slope = map.slopeAt(cell))
				{
					const auto center = projection.project(float(x), float(y), float(map.elevationAt(x, y)));
					const auto inset = SlopeMesh(*slope, projection).inset({world.x - center.x, world.y - center.y});
					if (inset >= 0.f && inset >= bestInset)
					{
						best = cell;
						bestInset = inset;
					}
					continue;
				}
				if (bestInset >= 0.f) continue;
				const float depth = projection.project(float(x), float(y)).y;
				const float level = std::clamp((depth - world.y) / projection.metrics().elevationStep,
					0.f, float(map.elevationAt(x, y)));
				if (!projection.containsDiamond(world.x, world.y, float(x), float(y), level)) continue;
				// Outside the stair outline, its raised tiles must not steal clicks from the floor beside it.
				if (interior_ && level > 0.f && std::any_of(floorFeatures_.begin(), floorFeatures_.end(),
					[x, y](const auto* e) {
						return e->stairs && x == e->point.tile.x && y >= e->point.tile.y && y < e->stairs->base.y;
					})) continue;
				if (!best || depth >= bestDepth)
				{
					best = cell;
					bestDepth = depth;
				}
			}
		}
		return best;
	}

	std::deque<Cell> FieldController::findClickPath(Cell from, Cell to) const
	{
		return walkPath(from, to, service_.player());
	}

	std::deque<Cell> FieldController::walkPath(Cell from, Cell to, int instance) const
	{
		std::deque<Cell> empty;
		if (from == to) return empty;
		if (!service_.standable(to, instance)) return empty;

		const auto& map = maps_.current();
		const int width = map.width;
		const auto key = [width](Cell cell) { return cell.y * width + cell.x; };
		std::queue<Cell> frontier;
		std::unordered_map<int, Cell> cameFrom;
		frontier.push(from);
		cameFrom.emplace(key(from), from);

		constexpr Cell dirs[] = { {0, -1}, {0, 1}, {-1, 0}, {1, 0} };
		bool found = false;
		while (!frontier.empty())
		{
			const Cell current = frontier.front();
			frontier.pop();
			if (current == to)
			{
				found = true;
				break;
			}
			for (const Cell step : dirs)
			{
				const Cell next = current + step;
				if (cameFrom.contains(key(next))) continue;
				if (!maps_.canStep(current, next)) continue;
				if (!service_.standable(next, instance)) continue;
				cameFrom.emplace(key(next), current);
				frontier.push(next);
			}
		}
		if (!found) return empty;

		std::deque<Cell> path;
		for (Cell cursor = to; cursor != from; cursor = cameFrom.at(key(cursor)))
			path.push_front(cursor);
		return path;
	}

	Cell FieldController::clickPathStep() const
	{
		if (clickPath_.empty()) return {};
		const Cell here = service_.playerCell();
		const Cell next = clickPath_.front();
		const Cell step = next - here;
		if (std::abs(step.x) + std::abs(step.y) != 1) return {};
		return step;
	}

	bool FieldController::actorMouseInteractable(const CharacterManager::Actor& actor) noexcept
	{
		return !actor.player
			&& !CharacterService::isEnemy(actor)
			&& (!actor.dialogueSetId.empty() || !actor.interactionId.empty());
	}

	bool FieldController::actorMouseFollowable(const CharacterManager::Actor& actor) noexcept
	{
		if (actor.player) return false;
		if (CharacterService::isEnemy(actor)) return true;
		return actorMouseInteractable(actor);
	}

	static bool overActor(sf::Vector2f point, sf::Vector2f foot, float scale)
	{
		const auto delta = (point - foot) / scale;
		return std::abs(delta.x) <= 36.f && delta.y <= 0.f && delta.y >= -112.f;
	}

	const CharacterManager::Actor* FieldController::followableActorAt(sf::Vector2f point, std::optional<Cell> cell) const
	{
		const auto camera = currentCamera();
		const CharacterManager::Actor* onTile = nullptr;
		for (const auto& actor : characters_.actors())
		{
			if (!actorMouseFollowable(actor)) continue;
			if (actor.chapter != maps_.currentChapter() || actor.mapX != maps_.currentMapX() || actor.mapY != maps_.currentMapY())
				continue;
			if (cell == Cell{ actor.x, actor.y })
			{
				if (CharacterService::isEnemy(actor)) return &actor;
				onTile = &actor;
			}
			if (!actorMouseInteractable(actor)) continue;
			float x = float(actor.x), y = float(actor.y), along = 0.f;
			service_.slide(actor.instance, x, y, along);
			const auto foot = view_.designFromWorld(standingPoint(x, y), camera);
			if (overActor(point, foot, view_.worldDrawScale())) return &actor;
		}
		return onTile;
	}

	std::optional<Cell> FieldController::bestApproachCell(Cell from, Cell target) const
	{
		constexpr Cell dirs[] = { {0, -1}, {0, 1}, {-1, 0}, {1, 0} };
		std::optional<Cell> best;
		std::size_t bestCost = static_cast<std::size_t>(-1);
		for (const Cell step : dirs)
		{
			const Cell approach = target + step;
			if (approach == from) return from;
			if (!service_.standable(approach, service_.player())) continue;
			auto path = findClickPath(from, approach);
			if (path.empty()) continue;
			if (path.size() < bestCost)
			{
				bestCost = path.size();
				best = approach;
			}
		}
		return best;
	}

	void FieldController::refreshFollowPath()
	{
		if (!clickFollow_) return;
		const int instance = clickFollow_->actorInstance;
		bool found = false;
		Cell target{};
		for (const auto& actor : characters_.actors())
		{
			if (actor.instance != instance) continue;
			const bool stillValid = clickFollow_->enemy
				? CharacterService::isEnemy(actor)
				: actorMouseInteractable(actor);
			if (!stillValid
				|| actor.chapter != maps_.currentChapter()
				|| actor.mapX != maps_.currentMapX()
				|| actor.mapY != maps_.currentMapY())
			{
				Log::warning("click follow lost " + actor.instanceId);
				clearClickMove();
				return;
			}
			target = { actor.x, actor.y };
			found = true;
			break;
		}
		if (!found)
		{
			Log::warning("click follow target missing");
			clearClickMove();
			return;
		}

		const Cell here = service_.playerCell();
		const int distance = std::abs(here.x - target.x) + std::abs(here.y - target.y);
		if (distance <= 1)
		{
			clearClickPath();
			clickFollow_->lastTarget = target;
			return;
		}

		const bool targetMoved = target != clickFollow_->lastTarget;
		clickFollow_->lastTarget = target;
		const auto approach = bestApproachCell(here, target);
		if (!approach)
		{
			Log::warning("click follow unreachable " + std::to_string(target.x) + "," + std::to_string(target.y));
			clearClickMove();
			return;
		}
		if (*approach == here)
		{
			clearClickPath();
			return;
		}
		if (!targetMoved && !clickPath_.empty() && clickPath_.back() == *approach) return;
		clickPath_ = findClickPath(here, *approach);
		if (clickPath_.empty())
		{
			Log::warning("click follow path failed to " + std::to_string(approach->x) + "," + std::to_string(approach->y));
			clearClickMove();
		}
	}

	std::optional<Cell> FieldController::followBumpStep() const
	{
		if (!clickFollow_ || !clickFollow_->enemy || dialogueOpen_ || maps_.loading() || service_.playerGliding())
			return std::nullopt;
		const CharacterManager::Actor* target = nullptr;
		for (const auto& actor : characters_.actors())
		{
			if (actor.instance != clickFollow_->actorInstance) continue;
			target = &actor;
			break;
		}
		if (target == nullptr || !CharacterService::isEnemy(*target)) return std::nullopt;
		if (target->chapter != maps_.currentChapter()
			|| target->mapX != maps_.currentMapX()
			|| target->mapY != maps_.currentMapY())
			return std::nullopt;

		const Cell here = service_.playerCell();
		const Cell there = { target->x, target->y };
		if (std::abs(here.x - there.x) + std::abs(here.y - there.y) != 1) return std::nullopt;

		float x = 0.f;
		float y = 0.f;
		float along = 0.f;
		if (service_.slide(target->instance, x, y, along)) return std::nullopt;
		return there - here;
	}

	bool FieldController::tryStartFollowInteraction()
	{
		if (!clickFollow_ || clickFollow_->enemy || dialogueOpen_ || maps_.loading() || service_.playerGliding())
			return false;
		const int instance = clickFollow_->actorInstance;
		const CharacterManager::Actor* target = nullptr;
		for (const auto& actor : characters_.actors())
		{
			if (actor.instance != instance) continue;
			target = &actor;
			break;
		}
		if (target == nullptr || !actorMouseInteractable(*target))
		{
			clearClickMove();
			return false;
		}
		if (target->chapter != maps_.currentChapter()
			|| target->mapX != maps_.currentMapX()
			|| target->mapY != maps_.currentMapY())
		{
			clearClickMove();
			return false;
		}

		const Cell here = service_.playerCell();
		const Cell there = { target->x, target->y };
		if (std::abs(here.x - there.x) + std::abs(here.y - there.y) != 1) return false;

		float x = 0.f;
		float y = 0.f;
		float along = 0.f;
		if (service_.slide(target->instance, x, y, along)) return false;

		service_.facePlayerToward(there);
		if (target->dialogueSetId.empty())
		{
			Log::info("click interact reached " + target->instanceId + " with no dialogue");
			clearClickMove();
			return true;
		}
		Log::info("click interact " + target->instanceId);
		openDialogue(target->instance);
		return true;
	}

	void FieldController::onMousePress(sf::Mouse::Button button, sf::Vector2i pixel, sf::Vector2u windowSize)
	{
		if (button != sf::Mouse::Button::Left) return;
		if (maps_.loading() || transitioning() || blackoutLeft_ > 0.f || playingAction()) return;
		if (dialogueOpen_)
		{
			if (delivery_.reveal()) return;
			if (dialogueLastLine_ && option_ >= 0)
			{
				const auto point = view_.windowToDesign(pixel, windowSize);
				for (int i = 0; i < 2; ++i)
					if (point && optionRects_[i].contains(*point)) { option_ = i; advanceDialogue(); }
				return;
			}
			advanceDialogue();
			return;
		}
		pointer_ = view_.windowToDesign(pixel, windowSize);
		if (interior_ && pointer_ && !insideRoom(view_.worldFromDesign(*pointer_, currentCamera()))) return;
		const auto cell = pointer_ ? designToCell(*pointer_, currentCamera()) : std::nullopt;
		if (const auto* event = pointer_ ? storyAt(*pointer_, cell) : nullptr)
		{
			approachStory(*event);
			return;
		}
		approaching_ = nullptr;
		if (!pointer_) return;
		const auto* target = followableActorAt(*pointer_, cell);
		if (!target && !cell) return;

		service_.clearPlayerInput();
		if (target)
		{
			clearClickPath();
			clickFollow_ = ClickFollow{ target->instance, { target->x, target->y }, CharacterService::isEnemy(*target) };
			Log::info(std::string(clickFollow_->enemy ? "click follow enemy " : "click follow actor ")
				+ target->instanceId);
			if (!clickFollow_->enemy && tryStartFollowInteraction()) return;
			refreshFollowPath();
			return;
		}
		const Cell here = service_.playerCell();
		if (*cell == here)
		{
			clearClickMove();
			// We may already be on the landing tile after crossing in the other direction.
			if (const auto* exit = maps_.boundaryExit(here); exit && !service_.playerGliding())
			{
				service_.advancePlayer(0.f, exit->outward);
				return;
			}
			Log::info("click move cancel at " + std::to_string(cell->x) + "," + std::to_string(cell->y));
			return;
		}

		if (hoverInteractableObject(*cell))
		{
			// Interactable objects are not placed yet.
			clearClickMove();
			Log::warning("click interact object not implemented at "
				+ std::to_string(cell->x) + "," + std::to_string(cell->y));
			return;
		}

		clearClickFollow();
		auto path = findClickPath(here, *cell);
		if (path.empty())
		{
			// A story opponent can guard the only route to the clicked tile.
			// Walk up to it only if the destination is reachable from its position.
			for (const auto* event : markers_)
			{
				if (!event->onEnter || event->battle.empty() || event->actor.empty()) continue;
				if (!findClickPath(storyTile(*event), *cell).empty() && approachStory(*event)) return;
			}
			clearClickPath();
			Log::warning("click move unreachable " + std::to_string(cell->x) + "," + std::to_string(cell->y));
			return;
		}
		clickPath_ = std::move(path);
		Log::info("click move to " + std::to_string(cell->x) + "," + std::to_string(cell->y)
			+ " steps " + std::to_string(clickPath_.size()));
	}

	void FieldController::onMouseMove(sf::Vector2i pixel, sf::Vector2u windowSize)
	{
		if (dialogueOpen_ || maps_.loading() || transitioning())
		{
			clearHover();
			return;
		}
		pointer_ = view_.windowToDesign(pixel, windowSize);
	}

	bool FieldController::onMouseWheel(float delta)
	{
		if (maps_.loading() || delta == 0.f) return false;
		const float before = cameraZoom();
		adjustCameraZoomBySteps(delta > 0.f ? 1 : -1);
		return cameraZoom() != before;
	}

	bool FieldController::hoverInteractableObject(Cell cell) const
	{
		// Pickups / usable objects are not placed yet. When they exist, mark cells they cover here.
		(void)cell;
		return false;
	}

	FieldController::HoverTarget FieldController::hoverTarget(const FieldCameraState& camera) const
	{
		if (!pointer_ || dialogueOpen_ || maps_.loading() || transitioning()) return {};
		if (interior_ && (!view_.playArea().contains(*pointer_)
			|| !insideRoom(view_.worldFromDesign(*pointer_, camera)))) return {};

		const auto cell = designToCell(*pointer_, camera);
		// Use the same target and priority as a click, including a moving speaker's visible position.
		if (const auto* event = storyAt(*pointer_, cell))
		{
			if (event->focus) return { .outline = event };
			if (const auto* actor = storyActor(*event)) return { .actor = actor };
			return { storyTile(*event), storyFoot(*event), HoverFocus::Interactable };
		}
		const auto* actor = followableActorAt(*pointer_, cell);
		if (actor && actorMouseInteractable(*actor)) return { .actor = actor };
		if (!cell) return {};
		const auto focus = actor ? HoverFocus::Enemy
			: hoverInteractableObject(*cell) ? HoverFocus::Interactable
			: maps_.walkable(*cell) ? HoverFocus::Walkable : HoverFocus::Blocked;
		if (interior_ && focus == HoverFocus::Blocked) return {};
		const auto world = standingPoint(float(cell->x), float(cell->y));
		return { cell, view_.designFromWorld(world, camera), focus };
	}

	void FieldController::drawHoverTile(sf::RenderTarget& out, const HoverTarget& hover, const FieldUiStyle& style) const
	{
		sf::Color fill;
		switch (hover.focus)
		{
		case HoverFocus::Enemy:
			fill = style.hover.enemy;
			break;
		case HoverFocus::Interactable:
			fill = style.hover.interactable;
			break;
		case HoverFocus::Walkable:
			fill = style.hover.walkable;
			break;
		case HoverFocus::Blocked:
			fill = style.hover.blocked;
			break;
		}

		const auto& metrics = view_.projection().metrics();
		const float zoom = view_.worldDrawScale();
		if (const auto slope = hover.tile ? maps_.current().slopeAt(*hover.tile) : std::nullopt)
		{
			SlopeMesh(*slope, view_.projection()).draw(out, {hover.center.x, hover.center.y}, zoom, fill);
			return;
		}
		sf::ConvexShape focus(4);
		focus.setPoint(0, { 0.f, -metrics.tileHeight * 0.5f });
		focus.setPoint(1, { metrics.tileWidth * 0.5f, 0.f });
		focus.setPoint(2, { 0.f, metrics.tileHeight * 0.5f });
		focus.setPoint(3, { -metrics.tileWidth * 0.5f, 0.f });
		focus.setPosition({ std::round(hover.center.x), std::round(hover.center.y) });
		focus.setScale({ zoom, zoom });
		focus.setFillColor(fill);
		out.draw(focus);
	}

	float FieldController::beginOpening(const StoryEvent& event)
	{
		const auto& opening = objects_.object(event.focus->object).opening;
		if (!opening) return 0.f;
		openings_[event.chest->instance] = { 0.f, opening->fps, opening->frames };
		return static_cast<float>(opening->frames) / opening->fps;
	}

	int FieldController::openingFrame(const std::string& instance) const
	{
		const auto it = openings_.find(instance);
		return it == openings_.end() ? -1 : static_cast<int>(it->second.frame);
	}

	void FieldController::setStoryMarkers(std::vector<const StoryEvent*> markers, std::vector<const StoryEvent*> floorFeatures,
		std::set<std::string> openedChests)
	{
		markers_ = std::move(markers);
		openedChests_ = std::move(openedChests);
		std::erase_if(openings_, [&](const auto& entry) { return !openedChests_.contains(entry.first); });
		floorFeatures_ = std::move(floorFeatures);
		revealedActor_.clear();
		clearHover();
		approaching_ = nullptr;
		// Arriving or loading a save on a threshold is not a step onto it.
		landingDoor_ = nullptr;
		for (const auto* door : markers_)
			if (door->stepOn && door->point.tile == service_.playerCell()) landingDoor_ = door;
	}

	void FieldController::showStory(const std::vector<StoryLine>& lines, const StoryState& state,
		const StoryEvent* interaction, const std::string& actorInstance)
	{
		clearPlayerInput();
		approachStops_.clear();
		if (interaction && interaction->boundary()) ignoreHeldMove_ = true;
		clearHover();
		storyLines_.clear();
		dialogueSpeaker_ = -1;
		directed_.clear();
		audioMix_.clear();
		resetShot();
		if (interaction && interaction->atmosphere)
		{
			if (interaction->atmosphere->afterBlack) deferredAtmosphere_ = interaction->atmosphere;
			else eventAtmosphere_ = interaction->atmosphere;
		}
		for (const auto& line : lines)
			if (state.visible(line)) storyLines_.push_back(line);
		dialogueActor_ = interaction && !interaction->actor.empty() ? interaction->actorInstanceId() : actorInstance;
		options_ = interaction ? interaction->options : std::array<std::string, 2>{};
		option_ = options_[0].empty() ? -1 : 0;
		optionRects_ = {};
		if (!storyLines_.empty())
		{
			dialogueOpen_ = true;
			nextStoryLine();
		}
	}

	const CharacterManager::Actor* FieldController::storyActor(const StoryEvent& event) const
	{
		return event.actor.empty() ? nullptr : characters_.findByInstanceId(event.actorInstanceId());
	}

	Cell FieldController::storyTile(const StoryEvent& event) const
	{
		const auto* actor = storyActor(event);
		return actor ? Cell{ actor->x, actor->y } : event.point.tile;
	}

	sf::Vector2f FieldController::storyFoot(const StoryEvent& event) const
	{
		const auto tile = storyTile(event);
		float x = float(tile.x), y = float(tile.y), along = 0.f;
		if (!event.actor.empty()) service_.slide(event.actorInstanceId(), x, y, along);
		return view_.designFromWorld(standingPoint(x, y), currentCamera());
	}

	sf::FloatRect FieldController::signBounds(const StoryEvent& event) const
	{
		const auto [x, y, w, h] = event.signHit.value();
		const auto scale = view_.worldDrawScale();
		return {storyFoot(event) + sf::Vector2f(float(x), float(y)) * scale,
			sf::Vector2f(float(w), float(h)) * scale};
	}

	std::optional<sf::FloatRect> FieldController::storySign(const StoryEvent& event) const
	{
		const auto area = view_.playArea();
		sf::Vector2f center;
		if (event.signHit)
		{
			if (!pointer_ || !area.contains(*pointer_) || transitioning()) return std::nullopt;
			const auto post = signBounds(event);
			if (!post.contains(*pointer_)) return std::nullopt;
			center = {post.getCenter().x, post.position.y - 32.f};
			if (center.y - 22.f < area.position.y)
				center.y = post.position.y + post.size.y + 32.f;
		}
		else
		{
			if (!event.signOffset) return std::nullopt;
			const auto offset = *event.signOffset;
			center = storyFoot(event) + sf::Vector2f(float(offset.x), float(offset.y)) * view_.worldDrawScale();
			if (!area.contains(center)) return std::nullopt;
		}
		const auto label = localizedText(event.label);
		const sf::Text text(dialogueFont_, sf::String::fromUtf8(label.begin(), label.end()), 25);
		const sf::Vector2f size{ std::clamp(text.getLocalBounds().size.x + 40.f, 110.f, 308.f), 44.f };
		if (event.signHit && area.size.x >= size.x + 2.f)
			center.x = std::clamp(center.x, area.position.x + size.x*.5f + 1.f,
				area.position.x + area.size.x - size.x*.5f - 1.f);
		const sf::FloatRect rect{ center - size * .5f, size };
		if (!area.contains(rect.position) || !area.contains(rect.position + size)) return std::nullopt;
		return rect;
	}

	sf::FloatRect FieldController::storyBounds(const StoryEvent& event) const
	{
		const auto& box = event.hit.value();
		const float zoom = view_.worldDrawScale();
		return { storyFoot(event) + sf::Vector2f(float(box[0]), float(box[1])) * zoom,
			sf::Vector2f(float(box[2]), float(box[3])) * zoom };
	}

	const StoryEvent* FieldController::hotspotAt(sf::Vector2f point) const
	{
		for (const auto* e : markers_)
		{
			if (e->signHit && signBounds(*e).contains(point)) return e;
			if (e->stairs || !e->hit || !storyBounds(*e).contains(point)) continue;
			if (e->hitPolygon.empty()) return e;
			const auto local = (point - storyFoot(*e)) / view_.worldDrawScale();
			if (e->insideHitPolygon(local.x, local.y)) return e;
		}
		return nullptr;
	}

	const StoryEvent* FieldController::storyAt(sf::Vector2f design, std::optional<Cell> cell) const
	{
		// Persistent labels remain clickable.
		// A hover label never extends the physical post's click target.
		for (auto it = markers_.rbegin(); it != markers_.rend(); ++it)
		{
			if (!(*it)->signOffset || (*it)->signHit) continue;
			if (const auto sign = storySign(**it); sign && sign->contains(design)) return *it;
		}
		// A foreground counter can cover the lower part of a merchant's sprite.
		const auto* hotspot = hotspotAt(design);
		if (hotspot && hotspot->shop && hotspot->actor.empty()) return hotspot;
		// A walking figure's destination can be a full tile ahead of its feet.
		for (const auto* event : markers_)
		{
			if (event->actor.empty()) continue;
			if (overActor(design, storyFoot(*event), view_.worldDrawScale())) return event;
		}
		if (hotspot) return hotspot;
		for (const auto* event : markers_)
		{
			// A house exit has a floor tile as well as the wooden steps outside the grid.
			if (!event->hitPolygon.empty() && !event->thresholdOffset && event != landingDoor_) continue;
			if ((event->hit && !event->door()) || cell != storyTile(*event)) continue;
			return event;
		}
		return nullptr;
	}

	bool FieldController::approachStory(const StoryEvent& event)
	{
		clearPlayerInput();
		const auto here = service_.playerCell();
		std::optional<Cell> target;
		if (event.interactFrom) target = event.interactFrom;
		else if (event.door()) target = storyTile(event);
		else target = bestApproachCell(here, storyTile(event));
		if (!target) return false;
		clickPath_ = findClickPath(here, *target);
		if (*target != here && clickPath_.empty()) return false;
		approaching_ = &event;
		return true;
	}

	const StoryEvent* FieldController::storyInteraction(bool interact)
	{
		if (service_.playerGliding() || maps_.loading() || dialogueOpen_) return nullptr;
		const auto here = service_.playerCell();
		for (const auto* e : markers_)
		{
			const bool steppedOn = e->stepOn && e != landingDoor_ && e->point.tile == here;
			if (!interact && e != approaching_ && !steppedOn) continue;
			const auto tile = storyTile(*e);
			const auto& from = e->interactFrom;
			if (from && here != *from)
			{
				if (interact && manhattan(here, *from) == 1 && approachStory(*e)) return nullptr;
				continue;
			}
			const bool near = from || manhattan(here, tile) <= 1;
			const auto* actor = storyActor(*e);
			float x, y, along;
			if (actor && service_.slide(actor->instance, x, y, along))
			{
				// Accept a key press beside a resident who has just stepped away.
				const Cell visible{ int(std::round(x)), int(std::round(y)) };
				if (!near && manhattan(here, visible) > 1) continue;
				if (interact) approachStory(*e);
				return nullptr;
			}
			if (!near || (e->stairs && here != tile)) continue;
			if (e->door() && here != tile)
			{
				if (interact) approachStory(*e);
				return nullptr;
			}
			if (actor) service_.faceTowardPlayer(actor->instance);
			service_.facePlayerToward(tile);
			clearPlayerInput();
			return e;
		}
		return nullptr;
	}

	void FieldController::drawStory(sf::RenderTarget& out, const FieldUiStyle& style)
	{
		const bool choosing = dialogueOpen_ && dialogueLastLine_ && option_ >= 0 && !delivery_.typing();
		if (!choosing && (dialogueOpen_ || markers_.empty())) return;
		const auto design = view_.designSize();
		const auto previous = out.getView();
		sf::View view(design * 0.5f, design);
		view.setViewport(FieldViewTransform::fitViewport(out.getSize(), design));
		out.setView(view);
		const auto caption = [&](const std::string& key, sf::FloatRect rect, bool accent) {
			const auto& panel = accent ? style.selected : style.button;
			drawUiFrame(out, panel, rect, panel.cut, panel.trim, panel.stroke);
			const auto label = localizedText(key);
			sf::Text text(dialogueFont_, sf::String::fromUtf8(label.begin(), label.end()), 25);
			const auto bounds = text.getLocalBounds();
			const float fit = std::min(1.f, (rect.size.x - 24.f) / std::max(1.f, bounds.size.x));
			text.setScale({ fit, 1.f });
			text.setPosition({ std::round(rect.position.x + rect.size.x / 2 - (bounds.position.x + bounds.size.x / 2) * fit),
				std::round(rect.position.y + (rect.size.y - bounds.size.y) / 2 - bounds.position.y) });
			text.setFillColor(accent ? style.selectedText : style.dialogue.text);
			out.draw(text);
		};
		if (choosing)
		{
			const float top = dialogueBox(maps_, style.dialogue).rect.position.y - 138.f;
			for (int i = 0; i < 2; ++i)
			{
				optionRects_[i] = { { design.x * 0.5f + (i ? 10.f : -400.f), top }, { 390.f, 66.f } };
				caption(options_[i], optionRects_[i], i == option_);
			}
		}
		else
		{
			// Only unoccupied story tiles need a visible interaction point.
			const auto camera = currentCamera();
			for (const auto* e : markers_)
			{
				if (const auto sign = storySign(*e))
				{
					caption(e->label, *sign, e->signHit || (pointer_ && sign->contains(*pointer_)));
					drawUiStar(out, {sign->getCenter().x, sign->position.y + sign->size.y}, 7.f, style.button.trim);
				}
				if (!e->actor.empty() || e->hit || e->signOffset) continue;
				const Cell tile = e->point.tile;
				const auto world = view_.projection().project(float(tile.x), float(tile.y),
					float(maps_.current().elevationAt(tile.x, tile.y)));
				const auto foot = view_.designFromWorld(world, camera);
				if (view_.playArea().contains(foot))
					drawUiStar(out, foot, 7.f, e->repeat ? sf::Color(153, 228, 222) : style.selectedText);
			}
		}
		out.setView(previous);
	}

	void FieldController::setIllustration(const std::filesystem::path& path)
	{
		// Consecutive lines share one texture, including the missing-image state.
		if (illustrationPath_ == path) return;
		illustrationPath_ = path;
		illustration_.reset();
		if (path.empty()) return;
		std::error_code error;
		if (!std::filesystem::is_regular_file(path, error) || !loadArtTexture(illustration_.emplace(),path))
		{
			illustration_.reset();
			Log::warning("cannot load dialogue illustration " + path.generic_string());
		}
	}

	void FieldController::showDialogueLine()
	{
		if (dialogueSpeaker_ < 0)
		{
			nextStoryLine();
			return;
		}
		const auto& actor = characters_.actor(dialogueSpeaker_);
		const auto line = dialogues_.next(actor.instanceId, actor.dialogueSetId);
		dialogueLastLine_ = line.last;
		dialogueLine_ = line.text;
		delivery_.begin(dialogueSpeakerKey_, {}, dialogueLine_);
		dialogueWrappedSize_ = 0;
		dialogueOpen_ = true;
		dialogueBobSeconds_ = 0.f;
	}

	void FieldController::nextStoryLine()
	{
		delivery_.clear();
		card_.reset();
		while (!storyLines_.empty() || returnFollower_)
		{
			const auto* next = !storyLines_.empty() && storyLines_.front().action ? &*storyLines_.front().action : nullptr;
			// Restore the party trail before another actor walks or control returns.
			if (returnFollower_ && (storyLines_.empty() || (next && next->kind == StoryAction::Kind::Move && next->actor != returnFollower_->actor)))
			{
				auto back = std::move(*returnFollower_);
				returnFollower_.reset();
				if (startAction(back, true)) { setIllustration({}); return; }
				continue;
			}
			if (!next) break;
			auto row = std::move(storyLines_.front());
			storyLines_.pop_front();
			if (!startAction(*row.action)) continue;
			setIllustration(row.illustration);
			return;
		}
		if (!storyLines_.empty())
		{
			const auto& line = storyLines_.front();
			for (const auto& actor : characters_.actors())
			{
				if (actor.player || actor.body.name != line.speaker) continue;
				if (disguiseFor(actor))
				{
					revealedActor_ = actor.instanceId;
					characters_.at(actor.instance).elapsed = 0.f;
				}
				if (actor.body.movement && !directedActor(actor.instance)) service_.faceTowardPlayer(actor.instance);
			}
			setIllustration(line.illustration);
			setDialogueSpeaker(line.speaker);
			dialogueLine_ = localizedText(line.text);
			card_ = line.card;
			if (!card_) delivery_.begin(line.speaker, line.text, dialogueLine_);
			if (card_ || line.effect != dialogueEffect_) dialogueBobSeconds_ = 0.f;
			dialogueEffect_ = line.effect;
			blackoutLeft_ = dialogueEffect_ == "blackout" ? 2.f : 0.f;
			storyLines_.pop_front();
			// A choice belongs to the last visible text, even when silent actions follow it.
			dialogueLastLine_ = option_ >= 0
				? std::none_of(storyLines_.begin(), storyLines_.end(), [](const auto& row) { return !row.action; })
				: storyLines_.empty() && !returnFollower_;
			dialogueWrappedSize_ = 0;
			dialogueOpen_ = true;
			return;
		}
		closeDialogue();
	}

	void FieldController::advanceDialogue()
	{
		if (delivery_.reveal()) return;
		if (dialogueLastLine_ && storyLines_.empty() && !returnFollower_) closeDialogue();
		else showDialogueLine();
	}

	void FieldController::closeDialogue()
	{
		if (!dialogueOpen_) return;
		if (action_) finishAction();
		returnFollower_.reset();
		directed_.clear();
		if (const auto* actor = characters_.findByInstanceId(dialogueActor_);
			actor && actor->body.dialogueFacing == DialogueFacing::Temporary)
			characters_.at(actor->instance).idle(actor->body.defaultDirection);
		dialogueOpen_ = false;
		dialogueSpeaker_ = -1;
		audioMix_.clear();
		setDialogueSpeaker({});
		resetShot();
		setIllustration({});
		storyLines_.clear();
		dialogueEffect_.clear();
		dialogueActor_.clear();
		blackoutLeft_ = 0.f;
		dialogueLine_.clear();
		delivery_.clear();
		dialogueWrapped_.clear();
		dialogueWrappedSize_ = 0;
		Log::info("dialogue close");
	}

	void FieldController::drawDialogue(sf::RenderTarget& out, const FieldUiStyle& style)
	{
		if (!dialogueOpen_ || (playingAction() && !showingIllustration() && !screenColor_[3])) return;
		const auto design = view_.designSize();
		const sf::View previousView = out.getView();
		sf::View view({ design.x * 0.5f, design.y * 0.5f }, design);
		view.setViewport(FieldViewTransform::fitViewport(out.getSize(), design));
		out.setView(view);
		if (blackoutLeft_ > 0.f)
		{
			const float opacity = std::clamp(std::min(2.f - blackoutLeft_, blackoutLeft_) * 2.f, 0.f, 1.f);
			sf::RectangleShape fade(design);
			fade.setFillColor({ 0, 0, 0, static_cast<std::uint8_t>(255.f * opacity) });
			out.draw(fade);
			out.setView(previousView);
			return;
		}
		const auto& d = style.dialogue;
		const auto& frame = style.window;
		const auto box = dialogueBox(maps_, d);
		std::optional<float> portraitCenter;
		if (showingIllustration())
		{
			// Keep the entire image visible and mask the world behind any margins.
			out.clear(sf::Color::Black);
			if (illustration_)
			{
				const sf::Vector2f pixels(illustration_->getSize());
				const float fit = std::min(design.x / pixels.x, design.y / pixels.y);
				sf::Sprite art(*illustration_);
				art.setScale({ fit, fit });
				art.setPosition((design - pixels * fit) * .5f);
				out.draw(art);
				const auto& tint = (eventAtmosphere_ ? *eventAtmosphere_ : mapAtmosphere_).artTint;
				if (tint[3])
				{
					sf::RectangleShape shade(design);
					shade.setFillColor({tint[0],tint[1],tint[2],tint[3]});
					out.draw(shade);
				}
				if (action_ && action_->step.kind == StoryAction::Kind::Fracture)
					drawFracture(out, art.getPosition(), fit);
			}
			else
			{
				const auto label = localizedText("ui.dialogue.noImage", "no Image");
				sf::Text text(dialogueFont_, sf::String::fromUtf8(label.begin(), label.end()), box.characterSize);
				const auto bounds = text.getLocalBounds();
				text.setOrigin(bounds.position + bounds.size * .5f);
				text.setPosition({ design.x * .5f, box.rect.position.y * .5f });
				text.setFillColor(d.text);
				out.draw(text);
			}
		}
		if (screenColor_[3])
		{
			sf::RectangleShape overlay(design);
			overlay.setFillColor({screenColor_[0], screenColor_[1], screenColor_[2], screenColor_[3]});
			out.draw(overlay);
		}
		if (playingAction())
		{
			out.setView(previousView);
			return;
		}
		if (card_)
		{
			drawCard(out);
			out.setView(previousView);
			return;
		}
		auto expression = delivery_.portrait();
		const auto* outfit = characters_.speakerPortraits(dialogueSpeakerKey_);
		auto sprite = expression;
		if (outfit) sprite.emplace(outfit->dialogue);
		if (!sprite)
			if (const auto it = d.portraits.find(dialogueSpeakerKey_); it != d.portraits.end())
				sprite.emplace(it->second);
		if (!showingIllustration() && sprite && d.portraitHeightTiles > 0.f)
		{
			const sf::Vector2f pixels(sprite->getTextureRect().size);
			const float height = std::min(d.portraitHeightTiles * maps_.config().viewUnit(), box.rect.position.y - box.padding);
			const float ratio = std::min(height / pixels.y, box.rect.size.x * d.portraitMaxWidthRatio / pixels.x);
			if (ratio > 0.f)
			{
				const auto size = pixels * ratio;
				const float left = box.rect.position.x + (box.rect.size.x - size.x) * d.portraitAlignment;
				portraitCenter = left + size.x * .5f;
				const float top = box.rect.position.y - size.y + box.padding * .5f;
				sprite->setScale({ ratio, ratio });
				sprite->setPosition({ std::round(left), std::round(top) });
				if (outfit && expression && outfit->expressionHeight)
				{
					// Keep the expression intact and replace the lower part, including
					// transparent pixels where a wider collar used to be.
					auto face = expression->getTextureRect();
					const auto body = sprite->getTextureRect().size;
					const int split = outfit->expressionHeight;
					face.size.y = std::clamp(static_cast<int>(std::round(
						float(split) * face.size.y / body.y)), 1, face.size.y);
					expression->setTextureRect(face);
					expression->setScale({size.x / face.size.x, ratio * split / face.size.y});
					expression->setPosition(sprite->getPosition());
					out.draw(*expression);
					sprite->setTextureRect({{0,split},{body.x,body.y-split}});
					sprite->move({0.f,ratio*split});
				}
				out.draw(*sprite);
				const float x = left + size.x + 18.f;
				delivery_.drawBubble(out, { x + 40.f < design.x ? x : left - 18.f, std::max(44.f, top + size.y * .17f) });
			}
		}
		else if (!showingIllustration())
			delivery_.drawBubble(out, { box.rect.position.x + box.padding + 44.f, box.rect.position.y - 102.f });
		drawUiFrame(out, frame, box.rect, frame.cut, frame.trim, frame.stroke);
		if (style.gem.showCorners)
		{
			const float corner = frame.cut * 0.5f;
			for (float x : { corner, box.rect.size.x - corner })
				drawUiGem(out, style.gem, box.rect.position + sf::Vector2f{ x, corner }, style.cornerRadius, style.gem.accent);
		}
		// Next-line marker: a small down triangle that bobs up and down. The last line shows none.
		if (!delivery_.typing() && !dialogueLastLine_ && d.markerScale > 0.f)
		{
			const float size = static_cast<float>(box.characterSize) * d.markerScale;
			const float bob = std::sin(dialogueBobSeconds_ * 2.f * 3.14159265f) * d.bob;
			sf::ConvexShape arrow(3);
			arrow.setPoint(0, { 0.f, 0.f });
			arrow.setPoint(1, { size, 0.f });
			arrow.setPoint(2, { size * 0.5f, size * 0.7f });
			arrow.setFillColor(d.name);
			arrow.setPosition({ box.rect.position.x + box.rect.size.x - box.padding - size,
				box.rect.position.y + box.rect.size.y - box.padding * 0.5f - size * 0.7f - d.bob + bob });
			out.draw(arrow);
		}

		// Text is drawn in window pixels at its final size and on whole pixels.
		// Scaling it with the design view, or placing it between pixels, blurs thin strokes such as the vertical stroke of Korean vowels.
		const auto target = out.getSize();
		const auto fitted = FieldViewTransform::fitViewport(target, design);
		const float scale = fitted.size.x * static_cast<float>(target.x) / design.x;
		const float originX = fitted.position.x * static_cast<float>(target.x);
		const float originY = fitted.position.y * static_cast<float>(target.y);
		out.setView(sf::View(sf::FloatRect({ 0.f, 0.f }, { static_cast<float>(target.x), static_cast<float>(target.y) })));
		const auto characterSize = static_cast<unsigned>(std::max(1.f, std::round(static_cast<float>(box.characterSize) * scale)));
		if (d.showSpeaker && !dialogueName_.isEmpty())
		{
			const auto size = static_cast<unsigned>(std::max(1.f, std::round(characterSize * d.nameScale)));
			sf::Text speaker(dialogueFont_, dialogueName_, size);
			const auto bounds = speaker.getLocalBounds();
			const float padding = box.padding * scale;
			const float height = std::round(size * 1.8f);
			const float left = originX + box.rect.position.x * scale + padding;
			const float y = std::round(originY + box.rect.position.y * scale - height * 0.75f);
			const float width = std::min(bounds.size.x + padding * 2.f, (box.rect.size.x - 2.f * box.padding) * scale);
			const float x = std::round(portraitCenter
				? std::clamp(originX + *portraitCenter * scale - width * .5f, left,
					left + std::max(0.f, (box.rect.size.x - 2.f * box.padding) * scale - width))
				: left);
			const sf::FloatRect plate{ { x, y }, { width, height } };
			drawUiFrame(out, style.button, plate, style.button.cut * scale, frame.trim, frame.stroke * scale);
			drawUiStar(out, { x, y + height * 0.5f }, style.starRadius * scale, d.name);
			const float fit = std::clamp((width - padding) / std::max(1.f, bounds.size.x), 0.f, 1.f);
			speaker.setScale({ fit, 1.f });
			speaker.setPosition({ std::round(x + width * 0.5f - (bounds.position.x + bounds.size.x * 0.5f) * fit),
				std::round(y + (height - bounds.size.y) * 0.5f - bounds.position.y) });
			speaker.setFillColor(d.name);
			out.draw(speaker);
		}
		if (characterSize != dialogueWrappedSize_)
		{
			dialogueWrapped_ = wrapDialogue(dialogueFont_, characterSize, dialogueLine_, (box.rect.size.x - box.padding * 2.f) * scale);
			dialogueWrappedSize_ = characterSize;
		}
		sf::Text text(dialogueFont_, dialogueWrapped_, characterSize);
		text.setFillColor(d.text);
		text.setPosition({ std::round(originX + (box.rect.position.x + box.padding) * scale),
			std::round(originY + (box.rect.position.y + box.padding) * scale) });
		delivery_.drawText(out, text);
		out.setView(previousView);
	}


	void FieldController::update(float deltaSeconds, KeyManager& keys)
	{
		atmosphereSeconds_ += deltaSeconds;
		for (auto& [id, playback] : openings_)
			playback.frame += deltaSeconds * playback.fps;
		std::erase_if(openings_, [](const auto& entry) { return entry.second.frame >= entry.second.count; });
		if (transitioning())
		{
			if (!doorFadeOut_ && !keys.moving()) ignoreHeldMove_ = false;
			const float step = deltaSeconds / .2f;
			doorOpacity_ = std::clamp(doorOpacity_ + (doorFadeOut_ ? step : -step), 0.f, 1.f);
			return;
		}
		if (playingAction())
		{
			updateAction(deltaSeconds);
			updateObjectFade(deltaSeconds);
			return;
		}
		if (blackoutLeft_ > 0.f)
		{
			blackoutLeft_ = std::max(0.f, blackoutLeft_ - deltaSeconds);
			return;
		}
		if (dialogueOpen_ && dialogueLastLine_ && option_ >= 0 && !delivery_.typing())
		{
			if (keys.pressed(KeyAction::MoveLeft) || keys.pressed(KeyAction::MoveUp)) option_ = 0;
			if (keys.pressed(KeyAction::MoveRight) || keys.pressed(KeyAction::MoveDown)) option_ = 1;
		}
		if (debugTools_ && keys.pressed(KeyAction::ObjectDebug))
		{
			objectDebug_ = !objectDebug_;
			Log::info(std::string("object collision debug ") + (objectDebug_ ? "on" : "off"));
		}

		if (keys.pressed(KeyAction::Interact))
		{
			if (dialogueOpen_)
			{
				advanceDialogue();
				return;
			}
			else if (!maps_.loading())
			{
				const int speaker = service_.talkTarget();
				if (speaker >= 0) openDialogue(speaker);
			}
		}

		if (auto arrived = maps_.pollNeighbor())
		{
			clearClickMove();
			ignoreHeldMove_ = true;
			Log::info("neighbor landing " + std::to_string(arrived->x) + "," + std::to_string(arrived->y));
			service_.arrive(*arrived);
			maps_.follow(camera_.focus(maps_, service_.playerCell()));
		}

		if (maps_.loading()) return;

		if (ignoreHeldMove_ && !keys.moving()) ignoreHeldMove_ = false;

		const bool talking = dialogueOpen_;
		if (talking)
		{
			dialogueBobSeconds_ += deltaSeconds;
			delivery_.update(deltaSeconds);
		}
		if (talking)
		{
			clearClickMove();
			clearHover();
		}
		else if (keys.moving() && !ignoreHeldMove_) clearClickMove();

		if (!talking && clickFollow_)
		{
			refreshFollowPath();
			if (!clickFollow_->enemy) tryStartFollowInteraction();
		}

		Cell desired{};
		if (!dialogueOpen_)
		{
			if (keys.moving() && !ignoreHeldMove_)
			{
				desired = directionStep(*keys.moving());
				const Cell here = service_.playerCell();
				for (const auto* door : markers_)
				{
					if (!door->door()) continue;
					if (!door->stepOn && CharacterService::directionStep(door->doorFacing) != desired) continue;
					const Cell tile = door->point.tile;
					if (tile == here)
					{
						// The stair base is always south of the top. Up deliberately goes back in.
						if (door == landingDoor_ && (!door->stairs || desired != Cell{0, -1})) continue;
						// A held key must stop at the threshold, including a return landing.
						service_.clearPlayerInput();
						approaching_ = door;
						desired = {};
						break;
					}
					// Keep a tap through the glide. Only an actual arrival activates the door.
					if (tile == here + desired) approaching_ = door;
				}
			}
			else if (const auto bump = followBumpStep())
			{
				desired = *bump;
				Log::info("click enemy bump "
					+ characters_.actor(clickFollow_->actorInstance).instanceId);
			}
			else if (!clickPath_.empty())
			{
				const Cell here = service_.playerCell();
				while (!clickPath_.empty() && clickPath_.front() == here) clickPath_.pop_front();
				if (!clickPath_.empty())
				{
					const Cell next = clickPath_.front();
					if (!maps_.canStep(here, next) || !service_.standable(next, service_.player()))
					{
						if (clickFollow_) refreshFollowPath();
						else if (approaching_) approachStory(*approaching_);
						else
						{
							const Cell goal = clickPath_.back();
							clickPath_ = findClickPath(here, goal);
							while (!clickPath_.empty() && clickPath_.front() == here) clickPath_.pop_front();
						}
					}
					desired = clickPathStep();
					if (desired == Cell{} && !clickPath_.empty())
					{
						Log::warning("click move path broken at " + std::to_string(here.x) + "," + std::to_string(here.y));
						clearClickMove();
					}
				}
			}
		}
		auto boundary = CharacterService::BoundaryMove::Walk;
		if (approaching_ || clickFollow_ || clickPath_.size() > 1)
			boundary = CharacterService::BoundaryMove::StayOnMap;
		else if (!clickPath_.empty())
			boundary = CharacterService::BoundaryMove::ClickDestination;
		service_.advancePlayer(deltaSeconds, desired, boundary);
		if (landingDoor_ && service_.playerCell() != landingDoor_->point.tile) landingDoor_ = nullptr;
		if (maps_.loading()) clearClickMove();
		else if (!dialogueOpen_ && clickFollow_ && !clickFollow_->enemy) tryStartFollowInteraction();
		// Game resolves the interaction immediately after this update. Keep nearby
		// residents on their current tile until the key press has been handled.
		if (!dialogueOpen_ && (markers_.empty() || !keys.pressed(KeyAction::Interact)))
		{
			const auto* waiting = approaching_ ? storyActor(*approaching_) : nullptr;
			service_.advanceNpcs(deltaSeconds, waiting ? waiting->instance : -1);
		}
		characters_.advance(deltaSeconds);
		updateObjectFade(deltaSeconds);
	}

	void FieldController::draw(sf::RenderTarget& out, const FieldUiStyle& style)
	{
		if (maps_.loading())
		{
			drawLoading(out, style);
			return;
		}
		if (!showingIllustration() || blackoutLeft_ > 0.f)
		{
			const auto camera = currentCamera();
			const auto hover = hoverTarget(camera);
			drawWorld(out, camera, hover, style);
		}
		drawDialogue(out, style);
		drawStory(out, style);
		if (transitioning())
		{
			const auto old = out.getView();
			out.setView(out.getDefaultView());
			sf::RectangleShape fade(out.getView().getSize());
			fade.setFillColor({ 10, 7, 12, static_cast<std::uint8_t>(doorOpacity_ * 255.f) });
			out.draw(fade);
			out.setView(old);
		}
	}

}
