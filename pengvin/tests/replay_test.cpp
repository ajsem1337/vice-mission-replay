// The whole mod without the game: upstream's MissionReplay.cpp on port/host.cpp, on a small PengVIn with a made-up story,
// saves and achievements. Only the story flow (sdk/vicehook-flow) is a stand-in. The clock is the test's: 100 ms a frame.
#include "fake_pengvin.h"

#include <flow.h>
#include <sys/wait.h>
#include <windows.h>

#include <filesystem>
#include <fstream>
#include <functional>
#include <map>
#include <set>

#include "../port/replay_saves.h"
#include "flow_read.h"

namespace fs = std::filesystem;
extern "C" {
bool mr_init(const pengvin_host_api_t*);
void mr_tick(bool);
void mr_overlay(const pengvin_overlay_t*);
bool mr_key(uint8_t, bool, uint16_t);
void mr_toggle();
uint32_t mr_pad(uint32_t, bool, pengvin_pad_t*);
void mr_shutdown();
}
static uint64_t g_now = 1000000;
ULONGLONG GetTickCount64() { return g_now; }

// ---- The story in memory, as the mod reads it ----
static uint32_t g_node = 0x444;  // of the mission, once a jump named it
struct Dict {
    uint64_t rec[16] = {}, prog[8] = {}, obj[8] = {};
    std::vector<uint64_t> arr;
    void set(const std::set<uint32_t>& ids) {
        arr.assign(5 + ids.size() * 3, 0);
        auto* a = reinterpret_cast<char*>(arr.data());
        const uint32_t esz = 24, generic = kDictionary;
        memcpy(a + 0x10, &esz, 4);
        size_t i = 0;
        for (uint32_t id : ids) memcpy(a + 0x28 + 24 * i++ + 8, &id, 4);
        memcpy(reinterpret_cast<char*>(rec) + kRecGeneric, &generic, 4);
        rec[kRecProgram / 8] = reinterpret_cast<uint64_t>(prog), prog[6] = reinterpret_cast<uint64_t>(rec);
        obj[0] = reinterpret_cast<uint64_t>(rec), obj[2] = reinterpret_cast<uint64_t>(arr.data()), obj[3] = ids.size();
    }
};
struct Story {
    Dict active, finished;
    uint64_t state[8] = {}, runner[8] = {};
    void set(const std::set<uint32_t>& a, const std::set<uint32_t>& f) {
        active.set(a), finished.set(f);
        state[3] = reinterpret_cast<uint64_t>(active.obj), state[4] = reinterpret_cast<uint64_t>(finished.obj);
        runner[1] = reinterpret_cast<uint64_t>(state);
        runner[4] = 1;  // ticking
    }
};
static Story g_story[2];
static int g_which;
static std::set<uint32_t> g_finished;
static void realStory() {
    for (uint32_t i = 1; i <= 60; i++) g_finished.insert(i);
    g_finished.insert(g_node);
    g_story[g_which].set({0x111, 0x222}, g_finished);
}
static bool g_refuse;
static int g_jumps;
namespace vhflow {
std::string init(const pengvin_host_api_t*, LogFn) { return ""; }
bool regionAt(uint64_t, Region&) { return false; }
bool run(const std::string& line, std::string& out) {
    char b[200];
    const Story& s = g_story[g_which];
    if (line.rfind("active", 0) == 0) {
        snprintf(b, sizeof(b), "program 1\nrunner 0x%lX  state 0x%lX\n00000111 00000222", reinterpret_cast<uint64_t>(s.runner), reinterpret_cast<uint64_t>(s.state));
        return out = b, true;
    }
    if (line.rfind("jump ", 0) == 0) {
        if (g_refuse) return out = "refused", false;
        g_jumps++, g_which ^= 1, g_node = static_cast<uint32_t>(strtoul(line.c_str() + 5, nullptr, 16));
        g_story[g_which].set({g_node, 0x333}, {1, 2, 3});
        // the jump keeps the runner and changes its state
        g_story[g_which ^ 1].runner[1] = reinterpret_cast<uint64_t>(g_story[g_which].state);
        return out = "jump: done", true;
    }
    if (line == "ctl") return out = "controller 0x1  busy 0  x  IsRunning true", true;
    return out = "", true;
}
}  // namespace vhflow

