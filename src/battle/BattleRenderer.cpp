#include "BattleRenderer.hpp"
#include "BattleCharacterAssets.hpp"
#include "BattleController.hpp"
#include "../model/Character.hpp"
#include "../model/MapFile.hpp"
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
sf::Color overlay(sf::Color base, std::uint8_t alpha)
{
	base.a = alpha;
	return base;
}

enum class BattleDrawLayer
{
	CliffFace,
	TileTop,
	GroundOverlay,
	GroundMarker,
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

struct BattleDrawItem
{
	float depthY = 0.f;
	float depthX = 0.f;
	BattleDrawLayer layer = BattleDrawLayer::TileTop;
	int stableId = 0;
	std::variant<DiamondPayload, SpritePayload, TextPayload> payload;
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

void BattleRenderer::draw(sf::RenderTarget& out, const BattleController& battle, const sf::Font* font,
	const BattleProjection& projection, sf::Vector2f origin)
{
	const BattleSession& session = battle.session();
	const BattleBoard& board = session.board();
	const BattleMapDefinition& map = battle.mapDefinition();
	const BattleViewMetrics& metrics = projection.metrics();
	if (map.width != board.width() || map.height != board.height())
		maptool::fail("battle map definition size does not match the board");
	if (static_cast<int>(map.tiles.size()) != map.height)
		maptool::fail("battle map tiles height mismatch");

	const sf::Texture& cliffLeft = auxTexture("cliff_front_left.png");
	const sf::Texture& cliffRight = auxTexture("cliff_front_right.png");
	const sf::Texture& slopeFront = auxTexture("slope_front_left.png");
	const sf::Texture& slopeBack = auxTexture("slope_back_left.png");

	std::vector<BattleDrawItem> items;
	items.reserve(static_cast<std::size_t>(board.width() * board.height() * 4 + session.units().size() + 8));

	auto pushDiamond = [&](float depthY, float depthX, BattleDrawLayer layer, int stableId, DiamondPayload payload)
	{
		BattleDrawItem item;
		item.depthY = depthY;
		item.depthX = depthX;
		item.layer = layer;
		item.stableId = stableId;
		item.payload = payload;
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
			const float depthY = screenY;
			const float depthX = screenX;
			const int baseId = stable++;

			const int elevRight = neighborElevation(board, cell, 1, 0, map.drawOuterCliffs);
			const int elevDown = neighborElevation(board, cell, 0, 1, map.drawOuterCliffs);
			const int dropRight = info.elevation - elevRight;
			const int dropDown = info.elevation - elevDown;

			for (int step = 0; step < dropRight; ++step)
			{
				SpritePayload cliff;
				cliff.texture = &cliffRight;
				cliff.textureRect = sf::IntRect({ 0, 0 },
					{ static_cast<int>(cliffRight.getSize().x), static_cast<int>(cliffRight.getSize().y) });
				cliff.originX = 0.f;
				cliff.originY = 0.f;
				cliff.x = screenX;
				cliff.y = screenY + metrics.tileHeight * 0.5f + static_cast<float>(step) * metrics.elevationStep;
				cliff.scaleX = metrics.tileWidth * 0.5f / static_cast<float>(cliffRight.getSize().x);
				cliff.scaleY = metrics.elevationStep / static_cast<float>(cliffRight.getSize().y);
				pushSprite(depthY + 0.01f * static_cast<float>(step), depthX + 0.1f,
					BattleDrawLayer::CliffFace, baseId * 10 + step, cliff);
			}
			for (int step = 0; step < dropDown; ++step)
			{
				SpritePayload cliff;
				cliff.texture = &cliffLeft;
				cliff.textureRect = sf::IntRect({ 0, 0 },
					{ static_cast<int>(cliffLeft.getSize().x), static_cast<int>(cliffLeft.getSize().y) });
				cliff.originX = static_cast<float>(cliffLeft.getSize().x);
				cliff.originY = 0.f;
				cliff.x = screenX;
				cliff.y = screenY + metrics.tileHeight * 0.5f + static_cast<float>(step) * metrics.elevationStep;
				cliff.scaleX = metrics.tileWidth * 0.5f / static_cast<float>(cliffLeft.getSize().x);
				cliff.scaleY = metrics.elevationStep / static_cast<float>(cliffLeft.getSize().y);
				pushSprite(depthY + 0.01f * static_cast<float>(step), depthX - 0.1f,
					BattleDrawLayer::CliffFace, baseId * 10 + 100 + step, cliff);
			}

			const auto& tileId = map.tiles[static_cast<std::size_t>(y)][static_cast<std::size_t>(x)];
			const sf::Texture* top = nullptr;
			bool mirrorSlope = false;
			if (!info.slopeDirection.empty())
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

			if (!info.enterable)
			{
				DiamondPayload blocked;
				blocked.x = screenX;
				blocked.y = screenY;
				blocked.fill = overlay(sf::Color(0, 0, 0), 110);
				blocked.outline = sf::Color(90, 90, 90);
				blocked.outlineThickness = 1.f;
				pushDiamond(depthY, depthX, BattleDrawLayer::GroundOverlay, baseId + 100000, blocked);
			}
		}
	}

