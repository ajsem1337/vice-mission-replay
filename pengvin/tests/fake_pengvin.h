// A small PengVIn for the tests: the host table, fibers, the overlay's texts. Not a game.
#pragma once
#undef NDEBUG
#include <pengvin_mod.h>
#include <sys/uio.h>
#include <ucontext.h>
#include <unistd.h>

#include <cassert>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

namespace fake {
inline std::vector<std::string> texts, images, toasts, logs;
inline pengvin_script_observer_fn observers[4];
inline int observerCount;
inline bool (*native)(uint64_t id, const uint64_t* a, size_t n, uint64_t* r, size_t cap);
inline std::string dataDir, modDir;

inline std::string str(pengvin_utf8_t s) { return {reinterpret_cast<const char*>(s.data), s.len}; }
inline pengvin_utf8_t view(const std::string& s) { return {reinterpret_cast<const uint8_t*>(s.data()), s.size()}; }
// Reads that fail in place of a fault, as PengVIn's
inline bool copy(void* to, const void* from, size_t n, bool write) {
    iovec mine{write ? const_cast<void*>(from) : to, n}, theirs{write ? to : const_cast<void*>(from), n};
    return static_cast<size_t>(write ? process_vm_writev(getpid(), &mine, 1, &theirs, 1, 0) : process_vm_readv(getpid(), &mine, 1, &theirs, 1, 0)) == n;
}

inline ucontext_t home, fiber;
inline pengvin_fiber_fn entry;
inline bool inFiber, spawned, over;
alignas(16) inline char stack[1 << 20];
inline void runFiber() { entry(0), over = true; }
inline uint64_t spawn(uintptr_t, pengvin_fiber_fn f, uintptr_t) {
    entry = f, spawned = true;
    getcontext(&fiber);
    fiber.uc_stack.ss_sp = stack, fiber.uc_stack.ss_size = sizeof(stack), fiber.uc_link = &home;
    makecontext(&fiber, runFiber, 0);
    return 1;
}
inline bool wait(uintptr_t, double) {
    if (!inFiber) return false;
    return swapcontext(&fiber, &home), true;
}
inline void turn() {
    if (!spawned || over) return;
    inFiber = true, swapcontext(&home, &fiber), inFiber = false;
}

inline size_t findAll(uintptr_t, uintptr_t start, size_t len, pengvin_utf8_t pattern, uintptr_t* out, size_t cap) {
    std::vector<int> want;
    const std::string p = str(pattern) + " ";
    for (size_t i = 0; i < p.size(); i = p.find(' ', i) + 1) want.push_back(p[i] == '?' ? -1 : static_cast<int>(strtol(p.c_str() + i, nullptr, 16)));
    const auto *b = reinterpret_cast<const uint8_t*>(start), *end = b + len - want.size();
    size_t n = 0;
    for (const uint8_t* at = b; (at = static_cast<const uint8_t*>(memchr(at, want[0], static_cast<size_t>(end - at)))); at++) {
        size_t i = 1;
        while (i < want.size() && (want[i] < 0 || at[i] == want[i])) i++;
        if (i == want.size() && n++ < cap) out[n - 1] = reinterpret_cast<uintptr_t>(at);
    }
    return n;
}

inline pengvin_host_api_t table(uintptr_t base, uint32_t size, uint32_t timestamp) {
    pengvin_host_api_t h{};
    h.abi_version = PENGVIN_MOD_ABI_VERSION, h.size = sizeof(h);
    h.title_base = base, h.title_image_size = size, h.title_timestamp = timestamp;
    h.mod_id = PENGVIN_UTF8_LIT("mission-replay"), h.data_dir = view(dataDir), h.mod_dir = view(modDir);
    h.log = [](uintptr_t, pengvin_log_level_t, pengvin_utf8_t m) { logs.push_back(str(m)); };
    h.toast = [](uintptr_t, pengvin_utf8_t m, uint32_t) { toasts.push_back(str(m)); };
    h.actions.register_action = [](uintptr_t, const pengvin_action_desc_t*) -> pengvin_action_id_t { return 1; };
    h.natives.invoke = [](uint64_t id, const uint64_t* a, size_t n, uint64_t* r, size_t cap) { return native && native(id, a, n, r, cap); };
    h.memory.read = [](uintptr_t at, uint8_t* out, size_t n) { return copy(out, reinterpret_cast<void*>(at), n, false); };
    h.memory.write = [](uintptr_t at, const uint8_t* in, size_t n) { return copy(reinterpret_cast<void*>(at), in, n, true); };
    h.memory.is_readable = [](uintptr_t at, size_t n) { std::vector<char> b(n); return copy(b.data(), reinterpret_cast<void*>(at), n, false); };
    h.memory.title_tls_block = []() -> uintptr_t { return 0; };
    h.memory.call_win64 = [](uintptr_t, const uint64_t*, size_t, uint64_t*, uint32_t*) { return false; };
    h.input.block_title = [](uintptr_t, uint32_t) {};
    h.memory_ext.register_script_observer = [](uintptr_t, pengvin_script_observer_fn f, uintptr_t) -> uint64_t { return observers[observerCount++] = f, observerCount; };
    h.fibers.spawn = spawn, h.fibers.wait = wait, h.fibers.cancel = [](uintptr_t, uint64_t) { return true; };
    h.natives_ext.find_pattern_all = findAll;
    h.programs.run = [](uintptr_t, const pengvin_program_run_t*, pengvin_program_started_t*) -> int32_t { return 38; };
    return h;
}
inline pengvin_overlay_t overlay() {
    pengvin_overlay_t o{};
    o.size = sizeof(o), o.width = 3440, o.height = 1440;
    o.rect = [](uintptr_t, float, float, float, float, float, float, float, float, float) {};
    o.text = [](uintptr_t, float, float, pengvin_utf8_t t, float, float, float, float, float, int32_t) { texts.push_back(str(t)); };
    o.measure = [](uintptr_t, pengvin_utf8_t t, float s, float* w, float* h) { *w = 9 * s * static_cast<float>(t.len), *h = 18 * s; };
    o.image = [](uintptr_t, pengvin_utf8_t path, float, float, float, float, float, float, float, float) -> int32_t { images.push_back(str(path)); return 0; };
    o.circle = [](uintptr_t, float, float, float, float, float, float, float, float) {};
    o.triangle = [](uintptr_t, float, float, float, float, float, float, float, float, float, float) { texts.push_back("star"); };
    return o;
}
}  // namespace fake
