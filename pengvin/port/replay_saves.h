// Keeps a replay out of the player's saves. GPL-3.0-or-later, as the mod.
//
// A replay writes real saves: the story jump makes autosaves, and the player can save by hand. So before a replay starts,
// all containers of the title are copied into <saves>/7952987A/replay. While that folder is there, a replay is open. When
// the real save is loaded again, or at the next start after a crash, a GPU reset or a kill, every container goes back to
// its copy and the folder goes away. It lies inside the saves, so each copy of them (a snapshot, a session folder) says by
// itself that it holds an open replay, and can be put right by itself.
//
// Each step is safe to stop at: the copy counts only under its final name, and a container is put back as PengVIn itself
// writes one (crates/pengvin-hle/src/modules/xgamesave.rs): a complete new version beside the others, then one rename to a
// higher number than any, so a save the game writes at the same moment is never mixed with it.
#pragma once
#include <fcntl.h>
#include <unistd.h>

#include <algorithm>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <stdexcept>
#include <string>
#include <vector>

namespace replay_saves {
namespace fs = std::filesystem;

constexpr const char* kTitle = "7952987A";

inline fs::path titleDir(const fs::path& saves) { return saves.filename() == kTitle ? saves : saves / kTitle; }
inline fs::path openDir(const fs::path& saves) { return titleDir(saves) / "replay"; }
inline bool isOpen(const fs::path& saves) { return fs::is_directory(openDir(saves)); }

inline void flush(const fs::path& p) {
    const int fd = ::open(p.c_str(), O_RDONLY | O_CLOEXEC);
    const bool ok = fd >= 0 && ::fsync(fd) == 0;
    if (fd >= 0) ::close(fd);
    if (!ok) throw std::runtime_error("could not flush " + p.string());
}
// Copies a folder and flushes all of it: a copy that counts must outlive a power cut.
inline void copyTree(const fs::path& from, const fs::path& to) {
    fs::copy(from, to, fs::copy_options::recursive);
    for (const auto& e : fs::recursive_directory_iterator(to)) flush(e.path());
    flush(to);
}
inline std::string bytes(const fs::path& p) {
    std::ifstream f(p, std::ios::binary);
    std::string s{std::istreambuf_iterator<char>(f), {}};
    if (!f.good() && !f.eof()) throw std::runtime_error("could not read " + p.string());
    return s;
}

// N of a folder named v<N>, 0 for any other.
inline uint64_t versionOf(const fs::path& p) {
    const std::string n = p.filename().string();
    if (n.size() < 2 || n.size() > 19 || n[0] != 'v' || n[1] == '0' || n.find_first_not_of("0123456789", 1) != std::string::npos) return 0;
    return std::stoull(n.substr(1));
}
// A version is complete when its manifest parses (strings with a u32 length: two names, then the blobs) and each blob is there.
inline bool complete(const fs::path& v) {
    std::error_code e;
    if (!fs::is_regular_file(v / "manifest", e)) return false;
    const std::string m = bytes(v / "manifest");
    size_t at = 0, names = 0;
    while (at < m.size()) {
        if (m.size() - at < 4) return false;
        uint32_t len = 0;
        for (int i = 0; i < 4; i++) len |= static_cast<uint32_t>(static_cast<unsigned char>(m[at + i])) << 8 * i;
        at += 4;
        if (len > m.size() - at) return false;
        at += len, names++;
    }
    for (size_t i = 2; i < names; i++)
        if (!fs::is_regular_file(v / std::to_string(i - 2), e)) return false;
    return names >= 2;
}
struct Newest { fs::path dir; uint64_t highest = 0; };  // the version PengVIn reads, and the highest number there is
inline Newest newest(const fs::path& container) {
    std::vector<std::pair<uint64_t, fs::path>> all;
    if (fs::is_directory(container))
        for (const auto& e : fs::directory_iterator(container))
            if (const uint64_t n = versionOf(e.path())) all.push_back({n, e.path()});
    std::sort(all.rbegin(), all.rend());
    Newest r;
    if (!all.empty()) r.highest = all[0].first;
    for (const auto& [n, dir] : all)
        if (complete(dir)) return r.dir = dir, r;
    return r;
}
inline bool same(const fs::path& a, const fs::path& b) {
    std::vector<std::string> na, nb;
    for (const auto& e : fs::directory_iterator(a)) na.push_back(e.path().filename().string());
    for (const auto& e : fs::directory_iterator(b)) nb.push_back(e.path().filename().string());
    std::sort(na.begin(), na.end()), std::sort(nb.begin(), nb.end());
    if (na != nb) return false;
    return std::all_of(na.begin(), na.end(), [&](const std::string& n) { return bytes(a / n) == bytes(b / n); });
}

// The containers below ROOT as paths from it: user / configuration / name~hash.
inline std::vector<fs::path> containers(const fs::path& root) {
    std::vector<fs::path> out;
    if (!fs::is_directory(root)) return out;
    for (const auto& user : fs::directory_iterator(root)) {
        if (!user.is_directory()) continue;
        for (const auto& config : fs::directory_iterator(user.path())) {
            if (!config.is_directory()) continue;
            for (const auto& c : fs::directory_iterator(config.path())) {
                const std::string name = c.path().filename().string();
                if (c.is_directory() && name.find('~') != std::string::npos && name.find('.') == std::string::npos) out.push_back(fs::relative(c.path(), root));
            }
        }
    }
    std::sort(out.begin(), out.end());
    return out;
}

// Opens a replay: from here on, what is in the saves now is what comes back. Throws, and then nothing is open.
inline void begin(const fs::path& saves) {
    const fs::path title = titleDir(saves), open = openDir(saves), fresh = title / "replay.new";
    if (fs::exists(open)) throw std::runtime_error("a replay is open already");
    if (containers(title / "saves").empty()) throw std::runtime_error("there are no saves in " + title.string());
    fs::remove_all(fresh);
    fs::create_directories(fresh);
    copyTree(title / "saves", fresh / "saves");
    for (const fs::path& c : containers(title / "saves"))
        if (!newest(title / "saves" / c).dir.empty() && newest(fresh / "saves" / c).dir.empty()) throw std::runtime_error("the copy of " + c.string() + " is not complete");
    flush(fresh);
    fs::rename(fresh, open);
    flush(title);
}

// Closes a replay without a change to the saves: for one that did not start.
inline void cancel(const fs::path& saves) {
    const fs::path gone = titleDir(saves) / "replay.gone";
    fs::remove_all(gone);
    if (!isOpen(saves)) return;
    fs::rename(openDir(saves), gone);
    flush(titleDir(saves));
    fs::remove_all(gone);
}

// Puts every container back as it was at begin(). KEEP, if not empty: a new folder that first gets a copy of what the replay
// wrote. Returns how many containers changed. Throws when a step fails: the replay stays open, and it can be called again.
inline int revert(const fs::path& saves, const fs::path& keep = {}) {
    const fs::path title = titleDir(saves), now = title / "saves", before = openDir(saves) / "saves";
    if (!isOpen(saves)) return 0;
    if (containers(before).empty()) throw std::runtime_error("the copy in " + before.string() + " is empty");
    if (!keep.empty() && !fs::exists(keep)) {
        fs::create_directories(keep.parent_path());
        fs::copy(now, keep, fs::copy_options::recursive);
    }
    int changed = 0;
    for (const fs::path& c : containers(before)) {
        const fs::path dir = now / c, staged = dir / "replay-revert";
        const Newest want = newest(before / c);
        if (want.dir.empty()) continue;  // it was not readable before either
        fs::create_directories(dir);
        for (int tries = 0;; tries++) {
            const Newest is = newest(dir);
            if (!is.dir.empty() && same(is.dir, want.dir)) break;
            fs::remove_all(staged);
            copyTree(want.dir, staged);
            std::error_code e;
            // The number is free unless the game has just written it: rename() does not replace a folder with files in it.
            fs::rename(staged, dir / ("v" + std::to_string(std::max(is.highest, want.highest) + 1)), e);
            if (!e) {
                flush(dir);
                changed++;
                break;
            }
            if (tries == 4) throw std::runtime_error("could not put back " + c.string() + ": " + e.message());
        }
        const Newest is = newest(dir);
        for (const auto& e : fs::directory_iterator(dir))
            if (const uint64_t n = versionOf(e.path()); n && e.path() != is.dir && n < is.highest) fs::remove_all(e.path());
    }
    // A slot that the replay made: a save by hand into an empty one.
    const auto old = containers(before);
    for (const fs::path& c : containers(now)) {
        if (std::find(old.begin(), old.end(), c) != old.end()) continue;
        const fs::path gone = now / (c.string() + ".gone");
        fs::remove_all(gone);
        fs::rename(now / c, gone);
        fs::remove_all(gone);
        changed++;
    }
    flush(now);
    cancel(saves);
    return changed;
}

}  // namespace replay_saves
