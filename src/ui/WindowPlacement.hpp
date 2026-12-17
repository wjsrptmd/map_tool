#pragma once
#include <SFML/Window/WindowBase.hpp>

namespace maptool
{
// Fit the decorated window once. Subsequent moves and resizes belong to the player.
void placeStartupWindow(sf::WindowBase& window, sf::Vector2u design, bool selfTest);

// Keep the SFML window and graphics context alive on both transitions.
class WindowMode
{
public:
	bool fullscreen() const { return fullscreen_; }
	bool setFullscreen(sf::WindowBase& window, bool enabled);

private:
	bool fullscreen_ = false;
	bool maximized_ = false;
	sf::Vector2i position_, outerSize_;
	sf::Vector2u clientSize_;
};
}
