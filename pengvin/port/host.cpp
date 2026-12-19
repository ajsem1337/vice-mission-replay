// The host of Mission & Moments Replay on PengVIn: the ViceHook functions that MissionReplay.cpp looks up, the Win32 calls
// that touch the game or the player, and what keeps a replay out of the saves and the achievements.
// GPL-3.0-or-later, as the mod. The drawing and the input follow ViceHook for PengVIn (MIT).
#include <flow.h>
#include <pengvin_mod.h>
#include <poll.h>
#include <unistd.h>
#include <windows.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <ctime>
#include <mutex>
#include <set>
#include <thread>
#include <utility>

#include "host.h"
#include "replay_saves.h"
#include "vh_text.h"

BOOL APIENTRY DllMain(HMODULE module, DWORD reason, LPVOID);

namespace {

namespace fs = std::filesystem;
const pengvin_host_api_t* g_host;
fs::path g_data, g_own;  // the data folder PengVIn gives, and MissionReplay in it: g_dir of the mod
std::atomic<bool> g_stopping{false};

pengvin_utf8_t utf8(const std::string& s) { return {reinterpret_cast<const uint8_t*>(s.data()), s.size()}; }
std::string text(pengvin_utf8_t s) { return {reinterpret_cast<const char*>(s.data), s.data ? s.len : 0}; }
void note(const std::string& s) {
    g_host->log(g_host->ctx, PENGVIN_LOG_INFO, utf8(s));
    if (std::ofstream f(g_own / "replay.log", std::ios::app); f) {
        SYSTEMTIME t;
        GetLocalTime(&t);
        char at[32];
        snprintf(at, sizeof(at), "%04d-%02d-%02d %02d:%02d:%02d  ", t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute, t.wSecond);
        f << at << s << '\n';
    }
}

// ---- Which story is loaded -----------------------------------------------------------------------------------------
// Upstream sees a load by the id of its script thread: a load starts all scripts again, with new ids. PengVIn ticks mods on
// a script it elects, and can elect another one without any load. So this looks at all scripts: while one of those known
// still runs, it is the same story. When none of them ran for some looks, but others did, a story was loaded.

constexpr uint32_t kLookEvery = 5, kLooks = 12;  // frames
std::mutex g_storyLock;
std::set<uint32_t> g_known, g_seen;
uint32_t g_lookFrame = UINT32_MAX, g_gone;
uint64_t g_lastThread;
std::atomic<uint32_t> g_story{0};

bool watchScripts(uintptr_t, uintptr_t thread, uint32_t frame) {
    std::lock_guard<std::mutex> lock(g_storyLock);
    if (frame != g_lookFrame && !g_seen.empty()) {
        const bool same = std::any_of(g_seen.begin(), g_seen.end(), [](uint32_t id) { return g_known.count(id) != 0; });
        if (same) g_known.insert(g_seen.begin(), g_seen.end()), g_gone = 0;
        else if (g_known.empty() || ++g_gone >= kLooks) g_known = g_seen, g_gone = 0, g_story++;
        g_seen.clear(), g_lastThread = 0;
    }
    if (frame % kLookEvery) return false;
    g_lookFrame = frame;
    if (thread == g_lastThread) return true;
    g_lastThread = thread;
    uint64_t instance = 0;
    uint32_t id = 0;
    const auto read = g_host->memory.read;
    if (read(thread + 0x8, reinterpret_cast<uint8_t*>(&instance), 8) && instance > 0x10000 && read(instance + 0x348, reinterpret_cast<uint8_t*>(&id), 4) && id) g_seen.insert(id);
    return true;  // the later scripts of this frame too
}

// ---- Drawing: the script fills a list, the overlay shows the last whole one ------------------------------------------

struct Cmd { char kind; float x, y, w, h; uint32_t rgba; int align; std::string text; };
std::vector<Cmd> g_building, g_shown;
std::mutex g_drawLock;
std::vector<std::string> g_textures;
vhtext::Painter g_painter;  // overlay thread
std::atomic<float> g_width{0}, g_height{0}, g_line{18}, g_em{0};  // the overlay, and PengVIn's letters at scale 1

// The favorite sign and the recorder dot are in neither font, so they are drawn as shapes.
void drawStar(const pengvin_overlay_t* o, float x, float y, float size, float r, float g, float b, float a) {
    const auto point = [&](int i, float d) { const float t = static_cast<float>(i) * 0.62831853f; return std::pair{x + std::sin(t) * d, y - std::cos(t) * d}; };
    for (int i = 0; i < 10; i++) {
        const auto p = point(i, i % 2 ? size * 0.4f : size), q = point(i + 1, i % 2 ? size : size * 0.4f);
        o->triangle(o->ctx, x, y, p.first, p.second, q.first, q.second, r, g, b, a);
    }
}
void drawRect(float x, float y, float w, float h, uint32_t c) { g_building.push_back({'R', x, y, w, h, c, 0, {}}); }
std::string letters(const char* t) {  // the arrows of the rows, which PengVIn's font does not have
    const std::string s = t;
    return s == "\xE2\x80\xB9" ? "<" : s == "\xE2\x80\xBA" ? ">" : s;
}
void drawText(const char* t, float x, float y, float size, uint32_t c, int align) {
    if (t && *t) g_building.push_back({'T', x, y, 0, size, c, align, letters(t)});
}
float scaleOf(float size) { return std::clamp(std::max(8.0f, size * g_height) / g_line, 0.45f, 4.0f); }
float getTextWidth(const char* t, float size) {  // in parts of the width; 0 until the overlay was there
    return t && g_em > 0 ? vhtext::units(letters(t), scaleOf(size)) * g_em * scaleOf(size) / g_width : 0;
}
int createTexture(const char* path) {
    const auto at = std::find(g_textures.begin(), g_textures.end(), path);
    if (at != g_textures.end()) return static_cast<int>(at - g_textures.begin());
    return g_textures.push_back(path), static_cast<int>(g_textures.size() - 1);
}
void drawImage(int id, float x, float y, float w, float h, float opacity) {
    if (id < 0 || id >= static_cast<int>(g_textures.size())) return;
    g_building.push_back({'I', x, y, w, h, 0xFFFFFF00u | static_cast<uint32_t>(std::clamp(opacity, 0.0f, 1.0f) * 255), 0, g_textures[static_cast<size_t>(id)]});
}
void showNotification(const char* t) { g_host->toast(g_host->ctx, utf8(t), 5000); }

// ---- Input ---------------------------------------------------------------------------------------------------------

using KeyHandler = void (*)(DWORD, WORD, BYTE, BOOL, BOOL, BOOL, BOOL);
struct KeyEvent { uint8_t vk; bool down; uint16_t repeats; };
std::mutex g_inputLock;
std::vector<KeyEvent> g_keyQueue;
KeyHandler g_keyHandler;
pengvin_pad_t g_pads[4];
bool g_padThere[4];
std::atomic<int> g_openFor{0};  // ticks: the menu blocks the game's input each frame while it is open
bool g_taken[256];              // keys whose press was kept, so their release is too

void keyboardHandlerRegister(KeyHandler h) { g_keyHandler = h; }
void keyboardHandlerUnregister(KeyHandler) { g_keyHandler = nullptr; }
void blockGameInput(uint32_t what) {
    g_openFor = 3;
    g_host->input.block_title(g_host->input.ctx, (what & 1 ? PENGVIN_BLOCK_KEYBOARD : 0) | (what & 2 ? PENGVIN_BLOCK_PAD_NAV : 0) | (what & 4 ? PENGVIN_BLOCK_MOUSE : 0));
}
struct XPad { WORD buttons; BYTE lt, rt; SHORT lx, ly, rx, ry; };
BOOL getPadState(XPad* out) {
    static constexpr struct { uint32_t pengvin; WORD xinput; } kBits[] = {
        {PENGVIN_PAD_DPAD_UP, 1}, {PENGVIN_PAD_DPAD_DOWN, 2}, {PENGVIN_PAD_DPAD_LEFT, 4}, {PENGVIN_PAD_DPAD_RIGHT, 8}, {PENGVIN_PAD_MENU, 0x10},
        {PENGVIN_PAD_VIEW, 0x20}, {PENGVIN_PAD_LEFT_THUMB, 0x40}, {PENGVIN_PAD_RIGHT_THUMB, 0x80}, {PENGVIN_PAD_LEFT_SHOULDER, 0x100},
        {PENGVIN_PAD_RIGHT_SHOULDER, 0x200}, {PENGVIN_PAD_A, 0x1000}, {PENGVIN_PAD_B, 0x2000}, {PENGVIN_PAD_X, 0x4000}, {PENGVIN_PAD_Y, 0x8000}};
    *out = {};
    bool any = false;
    std::lock_guard<std::mutex> lock(g_inputLock);
    for (int i = 0; i < 4; i++)
        for (const auto& b : kBits)
            if (g_padThere[i]) any = true, out->buttons |= g_pads[i].buttons & b.pengvin ? b.xinput : 0;
    return any;
}

// ---- Scripts and natives -------------------------------------------------------------------------------------------

void (*g_main)();
uint64_t g_fiber;
uint64_t g_native, g_args[32], g_results[16];
size_t g_argc;
constexpr uint64_t kThisThread = 0x9410969FAAADA3CBull;  // GET_ID_OF_THIS_THREAD

void scriptRegister(HMODULE, void (*main)()) { g_main = main; }
void scriptUnregister(HMODULE) {}
void scriptWait(DWORD ms) {
    {
        std::lock_guard<std::mutex> lock(g_drawLock);
        g_shown.swap(g_building);
    }
    g_building.clear();
    g_host->fibers.wait(g_host->fibers.ctx, ms);
    std::vector<KeyEvent> keys;
    {
        std::lock_guard<std::mutex> lock(g_inputLock);
        keys.swap(g_keyQueue);
    }
    for (const KeyEvent& k : keys)
        if (g_keyHandler) g_keyHandler(k.vk, k.repeats, 0, FALSE, FALSE, k.down ? k.repeats > 0 : TRUE, !k.down);
}
void runMain(uintptr_t) {
    try {
        g_main();
    } catch (const std::exception& e) {
        note(std::string("stopped: ") + e.what());
    }
}
void nativeInit(uint64_t id) { g_native = id, g_argc = 0; }
void nativePush64(uint64_t v) { if (g_argc < 32) g_args[g_argc++] = v; }
uint64_t* nativeCall() {  // null when it did not run
    memset(g_results, 0, sizeof(g_results));
    if (g_native == kThisThread) return g_results[0] = g_story, g_results;
    return g_host->natives.invoke(g_native, g_args, g_argc, g_results, 16) ? g_results : nullptr;
}
int flowRun(const char* line, char* out, int size) {
    std::string answer;
    const bool ok = vhflow::run(line, answer);
    snprintf(out, static_cast<size_t>(size), "%s", answer.c_str());
    return ok;
}
void* getGameBase() { return reinterpret_cast<void*>(g_host->title_base); }

// ---- The saves and the achievements of the player ------------------------------------------------------------------

fs::path xdg(const char* name, const char* fallback) {
    const char *v = getenv(name), *home = getenv("HOME");
    return (v && *v == '/' ? fs::path(v) : fs::path(home ? home : "/") / fallback) / "PengVIn";
}
bool holdsTitle(const fs::path& p) {
    std::error_code e;
    return p.is_absolute() && fs::is_directory(replay_saves::titleDir(p) / "saves", e);
}
// The saves folder named by whoever started the game: that is certain.
fs::path toldSaves() {
    const char* v = getenv("MISSION_REPLAY_SAVES");
    return v && holdsTitle(v) ? fs::path(v) : fs::path();
}
// PengVIn does not tell a mod its saves folder. These are the places it can be: the setting of this mod, else the command
// line of the PengVIn that started the title, every `saves = "..."` of its settings, and its usual place.
std::vector<fs::path> possibleSaves() {
    std::vector<fs::path> all;
    const auto add = [&](std::string p) {
        p.erase(std::remove(p.begin(), p.end(), '"'), p.end());
        while (p.size() > 1 && p.back() == '/') p.pop_back();
        std::error_code e;
        if (!holdsTitle(p)) return;
        if (const fs::path real = fs::canonical(p, e); !e && std::find(all.begin(), all.end(), real) == all.end()) all.push_back(real);
    };
    char own[MAX_PATH];
    GetPrivateProfileStringA("MissionReplay", "saves", "", own, sizeof(own), (g_own / "MissionReplay.ini").c_str());
    if (*own) return add(own), all;
    std::ifstream cmd("/proc/" + std::to_string(getppid()) + "/cmdline", std::ios::binary);
    for (std::string a; std::getline(cmd, a, '\0');)
        if (a.rfind("paths.saves=", 0) == 0) add(a.substr(12));
    std::ifstream config(xdg("XDG_CONFIG_HOME", ".config") / "config.toml");
    for (std::string l; std::getline(config, l);)
        if (l.rfind("saves", 0) == 0)
            if (const size_t a = l.find('"'), b = l.rfind('"'); a != std::string::npos && b > a) add(l.substr(a, b - a + 1));
    add((xdg("XDG_DATA_HOME", ".local/share") / "saves").string());
    return all;
}
fs::file_time_type g_started;
bool writtenNow(const fs::path& saves) {  // a story save that is newer than the start of the game
    std::error_code e;
    for (fs::recursive_directory_iterator i(replay_saves::titleDir(saves) / "saves", e), end; !e && i != end; i.increment(e)) {
        std::error_code f;
        if (i->path().string().find("/SARC") != std::string::npos && i->is_regular_file(f) && i->last_write_time(f) >= g_started && !f) return true;
    }
    return false;
}
fs::path g_saves;

// PengVIn reads and writes this file for each request of the title, so a changed one counts at once. BEFORE is the file as it
// was at the start of the replay, SEEN as the replay last left it. The old one comes back only over one of these two: after
// a crash the player can have earned more without this mod.
fs::path achievements() { return xdg("XDG_STATE_HOME", ".local/state") / "achievements.json"; }
std::string whole(const fs::path& p) {
    std::error_code e;
    return fs::is_regular_file(p, e) ? replay_saves::bytes(p) : std::string();
}
void put(const fs::path& p, const std::string& s) {
    const fs::path fresh = p.string() + ".mission-replay";
    std::ofstream f(fresh, std::ios::binary | std::ios::trunc);
    f << s;
    f.close();
    if (!f) throw std::runtime_error("could not write " + fresh.string());
    replay_saves::flush(fresh);
    fs::rename(fresh, p);
}
void achievementsBegin() {
    const std::string now = whole(achievements());
    put(g_own / "achievements.seen", now), put(g_own / "achievements.before", now);
}
void achievementsLook() {
    if (const std::string now = whole(achievements()); now != whole(g_own / "achievements.seen")) put(g_own / "achievements.seen", now);
}
void achievementsBack() {
    std::error_code e;
    if (!fs::exists(g_own / "achievements.before", e)) return;
    const std::string before = whole(g_own / "achievements.before"), now = whole(achievements());
    if (now != before && now == whole(g_own / "achievements.seen")) {
        if (before.empty()) fs::remove(achievements());
        else put(achievements(), before);
        note("the achievements are as they were before the replay");
    }
    fs::remove(g_own / "achievements.before");
}

void putBack(const fs::path& saves) {
    const fs::path kept = g_own / "replay-saves";
    char stamp[32];
    const std::time_t now = std::time(nullptr);
    std::strftime(stamp, sizeof(stamp), "%Y%m%dT%H%M%SZ", std::gmtime(&now));
    const int n = replay_saves::revert(saves, kept / stamp);
    note("the saves are as they were before the replay: " + std::to_string(n) + " containers put back, what the replay wrote is in " + (kept / stamp).string());
    std::vector<fs::path> old;
    for (const auto& e : fs::directory_iterator(kept)) old.push_back(e.path());
    std::sort(old.rbegin(), old.rend());
    for (size_t i = 5; i < old.size(); i++) fs::remove_all(old[i]);
}

// Before the title runs: whatever was cut off is put right here, so no story of a replay is ever opened by the game.
void recover() {
    std::vector<fs::path> places = possibleSaves();
    if (const fs::path told = toldSaves(); !told.empty()) places = {told};
    for (const fs::path& p : places)
        try {
            if (replay_saves::isOpen(p)) note("the last replay was cut off"), putBack(p);
        } catch (const std::exception& e) {
            note("the saves could not be put back: " + std::string(e.what()));
            const std::string say = "Mission Replay: your saves still hold a replay. See replay.log";
            g_host->toast(g_host->ctx, utf8(say), 20000);
            return;  // the marks below stay, so the mod warns as upstream does
        }
    try {
        achievementsBack();
    } catch (const std::exception& e) {
        note("the achievements could not be put back: " + std::string(e.what()));
    }
    const std::string ini = (g_own / "MissionReplay.ini").string();
    for (const char* key : {"before", "finished", "node"})
        if (GetPrivateProfileIntA("Replay", key, 0, ini.c_str())) WritePrivateProfileStringA("Replay", key, "0", ini.c_str());
    char pending[64];
    if (GetPrivateProfileStringA("Replay", "pending", "", pending, sizeof(pending), ini.c_str())) WritePrivateProfileStringA("Replay", "pending", "", ini.c_str());
}

// Starts a program outside the title. Its output up to MAX bytes, or nothing after 15 s.
bool program(std::vector<const char*> argv, size_t max, std::string* out) {
    pengvin_program_run_t run{};
    run.size = sizeof(run), run.argc = static_cast<uint32_t>(argv.size()), run.argv = argv.data(), run.input = -1, run.flags = PENGVIN_PROGRAM_NETWORK;
    pengvin_program_started_t started{};
    started.size = sizeof(started);
    if (g_host->programs.run(g_host->programs.ctx, &run, &started) != 0) return false;
    close(started.errors);
    bool whole = !out;
    const auto until = std::chrono::steady_clock::now() + std::chrono::seconds(15);
    while (out) {
        const auto left = std::chrono::duration_cast<std::chrono::milliseconds>(until - std::chrono::steady_clock::now()).count();
        pollfd p{started.output, POLLIN, 0};
        char part[4096];
        if (left <= 0 || poll(&p, 1, static_cast<int>(left)) <= 0) break;
        const ssize_t n = read(started.output, part, sizeof(part));
        if (n <= 0) { whole = n == 0; break; }
        out->append(part, static_cast<size_t>(n));
        if (out->size() > max) break;
    }
    close(started.output);
    return whole;
}
std::atomic<int> g_threads{0};

}  // namespace

