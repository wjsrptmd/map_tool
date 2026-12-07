#pragma once
#include <filesystem>
#include <map>
#include <string>

namespace maptool
{
// Reads resources/dialogues/{language}/{dialogueSetId}/flow.json and its numbered .txt lines.
// Each speaker (one NPC instance) remembers which node it shows next.
class DialogueManager
{
public:
    explicit DialogueManager(std::string language = "korean");

    const std::string& language() const noexcept { return language_; }

    // Loads and checks one dialogue set. Safe to call again; a loaded set is not read twice.
    void load(const std::string& dialogueSetId);
    bool loaded(const std::string& dialogueSetId) const;

    // Text the speaker says on this interaction. The speaker then moves on to the node's next.
    const std::string& talk(const std::string& speakerId, const std::string& dialogueSetId);
    // Node the speaker will show on its next interaction.
    const std::string& upcoming(const std::string& speakerId, const std::string& dialogueSetId);

    // Checks flow.json text. Node files are checked and read only when a folder is given. label is used in error messages.
    static void checkFlow(const std::string& text, const std::string& label, const std::filesystem::path& folder = {});

private:
    struct Node
    {
        std::string text;
        std::string next;
    };
    struct Set
    {
        std::string start;
        std::map<std::string, Node> nodes;
    };

    // With an empty folder only the structure is checked and no text is loaded.
    static Set read(const std::string& text, const std::string& label, const std::filesystem::path& folder);
    static std::string readText(const std::filesystem::path& file);
    const Set& set(const std::string& dialogueSetId) const;
    static std::string cursorKey(const std::string& speakerId, const std::string& dialogueSetId);

    std::string language_;
    std::map<std::string, Set> sets_;
    std::map<std::string, std::string> cursors_;
};
}
