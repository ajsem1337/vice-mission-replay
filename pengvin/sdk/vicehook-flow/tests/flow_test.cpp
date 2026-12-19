// The story flow on made-up script heaps and a made-up script VM: the scan, which thread a command runs on, a jump, a
// missing story script and a fault. Build with -I../../pengvin-mod/include -I../../../mission-replay/tests -I..
#include "../flow.cpp"

#include <sys/mman.h>

#include "fake_pengvin.h"

using Mem = std::vector<uint64_t>;
static uint64_t at(const Mem& m) { return reinterpret_cast<uint64_t>(m.data()); }
template <typename T> static void put(uint64_t p, T v) { memcpy(reinterpret_cast<void*>(p), &v, sizeof(v)); }

struct Program {
    Mem head = Mem(0x40), types = Mem(25000 * 0x88 / 8), imports;
    explicit Program(uint32_t name) { put(at(head) + 0x10, name), put(at(head) + 0x30, at(types)); }
    uint64_t type(uint32_t i) {
        const uint64_t r = at(types) + 0x88ull * i;
        return put(r + kRecIndex, i), put(r + kRecProgram, at(head)), r;
    }
    void import(const Program& p) {
        imports.insert(imports.end(), {at(p.head), 0, 0});
        put(at(imports) + imports.size() * 8 - 16, *reinterpret_cast<const uint32_t*>(at(p.head) + 0x10));
        put(at(head) + 0x144, static_cast<uint32_t>(imports.size() / 3)), put(at(head) + 0x148, at(imports));
    }
};
static Program lib(kLib), story(kStoryProgram), modes(kStoryModes), coll(kCollections), root(0x1111), other(0x2222);
static Mem tls(0x300), vmHeap(0x800), threads[2] = {Mem(0x20), Mem(0x20)};  // the story's script, another one
static char *oldHeap, *youngHeap;
constexpr size_t kHeap = 1 << 21;
constexpr uint64_t kQueryAddress = 0x77770001;
static size_t used = 0x100;
static uint64_t object(uint64_t rec, size_t bytes = 0x100, char* heap = oldHeap) {
    const uint64_t p = reinterpret_cast<uint64_t>(heap) + used;
    used += bytes;
    return put(p, rec | 0x4200000000000000ull), p;  // the high byte has bits of the GC
}
static uint64_t dictionaryOf(const std::vector<uint32_t>& ids) {
    const uint64_t rec = lib.type(77), arr = object(lib.type(78), 0x28 + 24 * ids.size() + 8), d = object(rec);
    put(rec + kRecGeneric, kDictionary), put(arr + 0x10, 24u), put(d + 0x10, arr), put(d + 0x18, static_cast<uint32_t>(ids.size()));
    for (size_t i = 0; i < ids.size(); i++) put(arr + 0x28 + 24 * i + 8, ids[i]);
    return d;
}
static uint64_t runner, ctl;
static uint64_t context(const std::vector<uint32_t>& active) {
    const uint64_t s = object(lib.type(kStateType));
    put(s + 0x10, object(lib.type(kProviderType))), put(s + kActive, dictionaryOf(active)), put(s + kFinished, dictionaryOf({7, 8, 9}));
    return s;
}