// ---- What upstream.patch calls ---------------------------------------------------------------------------------------

namespace mrhost {

fs::path saves(std::string& why) {
    if (g_saves.empty()) g_saves = toldSaves();
    if (g_saves.empty()) {
        std::vector<fs::path> now;
        for (const fs::path& p : possibleSaves())
            if (writtenNow(p)) now.push_back(p);
        if (now.size() == 1) g_saves = now[0];
        else if (now.empty()) why = "nothing was started. Save the game by hand in a new slot first, then start the replay again";
        else why = "nothing was started. More than one saves folder is in use. Write the path of yours after \"saves=\" in MissionReplay.ini";
        if (!g_saves.empty()) note("saves folder found: " + g_saves.string());
    }
    return g_saves.empty() ? fs::path() : replay_saves::titleDir(g_saves) / "saves";
}
bool begin(std::string& why) {
    if (saves(why).empty()) return false;
    try {
        achievementsBegin();
        replay_saves::begin(g_saves);
        return true;
    } catch (const std::exception& e) {
        note("the saves were not kept: " + std::string(e.what()));
        return why = "your saves could not be copied, so nothing was started", false;
    }
}
void cancel() {
    try {
        if (!g_saves.empty()) replay_saves::cancel(g_saves);
        fs::remove(g_own / "achievements.before");
    } catch (const std::exception& e) {
        note("the replay that did not start is still marked: " + std::string(e.what()));
    }
}
bool open() {
    std::error_code e;
    return !g_saves.empty() && fs::is_directory(replay_saves::openDir(g_saves), e);
}
void look() {
    try {
        if (open()) achievementsLook();
    } catch (const std::exception& e) {
        note("achievements: " + std::string(e.what()));
    }
}
bool end() {
    try {
        achievementsLook(), achievementsBack();
        putBack(g_saves);
        return true;
    } catch (const std::exception& e) {
        return note("the saves could not be put back: " + std::string(e.what())), false;
    }
}
bool readWeb(const std::string& url, size_t max, std::string& out) {
    out.clear();
    return program({"curl", "-fsS", "--proto", "=https", "--max-time", "12", "-A", "MissionReplay", "--", url.c_str()}, max, &out) && !out.empty();
}

}  // namespace mrhost

