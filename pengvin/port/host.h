// What MissionReplay.cpp asks of the port beside the ViceHook functions: see upstream.patch.
#pragma once
#include <filesystem>
#include <string>

namespace mrhost {
std::filesystem::path saves(std::string& why);  // <saves>/7952987A/saves, or empty while it is not certain, with WHY
bool begin(std::string& why);                   // keeps the saves and the achievements as they are now
void cancel();                                  // the replay did not start: nothing changes
bool open();
void look();                                    // once a second in a replay
bool end();                                     // the real save is loaded again: all as it was at begin()
constexpr float kCapitals = 0.38f;              // from the top of a text to the middle of its capitals, in PengVIn's letters
bool readWeb(const std::string& url, size_t max, std::string& out);
}  // namespace mrhost
