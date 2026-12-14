// Reads of the story flow, for MissionReplay. Nothing here writes to the game.
#pragma once
#include <windows.h>
#include <cctype>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <set>
#include <string>
#include <vector>

// ---- Pure parts --------------------------------------------------------------------------------

struct FlowRead {
    bool ok = false;           // a runner was found and the list was read
    std::string runner;        // runner address as printed ("0x..."), changes after a save load
    uint64_t state = 0;        // the runner's state object, read directly between scans
    std::string why;           // the last output line when !ok
    std::set<uint32_t> ids;    // node ids in the list
};

inline bool isHex8(const char* p, size_t n) {
    if (n != 8) return false;
    for (size_t i = 0; i < n; i++)
        if (!isxdigit(static_cast<unsigned char>(p[i]))) return false;
    return true;
}

// Parses flowRun output for "active N" or "finished N". Header lines start with "program" or "runner";
// id lines hold 8-digit hex ids separated by spaces.
inline FlowRead parseList(const std::string& out, int okFlag) {
    FlowRead r;
    size_t pos = 0;
    std::string last;
    while (pos <= out.size()) {
        size_t e = out.find('\n', pos);
        if (e == std::string::npos) e = out.size();
        std::string line = out.substr(pos, e - pos);
        pos = e + 1;
        if (line.empty()) continue;
        last = line;
        if (line.rfind("program", 0) == 0) continue;
        if (line.rfind("runner ", 0) == 0) {
            if (r.runner.empty()) r.runner = line.substr(7, line.find(' ', 7) - 7);
            size_t sp = line.find("  state ");
            if (!r.state && sp != std::string::npos) r.state = strtoull(line.c_str() + sp + 8, nullptr, 16);
            continue;
        }
        bool all = true;
        std::vector<uint32_t> got;
        for (size_t i = 0; i < line.size();) {
            while (i < line.size() && line[i] == ' ') i++;
            size_t j = i;
            while (j < line.size() && line[j] != ' ') j++;
            if (j > i) {
                if (isHex8(line.c_str() + i, j - i)) got.push_back(strtoul(line.substr(i, j - i).c_str(), nullptr, 16));
                else all = false;
            }
            i = j;
        }
        if (all) r.ids.insert(got.begin(), got.end());
    }
    r.ok = okFlag && !r.runner.empty();
    if (!r.ok) r.why = last.empty() ? "no output" : last;
    return r;
}

// The game's 32-bit text hash (joaat, lowercase).
inline uint32_t joaat(const std::string& t) {
    uint32_t h = 0;
    for (char c : t) {
        h += static_cast<unsigned char>(tolower(static_cast<unsigned char>(c)));
        h += h << 10;
        h ^= h >> 6;
    }
    h += h << 3;
    h ^= h >> 11;
    return h + (h << 15);
}

// ---- Direct reads of the flow state (ported from ViceHook src/flow.cpp, MIT, (c) 2026 Ethan Aldrich) ------
// flowRun scans the script heaps on every call (150-300 ms, a visible stutter). The runner's state object is
// long-lived, so the plugin takes its address from one flowRun and then reads its two dictionaries directly,
// as ViceHook's own `flow arm` keeps its objects between frames. Each read checks the object headers again.

// A bad address fails instead of faulting. VirtualQuery before each read did the same, but its cost grows with the
// size of the memory region, so a story read stuttered the game.
inline bool rawRead(uint64_t p, void* out, size_t n) {
    SIZE_T got = 0;
    return p >= 0x10000 && p + n >= p &&
           ReadProcessMemory(GetCurrentProcess(), reinterpret_cast<const void*>(p), out, n, &got) && got == n;
}
inline uint64_t q64(uint64_t p) { uint64_t v = 0; rawRead(p, &v, 8); return v; }
inline uint32_t q32(uint64_t p) { uint32_t v = 0; rawRead(p, &v, 4); return v; }

constexpr uint64_t kHeaderMask = 0x00FFFFFFFFFFFFFFull;
constexpr uint32_t kActiveOff = 0x18, kFinishedOff = 0x20;  // FlowContext dictionaries
constexpr uint32_t kRecIndex = 0x1C, kRecGeneric = 0x34, kRecProgram = 0x50, kDictionary = 0x8000004A;

// True when D is a Dictionary`2 whose type record is where its own program says.
inline bool isDictionary(uint64_t d) {
    uint64_t rec = q64(d) & kHeaderMask;
    if (!d || !rec) return false;
    uint64_t prog = q64(rec + kRecProgram), types = q64(prog + 0x30);
    return types && types + 0x88ull * q32(rec + kRecIndex) == rec && q32(rec + kRecGeneric) == kDictionary;
}

// The keys of a flow dictionary: {+0x10 entries array, +0x18 count}; the array's element size is at +0x10 and its
// data starts at +0x28; an entry is {i32 hash (negative: free), i32 next, i32 key, ...}.
inline bool readDict(uint64_t dict, std::set<uint32_t>& out) {
    out.clear();
    if (!isDictionary(dict)) return false;
    uint64_t arr = q64(dict + 0x10);
    int32_t count = static_cast<int32_t>(q32(dict + 0x18));
    uint32_t esz = q32(arr + 0x10);
    if (!arr || count < 0 || count > 100000 || esz < 16 || esz > 64) return false;
    // One copy of the whole array: a checked read per entry took milliseconds per list, in the game's frame.
    static std::vector<uint8_t> copy;
    copy.resize(static_cast<size_t>(count) * esz);
    if (count && !rawRead(arr + 0x28, copy.data(), copy.size())) return false;
    for (int32_t i = 0; i < count; i++) {
        int32_t hash;
        uint32_t key;
        memcpy(&hash, &copy[static_cast<size_t>(i) * esz], 4);
        memcpy(&key, &copy[static_cast<size_t>(i) * esz + 8], 4);
        if (hash >= 0) out.insert(key);
    }
    return true;
}
