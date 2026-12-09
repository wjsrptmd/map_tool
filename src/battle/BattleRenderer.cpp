#include "BattleRenderer.hpp"
#include "../util/Log.hpp"
#include <cmath>
#include <string>

namespace maptool
{
namespace
{
sf::Color overlay(sf::Color base, std::uint8_t alpha)
{
	base.a = alpha;
	return base;
}
}

const sf::Texture& BattleRenderer::tileTexture(const std::filesystem::path& image)
{
	const auto key = image.generic_string();
	if (const auto found = tileTextures_.find(key); found != tileTextures_.end())
		return found->second;
	sf::Texture texture(image);
	texture.setSmooth(false);
	Log::info("loaded battle tile " + key);
	return tileTextures_.emplace(key, std::move(texture)).first->second;
}

void BattleRenderer::draw(sf::RenderTarget& out, const BattleController& battle, const sf::Font* font,
	float tileSize, sf::Vector2f origin)
{
	const BattleSession& session = battle.session();
	const BattleBoard& board = session.board();
	const BattleMapDefinition& map = battle.mapDefinition();
	if (map.width != board.width() || map.height != board.height())
		maptool::fail("battle map definition size does not match the board");
	if (static_cast<int>(map.tiles.size()) != map.height)
		maptool::fail("battle map tiles height mismatch");

	for (int y = 0; y < board.height(); ++y)
	{
		if (static_cast<int>(map.tiles[static_cast<std::size_t>(y)].size()) != map.width)
			maptool::fail("battle map tiles width mismatch");
		for (int x = 0; x < board.width(); ++x)
		{
			const Cell cell{ x, y };
			const auto& tileId = map.tiles[static_cast<std::size_t>(y)][static_cast<std::size_t>(x)];
			const auto imageFound = map.tileImages.find(tileId);
			if (imageFound == map.tileImages.end())
				maptool::fail("battle map missing tile image for " + tileId);
			const sf::Texture& texture = tileTexture(imageFound->second);
			sf::Sprite sprite(texture);
			const auto size = texture.getSize();
			if (size.x == 0 || size.y == 0) maptool::fail("battle tile texture is empty: " + tileId);
			sprite.setScale({ tileSize / static_cast<float>(size.x), tileSize / static_cast<float>(size.y) });
			sprite.setPosition({ origin.x + x * tileSize, origin.y + y * tileSize });
			out.draw(sprite);

			const BattleCell& info = board.at(cell);
			if (!info.enterable)
			{
				sf::RectangleShape shade({ tileSize, tileSize });
				shade.setPosition({ origin.x + x * tileSize, origin.y + y * tileSize });
				shade.setFillColor(overlay(sf::Color(0, 0, 0), 110));
				shade.setOutlineThickness(1.f);
				shade.setOutlineColor(sf::Color(90, 90, 90));
				out.draw(shade);
			}
		}
	}

	for (const Cell cell : battle.moveTiles().reachable)
	{
		sf::RectangleShape tile({ tileSize, tileSize });
		tile.setPosition({ origin.x + cell.x * tileSize, origin.y + cell.y * tileSize });
		tile.setFillColor(overlay(sf::Color(60, 120, 220), 90));
		tile.setOutlineThickness(1.f);
		tile.setOutlineColor(sf::Color(120, 180, 255));
		out.draw(tile);
	}

	if (battle.inputState() == BattleInputState::ChoosingTarget
		|| battle.inputState() == BattleInputState::UnitCommand)
	{
		for (BattleUnitId id : battle.attackTargetIds())
		{
			const BattleUnit* unit = session.unit(id);
			if (!unit) continue;
			sf::RectangleShape tile({ tileSize, tileSize });
			tile.setPosition({ origin.x + unit->cell.x * tileSize, origin.y + unit->cell.y * tileSize });
			tile.setFillColor(overlay(sf::Color(200, 60, 60), 100));
			tile.setOutlineThickness(1.f);
			tile.setOutlineColor(sf::Color(255, 120, 120));
			out.draw(tile);
		}
	}

	for (const auto& unit : session.units())
	{
		if (unit.turnState == UnitTurnState::Defeated) continue;
		const float cx = origin.x + (unit.cell.x + 0.5f) * tileSize;
		const float cy = origin.y + (unit.cell.y + 0.5f) * tileSize;
		sf::CircleShape body(tileSize * 0.32f);
		body.setOrigin({ body.getRadius(), body.getRadius() });
		body.setPosition({ cx, cy });
		const bool acted = unit.turnState == UnitTurnState::Acted;
		if (unit.team == Team::Player)
			body.setFillColor(acted ? sf::Color(80, 120, 200) : sf::Color(80, 180, 255));
		else
			body.setFillColor(acted ? sf::Color(140, 70, 70) : sf::Color(220, 80, 80));
		if (battle.selected() && *battle.selected() == unit.id)
			body.setOutlineThickness(3.f);
		else
			body.setOutlineThickness(1.f);
		body.setOutlineColor(sf::Color::White);
		out.draw(body);

		if (font)
		{
			sf::Text hp(*font, std::to_string(unit.hp), static_cast<unsigned>(std::max(10.f, tileSize * 0.28f)));
			hp.setFillColor(sf::Color::White);
			const auto bounds = hp.getLocalBounds();
			hp.setPosition({ std::round(cx - bounds.size.x * 0.5f - bounds.position.x),
				std::round(cy - bounds.size.y * 0.5f - bounds.position.y) });
			out.draw(hp);
		}
	}

	{
		sf::RectangleShape cursor({ tileSize - 3.f, tileSize - 3.f });
		cursor.setPosition({ origin.x + battle.cursor().x * tileSize + 1.f,
			origin.y + battle.cursor().y * tileSize + 1.f });
		cursor.setFillColor(sf::Color::Transparent);
		cursor.setOutlineThickness(2.f);
		cursor.setOutlineColor(sf::Color(255, 230, 80));
		out.draw(cursor);
	}

	if (font)
	{
		sf::Text status(*font, sf::String::fromUtf8(battle.statusLine().begin(), battle.statusLine().end()), 16);
		status.setFillColor(sf::Color(240, 240, 240));
		status.setPosition({ origin.x, origin.y + board.height() * tileSize + 8.f });
		out.draw(status);

		const std::string helpUtf8 = "Space: select/confirm  |  Esc: cancel";
		sf::Text help(*font, sf::String::fromUtf8(helpUtf8.begin(), helpUtf8.end()), 14);
		help.setFillColor(sf::Color(180, 180, 180));
		help.setPosition({ origin.x, origin.y + board.height() * tileSize + 30.f });
		out.draw(help);
	}
}
}
