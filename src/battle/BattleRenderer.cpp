#include "BattleRenderer.hpp"
#include "BattleCharacterAssets.hpp"
#include "BattleController.hpp"
#include "BattleTargeting.hpp"
#include "BattleResolver.hpp"
#include "BattleRules.hpp"
#include "BattleSkills.hpp"
#include "../model/Character.hpp"
#include "../model/Localization.hpp"
#include "../render/ArtPalette.hpp"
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
#include <random>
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
	Fallen,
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
	float defeatProgress = -1.f;
	float visibleHeight = 0.f;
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

void drawBattleBackdrop(sf::RenderTarget& out, const BattleUiStyle::Backdrop& style, sf::Vector2f canvas)
{
	// Work in screen coordinates so panning or zooming the board never moves the stars.
	const auto& view = out.getView();
	sf::RenderStates state;
	state.transform.translate(view.getCenter() - view.getSize() * .5f);
	state.transform.scale(view.getSize().componentWiseDiv(canvas));
	const auto center = canvas * .5f;
	const sf::Vertex corners[] = {
		{{0.f, 0.f}, style.edge}, {{canvas.x, 0.f}, style.edge},
		{{0.f, canvas.y}, style.edge}, {canvas, style.edge}
	};
	out.draw(corners, 4, sf::PrimitiveType::TriangleStrip, state);
	std::array<sf::Vertex, 50> glow;
	glow.front() = {center, style.center};
	for (std::size_t i = 1; i < glow.size(); ++i)
	{
		const auto ray = sf::Vector2f{1.f, sf::degrees(360.f * (i - 1) / (glow.size() - 2))};
		glow[i] = {center + ray.componentWiseMul(canvas) * .64f, style.edge};
	}
	out.draw(glow.data(), glow.size(), sf::PrimitiveType::TriangleFan, state);

	// A fixed visual pattern, independent of encounter seeds and combat rolls.
	std::minstd_rand random(17);
	const auto sample = [&] { return static_cast<float>(random()) / random.max(); };
	std::vector<sf::Vertex> stars;
	stars.reserve(style.stars * 6);
	for (int i = 0; i < style.stars; ++i)
	{
		const sf::Vector2f p{std::round(sample() * canvas.x), std::round(sample() * canvas.y)};
		auto tint = style.star;
		tint.a = static_cast<std::uint8_t>(tint.a * (.28f + sample() * .72f));
		const float radius = i % 11 == 0 ? 2.5f + sample() * 2.5f : .7f + sample() * 1.2f;
		const sf::Vector2f dx{radius * .75f, 0.f}, dy{0.f, radius};
		if (radius > 2.f) drawUiStar(out, state.transform.transformPoint(p), radius * view.getSize().y / canvas.y, tint);
		else stars.insert(stars.end(), {
			{p - dx, tint}, {p - dy, tint}, {p + dx, tint},
			{p - dx, tint}, {p + dy, tint}, {p + dx, tint}
		});
	}
	if (!stars.empty()) out.draw(stars.data(), stars.size(), sf::PrimitiveType::Triangles, state);
}