// ---- The game ----
static std::map<uint32_t, bool> g_done;
static int g_autosaves;
static std::function<void()> g_autosave;
static bool native(uint64_t id, const uint64_t* a, size_t, uint64_t* r, size_t) {
    const auto mission = static_cast<uint32_t>(a[0]);
    if (id == 0x1F246A04BDDA99AE) r[0] = a[1] == 7 && g_done[mission];
    if (id == 0xF7049FB4CE6EA969 && a[1] == 7) g_done[mission] = true;
    if (id == 0xC663AE0D5D968A80 && a[1] == 7) g_done[mission] = false;
    if (id == 0x25B9A814D864F969) r[0] = 1, g_autosaves++, g_autosave();
    return true;
}
static std::set<uint32_t> g_scripts{5, 7, 17};
static void frame() {
    static uint32_t n = 0;
    static const pengvin_overlay_t o = fake::overlay();
    g_now += 100, n++;
    for (uint32_t id : g_scripts) {
        alignas(8) static char instance[0x400];
        static uint64_t thread[64][4];
        memcpy(instance + 0x348, &id, 4);
        thread[id % 64][1] = reinterpret_cast<uint64_t>(instance);
        for (int i = 0; i < fake::observerCount; i++) fake::observers[i](0, reinterpret_cast<uintptr_t>(thread[id % 64]), n);
    }
    mr_tick(true);
    fake::turn();
    fake::texts.clear(), fake::images.clear();
    mr_overlay(&o);
}
static void frames(int n) { while (n--) frame(); }
static bool shows(std::string t) {  // the menu has capitals only
    std::string all;
    for (const auto& s : fake::texts) all += s + ' ';
    for (std::string* s : {&all, &t}) for (char& c : *s) c = static_cast<char>(toupper(c));
    return all.find(t) != std::string::npos;
}
static void expect(bool ok, const char* what) {
    printf("%s  %s\n", ok ? "ok  " : "FAIL", what), fflush(stdout);
    if (ok) return;
    for (const auto& t : fake::texts) printf("      on screen: %s\n", t.c_str());
    std::ifstream log(fs::path(fake::dataDir) / "MissionReplay/replay.log");
    for (std::string l; std::getline(log, l);) printf("      %s\n", l.c_str());
    fflush(stdout), _exit(1);
}
static void key(uint8_t vk) { mr_key(vk, true, 0), mr_key(vk, false, 0), frames(2); }
static bool until(const std::string& t, int seconds) {
    for (int i = 0; i < seconds * 10; i++)
        if (frame(), shows(t)) return true;
    return false;
}
static void load() { g_scripts.clear(), frames(50), g_scripts = {105, 107, 117}, frames(1); }  // all scripts start again

// ---- The player's files ----
static fs::path g_top;
static fs::path saves() { return g_top / "saves"; }
static std::string le(const std::string& s) { const auto n = static_cast<uint32_t>(s.size()); return std::string(reinterpret_cast<const char*>(&n), 4) + s; }
static void save(const std::string& slot, const std::string& data) {
    const fs::path c = saves() / "7952987A/saves/0009000000000001/config" / slot;
    const auto old = replay_saves::newest(c);
    const fs::path v = c / ("v" + std::to_string(old.highest + 1));
    fs::create_directories(v);
    std::ofstream(v / "0") << data;
    std::ofstream(v / "manifest", std::ios::binary) << le(slot) << le("shown") << le("data");
    if (!old.dir.empty()) fs::remove_all(old.dir);
}
static std::map<std::string, std::string> read() {
    std::map<std::string, std::string> s;
    const fs::path root = saves() / "7952987A/saves";
    for (const auto& c : replay_saves::containers(root)) s[c.filename()] = replay_saves::bytes(replay_saves::newest(root / c).dir / "0");
    return s;
}
static fs::path achievements() { return g_top / "state/PengVIn/achievements.json"; }
static void earn(const std::string& s) { std::ofstream(achievements()) << s; }
static const std::map<std::string, std::string> kReal{{"Player~c", "profile"}, {"SARC0001~b", "by hand"}, {"SARC0015~a", "autosave"}};