	for (const Cell cell : battle.moveTiles().reachable)
	{
		const float elev = static_cast<float>(board.at(cell).elevation);
		const ProjectedPoint center = projection.project(static_cast<float>(cell.x), static_cast<float>(cell.y), elev);
		DiamondPayload move;
		move.x = origin.x + center.x;
		move.y = origin.y + center.y;
		move.fill = overlay(sf::Color(60, 120, 220), 90);
		move.outline = sf::Color(120, 180, 255);
		move.outlineThickness = 1.f;
		pushDiamond(move.y, move.x, BattleDrawLayer::GroundOverlay, 200000 + cell.y * 100 + cell.x, move);
	}

	if (battle.inputState() == BattleInputState::ChoosingTarget
		|| battle.inputState() == BattleInputState::UnitCommand)
	{
		for (BattleUnitId id : battle.attackTargetIds())
		{
			const BattleUnit* unit = session.unit(id);
			if (!unit) continue;
			const float elev = static_cast<float>(board.at(unit->cell).elevation);
			const ProjectedPoint center = projection.project(
				static_cast<float>(unit->cell.x), static_cast<float>(unit->cell.y), elev);
			DiamondPayload attack;
			attack.x = origin.x + center.x;
			attack.y = origin.y + center.y;
			attack.fill = overlay(sf::Color(200, 60, 60), 100);
			attack.outline = sf::Color(255, 120, 120);
			attack.outlineThickness = 1.f;
			pushDiamond(attack.y, attack.x, BattleDrawLayer::GroundOverlay,
				300000 + static_cast<int>(id), attack);
		}
	}

	{
		const Cell cursor = battle.cursor();
		const float elev = board.inBounds(cursor) ? static_cast<float>(board.at(cursor).elevation) : 0.f;
		const ProjectedPoint center = projection.project(
			static_cast<float>(cursor.x), static_cast<float>(cursor.y), elev);
		DiamondPayload cursorDiamond;
		cursorDiamond.x = origin.x + center.x;
		cursorDiamond.y = origin.y + center.y;
		cursorDiamond.fill = sf::Color::Transparent;
		cursorDiamond.outline = sf::Color(255, 230, 80);
		cursorDiamond.outlineThickness = 2.f;
		pushDiamond(cursorDiamond.y, cursorDiamond.x, BattleDrawLayer::GroundMarker, 400000, cursorDiamond);
	}

	const auto& sheet = assets_.sheet();
	for (const auto& unit : session.units())
	{
		const BattleUnitVisualState* visual = battle.presentation().visual(unit.id);
		if (!visual || !visual->visible) continue;

		const int cellX = static_cast<int>(std::lround(visual->visualX));
		const int cellY = static_cast<int>(std::lround(visual->visualY));
		float elev = 0.f;
		if (board.inBounds({ cellX, cellY }))
			elev = static_cast<float>(board.at({ cellX, cellY }).elevation);

		const ProjectedPoint foot = projection.project(visual->visualX, visual->visualY, elev);
		const float screenX = origin.x + foot.x;
		const float screenY = origin.y + foot.y;

		const ResolvedBattleAnimation resolved = assets_.resolveAnimation(
			unit.actorDefinitionId, visual->pose, visual->direction);
		const Animation& animation = *resolved.animation;
		const sf::Texture& texture = assets_.texture(animation);
		const int frame = animationFrame(animation, visual->elapsed);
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
		const std::uint8_t alpha = static_cast<std::uint8_t>(std::clamp(visual->alpha, 0.f, 255.f));
		sprite.color = sf::Color(
			static_cast<std::uint8_t>(255.f * dim),
			static_cast<std::uint8_t>(255.f * dim),
			static_cast<std::uint8_t>(255.f * dim),
			alpha);
		pushSprite(screenY, screenX, BattleDrawLayer::Unit, static_cast<int>(unit.id), sprite);
	}

	std::sort(items.begin(), items.end(), drawOrder);

	sf::ConvexShape diamond = makeDiamond(metrics.tileWidth, metrics.tileHeight);
	for (const BattleDrawItem& item : items)
	{
		if (const auto* diamondPayload = std::get_if<DiamondPayload>(&item.payload))
		{
			diamond.setPosition({ diamondPayload->x, diamondPayload->y });
			diamond.setFillColor(diamondPayload->fill);
			diamond.setOutlineColor(diamondPayload->outline);
			diamond.setOutlineThickness(diamondPayload->outlineThickness);
			out.draw(diamond);
		}
		else if (const auto* spritePayload = std::get_if<SpritePayload>(&item.payload))
		{
			sf::Sprite sprite(*spritePayload->texture, spritePayload->textureRect);
			sprite.setOrigin({ spritePayload->originX, spritePayload->originY });
			sprite.setScale({ spritePayload->scaleX, spritePayload->scaleY });
			sprite.setPosition({ spritePayload->x, spritePayload->y });
			sprite.setColor(spritePayload->color);
			out.draw(sprite);
		}
	}

	if (font)
	{
		const BattleViewRect bounds = projection.boardBounds(map);
		const float uiY = origin.y + bounds.top + bounds.height - metrics.statusUiHeight + 8.f;
		const float uiX = origin.x + bounds.left;

		sf::Text status(*font, sf::String::fromUtf8(battle.statusLine().begin(), battle.statusLine().end()), 16);
		status.setFillColor(sf::Color(240, 240, 240));
		status.setPosition({ uiX, uiY });
		out.draw(status);

		const std::string helpUtf8 = "Space: select/confirm  |  Esc: cancel";
		sf::Text help(*font, sf::String::fromUtf8(helpUtf8.begin(), helpUtf8.end()), 14);
		help.setFillColor(sf::Color(180, 180, 180));
		help.setPosition({ uiX, uiY + 22.f });
		out.draw(help);
	}
}
}
