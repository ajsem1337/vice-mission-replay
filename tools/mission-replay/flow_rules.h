#pragma once
// flow.txt: what the steps of the story do to the world. tools/lists/get-lists.ps1 makes it from the player's own game.
//   done NODE FLAG            the flag is on when this step is finished
//   while NODE FLAG           the flag is on while this step is active
//   offer NODE CONTENT        the content (16 bytes as hex) is on while this step is active: a mission, or a trigger for one
//   map NODE PLACE STATE F    the place has this state while this step is active (F: 1 for a change at once)
// A story jump goes back in the story, but leaves flags and places as they were later. The motel of Breakfast Run stayed
// closed that way (2026-12-13). So after a jump, the plugin looks for flags and places that no step explains any more.
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <map>
#include <set>
#include <vector>

struct FlowRow { char kind; uint32_t node, a, b; bool now; };  // kind: 'd', 'w' or 'm'
inline bool parseFlowRow(const char* line, FlowRow& r) {
    char kind[8];
    unsigned node = 0, a = 0, b = 0, now = 0;
    const int n = sscanf(line, "%7s %x %x %x %u", kind, &node, &a, &b, &now);
    r = {kind[0], node, a, b, now != 0};
    return n >= 3 && (r.kind == 'm' ? n == 5 : r.kind == 'd' || r.kind == 'w') && node && a;
}

struct Offer { uint32_t node; uint64_t content[2]; };
inline bool parseOffer(const char* line, Offer& o) {
    char hex[33];
    unsigned node = 0;
    if (sscanf(line, "offer %x %32[0-9a-f]", &node, hex) != 2 || strlen(hex) != 32) return false;
    unsigned char bytes[16];
    for (int i = 0; i < 16; i++) {
        unsigned b = 0;
        sscanf(hex + 2 * i, "%2x", &b);
        bytes[i] = static_cast<unsigned char>(b);
    }
    o.node = node;
    memcpy(o.content, bytes, 16);
    return true;
}
// What the story offered before the jump and does not offer now.
inline std::vector<Offer> leftOffers(const std::vector<Offer>& all, const std::set<uint32_t>& before, const std::set<uint32_t>& now) {
    std::set<std::pair<uint64_t, uint64_t>> keep;
    for (const Offer& o : all)
        if (now.count(o.node)) keep.insert({o.content[0], o.content[1]});
    std::vector<Offer> out;
    for (const Offer& o : all)
        if (before.count(o.node) && !now.count(o.node) && !keep.count({o.content[0], o.content[1]})) out.push_back(o);
    return out;
}

// The flags that are on although none of their steps is finished or active.
template <typename On>
std::set<uint32_t> leftFlags(const std::vector<FlowRow>& rows, const std::set<uint32_t>& active, const std::set<uint32_t>& finished, On on) {
    std::map<uint32_t, bool> explained;
    for (const FlowRow& r : rows)
        if (r.kind != 'm') explained[r.a] |= r.kind == 'd' ? finished.count(r.node) != 0 : active.count(r.node) != 0;
    std::set<uint32_t> out;
    for (const auto& [flag, ok] : explained)
        if (!ok && on(flag)) out.insert(flag);
    return out;
}

// The places that still have the state of a step that is not active, when no other step holds them.
template <typename State>
std::vector<FlowRow> leftPlaces(const std::vector<FlowRow>& rows, const std::set<uint32_t>& active, State state) {
    std::set<uint32_t> held;
    for (const FlowRow& r : rows)
        if (r.kind == 'm' && active.count(r.node)) held.insert(r.a);
    std::vector<FlowRow> out;
    for (const FlowRow& r : rows)
        if (r.kind == 'm' && !held.count(r.a) && state(r.a) == r.b) held.insert(r.a), out.push_back(r);
    return out;
}
