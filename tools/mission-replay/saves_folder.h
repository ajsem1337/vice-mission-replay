// Finds the saves folder of the running game, for MissionReplay. Nothing here writes to a file.
//
// Runners store the saves in "<data folder>\7952987A\saves", but each one has its own data folder, and old folders of other
// runners stay on the PC. So a place or a name proves nothing. What proves it: a save of the story that was written after
// this game started. Only the running game does that.
#pragma once
#include <windows.h>
#include <algorithm>
#include <filesystem>
#include <set>
#include <string>
#include <vector>

// The newest write in the save slots that start with SLOT ("SARC": all, "SARC0015": the autosave), or the smallest time.
// The settings and the player profile are not slots.
inline std::filesystem::file_time_type newestSave(const std::filesystem::path& saves, const wchar_t* slot) {
    namespace fs = std::filesystem;
    auto newest = fs::file_time_type::min();
    std::error_code e;
    for (fs::recursive_directory_iterator i(saves, e), end; !e && i != end; i.increment(e)) {
        std::error_code f;
        if (i->path().native().find(slot, saves.native().size()) == std::wstring::npos || !i->is_regular_file(f)) continue;
        const auto t = i->last_write_time(f);
        if (!f) newest = std::max(newest, t);
    }
    return newest;
}

// All saves folders that the game can use: beside the program, in a folder that an environment variable names (runners give
// their data folder that way), and in each folder of ROOTS (%APPDATA% and %LOCALAPPDATA%). Each real folder is there one time.
inline std::vector<std::filesystem::path> savesPlaces(const std::filesystem::path& program, const std::vector<std::wstring>& variables,
                                                      const std::vector<std::filesystem::path>& roots) {
    namespace fs = std::filesystem;
    std::vector<fs::path> data, out;
    for (const fs::path& p : {program.parent_path(), program.parent_path().parent_path()}) data.push_back(p / L"data");
    for (const std::wstring& v : variables)
        if (v.size() > 2 && v[1] == L':') data.push_back(v), data.push_back(fs::path(v) / L"data");
    std::error_code e;
    for (const fs::path& root : roots)
        for (fs::directory_iterator i(root, e), end; !e && i != end; i.increment(e)) data.push_back(i->path() / L"data");
    std::set<fs::path> seen;
    for (const fs::path& d : data) {
        std::error_code f;
        const fs::path p = d / L"7952987A" / L"saves";
        if (!fs::is_directory(p, f)) continue;
        const fs::path real = fs::canonical(p, f);  // a link to another folder is the same place
        if (!f && seen.insert(real).second) out.push_back(real);
    }
    return out;
}

// The places with a save that was written after START. One: this is the folder. None or more: it is not certain.
inline std::vector<std::filesystem::path> writtenSince(const std::vector<std::filesystem::path>& places, std::filesystem::file_time_type start) {
    std::vector<std::filesystem::path> out;
    for (const auto& p : places)
        if (newestSave(p, L"SARC") >= start) out.push_back(p);
    return out;
}

// The name of the runner's folder, for the backup: X in X\data\7952987A\saves.
inline std::wstring runnerName(const std::filesystem::path& saves) {
    const std::filesystem::path data = saves.parent_path().parent_path();
    const std::wstring name = (_wcsicmp(data.filename().c_str(), L"data") ? data : data.parent_path()).filename().wstring();
    return name.empty() ? L"Game" : name;
}
