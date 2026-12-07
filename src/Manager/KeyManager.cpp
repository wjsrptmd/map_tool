#include "KeyManager.hpp"
#include "../util/Log.hpp"

namespace maptool
{
KeyManager::KeyManager()
{
    bind(KeyAction::MoveUp, sf::Keyboard::Key::Up);
    bind(KeyAction::MoveDown, sf::Keyboard::Key::Down);
    bind(KeyAction::MoveLeft, sf::Keyboard::Key::Left);
    bind(KeyAction::MoveRight, sf::Keyboard::Key::Right);
    bind(KeyAction::Interact, sf::Keyboard::Key::Space);
}

void KeyManager::bind(KeyAction action, sf::Keyboard::Key key)
{
    if (action >= KeyAction::Count) maptool::failArgument("unknown key action");
    if (key == sf::Keyboard::Key::Unknown) maptool::failArgument("a key action cannot be bound to an unknown key");
    auto& slot = state(action);
    slot = State{};
    slot.key = key;
    pickMoving();
}

sf::Keyboard::Key KeyManager::binding(KeyAction action) const
{
    if (action >= KeyAction::Count) maptool::failArgument("unknown key action");
    return state(action).key;
}

void KeyManager::beginFrame()
{
    for (auto& slot : states_)
    {
        slot.pressed = false;
        slot.released = false;
    }
}

bool KeyManager::handle(const sf::Event& event)
{
    if (event.is<sf::Event::FocusLost>())
    {
        reset();
        return true;
    }
    if (const auto* down = event.getIf<sf::Event::KeyPressed>())
    {
        bool changed = false;
        for (std::size_t i = 0; i < states_.size(); ++i)
        {
            auto& slot = states_[i];
            if (slot.key != down->code || slot.held) continue;
            slot.held = true;
            slot.pressed = true;
            changed = true;
            const auto action = static_cast<KeyAction>(i);
            if (isMove(action)) moving_ = action;
        }
        return changed;
    }
    if (const auto* up = event.getIf<sf::Event::KeyReleased>())
    {
        bool changed = false;
        for (auto& slot : states_)
        {
            if (slot.key != up->code || !slot.held) continue;
            slot.held = false;
            slot.released = true;
            changed = true;
        }
        if (changed) pickMoving();
        return changed;
    }
    return false;
}

void KeyManager::reset()
{
    for (auto& slot : states_)
    {
        slot.held = false;
        slot.pressed = false;
        slot.released = false;
    }
    moving_.reset();
}

bool KeyManager::held(KeyAction action) const
{
    return action < KeyAction::Count && state(action).held;
}

bool KeyManager::pressed(KeyAction action) const
{
    return action < KeyAction::Count && state(action).pressed;
}

bool KeyManager::released(KeyAction action) const
{
    return action < KeyAction::Count && state(action).released;
}

bool KeyManager::isMove(KeyAction action) noexcept
{
    return action == KeyAction::MoveUp || action == KeyAction::MoveDown
        || action == KeyAction::MoveLeft || action == KeyAction::MoveRight;
}

void KeyManager::pickMoving()
{
    if (moving_ && state(*moving_).held) return;
    moving_.reset();
    for (std::size_t i = 0; i < states_.size(); ++i)
    {
        const auto action = static_cast<KeyAction>(i);
        if (isMove(action) && states_[i].held) moving_ = action;
    }
}
}
