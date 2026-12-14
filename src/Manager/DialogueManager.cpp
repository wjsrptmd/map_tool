#include "DialogueManager.hpp"
#include "../model/MapFile.hpp"
#include "../util/Log.hpp"
#include <nlohmann/json.hpp>
#include <fstream>
#include <initializer_list>
#include <set>
#include <sstream>
#include <utility>

namespace maptool
{
namespace
{
bool validSetId(const std::string& id)
{
    if (id.empty()) return false;
    for (const char c : id)
    {
        const bool letter = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z');
        const bool digit = c >= '0' && c <= '9';
        if (!letter && !digit && c != '_' && c != '-') return false;
    }
    return true;
}

bool validFileName(const std::string& name)
{
    if (name.size() != 9 || name.compare(5, 4, ".txt") != 0) return false;
    for (std::size_t i = 0; i < 5; ++i)
        if (name[i] < '0' || name[i] > '9') return false;
    return true;
}

void requireKeys(const nlohmann::json& object, std::initializer_list<const char*> required,
    std::initializer_list<const char*> optional, const std::string& where)
{
    if (!object.is_object()) maptool::fail(where + " needs an object");
    for (const auto& item : object.items())
    {
        bool known = false;
        for (const char* key : required)
            if (item.key() == key) known = true;
        for (const char* key : optional)
            if (item.key() == key) known = true;
        if (!known) maptool::fail(where + " has unknown key " + item.key());
    }
    for (const char* key : required)
        if (!object.contains(key)) maptool::fail(where + " " + std::string(key) + " is required");
}

std::string requireText(const nlohmann::json& object, const char* key, const std::string& where)
{
    if (!object.contains(key) || !object[key].is_string() || object[key].get<std::string>().empty())
        maptool::fail(where + "." + key + " must be text");
    return object[key].get<std::string>();
}
}

DialogueManager::DialogueManager(std::string language, std::string fallbackLanguage)
    : language_(std::move(language)), fallbackLanguage_(std::move(fallbackLanguage))
{
    if (!validSetId(language_)) maptool::failArgument("dialogue language is not a folder name: " + language_);
    if (!validSetId(fallbackLanguage_)) maptool::failArgument("dialogue fallback is not a folder name: " + fallbackLanguage_);
}

void DialogueManager::load(const std::string& dialogueSetId)
{
    if (sets_.contains(dialogueSetId)) return;
    if (!validSetId(dialogueSetId)) maptool::fail("dialogueSetId is not a folder name: " + dialogueSetId);
    const auto root = projectDirectory() / "dialogues";
    const auto loadSet = [&](const std::string& language) {
        const auto folder = root / language / dialogueSetId;
        const auto flow = folder / "flow.json";
        std::ifstream in(flow, std::ios::binary);
        if (!in) throw std::runtime_error("failed to open " + flow.generic_string());
        std::ostringstream buffer;
        buffer << in.rdbuf();
        return read(buffer.str(), flow.generic_string(), folder);
    };
    auto loaded = [&] {
        try { return loadSet(language_); }
        catch (const std::exception& error)
        {
            if (language_ == fallbackLanguage_) throw;
            Log::warning("using " + fallbackLanguage_ + " dialogue for " + dialogueSetId + ": " + error.what());
            return loadSet(fallbackLanguage_);
        }
    }();
    Log::info("loaded dialogue " + dialogueSetId + " nodes " + std::to_string(loaded.nodes.size()) + " start " + loaded.start);
    sets_.emplace(dialogueSetId, std::move(loaded));
}

const DialogueManager::Set& DialogueManager::set(const std::string& dialogueSetId) const
{
    const auto found = sets_.find(dialogueSetId);
    if (found == sets_.end()) maptool::failArgument("dialogue set is not loaded: " + dialogueSetId);
    return found->second;
}

DialogueManager DialogueManager::forLanguage(std::string language) const
{
    DialogueManager localized(std::move(language), fallbackLanguage_);
    for (const auto& entry : sets_)
        localized.load(entry.first);
    localized.cursors_ = cursors_;
    return localized;
}

std::string DialogueManager::cursorKey(const std::string& speakerId, const std::string& dialogueSetId)
{
    return speakerId + "|" + dialogueSetId;
}

DialogueManager::Line DialogueManager::next(const std::string& speakerId, const std::string& dialogueSetId)
{
    const auto& loadedSet = set(dialogueSetId);
    const auto key = cursorKey(speakerId, dialogueSetId);
    const auto found = cursors_.find(key);
    const std::string nodeId = found != cursors_.end() && loadedSet.nodes.contains(found->second)
        ? found->second : loadedSet.start;
    const auto& node = loadedSet.nodes.at(nodeId);
    cursors_[key] = node.next.empty() ? loadedSet.start : node.next;
    Log::info("dialogue " + dialogueSetId + " speaker " + speakerId + " node " + nodeId + (node.end ? " end" : "")
        + " next " + cursors_[key]);
    return { node.text, node.end };
}

DialogueManager::Set DialogueManager::read(const std::string& text, const std::string& label, const std::filesystem::path& folder)
{
    try
    {
        const auto root = nlohmann::json::parse(text);
        requireKeys(root, { "version", "start", "nodes" }, {}, "flow");
        if (!root["version"].is_number_integer() || root["version"].get<int>() != 1)
            maptool::fail("flow.version must be 1");
        Set result;
        result.start = requireText(root, "start", "flow");
        if (!root["nodes"].is_object() || root["nodes"].empty()) maptool::fail("flow.nodes needs at least one node");
        for (const auto& item : root["nodes"].items())
        {
            const auto where = "flow.nodes." + item.key();
            requireKeys(item.value(), { "file" }, { "next", "end" }, where);
            const auto file = requireText(item.value(), "file", where);
            if (!validFileName(file)) maptool::fail(where + ".file must be a 5 digit .txt name, not " + file);
            Node node;
            if (item.value().contains("next")) node.next = requireText(item.value(), "next", where);
            if (item.value().contains("end"))
            {
                if (!item.value()["end"].is_boolean()) maptool::fail(where + ".end must be true or false");
                node.end = item.value()["end"].get<bool>();
            }
            node.text = readText(folder / file);
            result.nodes.emplace(item.key(), std::move(node));
        }
        if (!result.nodes.contains(result.start)) maptool::fail("flow.start " + result.start + " is not in nodes");
        for (const auto& [id, node] : result.nodes)
            if (!node.next.empty() && !result.nodes.contains(node.next))
                maptool::fail("flow.nodes." + id + ".next " + node.next + " is not in nodes");

        // Every conversation must reach an end node. A conversation starts at flow.start
        // and right after each end node, and a node with no next goes back to flow.start.
        const auto after = [&](const Node& node) { return node.next.empty() ? result.start : node.next; };
        std::set<std::string> begins{ result.start };
        for (const auto& [id, node] : result.nodes)
            if (node.end) begins.insert(after(node));
        for (const auto& begin : begins)
        {
            std::set<std::string> seen;
            std::string current = begin;
            for (;;)
            {
                if (!seen.insert(current).second)
                    maptool::fail("flow conversation starting at " + begin + " never ends: put \"end\": true on a node of the loop");
                const auto& node = result.nodes.at(current);
                if (node.end) break;
                current = after(node);
            }
        }
        return result;
    }
    catch (const std::exception& error)
    {
        const std::string message = error.what();
        const auto prefix = label + ": ";
        if (message.starts_with(prefix)) throw;
        maptool::fail(prefix + message);
    }
}

std::string DialogueManager::readText(const std::filesystem::path& file)
{
    std::ifstream in(file, std::ios::binary);
    if (!in) maptool::fail("failed to open " + file.generic_string());
    std::ostringstream buffer;
    buffer << in.rdbuf();
    std::string raw = buffer.str();
    if (raw.compare(0, 3, "\xEF\xBB\xBF") == 0) raw.erase(0, 3);
    std::string text;
    text.reserve(raw.size());
    for (std::size_t i = 0; i < raw.size(); ++i)
    {
        if (raw[i] == '\r')
        {
            if (i + 1 < raw.size() && raw[i + 1] == '\n') continue;
            text.push_back('\n');
            continue;
        }
        text.push_back(raw[i]);
    }
    while (!text.empty() && (text.back() == '\n' || text.back() == ' ' || text.back() == '\t')) text.pop_back();
    if (text.empty()) maptool::fail(file.generic_string() + " has no dialogue text");
    return text;
}
}
