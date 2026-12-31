#include "KeyManager.hpp"
#include "../model/MapFile.hpp"
#include "../util/Log.hpp"
#include <nlohmann/json.hpp>
#include <algorithm>
#include <cctype>
#include <fstream>
#include <process.h>
#include <sstream>

namespace maptool
{
namespace
{
constexpr int configVersion = 1;

constexpr const char* actionNames[] = {
    "moveUp", "moveDown", "moveLeft", "moveRight", "interact", "cancel", "objectDebug", "battleCommandNext",
    "inventory", "status", "journal", "map" };
static_assert(sizeof(actionNames) / sizeof(actionNames[0]) == static_cast<std::size_t>(KeyAction::Count),
    "every KeyAction needs a name in key.config");

// Same order as sf::Keyboard::Key, so the key value is the index.
constexpr const char* keyNames[] = {
    "A", "B", "C", "D", "E", "F", "G", "H", "I", "J", "K", "L", "M",
    "N", "O", "P", "Q", "R", "S", "T", "U", "V", "W", "X", "Y", "Z",
    "Num0", "Num1", "Num2", "Num3", "Num4", "Num5", "Num6", "Num7", "Num8", "Num9",
    "Escape", "LControl", "LShift", "LAlt", "LSystem", "RControl", "RShift", "RAlt", "RSystem", "Menu",
    "LBracket", "RBracket", "Semicolon", "Comma", "Period", "Apostrophe", "Slash", "Backslash", "Grave",
    "Equal", "Hyphen", "Space", "Enter", "Backspace", "Tab", "PageUp", "PageDown", "End", "Home",
    "Insert", "Delete", "Add", "Subtract", "Multiply", "Divide", "Left", "Right", "Up", "Down",
    "Numpad0", "Numpad1", "Numpad2", "Numpad3", "Numpad4", "Numpad5", "Numpad6", "Numpad7", "Numpad8", "Numpad9",
    "F1", "F2", "F3", "F4", "F5", "F6", "F7", "F8", "F9", "F10", "F11", "F12", "F13", "F14", "F15",
    "Pause" };
static_assert(sizeof(keyNames) / sizeof(keyNames[0]) == sf::Keyboard::KeyCount, "keyNames must cover every sf::Keyboard::Key");

std::string lower(std::string text)
{
    std::transform(text.begin(), text.end(), text.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return text;
}
}

KeyManager::KeyManager()
{
    bind(KeyAction::MoveUp, sf::Keyboard::Key::Up);
    bind(KeyAction::MoveDown, sf::Keyboard::Key::Down);
    bind(KeyAction::MoveLeft, sf::Keyboard::Key::Left);
    bind(KeyAction::MoveRight, sf::Keyboard::Key::Right);
    bind(KeyAction::Interact, sf::Keyboard::Key::Space);
    bind(KeyAction::Cancel, sf::Keyboard::Key::Escape);
    bind(KeyAction::ObjectDebug, sf::Keyboard::Key::F3);
    bind(KeyAction::BattleCommandNext, sf::Keyboard::Key::Tab);
    bind(KeyAction::Inventory, sf::Keyboard::Key::I);
    bind(KeyAction::Status, sf::Keyboard::Key::C);
    bind(KeyAction::Journal, sf::Keyboard::Key::J);
    bind(KeyAction::Map, sf::Keyboard::Key::M);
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

std::filesystem::path KeyManager::defaultFile()
{
    return projectDirectory() / "config" / "key.config";
}

const char* KeyManager::actionName(KeyAction action)
{
    if (action >= KeyAction::Count) maptool::failArgument("unknown key action");
    return actionNames[index(action)];
}

std::string KeyManager::keyName(sf::Keyboard::Key key)
{
    const int value = static_cast<int>(key);
    if (value < 0 || value >= static_cast<int>(sf::Keyboard::KeyCount)) return "Unknown";
    return keyNames[value];
}

std::optional<sf::Keyboard::Key> KeyManager::keyFromName(const std::string& name)
{
    const auto wanted = lower(name);
    for (std::size_t i = 0; i < sf::Keyboard::KeyCount; ++i)
        if (lower(keyNames[i]) == wanted) return static_cast<sf::Keyboard::Key>(i);
    return std::nullopt;
}

void KeyManager::load(const std::filesystem::path& file, bool createIfMissing)
{
    const bool exists = std::filesystem::exists(file);
    std::array<sf::Keyboard::Key, static_cast<std::size_t>(KeyAction::Count)> chosen{};
    std::array<bool, chosen.size()> configured{};
    for (std::size_t i = 0; i < states_.size(); ++i) chosen[i] = states_[i].key;
    try
    {
        auto root = nlohmann::json{ { "version", configVersion }, { "keys", nlohmann::json::object() } };
        if (exists)
        {
            std::ifstream in(file, std::ios::binary);
            if (!in) maptool::fail("failed to open " + file.generic_string());
            root = nlohmann::json::parse(in);
        }
        if (!root.is_object()) maptool::fail("needs an object");
        for (const auto& item : root.items())
            if (item.key() != "version" && item.key() != "keys") maptool::fail("has unknown key " + item.key());
        if (!root.contains("version") || !root["version"].is_number_integer() || root["version"].get<int>() != configVersion)
            maptool::fail("version must be " + std::to_string(configVersion));
        if (!root.contains("keys") || !root["keys"].is_object()) maptool::fail("keys needs an object");
        for (const auto& item : root["keys"].items())
        {
            // Older key files include the retired equipment page.
            if (item.key() == "equipment") continue;
            std::size_t found = states_.size();
            for (std::size_t i = 0; i < states_.size(); ++i)
                if (item.key() == actionNames[i]) found = i;
            if (found == states_.size()) maptool::fail("keys has unknown action " + item.key());
            if (!item.value().is_string()) maptool::fail("keys." + item.key() + " must be a key name");
            const auto key = keyFromName(item.value().get<std::string>());
            if (!key || *key == sf::Keyboard::Key::Unknown)
                maptool::fail("keys." + item.key() + " has unknown key " + item.value().get<std::string>());
            chosen[found] = *key;
            configured[found] = true;
        }

        // Existing bindings take priority over defaults for actions missing from an older config.
        const auto inUse = [&](std::size_t action, sf::Keyboard::Key key) {
            for (std::size_t i = 0; i < chosen.size(); ++i)
                if (i != action && (i < action || configured[i]) && chosen[i] == key) return true;
            return false;
        };
        using Key = sf::Keyboard::Key;
        const auto battle = index(KeyAction::BattleCommandNext);
        if (!configured[battle] && inUse(battle, chosen[battle]))
        {
            constexpr std::array alternatives{ Key::PageDown, Key::PageUp, Key::Home, Key::End, Key::F6, Key::F7, Key::F8 };
            for (const auto key : alternatives)
            {
                if (inUse(battle, key)) continue;
                chosen[battle] = key;
                break;
            }
        }
        for (std::size_t i = index(KeyAction::Inventory); i < chosen.size(); ++i)
        {
            if (configured[i] || !inUse(i, chosen[i])) continue;
            for (int candidate = 0; candidate < sf::Keyboard::KeyCount; ++candidate)
            {
                const auto key = static_cast<Key>(candidate);
                if (std::find(chosen.begin(), chosen.end(), key) != chosen.end()) continue;
                chosen[i] = key;
                break;
            }
        }
        for (std::size_t i = 0; i < chosen.size(); ++i)
            for (std::size_t j = i + 1; j < chosen.size(); ++j)
                if (chosen[i] == chosen[j])
                    maptool::fail(std::string("keys ") + actionNames[i] + " and " + actionNames[j] + " both use " + keyName(chosen[i]));
    }
    catch (const std::exception& error)
    {
        const std::string message = error.what();
        const auto prefix = file.generic_string() + ": ";
        if (message.starts_with(prefix)) throw;
        maptool::fail(prefix + message);
    }
    for (std::size_t i = 0; i < chosen.size(); ++i)
        if (chosen[i] != states_[i].key) bind(static_cast<KeyAction>(i), chosen[i]);
    if (exists) Log::info("loaded key config " + file.generic_string());
    else if (createIfMissing) save(file);
}

void KeyManager::save(const std::filesystem::path& file) const
{
    nlohmann::ordered_json keys = nlohmann::ordered_json::object();
    for (std::size_t i = 0; i < states_.size(); ++i) keys[actionNames[i]] = keyName(states_[i].key);
    nlohmann::ordered_json root = nlohmann::ordered_json::object();
    root["version"] = configVersion;
    root["keys"] = keys;
    if (file.has_parent_path()) std::filesystem::create_directories(file.parent_path());
    auto temporary = file;
    temporary += "." + std::to_string(_getpid()) + ".tmp";
    try
    {
        std::ofstream out(temporary, std::ios::binary | std::ios::trunc);
        out.exceptions(std::ios::badbit | std::ios::failbit);
        out << root.dump(2) << '\n';
        out.close();
        std::filesystem::rename(temporary, file);
    }
    catch (...)
    {
        std::error_code ignored;
        std::filesystem::remove(temporary, ignored);
        throw;
    }
    Log::info("saved key config " + file.generic_string());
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