// The VM: what each script function does, and on which thread it was called.
static std::vector<std::pair<uint32_t, uint64_t>> calls;
static bool running_ = true, faults, wrongThread;
static std::vector<uint64_t> added;
static bool win64(uintptr_t f, const uint64_t* a, size_t n, uint64_t* rax, uint32_t* sig) {
    if (f == kQueryAddress) {
        assert(n == 4 && a[0] == ~0ull && a[3] == 48);
        MemoryInfo mi{};
        for (char* h : {oldHeap, youngHeap}) {
            const uint64_t b = reinterpret_cast<uint64_t>(h);
            if (a[1] >= b && a[1] < b + kHeap) mi.baseAddress = a[1], mi.allocationBase = b, mi.regionSize = b + kHeap - a[1], mi.state = kMemCommit, mi.protect = kPageReadWrite;
        }
        memcpy(reinterpret_cast<void*>(a[2]), &mi, sizeof(mi));
        return *rax = sizeof(mi), true;
    }
    if (f == g_found[P_NEWOBJ]) return put(a[0], object(a[1], 0x100, youngHeap)), put(*reinterpret_cast<uint64_t*>(a[0]), a[1]), true;
    assert(f == g_found[P_SCRIPT_CALL] && n == 6);
    if (faults) return *sig = 11, false;
    const auto* fn = reinterpret_cast<const FnRef*>(a[1]);
    const auto* args = reinterpret_cast<const uint64_t*>(a[3]);
    assert(q8(a[0] + 0x10) == 1);  // the VM runs only in this state
    wrongThread |= a[0] != at(threads[0]) || scriptThread() != a[0];
    calls.push_back({fn->offset, a[0]});
    uint64_t r = 0;
    if (fn->offset == kIsRunning) r = running_;
    if (fn->offset == kStopFlow) running_ = false;
    if (fn->offset == kStartFlow) running_ = true;
    if (fn->offset == kComparer) r = object(coll.type(5));
    if (fn->offset == kSetAdd) added.push_back(args[1]), r = 1;
    if (fn->offset == kJump) assert(a[2] == 5 && args[0] == ctl), put<uint8_t>(ctl + kCtlBusy, 1), r = 0xABC0;
    if (a[5]) put(a[4], r);
    return put<uint8_t>(a[0] + 0x10, kThreadDone), true;
}

static bool storyRuns = true;
static uint32_t frameNo;
static void frame() {
    frameNo++;
    for (int i : {1, 0}) {  // PengVIn ticks the mods on another script than the story's
        if (!i && !storyRuns) continue;
        put(at(tls) + 0x1478, at(threads[i]));
        fake::observers[0](0, at(threads[i]), frameNo);
        if (i) fake::turn();
    }
}
static void expect(bool ok, const char* what, const std::string& out = "") {
    printf("%s  %s\n", ok ? "ok  " : "FAIL", what);
    if (ok) return;
    printf("%s\n", out.c_str());
    for (const auto& l : fake::logs) printf("      %s\n", l.c_str());
    fflush(stdout), _exit(1);
}
static bool logged(const char* t) {
    return std::any_of(fake::logs.begin(), fake::logs.end(), [&](const std::string& l) { return l.find(t) != std::string::npos; });
}

static void scenario(uintptr_t) {
    std::string out;
    expect(vhflow::run("active 50000", out) && out.find("00000111 00000222") != std::string::npos && out.find("runner ") != std::string::npos, "the active nodes, asked on another script", out);
    const uint32_t f0 = frameNo;
    expect(vhflow::run("finished 50000", out) && out.find("00000007 00000008 00000009") != std::string::npos && frameNo == f0, "then lists need no wait", out);
    vhflow::State s{};
    expect(vhflow::state(s) && s.running && s.ticking && !s.busy && s.activeNodes == 2, "the state of the flow");
    expect(vhflow::activeNodes(nullptr, 0) == 2, "how many nodes are active");
    calls.clear();
    expect(vhflow::run("jump 00000444", out) && out.find("Jump returned task 0xABC0") != std::string::npos, "a jump", out);
    expect(calls.size() > 4 && calls[0].first == kIsRunning && calls[1].first == kStopFlow && calls.back().first == kJump && added == std::vector<uint64_t>{0x444}, "stops the flow, builds the set, then jumps");
    expect(vhflow::run("ctl", out) && out.find("  busy 1") != std::string::npos, "it is busy", out);
    expect(!vhflow::run("jump 00000555", out), "a second jump is refused meanwhile", out);
    put(runner + 8, context({0x444})), put<uint8_t>(ctl + kCtlBusy, 0), running_ = true;
    for (int i = 0; i < 5; i++) g_host->fibers.wait(0, 0);
    expect(logged("done after") && logged("active nodes 2 -> 1"), "its end is seen");
    expect(vhflow::run("ctl", out) && out.find("  busy 0") != std::string::npos && out.find("IsRunning true") != std::string::npos, "and the answer MissionReplay waits for", out);
    expect(vhflow::setRunning(false) && !running_ && vhflow::setRunning(true) && running_, "stop and start");
    storyRuns = false, calls.clear();
    const uint32_t f1 = frameNo;
    expect(!vhflow::run("jump 00000444", out) && frameNo - f1 <= 250 && calls.empty(), "without a story script: refused after some seconds, and the VM is not touched", out);
    storyRuns = true;
    expect(vhflow::run("ctl", out), "and it works again after that", out);
    expect(!wrongThread, "the VM ran only on the story's script");
    faults = true;
    expect(!vhflow::run("stop", out), "a fault in the VM", out);
    faults = false, calls.clear();
    expect(!vhflow::run("start", out) && out.find("refused") != std::string::npos && calls.empty(), "nothing calls it after that", out);
    expect(q8(at(threads[0]) + 0x10) == 3, "the state of the script is as it was");
}

