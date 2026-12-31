#include "BattleRenderer.hpp"
#include "BattlePresentation.hpp"
#include "../util/Log.hpp"
#include <algorithm>
#include <cmath>

namespace maptool
{
// Each layer is a sprite sheet. The artwork, layer order and blend modes belong to the resource pack.
void BattleRenderer::drawAttackEffect(sf::RenderTarget& out, sf::Vector2f hand, sf::Vector2f aim,
	const AttackPlayback& effect)
{
	const auto& motion = effect.motion;
	const float elapsed = effect.phase == EffectPhase::Flight ? effect.progress :
		effect.phase == EffectPhase::Impact ? 1.f : 0.f;
	const float fraction = elapsed * (1.f - motion.acceleration * (1.f - elapsed));
	const auto line = aim - hand;
	const float lift = 4.f * motion.arcHeight;
	const auto point = hand + line * fraction - sf::Vector2f(0.f, lift * fraction * (1.f - fraction));
	const auto tangent = line - sf::Vector2f(0.f, lift * (1.f - 2.f * fraction));

	for (const auto& layer : motion.visual->layers)
	{
		if (layer.phase != effect.phase) continue;
		const auto& texture = tileTexture(layer.image);
		const auto size = texture.getSize();
		const int rows = 1 + (layer.frames - 1) / layer.columns;
		if (size.x % layer.columns || size.y % rows)
			fail("invalid animation grid " + layer.image.generic_string());
		const int width = static_cast<int>(size.x) / layer.columns;
		const int height = static_cast<int>(size.y) / rows;
		const int index = std::min(layer.frames - 1, static_cast<int>(effect.progress * layer.frames));
		const auto center = layer.at == EffectAnchor::Source ? hand : layer.at == EffectAnchor::Target ? aim : point;
		int crop = 0;
		// A long directional sprite must not extend behind the caster on a short shot.
		if (layer.orient && !layer.stretch && layer.phase == EffectPhase::Flight)
			crop = std::clamp(layer.anchorX - static_cast<int>((point - hand).length()) - height / 6, 0, width - 1);
		const sf::IntRect rect({ index % layer.columns * width + crop, index / layer.columns * height },
			{ width - crop, height });
		sf::Sprite sprite(texture, rect);
		sprite.setOrigin({ float(layer.anchorX - crop), float(layer.anchorY) });
		sprite.setPosition(center);
		if (layer.stretch)
		{
			const auto span = center - hand;
			if (span.lengthSquared() == 0.f) continue;
			sprite.setRotation(span.angle());
			sprite.setScale({ span.length() / width, 1.f });
		}
		else if (layer.orient && tangent.lengthSquared() > 0.f)
		{
			sprite.setRotation(tangent.angle());
			if (tangent.x < 0.f) sprite.setScale({ 1.f, -1.f });
		}
		if (layer.phase == EffectPhase::Impact) sprite.scale({motion.impactScale, motion.impactScale});
		out.draw(sprite, layer.additive ? sf::BlendAdd : sf::BlendAlpha);
	}
}
}