// ---- win32/windows.h ---------------------------------------------------------------------------------------------------

BOOL ReadProcessMemory(HANDLE, const void* at, void* out, SIZE_T n, SIZE_T* got) {
    const bool ok = g_host->memory.read(reinterpret_cast<uintptr_t>(at), static_cast<uint8_t*>(out), n);
    if (got) *got = ok ? n : 0;
    return ok;
}
BOOL WriteProcessMemory(HANDLE, void* at, const void* in, SIZE_T n, SIZE_T* put) {
    const bool ok = g_host->memory.write(reinterpret_cast<uintptr_t>(at), static_cast<const uint8_t*>(in), n);
    if (put) *put = ok ? n : 0;
    return ok;
}
SIZE_T VirtualQuery(const void* at, MEMORY_BASIC_INFORMATION* mi, SIZE_T) {
    vhflow::Region r{};
    if (!vhflow::regionAt(reinterpret_cast<uint64_t>(at), r)) return 0;
    *mi = {reinterpret_cast<void*>(r.base), reinterpret_cast<void*>(r.allocation), r.size, r.state, r.protect};
    return sizeof(*mi);
}
BOOL K32GetModuleInformation(HANDLE, HMODULE m, MODULEINFO* out, DWORD) {
    *out = {m, g_host->title_image_size, nullptr};
    return TRUE;
}
HMODULE GetModuleHandleW(const WinText& name) { return name.s == "ViceHook.dll" ? &g_host : nullptr; }
void* GetProcAddress(HMODULE, const char* name) {
#define MR_EXPORT(f) {#f, reinterpret_cast<void*>(&f)}
    static const struct { const char* name; void* f; } kExports[] = {
        MR_EXPORT(scriptRegister), MR_EXPORT(scriptUnregister), MR_EXPORT(scriptWait), MR_EXPORT(nativeInit), MR_EXPORT(nativePush64), MR_EXPORT(nativeCall),
        MR_EXPORT(keyboardHandlerRegister), MR_EXPORT(keyboardHandlerUnregister), MR_EXPORT(showNotification), MR_EXPORT(blockGameInput), MR_EXPORT(drawRect),
        MR_EXPORT(drawText), MR_EXPORT(getTextWidth), MR_EXPORT(createTexture), MR_EXPORT(drawImage), MR_EXPORT(flowRun), MR_EXPORT(getPadState), MR_EXPORT(getGameBase)};
    for (const auto& e : kExports)
        if (!strcmp(e.name, name)) return e.f;
    return nullptr;
}
DWORD GetModuleFileNameW(HMODULE, wchar_t* out, DWORD size) {  // the mod takes its folder from beside this
    const std::wstring p = wide((g_data / "ViceHook.dll").string()).substr(0, size - 1);
    std::copy(p.begin(), p.end(), out);
    out[p.size()] = 0;
    return static_cast<DWORD>(p.size());
}
BOOL GetClientRect(HWND, RECT* r) {
    *r = {0, 0, static_cast<int>(g_width), static_cast<int>(g_height)};  // none yet: upstream takes 1920 x 1080
    return TRUE;
}
BOOL GetModuleHandleExW(DWORD, LPCWSTR, HMODULE* out) { return *out = &g_host, TRUE; }
HANDLE CreateThread(void*, SIZE_T, DWORD (*run)(void*), void* arg, DWORD, DWORD*) {
    g_threads++;
    std::thread([run, arg] {
        struct Done { ~Done() { g_threads--; } } done;
        run(arg);
    }).detach();
    return &g_host;
}
void* ShellExecuteW(HWND, LPCWSTR, LPCWSTR url, LPCWSTR, LPCWSTR, int) {
    const std::string u = WinText(url).s;
    if (u.rfind("https://", 0) == 0) program({"xdg-open", u.c_str()}, 0, nullptr);
    return nullptr;
}

