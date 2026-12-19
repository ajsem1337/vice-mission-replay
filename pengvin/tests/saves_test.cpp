// The isolation of the saves, with a copy of real saves (argument 1) or made-up ones, and a stop at every step.
#undef NDEBUG
#include <sys/wait.h>

#include <fcntl.h>
#include <unistd.h>

#include <algorithm>
#include <cassert>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <map>
#include <stdexcept>
#include <string>
#include <vector>

// Every change of the file system counts as a step; the child of the stop test ends at step g_stop.
static int g_step, g_stop = -1;
static void step() { if (++g_step == g_stop) _exit(9); }
namespace std::filesystem {
inline void testRename(const path& a, const path& b) { step(); rename(a, b); step(); }
inline void testRename(const path& a, const path& b, error_code& e) { step(); rename(a, b, e); step(); }
template <class... A> inline auto testRemove(A&&... a) { step(); return remove_all(a...); }
template <class... A> inline void testCopy(A&&... a) { step(); copy(a...); step(); }
}
#define rename testRename
#define remove_all testRemove
#define copy testCopy
#include "../port/replay_saves.h"
#undef rename
#undef remove_all
#undef copy

namespace rs = replay_saves;
namespace fs = std::filesystem;
using State = std::map<std::string, std::string>;  // what PengVIn would read: container/file -> bytes

static State read(const fs::path& saves) {
    State s;
    const fs::path root = rs::titleDir(saves) / "saves";
    for (const auto& c : rs::containers(root)) {
        const auto n = rs::newest(root / c);
        assert(!n.dir.empty());
        for (const auto& e : fs::directory_iterator(n.dir)) s[(c / e.path().filename()).string()] = rs::bytes(e.path());
    }
    return s;
}
static std::string text(const std::string& t) {
    std::string s;
    for (int i = 0; i < 4; i++) s += static_cast<char>(t.size() >> 8 * i & 0xFF);
    return s + t;
}
// As PengVIn commits: a whole new version, then the old one goes.
static void save(const fs::path& saves, const std::string& name, const std::string& data) {
    const fs::path c = rs::titleDir(saves) / "saves/0009000000000001/config" / name;
    const auto old = rs::newest(c);
    const fs::path v = c / ("v" + std::to_string(old.highest + 1));
    fs::create_directories(v.string() + ".new");
    std::ofstream(v.string() + ".new/0", std::ios::binary) << data;
    std::ofstream(v.string() + ".new/manifest", std::ios::binary) << text(name) << text("shown") << text("Save Game Data");
    fs::rename(v.string() + ".new", v);
    if (!old.dir.empty()) fs::remove_all(old.dir);
}
static void play(const fs::path& saves) {  // what a replay can do to the saves
    save(saves, "SARC0015~1", "autosave of the replay");
    save(saves, "SARC0015~1", "a second one");
    save(saves, "SARC0003~2", "saved by hand over a real one");
    save(saves, "SARC0009~3", "saved by hand in a new slot");
    save(saves, "Player~4", "profile of the replay");
}

int main(int argc, char** argv) {
    const fs::path top = fs::temp_directory_path() / ("replay-saves-test-" + std::to_string(getpid()));
    fs::create_directories(top);
    const fs::path saves = top / "saves";
    const auto fresh = [&] {
        fs::remove_all(saves);
        if (argc > 1) fs::copy(argv[1], saves, fs::copy_options::recursive);
        fs::create_directories(saves / "7952987A/storage/settings");
        std::ofstream(saves / "7952987A/storage/settings/settings.xml") << "mine";
        save(saves, "SARC0015~1", "real autosave"), save(saves, "SARC0003~2", "real"), save(saves, "Player~4", "profile");
    };
    fresh();
    const State real = read(saves);

    // A whole replay: its saves are gone after it, and kept aside.
    rs::begin(saves);
    assert(rs::isOpen(saves) && read(saves) == real);
    play(saves);
    std::ofstream(saves / "7952987A/storage/settings/settings.xml") << "changed in the replay";
    const State replay = read(saves);
    assert(replay != real);
    assert(rs::revert(saves, top / "kept") == 4);
    assert(!rs::isOpen(saves) && read(saves) == real && rs::revert(saves) == 0);
    assert(rs::bytes(saves / "7952987A/storage/settings/settings.xml") == "changed in the replay");  // settings are the player's
    fs::create_directories(top / "look/7952987A");
    fs::rename(top / "kept", top / "look/7952987A/saves");
    assert(read(top / "look") == replay);
    save(saves, "SARC0015~1", "real again");  // and the game goes on from there
    assert(read(saves).at("0009000000000001/config/SARC0015~1/0") == "real again");
    puts("ok  a whole replay");

    // One that did not start: what the player saves after that stays.
    rs::begin(saves);
    save(saves, "SARC0003~2", "real progress");
    const State progress = read(saves);
    rs::cancel(saves);
    assert(!rs::isOpen(saves) && read(saves) == progress);
    puts("ok  a replay that did not start");

    // No second copy over the first, and none of nothing.
    rs::begin(saves);
    bool threw = false;
    try { rs::begin(saves); } catch (const std::exception&) { threw = true; }
    assert(threw);
    threw = false;
    fs::create_directories(top / "empty/7952987A/saves");
    try { rs::begin(top / "empty"); } catch (const std::exception&) { threw = true; }
    assert(threw && !rs::isOpen(top / "empty"));
    // A copy of the saves with an open replay is put right by itself.
    play(saves);
    fs::copy(saves, top / "snapshot", fs::copy_options::recursive);
    rs::revert(top / "snapshot");
    assert(read(top / "snapshot") == progress && rs::isOpen(saves));
    // A half-written version of the game, left by a kill, is not taken for a save.
    const fs::path torn = saves / "7952987A/saves/0009000000000001/config/SARC0015~1/v99";
    fs::create_directories(torn);
    std::ofstream(torn / "manifest") << "\x08";
    rs::revert(saves);
    assert(read(saves) == progress);
    puts("ok  refusals, a copied snapshot, a torn version");

    // Stopped at each step of begin: either no replay is open, or its copy is whole. At each step of revert: the next start
    // finishes it.
    int stops = 0;
    for (const bool ending : {false, true})
        for (int stop = 1;; stop++) {
            fresh();
            if (ending) rs::begin(saves), play(saves);
            const pid_t child = fork();
            if (!child) {
                g_step = 0, g_stop = stop;
                if (ending) rs::revert(saves);
                else rs::begin(saves);
                _exit(0);
            }
            int status = 0;
            waitpid(child, &status, 0);
            assert(WIFEXITED(status) && (WEXITSTATUS(status) == 9 || WEXITSTATUS(status) == 0));
            if (!ending) assert(read(saves) == real);
            if (!ending && rs::isOpen(saves)) play(saves);
            rs::revert(saves);
            assert(!rs::isOpen(saves) && read(saves) == real);
            rs::begin(saves), play(saves), rs::revert(saves);
            assert(read(saves) == real);
            if (!WEXITSTATUS(status)) break;
            stops++;
        }
    printf("ok  stopped at %d steps\n", stops);
    fs::remove_all(top);
}
