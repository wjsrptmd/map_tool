#pragma once
#include "../manager/CharacterManager.hpp"
#include "../util/Log.hpp"
#include <SFML/Graphics/Rect.hpp>
#include <SFML/Graphics/Sprite.hpp>
#include <limits>

namespace maptool
{
// Infer the uniform scale from the sheet, leaving gameplay and anchors in logical pixels.
struct CharacterFrame
{
    sf::Vector2i size;
    int scaleFactor;

    static int sheetScale(const CharacterConfig& config, int frames, sf::Vector2u pixels)
    {
        constexpr unsigned limit = (std::numeric_limits<int>::max)();
        if (frames < 1 || config.frameWidth < 1 || config.frameHeight < 1
            || !pixels.x || !pixels.y || pixels.x > limit || pixels.y > limit
            || pixels.x % frames != 0) return 0;
        const int width = static_cast<int>(pixels.x) / frames;
        const int height = static_cast<int>(pixels.y);
        if (width % config.frameWidth || height % config.frameHeight
            || width / config.frameWidth != height / config.frameHeight) return 0;
        return height / config.frameHeight;
    }

    CharacterFrame(const CharacterConfig& config, const Animation& animation, sf::Vector2u pixels)
        : scaleFactor(sheetScale(config, animation.frames, pixels))
    {
        if (!scaleFactor)
            maptool::fail(animation.image.generic_string() + " has invalid sheet size "
                + std::to_string(pixels.x) + "x" + std::to_string(pixels.y)
                + " for " + std::to_string(animation.frames) + " frames");
        size = { config.frameWidth * scaleFactor, config.frameHeight * scaleFactor };
    }

    sf::IntRect rect(int frame) const { return { { frame * size.x, 0 }, size }; }
    sf::Vector2f origin(CharacterAnchor foot) const { return { foot.x * scaleFactor, foot.y * scaleFactor }; }

    sf::Sprite blinkSprite(sf::Sprite body, const IdleBlink& blink, float elapsed) const
    {
        const sf::Vector2i offset{ blink.x * scaleFactor, blink.y * scaleFactor };
        const auto source = rect(blink.frame(elapsed)).position + offset;
        body.setTextureRect({ source, { blink.width * scaleFactor, blink.height * scaleFactor } });
        body.setOrigin(body.getOrigin() - sf::Vector2f(offset));
        return body;
    }

    sf::Vector2f scale(bool mirrored, float zoom = 1.f) const
    {
        const float factor = zoom / scaleFactor;
        return { mirrored ? -factor : factor, factor };
    }
};
}
