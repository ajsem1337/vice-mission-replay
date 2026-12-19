// The built libmission_replay.so on the real image of the title, which is only mapped, never run: the engine functions
// are found, the entry point accepts this build and refuses another. Arguments: the .so, the title's .exe.
#include "fake_pengvin.h"

#include <dlfcn.h>
#include <sys/mman.h>

#include <fstream>

int main(int, char** argv) {
    std::ifstream exe(argv[2], std::ios::binary);
    std::vector<char> head(4096);
    exe.read(head.data(), 4096);
    const auto u32 = [&](size_t at) { uint32_t v; memcpy(&v, &head[at], 4); return v; };
    const uint32_t pe = u32(0x3C), size = u32(pe + 24 + 56), sections = u32(pe + 6) & 0xFFFF, first = pe + 24 + (u32(pe + 20) & 0xFFFF);
    char* base = static_cast<char*>(mmap(nullptr, size, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_NORESERVE, -1, 0));
    assert(base != MAP_FAILED);
    memcpy(base, head.data(), 4096);
    for (uint32_t i = 0; i < sections; i++) {
        const uint32_t s = first + 40 * i;
        exe.seekg(u32(s + 20)), exe.read(base + u32(s + 12), std::min(u32(s + 8), u32(s + 16)));
        assert(exe.good());
    }
    const std::string top = "/tmp/mission-replay-load-" + std::to_string(getpid());
    setenv("HOME", top.c_str(), 1);
    for (const char* v : {"XDG_STATE_HOME", "XDG_CONFIG_HOME", "XDG_DATA_HOME", "MISSION_REPLAY_SAVES"}) unsetenv(v);
    fake::dataDir = top, fake::modDir = top;
    void* so = dlopen(argv[1], RTLD_NOW | RTLD_LOCAL);
    if (!so) return puts(dlerror()), 1;
    const auto entry = reinterpret_cast<pengvin_mod_entry_fn>(dlsym(so, PENGVIN_MOD_ENTRY_SYMBOL));
    assert(entry);
    pengvin_host_api_t host = fake::table(reinterpret_cast<uintptr_t>(base), size, u32(pe + 8));
    pengvin_mod_callbacks_t cb{};
    cb.size = sizeof(cb);
    const bool ok = entry(&host, &cb);
    for (const auto& l : fake::logs) printf("log: %s\n", l.c_str());
    if (!ok) return puts("FAIL  refused"), 1;
    assert(cb.tick && cb.overlay && cb.on_key && cb.on_gamepad && cb.shutdown && fake::observerCount == 2);
    const auto o = fake::overlay();
    for (uint32_t i = 0; i < 400; i++) cb.tick(cb.user, i, 0.016, true), cb.overlay(cb.user, &o);
    cb.shutdown(cb.user);
    puts("ok    the title's build is accepted, and ticks and the overlay run");
    host.title_timestamp++;
    fake::logs.clear();
    assert(!entry(&host, &cb) && !fake::logs.empty());
    printf("ok    another build is refused: %s\n", fake::logs.back().c_str());
    (void)!system(("rm -rf '" + top + "'").c_str());
}