static void start() {
    static pengvin_host_api_t host = fake::table(0x140000000, 0xB06D000, 1794606036);
    fake::native = native;
    expect(mr_init(&host), "the mod starts");
}
static void toConfirm(bool jump) {  // without stages.txt there is no page with the parts of a mission
    mr_toggle(), frames(2);
    expect(shows("MISSION & MOMENTS"), "F5 opens the menu");
    expect(mr_key(VK_DOWN, true, 0) && mr_key(VK_DOWN, false, 0), "the open menu keeps its keys from the game");
    frames(2), key(VK_UP);
    key(VK_RETURN);
    expect(shows("Safe Word"), "the finished mission is in its chapter");
    key(VK_RETURN);
    expect(shows("Before you start"), "the start page");
    if (!jump) key(VK_RIGHT);  // Safe Word shares its place with other missions, so the mod proposes the jump
}
static void replayWrites() {
    save("SARC0015~a", "autosave of the replay"), save("SARC0001~b", "saved by hand in the replay"), save("SARC0007~d", "a new slot"), save("Player~c", "profile of the replay");
    earn("earned in the replay");
}
static bool clean() { return read() == kReal && replay_saves::bytes(achievements()) == "real" && !replay_saves::isOpen(saves()); }

// Runs PART in a process of its own, as each start of the game is one.
static void part(const char* name, void (*f)()) {
    printf("-- %s\n", name), fflush(stdout);
    if (const pid_t p = fork(); p) {
        int status = 0;
        waitpid(p, &status, 0);
        if (status) printf("FAIL  %s: %d\n", name, status), exit(1);
        return;
    }
    f(), fflush(stdout), _exit(0);
}

static void quick() {
    start();
    expect(until("Replay on: F5", 60), "the mod says that it is on");
    expect(std::any_of(fake::images.begin(), fake::images.end(), [](const std::string& p) { return p == fake::dataDir + "/MissionReplay/ui/card_top.png"; }), "with the pictures of upstream");
    toConfirm(false), key(VK_RETURN);
    expect(replay_saves::isOpen(saves()) && shows("quick replay"), "a quick replay keeps the saves first");
    expect(!g_done[joaat("ban_safe")] && !g_jumps, "the mission is on again, without a jump");
    replayWrites(), frames(200);
    g_scripts = {7, 301, 302}, frames(100);  // missions start and end scripts all the time
    expect(replay_saves::isOpen(saves()) && !shows("another save is loaded"), "new scripts are no load");
    g_story[g_which].runner[4] = 0, frames(300);  // the mission runs
    g_story[g_which].runner[4] = 1, g_done[joaat("ban_safe")] = true;
    expect(until("is finished", 10), "the mission is finished");
    expect(read() != kReal, "until then the replay has its own saves");
    g_autosave = [] { expect(clean(), "all is put back before the real story is saved"), save("SARC0015~a", "real story goes on"); };
    load();
    expect(until("The replay is over", 20), "the load of the real save ends the replay");
    expect(until("The autosave is your real story again", 60), "the game saves the real story");
    auto after = kReal;
    after["SARC0015~a"] = "real story goes on";
    expect(read() == after && g_autosaves == 1 && replay_saves::bytes(achievements()) == "real", "only that autosave is new");
    toConfirm(false), key(VK_RETURN);
    expect(replay_saves::isOpen(saves()), "and the next replay can start");
    mr_shutdown();
}
static void hidden() {
    start(), frames(400), toConfirm(false), key(VK_RETURN), frames(200);
    expect(shows("REPLAY MODE") && shows("Do not save"), "a replay shows its text");
    const std::string ini = fake::dataDir + "/MissionReplay/MissionReplay.ini";
    char now[32];
    const auto corner = [&] { return GetPrivateProfileStringA("MissionReplay", "corner", "", now, sizeof(now), ini.c_str()), std::string(now); };
    mr_toggle(), frames(2), key('Q'), key('Q');
    for (int i = 0; i < 8 && !shows("Replay text"); i++) key('E');
    expect(shows("Replay text"), "the settings have it");
    key(VK_LEFT);
    expect(shows("Hidden") && corner() == "hidden", "one step to the left is hidden, and it is kept");
    key(VK_ESCAPE), frames(20);
    expect(!shows("REPLAY MODE") && !shows("Do not save") && replay_saves::isOpen(saves()), "the text is away, the replay and the kept saves stay");
    mr_toggle(), frames(2);
    for (int i = 0; i < 8 && !shows("Replay text"); i++) key('E');
    key(VK_RIGHT), key(VK_ESCAPE), frames(20);
    expect(shows("REPLAY MODE") && corner() == "top right", "and it comes back");
}
static void jump(bool crash) {
    start(), frames(400), toConfirm(true);
    g_autosave = [] { save("SARC0015~a", "autosave of the replay"); };
    key(VK_RETURN);
    expect(g_jumps == 1 && replay_saves::isOpen(saves()), "a story jump keeps the saves first");
    frames(900);
    replayWrites(), frames(30);
    expect(!clean() && g_autosaves == 1, "the story of the replay is in the autosave");
    if (crash) _exit(0);
    g_which ^= 1, realStory(), g_autosave = [] { expect(clean(), "all is put back before the real story is saved"), save("SARC0015~a", "autosave"); };
    load();
    expect(until("The autosave is your real story again", 120) && clean(), "the load of the real save ends it");
}

