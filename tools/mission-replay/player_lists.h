// The two lists of the player: favorite moments (favorites.txt) and own scene names (names.txt), and the GitHub form
// that sends the names. Pure functions, also built by the self-check.
#pragma once
#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

// A favorite: "MISSION STAGE". Stage 0 is the beginning of the mission.
struct Favorite { std::string id; uint32_t stage; };
static bool parseFavorite(const std::string& line, Favorite& f) {
    char id[64];
    if (sscanf(line.c_str(), "%63s %x", id, &f.stage) != 2) return false;
    f.id = id;
    return true;
}
static int favoriteIndex(const std::vector<Favorite>& all, const std::string& id, uint32_t stage) {
    for (size_t i = 0; i < all.size(); i++)
        if (all[i].id == id && all[i].stage == stage) return static_cast<int>(i);
    return -1;
}

// A name that the player gave to a part: "SCRIPT STAGE SENT NAME". The same stage number can be in many scripts.
struct SceneName { uint32_t script, stage; bool sent; std::string name; };
constexpr size_t kNameMax = 48;
static bool nameChar(char c) {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || (c && strchr(" ',.!?&()/:-", c));
}
// Only the allowed characters, one space between words, at most kNameMax long. tools/stages/names.py has the same rules.
static std::string cleanName(const std::string& text) {
    std::string out;
    for (char c : text)
        if (nameChar(c) && (c != ' ' || (!out.empty() && out.back() != ' '))) out += c;
    if (out.size() > kNameMax) out.resize(kNameMax);
    while (!out.empty() && out.back() == ' ') out.pop_back();
    return out;
}
static bool parseSceneName(const std::string& line, SceneName& n) {
    int sent = 0, at = 0;
    if (sscanf(line.c_str(), "%x %x %d %n", &n.script, &n.stage, &sent, &at) != 3 || !at) return false;
    n.sent = sent != 0;
    n.name = cleanName(line.substr(static_cast<size_t>(at)));
    return !n.name.empty();
}

static std::string urlEncode(const std::string& s) {
    std::string out;
    char b[4];
    for (unsigned char c : s) {
        if (isalnum(c) || (c && strchr("-_.~", c))) out += static_cast<char>(c);
        else if (c == ' ') out += '+';
        else snprintf(b, sizeof(b), "%%%02X", c), out += b;
    }
    return out;
}

// One line of the form: "SCRIPT-STAGE | Safe Word, part 6 | Safe chase". Only the numbers and the name count. The middle
// is for people.
struct Submission { uint32_t script, stage; std::string where, name; bool late; };  // late: after chapter 3, or not known
static std::string submissionLine(const Submission& s) {
    char b[32];
    snprintf(b, sizeof(b), "%08X-%08X", s.script, s.stage);
    return std::string(b) + " | " + s.where + " | " + s.name + "\n";
}
// The address of the form with everything filled in, for as many of ALL as fit. Names of the late story get their own
// form with a warning in the subject, so that nobody opens a spoiler by accident. USED: the entries that are in it.
constexpr size_t kUrlMax = 2000;  // Windows opens addresses up to about 2080 characters
static std::string submissionUrl(const std::string& repo, const std::string& version, const std::vector<Submission>& all, std::vector<size_t>& used) {
    used.clear();
    if (all.empty()) return "";
    const bool late = std::all_of(all.begin(), all.end(), [](const Submission& s) { return s.late; });
    const std::string head = repo + "/issues/new?template=scene-names.yml&version=" + urlEncode(version) + "&title=", mid = "&names=";
    std::string names;
    for (size_t i = 0; i < all.size(); i++) {
        if (all[i].late != late) continue;
        const std::string more = urlEncode(submissionLine(all[i]));
        if (!used.empty() && head.size() + mid.size() + 100 + names.size() + more.size() > kUrlMax) break;
        names += more, used.push_back(i);
    }
    const std::string title = "[Scene names] " + std::to_string(used.size()) + (used.size() == 1 ? " name" : " names") + (late ? " (late story, SPOILERS)" : "");
    return head + urlEncode(title) + mid + names;
}