int main() {
    const auto map = [](size_t n) { return static_cast<char*>(mmap(nullptr, n, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0)); };
    oldHeap = map(kHeap), youngHeap = map(kHeap);
    char* image = map(0x10000);
    const uint64_t base = reinterpret_cast<uint64_t>(image);
    const auto plant = [&](uint32_t where, const char* pattern) {
        for (const char* p = pattern; p; p = strchr(p, ' ') ? strchr(p, ' ') + 1 : nullptr)
            image[where++] = *p == '?' ? 0 : static_cast<char>(strtol(p, nullptr, 16));
    };
    plant(0x2000, kPatterns[P_SCRIPT_CALL].bytes), plant(0x3000, kPatterns[P_NEWOBJ].bytes), plant(0x4000, kPatterns[P_YOUNG_SPACE].bytes);
    put<int32_t>(base + 0x4003, 0x5000 - 0x4007), put<int32_t>(base + 0x4000 + 39, 0x5008 - 0x4000 - 43);
    put(base + 0x5000, youngHeap), put(base + 0x5008, oldHeap);
    put(base + 0x3C, 0x100u), put(base + 0x100 + 24 + 112 + 8, 0x600u);  // one import: VirtualQueryEx
    put(base + 0x600, 0x700u), put(base + 0x60C, 0x7F0u), put(base + 0x610, 0x780u), put<uint64_t>(base + 0x700, 0x800), put<uint64_t>(base + 0x780, kQueryAddress);
    strcpy(image + 0x802, "VirtualQueryEx");

    for (Program* p : {&lib, &story, &modes, &coll}) root.import(*p);
    lib.import(coll);
    put(coll.type(kSetType) + kRecHash, kSetTypeHash);
    put(at(tls) + kTlsHeap, at(vmHeap));
    put(at(threads[0]) + 0x20, at(root.head)), put(at(threads[1]) + 0x20, at(other.head)), put<uint8_t>(at(threads[0]) + 0x10, 3);
    runner = object(lib.type(kRunnerType)), put(runner + 8, context({0x111, 0x222})), put<uint8_t>(runner + kRunnerTicking, 1);
    ctl = object(lib.type(kCtlType)), put(ctl + kCtlApi, object(lib.type(kApiType))), put(ctl + kCtlRunner, runner), put(ctl + kCtlStore, object(story.type(kStoreType)));

    pengvin_host_api_t host = fake::table(base, 0x10000, kBuild1021 + 1);
    host.memory.call_win64 = win64, host.memory.title_tls_block = []() -> uintptr_t { return at(tls); };
    const auto log = [](const char* l) { fake::logs.push_back(l); };
    expect(!vhflow::init(&host, log).empty() && !vhflow::known() && !fake::observerCount, "another build of the game is refused");
    host.title_timestamp = kBuild1021;
    const std::string off = vhflow::init(&host, log);
    expect(off.empty() && vhflow::known(), "this build is known", off);
    fake::spawn(0, scenario, 0);
    for (int i = 0; i < 3000 && !fake::over; i++) frame();
    expect(fake::over, "every command ended");
    puts("passed");
}