void drawUnitMarker(sf::RenderTarget& out, const BattleUnit& unit, int visibleHp, sf::Vector2f head,
	float width, float barOpacity, bool selected, const BattleUiStyle& style)
{
	const auto& hp = style.unitHp;
	const auto& arrow = style.arrow;
	const auto block = [&](sf::Vector2f position, sf::Vector2f size, sf::Color color) {
		sf::RectangleShape shape(size);
		shape.setPosition(position);
		color.a = static_cast<std::uint8_t>(color.a * barOpacity);
		shape.setFillColor(color);
		out.draw(shape);
	};
	const sf::Vector2f top = head + hp.offset - sf::Vector2f{ 0.f, hp.height };
	if (hp.visible && barOpacity > 0.f)
	{
		const sf::Vector2f bar{ top.x - width * 0.5f, top.y };
		const float fraction = unit.base.maxHp > 0 ? std::clamp(static_cast<float>(visibleHp) / unit.base.maxHp, 0.f, 1.f) : 0.f;
		block(bar - sf::Vector2f{ hp.border, hp.border }, { width + 2.f * hp.border, hp.height + 2.f * hp.border }, hp.track);
		block(bar, { width * fraction, hp.height }, unit.team == Team::Player ? hp.ally : hp.enemy);
		block(bar, { width * fraction, std::min(hp.height, hp.highlightHeight) }, hp.highlight);
		if (unit.shield > 0 && unit.base.maxHp > 0)
		{
			const float ratio = std::min(1.f, static_cast<float>(unit.shield) / unit.base.maxHp);
			const float height = hp.height * .5f;
			const sf::Vector2f start{ bar.x, bar.y + hp.height + hp.border };
			block(start - sf::Vector2f{hp.border, 0.f}, {width + 2.f * hp.border, height + hp.border}, hp.track);
			block(start, {std::max(1.f, width * ratio), height}, hp.shield);
		}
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
	sf::Texture texture;
	if (!loadArtTexture(texture, image)) maptool::fail("cannot load battle tile image " + key);
	texture.setSmooth(false);
	Log::info("loaded battle tile " + key);
	return tileTextures_.emplace(key, std::move(texture)).first->second;
}

BattleViewRect BattleRenderer::viewBounds(const BattleMapDefinition& map, const BattleViewMetrics& metrics) const
{
	BattleProjection projection(metrics);
	return projection.boardBounds(map);
}

const sf::Image& BattleRenderer::spritePixels(const sf::Texture& texture) const
{
	auto [cached, added] = spriteImages_.try_emplace(&texture);
	if (added) cached->second = texture.copyToImage();
	return cached->second;
}

std::optional<Cell> BattleRenderer::unitAt(const BattleController& battle, sf::Vector2f local) const
{
	const auto state = battle.inputState();
	// ChoosingMove picks the ground diamond even when a sprite covers it.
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
		const auto pixel = sprite.getTextureRect().position + sf::Vector2i(point);
		if (spritePixels(sprite.getTexture()).getPixel(sf::Vector2u(pixel)).a >= 128) return unit->cell;
	}
	return std::nullopt;
}

