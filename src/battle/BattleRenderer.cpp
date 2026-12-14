#include "BattleRenderer.hpp"
#include "BattleCharacterAssets.hpp"
#include "BattleController.hpp"
#include "BattleTargeting.hpp"
#include "../model/Character.hpp"
#include "../model/MapFile.hpp"
#include "../ui/UiResources.hpp"
#include "../util/Log.hpp"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <string>
#include <variant>
#include <vector>

namespace maptool
{
namespace
{
enum class BattleDrawLayer
{
	CliffFace,
	TileTop,
	TileTint,
	GroundOverlay,
	GroundMarker,
	Object,
	Unit,
	Effect,
	Ui
};

struct DiamondPayload
{
	float x = 0.f;
	float y = 0.f;
	sf::Color fill = sf::Color::Transparent;
	sf::Color outline = sf::Color::Transparent;
	float outlineThickness = 0.f;
};

struct SpritePayload
{
	const sf::Texture* texture = nullptr;
	sf::IntRect textureRect;
	float x = 0.f;
	float y = 0.f;
	float originX = 0.f;
	float originY = 0.f;
	float scaleX = 1.f;
	float scaleY = 1.f;
	sf::Color color = sf::Color::White;
};

struct TextPayload
{
	std::string utf8;
	unsigned size = 16;
	float x = 0.f;
	float y = 0.f;
	sf::Color color = sf::Color::White;
};

// Four vertices of a triangle strip. Texture is empty for flat tints.
struct QuadPayload
{
	const sf::Texture* texture = nullptr;
	sf::Vertex verts[4]{};
};

struct BattleDrawItem
{
	float depthY = 0.f;
	float depthX = 0.f;
	BattleDrawLayer layer = BattleDrawLayer::TileTop;
	int stableId = 0;
	std::variant<DiamondPayload, SpritePayload, TextPayload, QuadPayload> payload;
};

bool drawOrder(const BattleDrawItem& a, const BattleDrawItem& b)
{
	if (a.depthY != b.depthY) return a.depthY < b.depthY;
	if (static_cast<int>(a.layer) != static_cast<int>(b.layer))
		return static_cast<int>(a.layer) < static_cast<int>(b.layer);
	if (a.depthX != b.depthX) return a.depthX < b.depthX;
	return a.stableId < b.stableId;
}

sf::ConvexShape makeDiamond(float tileWidth, float tileHeight)
{
	sf::ConvexShape diamond(4);
	diamond.setPoint(0, { 0.f, -tileHeight * 0.5f });
	diamond.setPoint(1, { tileWidth * 0.5f, 0.f });
	diamond.setPoint(2, { 0.f, tileHeight * 0.5f });
	diamond.setPoint(3, { -tileWidth * 0.5f, 0.f });
	return diamond;
}

int neighborElevation(const BattleBoard& board, Cell cell, int dx, int dy, bool outerAsZero)
{
	const Cell next{ cell.x + dx, cell.y + dy };
	if (!board.inBounds(next)) return outerAsZero ? 0 : board.at(cell).elevation;
	return board.at(next).elevation;
}

void drawUnitMarker(sf::RenderTarget& out, const BattleUnit& unit, int visibleHp, sf::Vector2f foot, float anchorY,
	const BattleViewMetrics& metrics, bool selected, const BattleUiStyle& style)
{
	const auto& hp = style.unitHp;
	const auto& arrow = style.arrow;
	const auto block = [&](sf::Vector2f position, sf::Vector2f size, sf::Color color) {
		sf::RectangleShape shape(size);
		shape.setPosition(position);
		shape.setFillColor(color);
		out.draw(shape);
	};
	const sf::Vector2f top = foot - sf::Vector2f{ 0.f, anchorY } + hp.offset;
	if (hp.visible)
	{
		const float width = metrics.tileWidth * hp.widthRatio;
		const sf::Vector2f bar{ top.x - width * 0.5f, top.y };
		const float fraction = unit.base.maxHp > 0 ? std::clamp(static_cast<float>(visibleHp) / unit.base.maxHp, 0.f, 1.f) : 0.f;
		block(bar - sf::Vector2f{ hp.border, hp.border }, { width + 2.f * hp.border, hp.height + 2.f * hp.border }, hp.track);
		block(bar, { width * fraction, hp.height }, unit.team == Team::Player ? hp.ally : hp.enemy);
		block(bar, { width * fraction, std::min(hp.height, hp.highlightHeight) }, hp.highlight);
	}
	if (!selected || !arrow.visible) return;

	for (const auto& layer : arrow.layers)
	{
		const auto vertex = [&](float x, float dy) {
			return sf::Vertex{ top + arrow.offset + sf::Vector2f{ x, layer.y + dy } * arrow.scale, layer.color };
		};
		const float span = layer.halfWidth;
		const sf::Vertex strip[] = {
			vertex(-span, 0.f), vertex(-span, arrow.wingHeight),
			vertex(0.f, span * arrow.notchRatio), vertex(0.f, span + arrow.tipExtension),
			vertex(span, 0.f), vertex(span, arrow.wingHeight)
		};
		out.draw(strip, 6, sf::PrimitiveType::TriangleStrip);
	}
}
}

BattleRenderer::BattleRenderer(BattleCharacterAssets& assets)
	: assets_(assets)
{
}

std::filesystem::path BattleRenderer::isoTilePath(const std::string& fileName) const
{
	return projectDirectory() / "battles" / "tiles" / fileName;
}

const sf::Texture& BattleRenderer::tileTexture(const std::filesystem::path& image)
{
	const auto key = image.generic_string();
	if (const auto found = tileTextures_.find(key); found != tileTextures_.end())
		return found->second;
	if (!std::filesystem::is_regular_file(image))
		maptool::fail("missing battle tile image " + key);
	sf::Texture texture(image);
	texture.setSmooth(false);
	Log::info("loaded battle tile " + key);
	return tileTextures_.emplace(key, std::move(texture)).first->second;
}

const sf::Texture& BattleRenderer::auxTexture(const std::string& name)
{
	return tileTexture(isoTilePath(name));
}

const std::filesystem::path& BattleRenderer::topImageForTile(const std::string& tileId)
{
	if (const auto found = topImageCache_.find(tileId); found != topImageCache_.end())
		return found->second;

	std::string file = "grass_top.png";
	if (tileId == "00000077") file = "dirt_top.png";
	else if (tileId == "00000093") file = "water_top.png";
	else if (!tileId.empty())
	{
		unsigned hash = 0;
		for (const unsigned char c : tileId) hash = hash * 131u + c;
		const unsigned pick = hash % 3u;
		if (pick == 1) file = "stone_top.png";
		else if (pick == 2) file = "dirt_top.png";
	}
	return topImageCache_.emplace(tileId, isoTilePath(file)).first->second;
}

BattleViewRect BattleRenderer::viewBounds(const BattleMapDefinition& map, const BattleViewMetrics& metrics) const
{
	BattleProjection projection(metrics);
	return projection.boardBounds(map);
}

void BattleRenderer::draw(sf::RenderTarget& out, const BattleController& battle,
	const BattleProjection& projection, sf::Vector2f origin, const UiResources& ui)
{
	const auto& style = ui.battleHud.style;
	const auto& tiles = style.tiles;
	const BattleSession& session = battle.session();
	const BattleBoard& board = session.board();
	const BattleMapDefinition& map = battle.mapDefinition();
	const BattleViewMetrics& metrics = projection.metrics();
	const auto state = battle.inputState();
	const bool targeting = state == BattleInputState::ChoosingTarget;
	const bool showGrid = state == BattleInputState::UnitCommand || targeting;
	if (map.width != board.width() || map.height != board.height())
		maptool::fail("battle map definition size does not match the board");
	if (static_cast<int>(map.tiles.size()) != map.height)
		maptool::fail("battle map tiles height mismatch");

	const bool fieldMap = map.fieldMovement;
	const sf::Texture* fieldCliff = nullptr;
	int fieldCliffPanel = 0;
	int fieldCliffPanels = 1;
	if (fieldMap)
	{
		fieldCliff = &tileTexture(projectDirectory() / "maps" / "terrain" / "cliff_strip.png");
		const auto strip = fieldCliff->getSize();
		if (strip.y == 0 || strip.x % strip.y != 0)
			maptool::fail("cliff strip must contain square material samples");
		fieldCliffPanel = static_cast<int>(strip.y);
		fieldCliffPanels = static_cast<int>(strip.x / strip.y);
	}
	const sf::Texture& cliffLeft = fieldMap ? *fieldCliff : auxTexture("cliff_front_left.png");
	const sf::Texture& cliffRight = fieldMap ? *fieldCliff : auxTexture("cliff_front_right.png");
	const sf::Texture& slopeFront = auxTexture("slope_front_left.png");
	const sf::Texture& slopeBack = auxTexture("slope_back_left.png");

	std::vector<BattleDrawItem> items;
	items.reserve(static_cast<std::size_t>(board.width() * board.height() * 4 + session.units().size() + 8));

	auto pushDiamond = [&](float depthY, float depthX, BattleDrawLayer layer, int stableId,
		float x, float y, const BattleUiStyle::Tile& tile)
	{
		if (tile.fill.a == 0 && (tile.outline.a == 0 || tile.thickness == 0.f)) return;
		BattleDrawItem item;
		item.depthY = depthY;
		item.depthX = depthX;
		item.layer = layer;
		item.stableId = stableId;
		item.payload = DiamondPayload{ x, y, tile.fill, tile.outline, tile.thickness };
		items.push_back(std::move(item));
	};

	auto pushSprite = [&](float depthY, float depthX, BattleDrawLayer layer, int stableId, SpritePayload payload)
	{
		BattleDrawItem item;
		item.depthY = depthY;
		item.depthX = depthX;
		item.layer = layer;
		item.stableId = stableId;
		item.payload = payload;
		items.push_back(std::move(item));
	};
	auto pushQuad = [&](float depthY, float depthX, BattleDrawLayer layer, int stableId, QuadPayload payload)
	{
		BattleDrawItem item;
		item.depthY = depthY;
		item.depthX = depthX;
		item.layer = layer;
		item.stableId = stableId;
		item.payload = payload;
		items.push_back(std::move(item));
	};
	const bool fieldCliffs = fieldMap && static_cast<int>(map.elevationHalo.size()) == board.height() + 2;
	auto haloAt = [&](int hx, int hy) -> int
	{
		const int row = hy + 1;
		const int col = hx + 1;
		if (row < 0 || col < 0 || row >= static_cast<int>(map.elevationHalo.size())) return 0;
		const auto& line = map.elevationHalo[static_cast<std::size_t>(row)];
		if (col >= static_cast<int>(line.size())) return 0;
		return line[static_cast<std::size_t>(col)];
	};

	int stable = 0;
	for (int y = 0; y < board.height(); ++y)
	{
		if (static_cast<int>(map.tiles[static_cast<std::size_t>(y)].size()) != map.width)
			maptool::fail("battle map tiles width mismatch");
		for (int x = 0; x < board.width(); ++x)
		{
			const Cell cell{ x, y };
			const BattleCell& info = board.at(cell);
			const float elev = static_cast<float>(info.elevation);
			const ProjectedPoint center = projection.project(static_cast<float>(x), static_cast<float>(y), elev);
			const float screenX = origin.x + center.x;
			const float screenY = origin.y + center.y;
			// Flat ground is a backdrop, as on the field. Raised cells sort with objects.
			const ProjectedPoint ground = projection.project(static_cast<float>(x), static_cast<float>(y), 0.f);
			const float depthY = info.elevation <= 0
				? -1000000.f + static_cast<float>(y * board.width() + x)
				: origin.y + ground.y - metrics.tileHeight * 0.25f;
			const float depthX = info.elevation <= 0 ? 0.f : origin.x + ground.x;
			const int baseId = stable++;

			const int elevRight = fieldCliffs ? haloAt(x + 1, y) : neighborElevation(board, cell, 1, 0, map.drawOuterCliffs);
			const int elevDown = fieldCliffs ? haloAt(x, y + 1) : neighborElevation(board, cell, 0, 1, map.drawOuterCliffs);
			const int dropRight = info.elevation - elevRight;
			const int dropDown = info.elevation - elevDown;
			const float halfW = metrics.tileWidth * 0.5f;
			const float halfH = metrics.tileHeight * 0.5f;
			const sf::Vector2f topCenter{ screenX, screenY };
			const sf::Vector2f front{ topCenter.x, topCenter.y + halfH };

			if (fieldCliffs)
			{
				const auto pushCliff = [&](sf::Vector2f a, sf::Vector2f b, int drop, int sample, sf::Color shade, int stableOffset)
				{
					if (drop <= 0 || fieldCliff == nullptr || fieldCliffPanels <= 0) return;
					const int panelIndex = sample % fieldCliffPanels;
					const float u = static_cast<float>(panelIndex * fieldCliffPanel);
					const float span = static_cast<float>(fieldCliffPanel);
					const sf::Vector2f down{ 0.f, static_cast<float>(drop) * metrics.elevationStep };
					QuadPayload quad;
					quad.texture = fieldCliff;
					quad.verts[0] = { a, shade, { u, 0.f } };
					quad.verts[1] = { b, shade, { u + span, 0.f } };
					quad.verts[2] = { a + down, shade, { u, span } };
					quad.verts[3] = { b + down, shade, { u + span, span } };
					pushQuad(depthY, depthX, BattleDrawLayer::CliffFace, baseId * 10 + stableOffset, std::move(quad));
				};
				const int fieldX = map.cliffSampleOrigin.x + x;
				const int fieldY = map.cliffSampleOrigin.y + y;
				const int rightSample = map.cliffSampleHeight - fieldY;
				pushCliff({ topCenter.x - halfW, topCenter.y }, front, dropDown, fieldX, sf::Color(181, 182, 161), 100);
				pushCliff(front, { topCenter.x + halfW, topCenter.y }, dropRight,
					rightSample < 0 ? 0 : rightSample, sf::Color(227, 221, 198), 0);
			}
			else
			{
				const auto cliffFace = [&](const sf::Texture& texture, bool leftFace, sf::Color shade, int step, int stableOffset)
				{
					SpritePayload cliff;
					cliff.texture = &texture;
					const int panel = static_cast<int>(texture.getSize().y);
					const int sourceW = static_cast<int>(texture.getSize().x);
					cliff.textureRect = sf::IntRect({ 0, 0 }, { sourceW, panel });
					cliff.originX = leftFace ? static_cast<float>(sourceW) : 0.f;
					cliff.originY = 0.f;
					cliff.x = screenX;
					cliff.y = screenY + metrics.tileHeight * 0.5f + static_cast<float>(step) * metrics.elevationStep;
					cliff.scaleX = metrics.tileWidth * 0.5f / static_cast<float>(sourceW);
					cliff.scaleY = metrics.elevationStep / static_cast<float>(panel);
					cliff.color = shade;
					pushSprite(depthY, depthX, BattleDrawLayer::CliffFace, baseId * 10 + stableOffset + step, cliff);
				};
				for (int step = 0; step < dropRight; ++step)
					cliffFace(cliffRight, false, sf::Color::White, step, 0);
				for (int step = 0; step < dropDown; ++step)
					cliffFace(cliffLeft, true, sf::Color::White, step, 100);
			}

			const auto& tileId = map.tiles[static_cast<std::size_t>(y)][static_cast<std::size_t>(x)];
			const sf::Texture* top = nullptr;
			bool mirrorSlope = false;
			if (fieldMap)
			{
				const auto image = map.tileImages.find(tileId);
				if (image == map.tileImages.end())
					maptool::fail("field battle tile image missing for " + tileId);
				top = &tileTexture(image->second);
			}
			else if (!info.slopeDirection.empty())
			{
				if (info.slopeDirection == "up" || info.slopeDirection == "left")
					top = &slopeBack;
				else
					top = &slopeFront;
				mirrorSlope = (info.slopeDirection == "right" || info.slopeDirection == "up");
			}
			else
			{
				top = &tileTexture(topImageForTile(tileId));
			}

			SpritePayload topSprite;
			topSprite.texture = top;
			topSprite.textureRect = sf::IntRect({ 0, 0 },
				{ static_cast<int>(top->getSize().x), static_cast<int>(top->getSize().y) });
			const float topScale = metrics.tileWidth / static_cast<float>(top->getSize().x);
			topSprite.originX = static_cast<float>(top->getSize().x) * 0.5f;
			topSprite.originY = static_cast<float>(top->getSize().y)
				- metrics.tileHeight / (2.f * topScale);
			topSprite.x = screenX;
			topSprite.y = screenY;
			topSprite.scaleX = (mirrorSlope ? -1.f : 1.f) * topScale;
			topSprite.scaleY = topScale;
			pushSprite(depthY, depthX, BattleDrawLayer::TileTop, baseId, topSprite);
			if (showGrid && info.enterable)
			{
				pushDiamond(depthY, depthX, BattleDrawLayer::GroundOverlay, baseId, screenX, screenY, tiles.grid);
			}

			if (!fieldCliffs) continue;
			if (info.elevation > 0)
			{
				const sf::Color light{ 249, 232, 142, static_cast<std::uint8_t>(std::min(36, 12 * info.elevation)) };
				QuadPayload turf;
				turf.verts[0] = { { topCenter.x, topCenter.y - halfH }, light };
				turf.verts[1] = { { topCenter.x - halfW, topCenter.y }, light };
				turf.verts[2] = { { topCenter.x + halfW, topCenter.y }, light };
				turf.verts[3] = { front, light };
				pushQuad(depthY, depthX, BattleDrawLayer::TileTint, baseId + 1, std::move(turf));
			}
			const auto shadow = [&](sf::Vector2f end, int neighborHeight, float direction, int stableOffset)
			{
				if (neighborHeight <= info.elevation) return;
				const float width = 0.16f + 0.05f * static_cast<float>(std::min(3, neighborHeight - info.elevation));
				const sf::Vector2f inset{ direction * width * halfW, width * halfH };
				const sf::Vector2f back{ topCenter.x, topCenter.y - halfH };
				const sf::Color dark{ 42, 51, 24, 78 };
				const sf::Color clear{ 42, 51, 24, 0 };
				QuadPayload band;
				band.verts[0] = { back, dark };
				band.verts[1] = { end, dark };
				band.verts[2] = { back + inset, clear };
				band.verts[3] = { end + inset, clear };
				pushQuad(depthY, depthX, BattleDrawLayer::TileTint, baseId + stableOffset, std::move(band));
			};
			shadow({ topCenter.x - halfW, topCenter.y }, haloAt(x - 1, y), 1.f, 2);
			shadow({ topCenter.x + halfW, topCenter.y }, haloAt(x, y - 1), -1.f, 3);
		}
	}

	const auto markCell = [&](Cell cell, BattleDrawLayer layer, int id, const BattleUiStyle::Tile& tile) {
		const auto x = static_cast<float>(cell.x);
		const auto y = static_cast<float>(cell.y);
		const auto ground = projection.project(x, y, 0.f);
		const auto center = projection.project(x, y, static_cast<float>(board.at(cell).elevation));
		pushDiamond(origin.y + ground.y - metrics.tileHeight * 0.25f, origin.x + ground.x, layer, id,
			origin.x + center.x, origin.y + center.y, tile);
	};
	if (state == BattleInputState::UnitCommand)
	{
		for (const Cell cell : battle.moveTiles().reachable)
		{
			if (board.occupant(cell) == battle.selected()) continue;
			markCell(cell, BattleDrawLayer::GroundOverlay, 200000 + cell.y * board.width() + cell.x, tiles.move);
		}
	}

	const auto* meleeAttacker = targeting && battle.menuAction() == BattleMenuAction::Attack ? battle.selectedUnit() : nullptr;
	if (meleeAttacker)
	{
		for (const Cell cell : BattleTargeting::meleeRange(meleeAttacker->cell))
		{
			if (!board.inBounds(cell)) continue;
			markCell(cell, BattleDrawLayer::GroundOverlay, 200000 + cell.y * board.width() + cell.x, tiles.attackRange);
		}
	}
	if (targeting)
	{
		for (const auto id : battle.attackTargetIds())
		{
			const auto* unit = session.unit(id);
			if (!unit) continue;
			const auto& tile = meleeAttacker ? tiles.attackTarget : unit->team == Team::Player ? tiles.skillAlly : tiles.skillEnemy;
			markCell(unit->cell, BattleDrawLayer::GroundOverlay, 300000 + static_cast<int>(id), tile);
		}
	}

	const bool interactive = state != BattleInputState::Animating && state != BattleInputState::EnemyThinking
		&& state != BattleInputState::BattleEnded;
	const auto* selected = interactive ? battle.selectedUnit() : nullptr;
	const Cell cursor = battle.cursor();
	if (selected && selected->cell != cursor)
	{
		markCell(selected->cell, BattleDrawLayer::GroundMarker, 400000, tiles.selectionGlow);
		markCell(selected->cell, BattleDrawLayer::GroundMarker, 400001, tiles.selection);
	}
	if (interactive && board.inBounds(cursor))
	{
		const auto* tile = board.at(cursor).enterable ? &tiles.cursor : &tiles.cursorBlocked;
		if (const auto occupant = board.occupant(cursor))
		{
			if (const auto* unit = session.unit(*occupant))
				tile = unit->team == Team::Player ? &tiles.cursorAlly : &tiles.cursorEnemy;
			if (meleeAttacker && battle.targetUnit()) tile = &tiles.cursorAttack;
		}
		markCell(cursor, BattleDrawLayer::GroundMarker, 400002, *tile);
	}

	for (const BattleProp& prop : map.props)
	{
		const sf::Texture& texture = tileTexture(prop.image);
		const ProjectedPoint foot = projection.project(prop.footX, prop.footY, prop.elevation);
		const ProjectedPoint sort = projection.project(prop.sortX, prop.sortY, 0.f);
		const float propScale = metrics.tileWidth / 64.f;
		SpritePayload sprite;
		sprite.texture = &texture;
		sprite.textureRect = sf::IntRect({ 0, 0 },
			{ static_cast<int>(texture.getSize().x), static_cast<int>(texture.getSize().y) });
		sprite.originX = prop.originX;
		sprite.originY = prop.originY;
		sprite.x = origin.x + foot.x;
		sprite.y = origin.y + foot.y;
		sprite.scaleX = propScale;
		sprite.scaleY = propScale;
		pushSprite(origin.y + sort.y, origin.x + sort.x, BattleDrawLayer::Object, stable++, sprite);
	}

	struct Marker { const BattleUnit* unit; int hp; sf::Vector2f foot; float anchorY; };
	std::vector<Marker> markers;
	markers.reserve(session.units().size());
	const auto& sheet = assets_.sheet();
	auto drawUnit = [&](const BattleUnit& unit, const BattleUnitVisualState& visual, int stableId)
	{
		const ProjectedPoint foot = projection.project(visual.visualX + visual.offsetX, visual.visualY + visual.offsetY, visual.elevation);
		const ProjectedPoint sortFoot = projection.project(visual.visualX, visual.visualY, 0.f);
		const float screenX = origin.x + foot.x;
		const float screenY = origin.y + foot.y;

		const ResolvedBattleAnimation resolved = assets_.resolveAnimation(
			unit.actorDefinitionId, visual.pose, visual.direction);
		const Animation& animation = *resolved.animation;
		const sf::Texture& texture = assets_.texture(animation);
		const int frame = animationFrame(animation, visual.elapsed);
		const Character& body = assets_.character(unit.actorDefinitionId);

		SpritePayload sprite;
		sprite.texture = &texture;
		sprite.textureRect = sf::IntRect(
			{ frame * sheet.frameWidth, 0 },
			{ sheet.frameWidth, sheet.frameHeight });
		// Negative scale flips around the origin, so keep the foot anchor as origin.
		// Non-centered anchors still stay planted because the flip is around that point.
		const auto anchor = animation.anchorForFrame(frame, body.anchor);
		sprite.originX = anchor.x;
		sprite.originY = anchor.y;
		sprite.x = screenX;
		sprite.y = screenY;
		sprite.scaleX = resolved.mirrored ? -1.f : 1.f;
		sprite.scaleY = 1.f;
		const bool acted = unit.turnState == UnitTurnState::Acted;
		const float dim = acted ? 0.72f : 1.f;
		const std::uint8_t alpha = static_cast<std::uint8_t>(std::clamp(visual.alpha, 0.f, 255.f));
		sprite.color = sf::Color(
			static_cast<std::uint8_t>(255.f * dim),
			static_cast<std::uint8_t>(255.f * dim),
			static_cast<std::uint8_t>(255.f * dim),
			alpha);
		pushSprite(origin.y + sortFoot.y, origin.x + sortFoot.x, BattleDrawLayer::Unit, stableId, sprite);
		if (visual.hp > 0 || visual.alpha == 255.f)
			markers.push_back({ &unit, visual.hp, { screenX, screenY }, anchor.y });
	};
	for (const auto& unit : session.units())
	{
		const auto* visual = battle.presentation().visual(unit.id);
		if (visual && visual->visible) drawUnit(unit, *visual, static_cast<int>(unit.id));
	}

	std::sort(items.begin(), items.end(), drawOrder);

	auto drawSprite = [&](const SpritePayload& spritePayload)
	{
		sf::Sprite sprite(*spritePayload.texture, spritePayload.textureRect);
		sprite.setOrigin({ spritePayload.originX, spritePayload.originY });
		sprite.setScale({ spritePayload.scaleX, spritePayload.scaleY });
		sprite.setPosition({ spritePayload.x, spritePayload.y });
		sprite.setColor(spritePayload.color);
		out.draw(sprite);
	};
	sf::ConvexShape diamond = makeDiamond(metrics.tileWidth, metrics.tileHeight);
	auto drawDiamond = [&](const DiamondPayload& diamondPayload)
	{
		diamond.setPosition({ diamondPayload.x, diamondPayload.y });
		diamond.setFillColor(diamondPayload.fill);
		diamond.setOutlineColor(diamondPayload.outline);
		diamond.setOutlineThickness(diamondPayload.outlineThickness);
		out.draw(diamond);
	};

	for (const BattleDrawItem& item : items)
	{
		if (const auto* diamondPayload = std::get_if<DiamondPayload>(&item.payload))
			drawDiamond(*diamondPayload);
		else if (const auto* spritePayload = std::get_if<SpritePayload>(&item.payload))
			drawSprite(*spritePayload);
		else if (const auto* quad = std::get_if<QuadPayload>(&item.payload))
		{
			sf::RenderStates states;
			states.texture = quad->texture;
			out.draw(quad->verts, 4, sf::PrimitiveType::TriangleStrip, states);
		}
	}
	for (const auto& marker : markers)
		drawUnitMarker(out, *marker.unit, marker.hp, marker.foot, marker.anchorY, metrics, marker.unit == selected, style);
}

const BattleUnit* BattleRenderer::previewTarget(const BattleController& battle)
{
	return battle.targetUnit();
}

BattleRenderer::HudLayout BattleRenderer::hudLayout(const BattleController& battle, const UiResources& ui) const
{
	const auto& config = ui.battleHud;
	const auto& style = config.style;
	const auto& placement = style.layout;
	const auto& hints = style.hint;
	const auto& skills = style.skills;
	const auto canvas = ui.canvas;
	const auto state = battle.inputState();
	const float margin = std::min(config.margin, canvas.x * placement.maxMarginRatio);
	const float gap = config.gap;
	const float bottom = canvas.y - margin - gap;
	const auto centered = [&](sf::Vector2f size, float top) {
		return sf::FloatRect{ { (canvas.x - size.x) * 0.5f, top }, size };
	};
	const auto offset = [&](sf::FloatRect& rect, sf::Vector2f delta) {
		rect.position += delta;
		rect.position.x = std::clamp(rect.position.x, 0.f, std::max(0.f, canvas.x - rect.size.x));
		rect.position.y = std::clamp(rect.position.y, 0.f, std::max(0.f, canvas.y - rect.size.y));
	};
	HudLayout layout;
	layout.phase = centered({ std::min(config.phase.x, canvas.x - 2.f * margin), config.phase.y }, margin);
	offset(layout.phase, placement.phaseOffset);
	const float minRow = ui.fontHint + placement.minRowPadding;
	const auto minHeight = [&](const BattleUiStyle::Portrait& portrait, float rows) {
		const float header = ui.fontSmall + std::max(placement.minHeaderPadding, portrait.headerPadding + style.gauge.bottomPadding);
		return header + rows * std::max(minRow, ui.fontHint + style.gauge.maxHeight + portrait.barBottomGap);
	};
	const sf::Vector2f actor{ std::min(config.actor.x, canvas.x * placement.maxCardWidthRatio), std::max(config.actor.y, minHeight(style.actor, 3.f)) };
	const sf::Vector2f target{ std::min(config.target.x, canvas.x * placement.maxCardWidthRatio), std::max(config.target.y, minHeight(style.target, 1.f)) };
	layout.actor = { { margin, bottom - actor.y }, actor };
	layout.target = { { canvas.x - margin - target.x, bottom - gap - target.y }, target };
	offset(layout.actor, placement.actorOffset);
	offset(layout.target, placement.targetOffset);
	const float reserved = std::max(layout.actor.position.x + actor.x, canvas.x - layout.target.position.x);
	const float centerLimit = std::max(60.f, canvas.x - 2.f * (gap + reserved + std::abs(placement.commandOffset.x)));
	const float commandCount = static_cast<float>(layout.commands.size());
	const sf::Vector2f button{ std::clamp((centerLimit - (commandCount - 1.f) * gap) / commandCount, 1.f, config.command.x), config.command.y };
	const float commandWidth = commandCount * button.x + (commandCount - 1.f) * gap;
	const float commandY = std::clamp(bottom - placement.commandBottomGaps * gap - button.y + placement.commandOffset.y,
		0.f, std::max(0.f, canvas.y - button.y));
	const float commandX = std::clamp((canvas.x - commandWidth) * 0.5f + placement.commandOffset.x,
		0.f, std::max(0.f, canvas.x - commandWidth));
	const bool commands = state == BattleInputState::UnitCommand || state == BattleInputState::ChoosingSkill
		|| state == BattleInputState::ChoosingTarget;
	if (commands)
	{
		for (std::size_t i = 0; i < layout.commands.size(); ++i)
			layout.commands[i] = { { commandX + i * (button.x + gap), commandY }, button };
	}
	if (state == BattleInputState::BattleEnded)
	{
		layout.returnButton = centered({ std::min(centerLimit, placement.returnWidth), button.y }, commandY);
		offset(layout.returnButton, { placement.commandOffset.x, 0.f });
	}
	else
	{
		layout.context = centered({ std::min(config.context.x, centerLimit), config.context.y },
			commands ? commandY - placement.contextGaps * gap - config.context.y : commandY);
		offset(layout.context, placement.contextOffset);
	}

	if (hints.visible && state != BattleInputState::Animating && state != BattleInputState::EnemyThinking)
	{
		const float room = canvas.x - margin - (layout.phase.position.x + layout.phase.size.x) - gap;
		const sf::Vector2f hint{ std::min(hints.width, canvas.x - margin * 2.f), ui.fontHint + hints.heightPadding };
		float top = room < hint.x ? layout.phase.position.y + layout.phase.size.y + gap : margin;
		const auto nextHint = [&]() {
			sf::FloatRect rect{ { canvas.x - margin - hint.x, top }, hint };
			offset(rect, hints.offset);
			top += hint.y + hints.rowGap;
			return rect;
		};
		if (state == BattleInputState::UnitCommand) layout.commandHint = nextHint();
		else if (state != BattleInputState::ChoosingTarget || !battle.attackTargetIds().empty()) layout.selectHint = nextHint();
		if (state != BattleInputState::FreeCursor && (state != BattleInputState::UnitCommand || battle.canDeselectUnit()))
			layout.cancelHint = nextHint();
	}

	if (battle.inputState() == BattleInputState::ChoosingSkill)
	{
		if (const auto* unit = battle.selectedUnit(); unit && !unit->skills.empty())
		{
			const auto maxRows = static_cast<std::size_t>(skills.maxRows);
			const std::size_t rows = std::min(unit->skills.size(), maxRows);
			layout.firstSkill = battle.skillIndex() >= rows ? battle.skillIndex() - rows + 1 : 0;
			const float rowHeight = skills.rowHeight;
			const float width = std::min(centerLimit, skills.width);
			const float padding = std::min(skills.padding, width * 0.45f);
			const float height = rowHeight * static_cast<float>(rows) + 2.f * padding;
			layout.skills = centered({ width, height }, layout.context.position.y - gap - height);
			offset(layout.skills, { placement.contextOffset.x, 0.f });
			for (std::size_t i = 0; i < rows; ++i)
				layout.skillRows.emplace_back(sf::Vector2f{ layout.skills.position.x + padding, layout.skills.position.y + padding + i * rowHeight },
					sf::Vector2f{ width - 2.f * padding, rowHeight });
		}
	}
	return layout;
}

std::optional<BattleHudHit> BattleRenderer::hudHit(const BattleController& battle, const UiResources& ui, sf::Vector2f point) const
{
	const auto layout = hudLayout(battle, ui);
	const auto state = battle.inputState();
	for (std::size_t i = 0; i < layout.skillRows.size(); ++i)
		if (layout.skillRows[i].contains(point)) return BattleHudHit{ BattleHudControl::Skill, layout.firstSkill + i };
	if (layout.commands.front().size.x > 0.f)
	{
		constexpr std::array controls{ BattleHudControl::Attack, BattleHudControl::SkillMenu, BattleHudControl::Defend };
		for (std::size_t i = 0; i < controls.size(); ++i)
			if (layout.commands[i].contains(point))
				return BattleHudHit{ state == BattleInputState::UnitCommand ? controls[i] : BattleHudControl::Surface };
	}
	if (state == BattleInputState::BattleEnded && layout.returnButton.contains(point))
		return BattleHudHit{ BattleHudControl::Return };
	if (layout.phase.contains(point) || layout.context.contains(point)
		|| layout.commandHint.contains(point) || layout.selectHint.contains(point) || layout.cancelHint.contains(point)
		|| (battle.selectedUnit() && layout.actor.contains(point))
		|| (layout.target.contains(point) && previewTarget(battle))
		|| layout.skills.contains(point))
		return BattleHudHit{};
	return std::nullopt;
}
}