// ---- Called by src/lib.rs ------------------------------------------------------------------------------------------------

extern "C" bool mr_init(const pengvin_host_api_t* host) {
    if (!host || host->abi_version != PENGVIN_MOD_ABI_VERSION || host->size < sizeof(pengvin_host_api_t)) return false;
    g_host = host;
    g_data = text(host->data_dir), g_own = g_data / "MissionReplay";
    g_started = fs::file_time_type::clock::now();
    try {
        fs::create_directories(g_own);
        const fs::path stages = fs::path(text(host->mod_dir)) / "stages.txt";
        if (fs::is_regular_file(stages)) fs::copy_file(stages, g_own / "stages.txt", fs::copy_options::overwrite_existing);
        if (const fs::path ui = fs::path(text(host->mod_dir)) / "ui"; fs::is_directory(ui)) fs::copy(ui, g_own / "ui", fs::copy_options::recursive | fs::copy_options::overwrite_existing);
        recover();
    } catch (const std::exception& e) {
        note(std::string("start: ") + e.what());
        return false;
    }
    if (const std::string why = vhflow::init(host, [](const char* l) { note(l); }); !why.empty()) return note(why), false;
    if (!host->memory_ext.register_script_observer(host->memory_ext.ctx, watchScripts, 0)) return note("PengVIn gave no script observer"), false;
    DllMain(&g_host, DLL_PROCESS_ATTACH, nullptr);
    return g_main != nullptr;
}
extern "C" void mr_tick(bool ready) {
    static int calm = 0;
    if (g_openFor > 0) g_openFor--;
    calm = ready ? calm + 1 : 0;
    // The first story counts as the one the game opened by itself, so the mod starts when that one surely runs.
    if (!g_fiber && calm > 300 && g_story && !g_stopping) g_fiber = g_host->fibers.spawn(g_host->fibers.ctx, runMain, 0);
}
extern "C" void mr_overlay(const pengvin_overlay_t* o) {
    if (!o || o->width <= 0 || o->height <= 0) return;
    float mw = 0, line = 0;
    o->measure(o->ctx, PENGVIN_UTF8_LIT("Mg"), 1.0f, &mw, &line);
    g_line = line >= 6 && line <= 64 ? line : 18, g_em = vhtext::em(o), g_width = o->width, g_height = o->height;
    std::vector<Cmd> cmds;
    {
        std::lock_guard<std::mutex> lock(g_drawLock);
        cmds = g_shown;
    }
    if (cmds.empty()) return;
    const float W = o->width, H = o->height;
    for (const Cmd& c : cmds) {
        const float r = static_cast<float>(c.rgba >> 24) / 255, g = static_cast<float>(c.rgba >> 16 & 0xFF) / 255, b = static_cast<float>(c.rgba >> 8 & 0xFF) / 255, a = static_cast<float>(c.rgba & 0xFF) / 255;
        if (c.kind == 'R') o->rect(o->ctx, c.x * W, c.y * H, c.w * W, c.h * H, r, g, b, a, 0);
        else if (c.kind == 'I') o->image(o->ctx, utf8(c.text), c.x * W, c.y * H, c.w * W, c.h * H, 1, 1, 1, a);
        else if (c.text == "\xE2\x97\x8F") o->circle(o->ctx, c.x * W + (c.align ? 0 : 0.3f * c.h * H), (c.y + c.h * 0.5f) * H, c.h * H * 0.3f, r, g, b, a, 0);
        else if (c.text == "\xE2\x98\x85") drawStar(o, (c.align == 2 ? c.x * W - 0.4f * c.h * H : c.x * W + 0.4f * c.h * H), (c.y + c.h * 0.5f) * H, c.h * H * 0.45f, r, g, b, a);
        else g_painter.draw(o, c.x * W, c.y * H, c.text, scaleOf(c.h), r, g, b, a, c.align);
    }
}
extern "C" bool mr_key(uint8_t vk, bool down, uint16_t repeats) {
    std::lock_guard<std::mutex> lock(g_inputLock);
    // Upstream's F5 comes from mr_toggle: the key is an action of PengVIn, which the player can change.
    if (vk != VK_F5 && g_keyQueue.size() < 256) g_keyQueue.push_back({vk, down, repeats});
    if (!down) return std::exchange(g_taken[vk], false);
    return g_taken[vk] = g_openFor > 0;
}
extern "C" void mr_toggle() {
    std::lock_guard<std::mutex> lock(g_inputLock);
    g_keyQueue.push_back({VK_F5, true, 0}), g_keyQueue.push_back({VK_F5, false, 0});
}
extern "C" uint32_t mr_pad(uint32_t slot, bool connected, pengvin_pad_t* pad) {
    if (slot >= 4 || !pad) return 0;
    std::lock_guard<std::mutex> lock(g_inputLock);
    g_padThere[slot] = connected, g_pads[slot] = *pad;
    const uint32_t taken = g_openFor > 0 ? PENGVIN_PAD_NAV_MASK | PENGVIN_PAD_LEFT_SHOULDER | PENGVIN_PAD_RIGHT_SHOULDER : 0;
    pad->buttons &= ~taken;
    return taken;
}
extern "C" void mr_shutdown() {
    g_stopping = true;
    if (g_fiber) g_host->fibers.cancel(g_host->fibers.ctx, g_fiber);
    DllMain(&g_host, DLL_PROCESS_DETACH, nullptr);
    for (int i = 0; i < 160 && g_threads; i++) std::this_thread::sleep_for(std::chrono::milliseconds(100));
}