void BattleRenderer::draw(sf::RenderTarget& out, const BattleController& battle,
	const BattleProjection& projection, sf::Vector2f origin, const UiResources& ui, const sf::View& hudView,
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
	const bool showMoves = state == BattleInputState::UnitCommand || state == BattleInputState::ChoosingMove;
	const bool showGrid = showMoves || targeting || facing;
	if (map.width != board.width() || map.height != board.height())
		maptool::fail("battle map definition size does not match the board");
	if (static_cast<int>(map.tiles.size()) != map.height)
		maptool::fail("battle map tiles height mismatch");

	if (style.backdrop.visible) drawBattleBackdrop(out, style.backdrop, ui.canvas);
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
	if (showMoves)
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
	if (const auto* row = battle.targetingItem(); attackerUnit && row)
	{
		const Cell origin = attackerUnit->cell;
		for (int y = std::max(0,origin.y-row->range); y <= std::min(board.height()-1,origin.y+row->range); ++y)
		for (int x = std::max(0,origin.x-row->range); x <= std::min(board.width()-1,origin.x+row->range); ++x)
			markCell({x,y}, BattleDrawLayer::GroundOverlay, 200000+y*board.width()+x, tiles.skillAlly);
	}
	if (const auto* skill = battle.targetingSkill(); attackerUnit && skill)
	{
		const Cell origin = attackerUnit->cell;
		const int range = skill->target == SkillTarget::Self ? 0 : std::min(BattleTargeting::range(*attackerUnit, *skill), board.width() + board.height());
		for (int y = std::max(0, origin.y - range); y <= std::min(board.height() - 1, origin.y + range); ++y)
		for (int x = std::max(0, origin.x - range); x <= std::min(board.width() - 1, origin.x + range); ++x)
		{
			const Cell cell{ x, y };
			if (cell == origin ? (skill->target != SkillTarget::Self && skill->target != SkillTarget::Friendly)
				: !BattleTargeting::inAttackRange(origin, cell, *skill, *attackerUnit)) continue;
			markCell(cell, BattleDrawLayer::GroundOverlay, 200000 + cell.y * board.width() + cell.x,
				skill->target != SkillTarget::Enemy ? tiles.skillAlly : tiles.attackRange);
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
						skill->target != SkillTarget::Enemy ? tiles.cursorAlly : tiles.cursorAttack);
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

	struct Marker { const BattleUnit* unit; int hp; sf::Vector2f frameTop, head; bool showBar; float footY, swing; };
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
		const bool acted = unit.turnState == UnitTurnState::Acted || unit.turnState == UnitTurnState::Sleeping;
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
		sprite.defeatProgress = visual.defeatProgress;
		sprite.visibleHeight = (anchor.y - sprites.topInsets.at(frame)) * heightScale;
		// Defeated allies leave their cell free for movement and picking.
		const bool fallen = visual.pose == "collapse";
		pushSprite(origin.y + sortFoot.y, origin.x + sortFoot.x, fallen ? BattleDrawLayer::Fallen : BattleDrawLayer::Unit, stableId, sprite);
		const bool showBar = !fallen && visual.defeatProgress < 0.f && (visual.hp > 0 || visual.alpha == 255.f);
		if (showBar || visual.popup || visual.hitLabel != HitLabel::None)
		{
			const sf::Vector2f frameTop{ screenX, screenY - anchor.y };
			const sf::Vector2f head{ screenX, screenY - sprite.visibleHeight };
			// Follow the animation clock, including its contact hold, in either facing.
			const float progress = visual.elapsed * animation.fps / animation.frames;
			const float swing = visual.pose == "battle_basic_melee"
				? std::clamp(2.f - 8.f * std::abs(progress - .5f), 0.f, 1.f) : 0.f;
			markers.push_back({ &unit, visual.hp, frameTop, head, showBar, screenY, swing });
		}
	};
	for (const auto& unit : session.units())
	{
		const auto* visual = battle.presentation().visual(unit.id);
		if (visual && visual->visible) drawUnit(unit, *visual, static_cast<int>(unit.id));
	}

	std::stable_sort(items.begin(), items.end(), drawOrder);

	unitSprites_.clear();
	const auto toHud = [&](sf::Vector2f p) { return out.mapPixelToCoords(out.mapCoordsToPixel(p), hudView); };
	auto drawSprite = [&](const SpritePayload& spritePayload, const BattleDrawItem& item)
	{
		sf::Sprite sprite(*spritePayload.texture, spritePayload.textureRect);
		sprite.setOrigin({ spritePayload.originX, spritePayload.originY });
		sprite.setScale({ spritePayload.scaleX, spritePayload.scaleY });
		sprite.setPosition({ spritePayload.x, spritePayload.y });
		sprite.setColor(spritePayload.color);
		if (spritePayload.blobRadius > 0.f)
			drawBlobShadow(out, sprite.getPosition(), spritePayload.blobRadius, spritePayload.color.a / 255.f);
		if (spritePayload.defeatProgress >= 0.f)
		{
			drawDefeatEffect(out, sprite, spritePayload.visibleHeight, spritePayload.defeatProgress);
			return;
		}
		out.draw(sprite);
		if (interactive && item.layer == BattleDrawLayer::Unit)
		{
			// Anchor the menu to the projected feet. Using the nominal body size keeps
			// the controls still through idle animation, camera zoom and letterboxing.
			const sf::Vector2f halfBody{metrics.characterHeight * .31f, metrics.characterHeight * .40f};
			const auto center = sprite.getPosition() - sf::Vector2f{0.f, halfBody.y};
			const auto topLeft = toHud(center - halfBody);
			const sf::FloatRect bounds{topLeft, toHud(center + halfBody) - topLeft};
			sprite.move(-origin);
			unitSprites_.push_back({ static_cast<BattleUnitId>(item.stableId), sprite, bounds });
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
		// The effect's anchors are independent of the caster's animation.
		auto source = point(shot->source, shot->motion.visual->sourceHeight);
		const auto aim = point(shot->target, shot->motion.visual->targetHeight);
		if (const auto delta = shot->motion.launchDelta)
		{
			// Measure one tile along the selected line, even when a guard takes the hit.
			const Cell cell = session.unit(shot->source)->cell + *delta;
			const auto foot = projection.project(static_cast<float>(cell.x), static_cast<float>(cell.y),
				static_cast<float>(board.at(cell).elevation));
			const auto selected = origin + sf::Vector2f(foot.x, foot.y - shot->motion.visual->targetHeight);
			source += (selected - source) / std::hypot(static_cast<float>(delta->x), static_cast<float>(delta->y));
		}
		else source.x += aim.x < source.x ? -20.f : 20.f;
		drawAttackEffect(out, source, aim, *shot);
		if (shot->phase == EffectPhase::Impact && shot->motion.impactPerTarget)
			for (const auto id : battle.presentation().secondaryImpacts())
				drawAttackEffect(out, source, point(id, shot->motion.visual->targetHeight), *shot);
	};
	if (shot && !foreground) renderShot();
	if (tiles.showPathDots && showMoves && selected && selected->cell != cursor)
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
		float barOpacity = 1.f;
		// Share a small edge overlap equally. Keep bars near their units as sprites cross.
		for (const auto& other : markers)
		{
			if (!other.showBar) continue;
			const auto delta = marker.head - other.head;
			// A short target's bar can cross the attacker's eyes and weapon mid-swing.
			const float barY = head.y + hp.offset.y - hp.height * .5f;
			if (other.swing > 0.f && marker.footY > other.footY && barY > other.head.y && barY < other.footY &&
				std::abs(delta.x + hp.offset.x) < barWidth * .5f + metrics.tileWidth * .3f)
				barOpacity = std::min(barOpacity, 1.f - other.swing);
			if (std::abs(delta.y) >= hp.height + 2.f * hp.border) continue;
			const float dx = std::abs(delta.x);
			if (dx < barWidth * 0.5f || dx >= spacing) continue;
			head.x += std::copysign((spacing - dx) * 0.5f, delta.x);
		}
		if (marker.hp > 0 || !foreground || unit.id != shot->target)
			drawUnitMarker(out, unit, marker.hp, head, barWidth, barOpacity, unit.id == session.activeId(), style);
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
			if (visual.hitLabel == HitLabel::ItemHp) text = localizedText("ui.status.gauges.hp") + " " + text;
			if (visual.hitLabel == HitLabel::ItemMp) text = localizedText("ui.status.gauges.mp") + " " + text;
			if (visual.hitLabel == HitLabel::Survived)
				text = localizedText("battle.trait.survived") + (visual.popup ? " " + text : "");
			if (visual.hitLabel == HitLabel::Miss) text = localizedText("battle.roll.evade");
			if (visual.hitLabel == HitLabel::Immune) text = localizedText("battle.roll.immune");
			if (visual.statusResult == BattleEvent::StatusResult::Cleansed) text = localizedText("battle.remove.cleansed");
			if (visual.statusResult == BattleEvent::StatusResult::Dispelled) text = localizedText("battle.remove.dispelled");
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
			const bool healed = visual.hitLabel == HitLabel::Heal || visual.hitLabel == HitLabel::ItemHp;
			value.setFillColor(critical ? style.command.selected : healed ? style.unitHp.ally :
				visual.hitLabel == HitLabel::ItemMp ? style.gauge.mp : sf::Color::White);
			value.setOutlineColor(style.unitHp.track);
			value.setOutlineThickness(2.f);
			out.draw(value);
		}
	}
}