int main() {
    g_top = fs::temp_directory_path() / ("mission-replay-test-" + std::to_string(getpid()));
    fake::dataDir = g_top / "data", fake::modDir = g_top / "mod";
    const auto fresh = [] {
        fs::remove_all(g_top);
        fs::create_directories(g_top / "mod"), fs::copy("../tools/mission-replay/ui", g_top / "mod/ui"), fs::create_directories(achievements().parent_path());
        fs::create_directories(fs::path(fake::dataDir) / "MissionReplay/game");
        const fs::path lists = fs::path(fake::dataDir) / "MissionReplay/game";
        std::ofstream(lists / "starts.txt") << "some_other 1000 1000 10\n";
        std::ofstream(lists / "rules.txt") << "ban_safe\t-1\t-1\t0100000000000000ff00000000000000\tplay as Jason\n";
        std::ofstream(lists / "flow.txt") << "done 1 A1\n";
        for (const auto& [slot, data] : kReal) save(slot, data);
        earn("real");
    };
    setenv("MISSION_REPLAY_SAVES", saves().c_str(), 1), setenv("XDG_STATE_HOME", (g_top / "state").c_str(), 1);
    setenv("XDG_CONFIG_HOME", (g_top / "config").c_str(), 1), setenv("XDG_DATA_HOME", (g_top / "share").c_str(), 1);
    g_done[joaat("ban_safe")] = true, realStory();
    fresh(), part("quick replay", quick);
    fresh(), part("the replay text", hidden);
    fresh(), part("story jump", [] { jump(false); });
    fresh(), part("a refused jump", [] {
        g_refuse = true, start(), frames(400), toConfirm(true), key(VK_RETURN);
        expect(shows("refused") && clean(), "nothing is open after a refused jump");
    });
    fresh(), part("the game ends in a story jump", [] { jump(true); });
    expect(replay_saves::isOpen(saves()) && !clean(), "the files are those of the replay");
    part("the next start", [] { start(), expect(clean(), "puts all back before the game reads a save"); });
    fresh(), part("the game ends in a story jump", [] { jump(true); });
    earn("earned later, without the mod");
    part("the next start, much later", [] {
        start();
        expect(read() == kReal && replay_saves::bytes(achievements()) == "earned later, without the mod", "does not take back what was earned since");
    });
    unsetenv("MISSION_REPLAY_SAVES");
    fresh(), part("a saves folder that nobody named", [] {
        fs::create_directories(g_top / "config/PengVIn");
        std::ofstream(g_top / "config/PengVIn/config.toml") << "[paths]\nsaves = \"" << saves().string() << "\"\n";
        for (const auto& e : fs::recursive_directory_iterator(saves())) fs::last_write_time(e.path(), fs::file_time_type::clock::now() - std::chrono::hours(1));
        start(), frames(400), toConfirm(false), key(VK_RETURN);
        expect(shows("Save the game by hand") && !replay_saves::isOpen(saves()), "no replay while it is not certain");
        save("SARC0001~b", "by hand"), frames(50), key(VK_RETURN);
        if (!replay_saves::isOpen(saves())) toConfirm(false), key(VK_RETURN);
        expect(replay_saves::isOpen(saves()), "a save of this session makes it certain");
    });
    fs::remove_all(g_top);
    puts("passed");
}
