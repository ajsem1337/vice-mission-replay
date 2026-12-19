// The story flow tools of ViceHook for native PengVIn mods: compile flow.cpp into the mod. MIT, see LICENSE.
#pragma once
#include <pengvin_mod.h>

#include <cstdint>
#include <string>

namespace vhflow {

using LogFn = void (*)(const char* line);
struct State { bool running, ticking, busy; int activeNodes; };
struct Region { uint64_t base, allocation, size; uint32_t state, protect; };  // as MEMORY_BASIC_INFORMATION

// From pengvin_mod_entry. "" when the story tools work with this title, else why not.
std::string init(const pengvin_host_api_t* host, LogFn log);
bool known();

// The rest is for the script thread PengVIn ticks the mod on. From a fiber, a command that needs the script VM waits some
// frames for a script of the story; outside one it runs where it is, and may be refused there.
bool run(const std::string& line, std::string& out);  // ViceHook's `flow LINE`: see flow.cpp
bool state(State& s);
bool setRunning(bool on);
bool addCash();
int activeNodes(uint32_t* ids, int cap);  // how many there are, -1 when not known
bool regionAt(uint64_t address, Region& r);

}  // namespace vhflow
