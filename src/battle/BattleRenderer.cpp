#include "BattleRenderer.hpp"
#include "BattleCharacterAssets.hpp"
#include "BattleController.hpp"
#include "BattleTargeting.hpp"
#include "BattleSkills.hpp"
#include "../model/Character.hpp"
#include "../model/Localization.hpp"
#include "../render/CharacterFrame.hpp"
#include "../render/IsometricProjection.hpp"
#include "../render/ObjectShadows.hpp"
#include "../model/MapFile.hpp"
#include "../manager/MapManger.hpp"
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
	ObjectShadow,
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
	float blobRadius = 0.f;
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

void drawUnitMarker(sf::RenderTarget& out, const BattleUnit& unit, int visibleHp, sf::Vector2f head,
	float width, bool selected, const BattleUiStyle& style)
{
	const auto& hp = style.unitHp;
	const auto& arrow = style.arrow;
	const auto block = [&](sf::Vector2f position, sf::Vector2f size, sf::Color color) {
		sf::RectangleShape shape(size);
		shape.setPosition(position);
		shape.setFillColor(color);
		out.draw(shape);
	};
	const sf::Vector2f top = head + hp.offset - sf::Vector2f{ 0.f, hp.height };
	if (hp.visible)
	{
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

BattleRenderer::BattleRenderer(BattleCharacterAssets& assets, const MapManger& maps)
	: assets_(assets), maps_(maps)
{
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

BattleViewRect BattleRenderer::viewBounds(const BattleMapDefinition& map, const BattleViewMetrics& metrics) const
{
	BattleProjection projection(metrics);
	return projection.boardBounds(map);
}

std::optional<Cell> BattleRenderer::unitAt(const BattleController& battle, sf::Vector2f local) const
{
	const auto state = battle.inputState();
	if (state != BattleInputState::FreeCursor && state != BattleInputState::UnitCommand
		&& state != BattleInputState::ChoosingTarget) return std::nullopt;
	for (auto it = unitSprites_.rbegin(); it != unitSprites_.rend(); ++it)
	{
		const auto* unit = battle.session().unit(it->id);
		if (!unit || unit->turnState == UnitTurnState::Defeated) continue;
		if (state == BattleInputState::ChoosingTarget)
		{
			const auto& targets = battle.attackTargetIds();
			if (std::find(targets.begin(), targets.end(), it->id) == targets.end()) continue;
		}
		const auto& sprite = it->sprite;
		const auto point = sprite.getInverseTransform().transformPoint(local);
		if (!sprite.getLocalBounds().contains(point)) continue;
		const auto* texture = &sprite.getTexture();
		auto [cached, added] = hitImages_.try_emplace(texture);
		if (added) cached->second = texture->copyToImage();
		const auto pixel = sprite.getTextureRect().position + sf::Vector2i(point);
		if (cached->second.getPixel(sf::Vector2u(pixel)).a >= 128) return unit->cell;
	}
	return std::nullopt;
}

void BattleRenderer::draw(sf::RenderTarget& out, const BattleController& battle,
	const BattleProjection& projection, sf::Vector2f origin, const UiResources& ui,
	const ObjectShadows* shadows, const ShadowSettings& settings)
{
	const auto& style = ui.battleHud.style;
	const auto& tiles = style.tiles;
	const BattleSession& session = battle.session();
	const BattleBoard& board = session.board();
	const BattleMapDefinition& map = battle.mapDefinition();
	const BattleViewMetrics& metrics = projection.metrics();
	const auto state = battle.inputState();
	const bool targeting = state == BattleInputState::ChoosingTarget;
	const bool facing = state == BattleInputState::ChoosingFacing;
	const bool showGrid = state == BattleInputState::UnitCommand || targeting || facing;
	if (map.width != board.width() || map.height != board.height())
		maptool::fail("battle map definition size does not match the board");
	if (static_cast<int>(map.tiles.size()) != map.height)
		maptool::fail("battle map tiles height mismatch");

	const bool fieldMap = map.fieldMovement;
	const auto& cliffStyle = fieldMap ? map.fieldCliff : maps_.config().cliff;
	const sf::Texture* fieldCliff = nullptr;
	int fieldCliffPanel = 0;
	int fieldCliffPanels = 0;
	const auto& leftTint = cliffStyle.leftTint;
	const auto& rightTint = cliffStyle.rightTint;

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
			// In a field encounter only a rise can cover actors on lower ground behind it.
			// Group the remaining tops by height so their shadows follow all overlapping tiles.
			const bool sortedRise = info.elevation > 0 && (!fieldCliffs
				|| info.elevation > haloAt(x - 1, y) || info.elevation > haloAt(x, y - 1));
			const ProjectedPoint ground = projection.project(static_cast<float>(x), static_cast<float>(y), 0.f);
			const float depthY = sortedRise ? origin.y + ground.y - metrics.tileHeight * 0.25f : -1000000.f + elev;
			const float depthX = sortedRise ? origin.x + ground.x : 0.f;
			const int baseId = stable++;

			const int elevRight = fieldCliffs ? haloAt(x + 1, y) : neighborElevation(board, cell, 1, 0, map.drawOuterCliffs);
			const int elevDown = fieldCliffs ? haloAt(x, y + 1) : neighborElevation(board, cell, 0, 1, map.drawOuterCliffs);
			const int dropRight = info.elevation - elevRight;
			const int dropDown = info.elevation - elevDown;
			const float halfW = metrics.tileWidth * 0.5f;
			const float halfH = metrics.tileHeight * 0.5f;
			const sf::Vector2f topCenter{ screenX, screenY };
			const sf::Vector2f front{ topCenter.x, topCenter.y + halfH };

			if (fieldMap || map.fieldTiles)
			{
				const auto pushCliff = [&](sf::Vector2f a, sf::Vector2f b, int drop, int sample, sf::Color shade, int stableOffset)
				{
					if (drop <= 0) return;
					if (!fieldCliff)
					{
						fieldCliff = &tileTexture(cliffStyle.image);
						const auto strip = fieldCliff->getSize();
						if (strip.y == 0 || strip.x == 0 || strip.x % strip.y != 0)
							maptool::fail("cliff strip must contain square material samples");
						fieldCliffPanel = static_cast<int>(strip.y);
						fieldCliffPanels = static_cast<int>(strip.x / strip.y);
					}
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
				pushCliff({ topCenter.x - halfW, topCenter.y }, front, dropDown, fieldX, { leftTint.r, leftTint.g, leftTint.b }, 100);
				pushCliff(front, { topCenter.x + halfW, topCenter.y }, dropRight,
					rightSample < 0 ? 0 : rightSample, { rightTint.r, rightTint.g, rightTint.b }, 0);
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
					cliffFace(tileTexture(map.terrainImages.cliffRight), false, sf::Color::White, step, 0);
				for (int step = 0; step < dropDown; ++step)
					cliffFace(tileTexture(map.terrainImages.cliffLeft), true, sf::Color::White, step, 100);
			}

			const auto& tileId = map.tiles[static_cast<std::size_t>(y)][static_cast<std::size_t>(x)];
			const sf::Texture* top = nullptr;
			bool mirrorSlope = false;
			if (!fieldMap && !map.fieldTiles && !info.slopeDirection.empty())
			{
				if (info.slopeDirection == "up" || info.slopeDirection == "left")
					top = &tileTexture(map.terrainImages.slopeBack);
				else
					top = &tileTexture(map.terrainImages.slopeFront);
				mirrorSlope = (info.slopeDirection == "right" || info.slopeDirection == "up");
			}
			else
			{
				const auto image = map.tileImages.find(tileId);
				if (image == map.tileImages.end()) maptool::fail("battle tile image missing for " + tileId);
				top = &tileTexture(image->second);
			}

			const sf::Vector2f size(top->getSize());
			if (fieldCliffs && sortedRise && size.x == 2.f * size.y)
			{
				// A separately sorted tile must not paint its texture's extra margin
				// over neighboring shadows. Clip its top to the same diamond as the mask.
				QuadPayload surface;
				surface.texture = top;
				surface.verts[0] = { {screenX, screenY - halfH}, sf::Color::White, {size.x * .5f, 0.f} };
				surface.verts[1] = { {screenX - halfW, screenY}, sf::Color::White, {0.f, size.y * .5f} };
				surface.verts[2] = { {screenX + halfW, screenY}, sf::Color::White, {size.x, size.y * .5f} };
				surface.verts[3] = { front, sf::Color::White, {size.x * .5f, size.y} };
				pushQuad(depthY, depthX, BattleDrawLayer::TileTop, baseId, std::move(surface));
			}
			else
			{
				SpritePayload topSprite;
				topSprite.texture = top;
				topSprite.textureRect = sf::IntRect({ 0, 0 }, sf::Vector2i(top->getSize()));
				const float topScale = metrics.tileWidth / size.x;
				topSprite.originX = size.x * 0.5f;
				topSprite.originY = size.y - metrics.tileHeight / (2.f * topScale);
				topSprite.x = screenX;
				topSprite.y = screenY;
				topSprite.scaleX = (mirrorSlope ? -1.f : 1.f) * topScale;
				topSprite.scaleY = topScale;
				pushSprite(depthY, depthX, BattleDrawLayer::TileTop, baseId, topSprite);
			}
			if (shadows)
			{
				QuadPayload shade;
				shade.texture = &shadows->texture();
				shadows->tile(shade.verts, map.cliffSampleOrigin.x + x, map.cliffSampleOrigin.y + y,
					elev, topCenter, { halfW, halfH });
				pushQuad(depthY, depthX, BattleDrawLayer::ObjectShadow, baseId, std::move(shade));
			}
			if (showGrid && info.enterable)
			{
				pushDiamond(depthY, depthX, BattleDrawLayer::GroundOverlay, baseId, screenX, screenY, tiles.grid);
			}

			if (fieldCliffs && info.elevation > 0)
			{
				const sf::Color light{ 249, 232, 142, static_cast<std::uint8_t>(std::min(36, 12 * info.elevation)) };
				QuadPayload turf;
				turf.verts[0] = { { topCenter.x, topCenter.y - halfH }, light };
				turf.verts[1] = { { topCenter.x - halfW, topCenter.y }, light };
				turf.verts[2] = { { topCenter.x + halfW, topCenter.y }, light };
				turf.verts[3] = { front, light };
				pushQuad(depthY, depthX, BattleDrawLayer::TileTint, baseId + 1, std::move(turf));
			}
			if (!settings.contact && !settings.ambient) continue;
			const auto riseBehind = [&](Cell neighbor) {
				if (fieldCliffs) return haloAt(neighbor.x, neighbor.y) - info.elevation;
				if (!board.inBounds(neighbor) || !info.slopeDirection.empty()
					|| !board.at(neighbor).slopeDirection.empty()) return 0;
				return board.at(neighbor).elevation - info.elevation;
			};
			const sf::Vector2f back{ topCenter.x, topCenter.y - halfH };
			const auto drawBand = [&](const auto& vertices) {
				QuadPayload band;
				std::copy_n(vertices, 4, band.verts);
				pushQuad(depthY, depthX, BattleDrawLayer::TileTint, baseId + 2, std::move(band));
			};
			shadeBank(back, { screenX - halfW, screenY }, riseBehind({ x - 1, y }), settings, drawBand);
			shadeBank(back, { screenX + halfW, screenY }, riseBehind({ x, y - 1 }), settings, drawBand);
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

	if (facing)
	{
		for (const Cell step : { Cell{ -1, 0 }, Cell{ 1, 0 }, Cell{ 0, -1 }, Cell{ 0, 1 } })
		{
			const Cell cell = battle.selectedUnit()->cell + step;
			if (board.inBounds(cell))
				markCell(cell, BattleDrawLayer::GroundOverlay, 250000 + cell.y * board.width() + cell.x,
					step == battle.facing() ? tiles.cursorAlly : tiles.move);
		}
	}
	const auto* attackerUnit = targeting ? battle.selectedUnit() : nullptr;
	if (const auto* skill = battle.targetingSkill(); attackerUnit && skill)
	{
		const Cell origin = attackerUnit->cell;
		const int range = std::min(skill->range, board.width() + board.height());
		for (int y = std::max(0, origin.y - range); y <= std::min(board.height() - 1, origin.y + range); ++y)
		for (int x = std::max(0, origin.x - range); x <= std::min(board.width() - 1, origin.x + range); ++x)
		{
			const Cell cell{ x, y };
			if (!BattleTargeting::inAttackRange(origin, cell, range)) continue;
			markCell(cell, BattleDrawLayer::GroundOverlay, 200000 + cell.y * board.width() + cell.x,
				skill->target == SkillTarget::Ally ? tiles.skillAlly : tiles.attackRange);
		}
		if (skill->radius > 0 && battle.targetUnit())
		{
			const Cell center = battle.targetUnit()->cell;
			const int radius = std::min(skill->radius, board.width() + board.height());
			for (int y = std::max(0, center.y - radius); y <= std::min(board.height() - 1, center.y + radius); ++y)
			for (int x = std::max(0, center.x - radius); x <= std::min(board.width() - 1, center.x + radius); ++x)
			{
				const Cell cell{ x, y };
				if (manhattan(cell, center) <= radius)
					markCell(cell, BattleDrawLayer::GroundMarker, 350000 + y * board.width() + x,
						skill->target == SkillTarget::Ally ? tiles.cursorAlly : tiles.cursorAttack);
			}
		}
	}
	if (targeting)
	{
		for (const auto id : battle.attackTargetIds())
		{
			const auto* unit = session.unit(id);
			if (!unit) continue;
			const auto& tile = unit->team == Team::Player ? tiles.cursorAlly : tiles.attackTarget;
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
			if (const auto* target = battle.targetUnit(); attackerUnit && target && target->team == Team::Enemy)
				tile = &tiles.cursorAttack;
		}
		markCell(cursor, BattleDrawLayer::GroundMarker, 400002, *tile);
	}

	const float objectScale = static_cast<float>(maps_.objectScale());
	for (const BattleProp& prop : map.props)
	{
		const sf::Texture& texture = tileTexture(prop.image);
		const ProjectedPoint foot = projection.project(prop.footX, prop.footY, prop.elevation);
		const ProjectedPoint sort = projection.project(prop.sortX, prop.sortY, 0.f);
		const float propScale = metrics.tileWidth / (IsometricMetrics{}.tileWidth * objectScale);
		SpritePayload sprite;
		sprite.texture = &texture;
		sprite.textureRect = sf::IntRect({ 0, 0 },
			{ static_cast<int>(texture.getSize().x), static_cast<int>(texture.getSize().y) });
		sprite.originX = prop.originX * objectScale;
		sprite.originY = prop.originY * objectScale;
		sprite.x = origin.x + foot.x;
		sprite.y = origin.y + foot.y;
		sprite.scaleX = propScale;
		sprite.scaleY = propScale;
		// A deck is part of the walking surface. Never paint it over a unit or a marker.
		pushSprite(prop.ground ? -100000.f : origin.y + sort.y, origin.x + sort.x, BattleDrawLayer::Object, stable++, sprite);
	}

	struct Marker { const BattleUnit* unit; int hp; sf::Vector2f frameTop, head; bool showBar; };
	std::vector<Marker> markers;
	markers.reserve(session.units().size());
	const auto& sheet = assets_.sheet();
	auto drawUnit = [&](const BattleUnit& unit, const BattleUnitVisualState& visual, int stableId)
	{
		const ProjectedPoint foot = projection.project(visual.visualX + visual.offsetX, visual.visualY + visual.offsetY, visual.elevation);
		const ProjectedPoint sortFoot = projection.project(visual.visualX, visual.visualY, 0.f);
		const float screenX = origin.x + foot.x;
		const float screenY = origin.y + foot.y;

		const auto direction = facing && selected == &unit ? battleDirection(battle.facing()) : visual.direction;
		const ResolvedBattleAnimation resolved = assets_.resolveAnimation(
			unit.actorDefinitionId, visual.pose, direction);
		const Animation& animation = *resolved.animation;
		const auto& sprites = assets_.spriteSheet(animation);
		const auto& texture = sprites.texture;
		const int frame = animationFrame(animation, visual.elapsed);
		const Character& body = assets_.character(unit.actorDefinitionId);

		SpritePayload sprite;
		sprite.texture = &texture;
		const CharacterFrame layout(sheet, animation, texture.getSize());
		sprite.textureRect = layout.rect(frame);
		// Negative scale flips around the origin, so keep the foot anchor as origin.
		// Non-centered anchors still stay planted because the flip is around that point.
		const auto anchor = animation.anchorForFrame(frame, body.anchor);
		const auto originInPixels = layout.origin(anchor);
		sprite.originX = originInPixels.x;
		sprite.originY = originInPixels.y;
		sprite.x = screenX;
		sprite.y = screenY;
		const auto scale = layout.scale(resolved.mirrored);
		const float heightScale = 1.f - .25f * visual.squash;
		sprite.scaleX = scale.x * (1.f + .13f * visual.squash);
		sprite.scaleY = scale.y * heightScale;
		const bool acted = unit.turnState == UnitTurnState::Acted;
		const float dim = acted ? 0.72f : 1.f;
		const std::uint8_t alpha = static_cast<std::uint8_t>(std::clamp(visual.alpha, 0.f, 255.f));
		sprite.color = sf::Color(
			static_cast<std::uint8_t>(255.f * dim),
			static_cast<std::uint8_t>(255.f * dim),
			static_cast<std::uint8_t>(255.f * dim),
			alpha);
		if (visual.dashing)
		{
			const auto step = facingStep(direction);
			const auto offset = projection.project(static_cast<float>(step.x), static_cast<float>(step.y));
			for (int i = 3; i > 0; --i)
			{
				auto trail = sprite;
				trail.x -= i * offset.x * 0.22f;
				trail.y -= i * offset.y * 0.22f;
				trail.color.a = static_cast<std::uint8_t>(132 - i * 32);
				pushSprite(origin.y + sortFoot.y, origin.x + sortFoot.x, BattleDrawLayer::Unit, stableId, trail);
			}
		}
		if (settings.blob) sprite.blobRadius = blobShadowRadius(body.collisionRadius);
		pushSprite(origin.y + sortFoot.y, origin.x + sortFoot.x, BattleDrawLayer::Unit, stableId, sprite);
		// A lethal hit can start a fade before its damage number has finished rising.
		const bool showBar = visual.hp > 0 || visual.alpha == 255.f;
		if (showBar || visual.popup || visual.hitLabel != HitLabel::None)
		{
			const sf::Vector2f frameTop{ screenX, screenY - anchor.y };
			const sf::Vector2f head{ screenX, screenY - (anchor.y - sprites.topInsets.at(frame)) * heightScale };
			markers.push_back({ &unit, visual.hp, frameTop, head, showBar });
		}
	};
	for (const auto& unit : session.units())
	{
		const auto* visual = battle.presentation().visual(unit.id);
		if (visual && visual->visible) drawUnit(unit, *visual, static_cast<int>(unit.id));
	}

	std::stable_sort(items.begin(), items.end(), drawOrder);

	unitSprites_.clear();
	auto drawSprite = [&](const SpritePayload& spritePayload, const BattleDrawItem& item)
	{
		sf::Sprite sprite(*spritePayload.texture, spritePayload.textureRect);
		sprite.setOrigin({ spritePayload.originX, spritePayload.originY });
		sprite.setScale({ spritePayload.scaleX, spritePayload.scaleY });
		sprite.setPosition({ spritePayload.x, spritePayload.y });
		sprite.setColor(spritePayload.color);
		if (spritePayload.blobRadius > 0.f)
			drawBlobShadow(out, sprite.getPosition(), spritePayload.blobRadius, spritePayload.color.a / 255.f);
		out.draw(sprite);
		if (interactive && item.layer == BattleDrawLayer::Unit)
		{
			sprite.move(-origin);
			unitSprites_.push_back({ static_cast<BattleUnitId>(item.stableId), sprite });
		}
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
			drawSprite(*spritePayload, item);
		else if (const auto* quad = std::get_if<QuadPayload>(&item.payload))
		{
			sf::RenderStates states;
			states.texture = quad->texture;
			out.draw(quad->verts, 4, sf::PrimitiveType::TriangleStrip, states);
		}
	}
	const auto& shot = battle.presentation().effect();
	const bool foreground = shot && shot->motion.visual->aboveBars;
	const auto renderShot = [&] {
		auto point = [&](BattleUnitId id, float height) {
			const auto& v = *battle.presentation().visual(id);
			const auto foot = projection.project(v.visualX, v.visualY, v.elevation);
			return origin + sf::Vector2f(foot.x, foot.y - height);
		};
		auto hand = point(shot->source, shot->motion.visual->sourceHeight);
		const auto aim = point(shot->target, shot->motion.visual->targetHeight);
		hand.x += aim.x < hand.x ? -20.f : 20.f;
		drawAttackEffect(out, hand, aim, *shot);
	};
	if (shot && !foreground) renderShot();
	if (state == BattleInputState::UnitCommand && selected && selected->cell != cursor)
	{
		const auto path = BattlePathfinder::reconstructPath(battle.moveTiles(), selected->cell, cursor, board.width());
		sf::CircleShape dot(metrics.tileHeight * .065f, 4);
		dot.setOrigin({ dot.getRadius(), dot.getRadius() });
		dot.setFillColor(tiles.cursor.outline);
		dot.setOutlineColor(style.unitHp.track);
		dot.setOutlineThickness(1.f);
		for (std::size_t i = 1; i < path.size(); ++i)
		{
			const auto cell = path[i];
			const auto p = projection.project(float(cell.x), float(cell.y), float(board.at(cell).elevation));
			dot.setPosition(origin + sf::Vector2f{ p.x, p.y });
			out.draw(dot);
		}
	}
	const auto& hp = style.unitHp;
	const float barWidth = metrics.tileWidth * hp.widthRatio;
	const float spacing = barWidth + 3.f * hp.border; // Two outlines and a border-sized gap.
	auto numberedTargets = battle.elementTargets();
	if (numberedTargets.empty()) numberedTargets = battle.statusTargets();
	for (const auto& marker : markers)
	{
		if (!marker.showBar) continue;
		const auto& unit = *marker.unit;
		auto head = marker.head;
		// Share a small edge overlap equally. Keep bars near their units as sprites cross.
		for (const auto& other : markers)
		{
			if (!other.showBar) continue;
			const auto delta = marker.head - other.head;
			if (std::abs(delta.y) >= hp.height + 2.f * hp.border) continue;
			const float dx = std::abs(delta.x);
			if (dx < barWidth * 0.5f || dx >= spacing) continue;
			head.x += std::copysign((spacing - dx) * 0.5f, delta.x);
		}
		if (marker.hp > 0 || !foreground || unit.id != shot->target)
			drawUnitMarker(out, unit, marker.hp, head, barWidth, unit.id == session.activeId(), style);
		if (ui.available() && numberedTargets.size() > 1)
		{
			const auto it = std::find(numberedTargets.begin(), numberedTargets.end(), unit.id);
			if (it == numberedTargets.end()) continue;
			const auto center = head + hp.offset - sf::Vector2f{barWidth * .5f + 10.f, hp.height * .5f};
			sf::CircleShape badge(11.f);
			badge.setOrigin({11.f,11.f});
			badge.setPosition(center);
			badge.setFillColor(hp.track);
			badge.setOutlineThickness(1.5f);
			badge.setOutlineColor(style.command.selected);
			out.draw(badge);
			sf::Text number(ui.font(), std::to_string(it - numberedTargets.begin() + 1), 17);
			number.setOrigin(number.getLocalBounds().getCenter());
			number.setPosition(center);
			number.setFillColor(style.command.selected);
			out.draw(number);
		}
	}
	// Floating damage numbers always remain above the effect.
	if (foreground) renderShot();
	std::vector<sf::FloatRect> labels;
	for (const auto& marker : markers)
	{
		const auto& visual = *battle.presentation().visual(marker.unit->id);
		if (ui.available() && (visual.popup != 0 || visual.hitLabel != HitLabel::None))
		{
			const bool critical = visual.hitLabel == HitLabel::Critical;
			std::string text = (visual.popup > 0 ? "+" : "") + std::to_string(visual.popup);
			if (critical) text = localizedText("battle.roll.critical") + " " + text;
			if (visual.hitLabel == HitLabel::Survived)
				text = localizedText("battle.trait.survived") + (visual.popup ? " " + text : "");
			if (visual.hitLabel == HitLabel::Miss) text = localizedText("battle.roll.evade");
			if (visual.hitLabel == HitLabel::Immune) text = localizedText("battle.roll.immune");
			if (!visual.statusTag.empty())
			{
				using Outcome = BattleEvent::StatusResult;
				const auto caption = visual.statusResult == Outcome::Blocked ? localizedText("battle.roll.immune") :
					visual.statusResult == Outcome::Resisted ? localizedText("battle.status.resisted") :
					localizedText("status." + visual.statusTag + ".name", visual.statusTag);
				text = (visual.popup || visual.hitLabel == HitLabel::Survived) ? text + "  " + caption : caption;
			}
			sf::Text value(ui.font(), sf::String::fromUtf8(text.begin(), text.end()), static_cast<unsigned>(ui.fontBody));
			const auto bounds = value.getLocalBounds();
			value.setOrigin(bounds.position + bounds.size * .5f);
			auto origin = marker.frameTop - sf::Vector2f{ 0.f, 24.f };
			// Longer combat labels can span an adjacent unit's HP bar on a diagonal.
			if (hp.visible && (visual.hitLabel != HitLabel::None || !visual.statusTag.empty()))
			{
				for (const auto& other : markers)
				{
					if (!other.showBar || other.hp <= 0) continue;
					const auto bar = other.head + hp.offset;
					if (std::abs(bar.x - origin.x) > (barWidth + bounds.size.x) * .5f + hp.border) continue;
					const auto clearY = bar.y - hp.height - hp.border - bounds.size.y * .5f - 5.f;
					if (bar.y >= origin.y - bounds.size.y) origin.y = std::min(origin.y, clearY);
				}
			}
			origin.y -= visual.popupRise;
			// Keep simultaneous area results readable even when two units share a screen column.
			const sf::Vector2f padded = bounds.size + sf::Vector2f{10.f, 10.f};
			sf::FloatRect area{origin - padded * .5f, padded};
			for (const auto& prior : labels)
				if (area.findIntersection(prior)) area.position.y = prior.position.y - area.size.y;
			labels.insert(std::lower_bound(labels.begin(), labels.end(), area, [](const auto& a, const auto& b) {
				return a.position.y > b.position.y;
			}), area);
			origin.y = area.getCenter().y;
			value.setPosition(origin);
			value.setFillColor(critical ? style.command.selected : visual.popup > 0 ? style.unitHp.ally : sf::Color::White);
			value.setOutlineColor(style.unitHp.track);
			value.setOutlineThickness(2.f);
			out.draw(value);
		}
	}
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
	if (state == BattleInputState::BattleEnded || battle.session().tactics().teamTurns)
	{
		layout.phase = centered({ std::min(config.phase.x, canvas.x - 2.f * margin), config.phase.y }, margin);
		offset(layout.phase, placement.phaseOffset);
	}
	const float minRow = ui.fontHint + placement.minRowPadding;
	const auto& portrait = style.actor;
	const float header = ui.fontSmall + std::max(placement.minHeaderPadding, portrait.headerPadding + style.gauge.bottomPadding);
	const float row = std::max(minRow, ui.fontHint + style.gauge.maxHeight + portrait.barBottomGap);
	const sf::Vector2f cardSize{ std::min(config.actor.x, canvas.x * placement.maxCardWidthRatio),
		std::max(config.actor.y, header + 2.f * row) };
	layout.actor = { { margin, bottom - cardSize.y }, cardSize };
	layout.target = { { canvas.x - margin - cardSize.x, bottom - cardSize.y }, cardSize };
	offset(layout.actor, placement.actorOffset);
	offset(layout.target, placement.targetOffset);
	const float reserved = std::max(layout.actor.position.x + cardSize.x, canvas.x - layout.target.position.x);
	const float centerLimit = std::max(60.f, canvas.x - 2.f * (gap + reserved + std::abs(placement.commandOffset.x)));
	const float commandCount = static_cast<float>(layout.commands.size());
	const sf::Vector2f button{ std::clamp((centerLimit - (commandCount - 1.f) * gap) / commandCount, 1.f, config.command.x), config.command.y };
	const float commandWidth = commandCount * button.x + (commandCount - 1.f) * gap;
	const float commandY = std::clamp(bottom - placement.commandBottomGaps * gap - button.y + placement.commandOffset.y,
		0.f, std::max(0.f, canvas.y - button.y));
	const float commandX = std::clamp((canvas.x - commandWidth) * 0.5f + placement.commandOffset.x,
		0.f, std::max(0.f, canvas.x - commandWidth));
	const bool commands = state == BattleInputState::UnitCommand || state == BattleInputState::ChoosingSkill
		|| state == BattleInputState::ChoosingTarget || state == BattleInputState::ChoosingFacing;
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
		top = std::max(top, hintTop_);
		const auto nextHint = [&]() {
			sf::FloatRect rect{ { canvas.x - margin - hint.x, top }, hint };
			offset(rect, hints.offset);
			top += hint.y + hints.rowGap;
			return rect;
		};
		if (state == BattleInputState::UnitCommand || (state == BattleInputState::FreeCursor && battle.session().tactics().teamTurns))
			layout.commandHint = nextHint();
		else if (state != BattleInputState::ChoosingTarget || !battle.attackTargetIds().empty()) layout.selectHint = nextHint();
		if (state != BattleInputState::FreeCursor && (state != BattleInputState::UnitCommand || battle.canCancelCommand()))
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
