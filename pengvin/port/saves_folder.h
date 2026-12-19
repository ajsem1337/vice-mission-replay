// In place of upstream's search for the saves folder of a Windows runner: ../host.cpp knows PengVIn's places.
#pragma once
#include <windows.h>
#include <algorithm>
#include <filesystem>

// The newest write in the save slots that start with SLOT ("SARC0015": the autosave), or the smallest time.
inline std::filesystem::file_time_type newestSave(const std::filesystem::path& saves, const WinText& slot) {
    namespace fs = std::filesystem;
    auto newest = fs::file_time_type::min();
    std::error_code e;
    for (fs::recursive_directory_iterator i(saves, e), end; !e && i != end; i.increment(e)) {
        std::error_code f;
        if (i->path().native().find(slot.s, saves.native().size()) == std::string::npos || !i->is_regular_file(f)) continue;
        const auto t = i->last_write_time(f);
        if (!f) newest = std::max(newest, t);
    }
    return newest;
}