BattleRenderer::HudLayout BattleRenderer::hudLayout(const BattleController& battle, const UiResources& ui) const
{
	const auto& config = ui.battleHud;
	const auto& style = config.style;
	const auto& placement = style.layout;
	const auto& hints = style.hint;
	const auto canvas = ui.canvas;
	const auto state = battle.inputState();
	const float margin = std::min(config.margin, canvas.x * placement.maxMarginRatio);
	const float gap = config.gap;
	const float bottom = canvas.y - margin;
	const auto centered = [&](sf::Vector2f size, float top) {
		return sf::FloatRect{ { (canvas.x - size.x) * 0.5f, top }, size };
	};
	const auto offset = [&](sf::FloatRect& rect, sf::Vector2f delta) {
		rect.position += delta;
		rect.position.x = std::clamp(rect.position.x, 0.f, std::max(0.f, canvas.x - rect.size.x));
		rect.position.y = std::clamp(rect.position.y, 0.f, std::max(0.f, canvas.y - rect.size.y));
	};
	HudLayout layout;
	const auto& session = battle.session();
	const bool ended = state == BattleInputState::BattleEnded;
	if (ended && !battle.rewards().empty())
	{
		const float width = std::min(canvas.x-2.f*margin,904.f);
		const auto& loot = battle.victoryLoot();
		const std::size_t count = loot.items.size() + (loot.gold > 0 ? 1 : 0);
		const std::size_t columns = (count == 3 || count > 4) ? 3 : 2;
		const auto rows = (count+columns-1)/columns;
		const float content = 156.f*battle.rewards().size() + (count ? 48.f+86.f*rows : 0.f);
		const float height = std::min(canvas.y-2.f*margin,242.f+content);
		layout.result = centered({width,height},(canvas.y-height)*.5f);
		const float scale = std::clamp((height-242.f)/content,0.f,1.f);
		layout.rewardRowHeight = 156.f*scale;
		if (count)
		{
			const float y = layout.result.position.y+139.f+layout.rewardRowHeight*battle.rewards().size();
			layout.rewardHeading = centered({width-64.f,42.f*scale},y);
			const float pitch = (width-64.f+12.f)/columns;
			for (std::size_t i=0; i<count; ++i)
			{
				const auto row = i/columns;
				const auto cells = std::min(columns,count-row*columns);
				const float x = canvas.x*.5f - (pitch*cells-12.f)*.5f + pitch*(i%columns);
				layout.rewardCells.push_back({{x,y+(48.f+86.f*row)*scale},{pitch-12.f,74.f*scale}});
			}
		}
		layout.returnButton = centered({std::min(316.f,width*.65f),58.f},layout.result.position.y+height-88.f);
		return layout;
	}
	const float sideWidth = std::min(config.actor.x, canvas.x * placement.maxPanelWidthRatio);
	const float centerLimit = std::max(60.f, canvas.x - 2.f * (gap + margin + sideWidth + std::abs(placement.phaseOffset.x)));
	layout.phase = centered({ std::min(config.phase.x, centerLimit), config.phase.y }, margin);
	offset(layout.phase, placement.phaseOffset);
	if (!ended && session.tactics().teamTurns)
	{
		layout.phaseDetail = centered({ layout.phase.size.x, ui.fontHint + 14.f },
			layout.phase.position.y + layout.phase.size.y);
		offset(layout.phaseDetail, { placement.phaseOffset.x, 0.f });
	}
	if (ended)
	{
		layout.returnButton = centered({ std::min(centerLimit, placement.returnWidth), config.phase.y },
			layout.phase.position.y + layout.phase.size.y + gap);
		offset(layout.returnButton, {placement.phaseOffset.x, 0.f});
	}

	// Training reserves both upper corners for its controls.
	const float sideTop = std::max(margin, hintTop_);
	float rightTop = sideTop;
	const bool canRollback = (state == BattleInputState::UnitCommand && battle.canCancelCommand())
		|| battle.choosingList() || state == BattleInputState::ChoosingTarget
		|| state == BattleInputState::ChoosingMove || state == BattleInputState::ChoosingFacing;
	if ((hints.visible || canRollback) && state != BattleInputState::Animating && state != BattleInputState::EnemyThinking)
	{
		const float room = canvas.x - margin - (layout.phase.position.x + layout.phase.size.x) - gap;
		const sf::Vector2f hint{ std::min(hints.width, canvas.x - margin * 2.f), ui.fontHint + hints.heightPadding };
		float top = room < hint.x ? layout.phase.position.y + layout.phase.size.y + gap : margin;
		top = std::max(top, hintTop_);
		const auto nextHint = [&]() {
			sf::FloatRect rect{ { canvas.x - margin - hint.x, top }, hint };
			offset(rect, hints.offset);
			top += hint.y + hints.rowGap;
			rightTop = std::max(rightTop, rect.position.y + hint.y + gap);
			return rect;
		};
		if (hints.visible)
		{
			// Reserve the shortcut row even when there is no target. Rollback stays in place.
			const auto first = nextHint();
			if (state == BattleInputState::UnitCommand || (state == BattleInputState::FreeCursor && session.tactics().teamTurns))
				layout.commandHint = first;
			else if (state != BattleInputState::ChoosingTarget || !battle.attackTargetIds().empty()) layout.selectHint = first;
			if (ended) layout.cancelHint = nextHint();
		}
		if (canRollback) layout.rollback = nextHint();
	}

	if (ended) return layout;

	const auto& portrait = style.actor;
	const auto& roster = style.roster;
	const float header = ui.fontSmall + std::max(placement.minHeaderPadding, portrait.headerPadding + style.gauge.bottomPadding);
	const float row = ui.fontHint + std::max(placement.minRowPadding, style.gauge.maxHeight + portrait.barBottomGap);
	const float unitHeight = std::max(config.actor.y, header + 2.f * row);
	const auto detailsCount = [&](const BattleUnit& unit) -> std::size_t {
		if (!session.tactics().rules) return 0;
		auto count = unit.statuses.size() + static_cast<std::size_t>(style.unitPanel.showStats);
		if (style.unitPanel.showTraits)
			for (const auto& slot : unit.traits)
				if (!session.tactics().rules->traits.definitionFor(slot).hidden) ++count;
		return count;
	};
	const auto placeUnit = [&](HudUnit& entry, float top, float height, float step, bool right) {
		entry.panel = { { right ? canvas.x - margin - sideWidth : margin, top }, { sideWidth, height } };
		offset(entry.panel, right ? placement.targetOffset : placement.actorOffset);
		const auto inset = right ? style.unitPanel.portraitInset : sf::Vector2f{roster.inset, roster.inset};
		const float caption = portrait.titleAbovePortrait ? ui.fontSmall + portrait.headerPadding : 0.f;
		const float size = std::max(1.f, std::min({sideWidth * portrait.widthRatio, height - caption - 2.f * inset.y,
			right ? height : roster.size}));
		entry.portrait = { entry.panel.position + sf::Vector2f{inset.x, (height + caption - size) * .5f}, {size, size} };
		top = entry.panel.position.y + height;
		if (entry.detailCount)
		{
			entry.details = { { entry.panel.position.x, top + 2.f }, { sideWidth, step * entry.detailCount } };
			top += 2.f + entry.details.size.y;
		}
		return top;
	};

	// Use encounter order even when control passes to an enemy. Never move a clicked
	// row out from under the pointer, and keep incapacitated allies in their slots.
	const auto* actor = battle.selectedUnit();
	std::size_t detailRows = 0;
	for (const auto& unit : session.units())
	{
		if (unit.team != Team::Player || (!roster.visible && &unit != actor)) continue;
		auto& entry = layout.allies.emplace_back();
		entry.unit = &unit;
		entry.detailCount = detailsCount(unit);
		detailRows += entry.detailCount;
	}
	const float detailStep = ui.fontHint + gap;
	if (!layout.allies.empty())
	{
		const float room = std::max(1.f, bottom - sideTop - std::abs(placement.actorOffset.y));
		const float needed = layout.allies.size() * (unitHeight + roster.gap + 2.f) + detailRows * detailStep;
		const float scale = std::min(1.f, room / needed);
		float top = sideTop;
		for (auto& entry : layout.allies)
		{
			top = placeUnit(entry, top, unitHeight * scale, detailStep * scale, false)
				+ roster.gap * scale - placement.actorOffset.y;
		}
	}

	const auto* target = battle.targetUnit();
	// Preview health on the actual recipient, including cover redirects.
	// An opening spell can be replaced on commit, so never expose its result early.
	const auto* skill = battle.targetingSkill();
	const auto& legal = battle.attackTargetIds();
	if (const auto* row = battle.targetingItem(); actor && row)
	{
		for (auto& entry : layout.allies)
		{
			const int gain = row->recovery(*actor,*entry.unit);
			entry.itemTarget = gain > 0;
			if (gain && entry.unit == target)
				(row->item.stat=="hp" ? entry.hpChange : entry.mpChange) = gain;
		}
	}
	if (actor && skill && target && battle.opening().replacement.empty()
		&& std::find(legal.begin(), legal.end(), target->id) != legal.end())
	{
		const auto recipients = session.recipients(*actor, *target, *skill);
		if (!recipients.empty() && (skill->effect == SkillEffect::Strike || skill->effect == SkillEffect::Spell))
		{
			target = session.unit(recipients.front());
			const auto hit = BattleResolver::forecast(session.board(), session.tactics(), *actor, *target, *skill);
			layout.target.hpChange = -hit.shownDamage();
		}
		if (skill->effect == SkillEffect::Heal)
		{
			for (auto& entry : layout.allies)
				if (std::find(recipients.begin(), recipients.end(), entry.unit->id) != recipients.end())
					entry.hpChange = BattleResolver::healing(session.tactics(), *actor, *entry.unit, *skill);
		}
	}
	if (state == BattleInputState::EnemyThinking || state == BattleInputState::Animating)
		target = session.unit(session.activeId());
	if (target && target->team == Team::Enemy && !battle.choosingList())
	{
		layout.target.unit = target;
		layout.target.detailCount = detailsCount(*target);
		const float height = std::max(unitHeight - row, header + row);
		const auto step = std::min(detailStep, std::max(1.f,bottom - rightTop - height) / std::max<std::size_t>(1,layout.target.detailCount));
		placeUnit(layout.target, rightTop, height, step, true);
	}

	if (actor && (state == BattleInputState::UnitCommand || battle.choosingList()))
	{
		const auto it = std::find_if(unitSprites_.begin(), unitSprites_.end(), [&](const auto& sprite) { return sprite.id == actor->id; });
		if (it != unitSprites_.end()) placeMenu(layout, battle, ui, it->hudBounds);
	}
	return layout;
}

