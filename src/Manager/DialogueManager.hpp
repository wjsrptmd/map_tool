#pragma once
#include <filesystem>
#include <map>
#include <string>

namespace maptool
{
// Reads resources/dialogues/{language}/{dialogueSetId}/flow.json and its numbered .txt lines.
//
// One flow.json can hold several conversations. A node with "end": true is the last line of a conversation.
// Each interaction plays lines from the speaker's current node up to and including the next end node, then the
// speaker moves on to that end node's next, which is where its following conversation starts.
// Each speaker (one NPC instance) remembers its own position.
class DialogueManager
{
public:
    // One line of a conversation. last is true on the end node: nothing follows in this conversation.
    struct Line
    {
        std::string text;
        bool last = false;
    };

    DialogueManager(std::string language, std::string fallbackLanguage);

    const std::string& language() const noexcept { return language_; }

    // Loads and checks one dialogue set from disk. Safe to call again; a loaded set is not read twice.
    void load(const std::string& dialogueSetId);
    DialogueManager forLanguage(std::string language) const;

    // The speaker's next line, then the speaker moves on to the node's next.
    // Call it again while the previous line was not last to continue the same conversation.
    Line next(const std::string& speakerId, const std::string& dialogueSetId);

private:
    struct Node
    {
        std::string text;
        std::string next;
        bool end = false;
    };
    struct Set
    {
        std::string start;
        std::map<std::string, Node> nodes;
    };

    // Parses and checks flow.json text and reads every node file from the folder. label is used in error messages.
    static Set read(const std::string& text, const std::string& label, const std::filesystem::path& folder);
    static std::string readText(const std::filesystem::path& file);
    const Set& set(const std::string& dialogueSetId) const;
    static std::string cursorKey(const std::string& speakerId, const std::string& dialogueSetId);

    std::string language_;
    std::string fallbackLanguage_;
    std::map<std::string, Set> sets_;
    std::map<std::string, std::string> cursors_;
};
}
