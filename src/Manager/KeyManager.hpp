#pragma once
#include <SFML/Window.hpp>
#include <array>
#include <cstddef>
#include <optional>

namespace maptool
{
// What the player can ask for. Game code uses these, never raw keys.
enum class KeyAction
{
    MoveUp,
    MoveDown,
    MoveLeft,
    MoveRight,
    Interact,
    Count
};

// Owns the key bindings and the per-frame key state. Feed it window events, read it everywhere else.
class KeyManager
{
public:
    KeyManager();

    void bind(KeyAction action, sf::Keyboard::Key key);
    sf::Keyboard::Key binding(KeyAction action) const;

    // Call once per frame before polling events. Clears the pressed/released edges.
    void beginFrame();
    // Returns true when the event was a key or focus event that changed the state.
    bool handle(const sf::Event& event);
    // Forget everything that is held, for example when the window loses focus.
    void reset();

    bool held(KeyAction action) const;
    // True only on the frame the key went down. Key repeat does not count.
    bool pressed(KeyAction action) const;
    bool released(KeyAction action) const;

    // The movement action that wins right now: the last one pressed, or the latest still held after a release.
    std::optional<KeyAction> moving() const noexcept { return moving_; }

    static bool isMove(KeyAction action) noexcept;

private:
    struct State
    {
        sf::Keyboard::Key key = sf::Keyboard::Key::Unknown;
        bool held = false;
        bool pressed = false;
        bool released = false;
    };

    static std::size_t index(KeyAction action) noexcept { return static_cast<std::size_t>(action); }
    State& state(KeyAction action) { return states_[index(action)]; }
    const State& state(KeyAction action) const { return states_[index(action)]; }
    void pickMoving();

    std::array<State, static_cast<std::size_t>(KeyAction::Count)> states_;
    std::optional<KeyAction> moving_;
};
}