void BattleRenderer::placeMenu(HudLayout& layout, const BattleController& battle, const UiResources& ui,
	sf::FloatRect body) const
{
	const auto& config = ui.battleHud;
	const auto& style = config.style;
	const auto canvas = ui.canvas;
	const float margin = std::min(config.margin, canvas.x * style.layout.maxMarginRatio);
	const float top = std::max(margin, hintTop_);
	const float gap = config.gap;
	// Both menus use the same anchor, regardless of who occupies the surrounding cells.
	const auto anchor = sf::Vector2f{body.position.x + body.size.x + gap, body.getCenter().y} + style.layout.commandOffset;
	const auto placeRight = [&](sf::Vector2f size) {
		const float x = std::clamp(anchor.x, margin, std::max(margin, canvas.x - size.x - margin));
		float minY = top;
		// Keep the fixed rollback control clickable in the upper right corner.
		const auto& rollback = layout.rollback;
		if (rollback.size.x > 0.f && x + size.x > rollback.position.x && x < rollback.position.x + rollback.size.x)
			minY = std::max(minY, rollback.position.y + rollback.size.y + gap);
		const float bottom = std::max(top, canvas.y - size.y - margin);
		const float y = std::clamp(anchor.y - size.y * .5f, std::min(minY, bottom), bottom);
		return sf::FloatRect{{x, y}, size};
	};

	if (battle.choosingList())
	{
		const auto& list = style.skills;
		const auto count = battle.choiceCount();
		if (battle.choiceIndex() >= count) return;
		const auto page = static_cast<std::size_t>(list.maxRows);
		layout.firstSkill = battle.choiceIndex() / page * page;
		const auto rows = std::min(page, count - layout.firstSkill);
		const bool items = battle.inputState() == BattleInputState::ChoosingItem;
		const float width = std::min(list.width * (items ? 1.2f : 1.f), canvas.x * style.layout.maxPanelWidthRatio);
		const float padding = std::min(list.padding, width * .45f);
		const auto lines = rows + (items ? 1 : 0);
		const float rowHeight = std::min(list.rowHeight, std::max(1.f, canvas.y - top - margin - padding * 2.f) / lines);
		const sf::Vector2f size{width, rowHeight * lines + 2.f * padding};
		layout.skills = placeRight(size);
		if (items) layout.itemHeading = {layout.skills.position + sf::Vector2f{padding,padding},{width-2.f*padding,rowHeight}};
		for (std::size_t i = 0; i < rows; ++i)
			layout.skillRows.emplace_back(layout.skills.position + sf::Vector2f{ padding, padding + layout.itemHeading.size.y + i * rowHeight },
				sf::Vector2f{ width - 2.f * padding, rowHeight });
		return;
	}

	// Clamp the entire column so moving never reorders the commands or changes their spacing.
	const float count = static_cast<float>(layout.commands.size());
	const float spacing = gap * .5f;
	const float available = std::max(1.f, (canvas.y - top - margin - (count - 1.f) * spacing) / count);
	const sf::Vector2f button{std::min(config.command.x, canvas.x - 2.f * margin), std::min(config.command.y, available)};
	const sf::Vector2f size{button.x, count * button.y + (count - 1.f) * spacing};
	// Reserve the top row for Move. Keep Skill aligned with the skill list even when Move disappears.
	const auto column = placeRight(size);
	const std::size_t first = battle.actionAvailable(BattleMenuAction::Move) ? 0 : 1;
	for (std::size_t i = first; i < layout.commands.size(); ++i)
		layout.commands[i] = {column.position + sf::Vector2f{0.f, i * (button.y + spacing)}, button};
}

std::optional<BattleHudHit> BattleRenderer::HudLayout::hit(sf::Vector2f point, BattleInputState state) const
{
	if (state == BattleInputState::BattleEnded)
		return BattleHudHit{ returnButton.contains(point) ? BattleHudControl::Return : BattleHudControl::Surface };
	if (rollback.contains(point)) return BattleHudHit{ BattleHudControl::Rollback };
	for (std::size_t i = 0; i < skillRows.size(); ++i)
		if (skillRows[i].contains(point)) return BattleHudHit{ BattleHudControl::Entry, firstSkill + i };
	for (std::size_t i = 0; i < commands.size(); ++i)
	{
		const auto& button = commands[i];
		if (button.contains(point))
			return BattleHudHit{.control = BattleHudControl::Command, .commandFocus = static_cast<BattleMenuAction>(i)};
		if (!i || button.size.x <= 0.f || commands[i-1].size.x <= 0.f) continue;

		// Bridge only adjacent visible buttons. The gap owns the pointer but cannot trigger a command.
		const auto& above = commands[i-1];
		const float top = above.position.y + above.size.y;
		const sf::FloatRect gap{{button.position.x, top}, {button.size.x, button.position.y - top}};
		if (!gap.contains(point)) continue;
		const auto nearest = point.y < gap.getCenter().y ? i-1 : i;
		return BattleHudHit{.commandFocus = static_cast<BattleMenuAction>(nearest)};
	}
	if (phase.contains(point) || phaseDetail.contains(point)
		|| commandHint.contains(point) || selectHint.contains(point) || cancelHint.contains(point)
		|| target.panel.contains(point) || target.details.contains(point)
		|| skills.contains(point)) return BattleHudHit{};
	const bool select = state == BattleInputState::FreeCursor || state == BattleInputState::UnitCommand;
	for (const auto& ally : allies)
	{
		if (ally.panel.contains(point))
			return (select || ally.itemTarget) ? BattleHudHit{ BattleHudControl::Portrait, 0, ally.unit->id } : BattleHudHit{};
		if (ally.details.contains(point)) return BattleHudHit{};
	}
	return std::nullopt;
}

std::optional<BattleHudHit> BattleRenderer::hudHit(const BattleController& battle, const UiResources& ui, sf::Vector2f point) const
{
	return hudLayout(battle, ui).hit(point, battle.inputState());
}
}
