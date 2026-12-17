// Runs the real MissionReplay.asi without the game: the menu, favorites, scene names and the page in VISE Menu. Built
// three times: as ViceHook.dll (/LD /D_USRDLL), as a small vise-menu.asi (/LD /DFAKE_MENU), and as the program that
// loads them. It has no code of the game.
#undef NDEBUG
#define _CRT_SECURE_NO_WARNINGS
#define NOMINMAX
#include <windows.h>
#include <cassert>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>
#define API extern "C" __declspec(dllexport)

#ifdef FAKE_MENU
struct Item { std::string label; std::vector<std::string> names; int value; void (*action)(void*); void (*list)(void*, int32_t); void* user; uint64_t handle; };
static std::vector<Item> g_items;
static uint64_t g_next = 1;
static int32_t g_open;
static int add(Item i, uint64_t* h) { return *h = i.handle = g_next++, g_items.push_back(i), 0; }
static int submenu(const char*, const char*, const char*, uint64_t* h) { return *h = g_next++, 0; }
static int unSubmenu(uint64_t) { return g_items.clear(), 0; }
static int action(const char*, const char* l, const char*, void (*f)(void*), void* u, uint64_t* h) { return add({l, {}, 0, f, nullptr, u, 0}, h); }
static int unItem(uint64_t) { return 0; }
static int32_t isOpen() { return g_open; }
static int list(const char*, const char* l, const char*, const char* const* n, uint32_t c, int32_t i, void (*f)(void*, int32_t), void* u, uint64_t* h) {
    return c && c <= 64 && i < static_cast<int32_t>(c) ? add({l, {n, n + c}, i, nullptr, f, u, 0}, h) : 1;
}
static int header(const char*, const char* l, uint64_t* h) { return add({l, {}, 0, nullptr, nullptr, nullptr, 0}, h); }
static int setList(uint64_t h, int32_t v) { for (Item& i : g_items) if (i.handle == h) return i.value = v, 0; return 1; }
static int info(const char*, const char* l, const char* t, uint64_t* h) { return add({l, {t}, 0, nullptr, nullptr, nullptr, 0}, h); }
static int setInfo(uint64_t h, const char* t) { for (Item& i : g_items) if (i.handle == h) return i.names = {t}, 0; return 1; }
static struct { uint32_t size; uint16_t major, minor; void* f[18]; } g_table = {sizeof(g_table), 1, 2, {(void*)submenu, (void*)unSubmenu, (void*)action, nullptr,
    (void*)unItem, nullptr, (void*)isOpen, nullptr, nullptr, (void*)list, (void*)header, nullptr, nullptr, (void*)setList, (void*)info, (void*)setInfo, nullptr, nullptr}};
API const void* vise_menu_get_ext_v1() { return &g_table; }
API void testOpen(int32_t open) { g_open = open; }
API int testPress(const char* label, int value) {
    for (Item& i : g_items)
        if (i.label == label) return i.action ? i.action(i.user) : (i.value = value, i.list(i.user, value)), 1;
    return 0;
}
API const char* testText(const char* label, int index) {  // a name of a list, or the text of an info row
    for (Item& i : g_items)
        if (i.label == label) return index < static_cast<int>(i.names.size()) ? i.names[index].c_str() : "";
    return "no row";
}
#elif defined(_USRDLL)
using KeyHandler = void (*)(DWORD, WORD, BYTE, BOOL, BOOL, BOOL, BOOL);
static void (*g_main)();
static KeyHandler g_keys;
static uint64_t g_id, g_args[16], g_ret[2];
static int g_n;
static WORD g_pad;
static std::string g_dir;
static std::vector<std::string> g_texts, g_last;  // what this frame draws, and what the last frame drew
static FILE* g_shot;                              // the draw calls of one frame, for a picture

static uint32_t joaat(const char* s) {
    uint32_t h = 0;
    for (; *s; s++) h += static_cast<unsigned char>(tolower(*s)), h += h << 10, h ^= h >> 6;
    return h += h << 3, h ^= h >> 11, h + (h << 15);
}
static void key(int vk, bool shift = false) {
    const BYTE scan = static_cast<BYTE>(MapVirtualKeyW(vk, MAPVK_VK_TO_VSC));
    if (shift) g_keys(VK_SHIFT, 1, 0, 0, 0, 0, 0);
    g_keys(vk, 1, scan, 0, 0, 0, 0), g_keys(vk, 1, scan, 0, 0, 1, 1);
    if (shift) g_keys(VK_SHIFT, 1, 0, 0, 0, 1, 1);
}
static void type(const char* text) {
    for (const char* c = text; *c; c++) {
        const SHORT k = VkKeyScanA(*c);
        key(k & 0xFF, (k & 0x100) != 0);
    }
}
static bool shows(const std::string& text) {  // also over the end of a line: the width of a line depends on the window in front
    std::string all;
    for (const std::string& t : g_last) all += t + ' ';
    return all.find(text) != std::string::npos;
}
static std::string file(const char* name) {
    std::ifstream f(g_dir + "\\MissionReplay\\" + name);
    return {std::istreambuf_iterator<char>(f), {}};
}
static void expect(bool ok, const char* what) {
    printf("%s  %s\n", ok ? "ok  " : "FAIL", what);
    if (!ok) {
        for (const auto& t : g_last) printf("      on screen: %s\n", t.c_str());
        printf("%s", file("replay.log").c_str());
    }
    fflush(stdout);
    if (!ok) ExitProcess(1);
}
static void open(int o) { reinterpret_cast<void (*)(int32_t)>(GetProcAddress(GetModuleHandleA("vise-menu.asi"), "testOpen"))(o); }
static bool press(const char* label, int v = 0) { return reinterpret_cast<int (*)(const char*, int)>(GetProcAddress(GetModuleHandleA("vise-menu.asi"), "testPress"))(label, v) != 0; }
static std::string row(const char* label, int i = 0) { return reinterpret_cast<const char* (*)(const char*, int)>(GetProcAddress(GetModuleHandleA("vise-menu.asi"), "testText"))(label, i); }
static void online(const char* text) { std::ofstream(g_dir + "\\MissionReplay\\test-online.txt", std::ios::binary) << text; }  // in place of the internet
static void toStart() { for (int i = 0; i < 4; i++) key(VK_RETURN); }  // chapter, mission, part, start
static void setting(const char* name, const char* value) { WritePrivateProfileStringA("MissionReplay", name, value, (g_dir + "\\MissionReplay\\MissionReplay.ini").c_str()); }
static void shot(const char* name) { g_shot = fopen((g_dir + "\\" + name + ".txt").c_str(), "w"); }

// Saves of runners, all below build\fake. A save of "an hour ago" is from before this session.
namespace fs = std::filesystem;
static fs::path saves(const char* runner) { return fs::path(g_dir) / "local" / runner / "data\\7952987A\\saves"; }
static void save(const char* runner, const char* slot, const char* text, bool old = false) {
    const fs::path f = saves(runner) / "1" / slot / "v1" / "0";
    fs::create_directories(f.parent_path());
    std::ofstream(f) << text;
    if (old) fs::last_write_time(f, fs::file_time_type::clock::now() - std::chrono::hours(1));
}
static std::vector<fs::path> backups() {  // the folders in backups\<time>
    std::vector<fs::path> out;
    std::error_code e;
    for (const auto& t : fs::directory_iterator(fs::path(g_dir) / "MissionReplay\\backups", e))
        for (const auto& r : fs::directory_iterator(t)) out.push_back(r);
    return out;
}

// A story that the plugin can read (flow_read.h): one active step and one finished step. It is there from step 80.
static bool g_story;
static std::string runnerLine() {
    static uint64_t rec[16], prog[8], lists[2][12], dicts[2][4], state[8], runner[8];
    rec[0x50 / 8] = reinterpret_cast<uint64_t>(prog), prog[0x30 / 8] = reinterpret_cast<uint64_t>(rec);
    reinterpret_cast<uint32_t*>(rec)[0x34 / 4] = 0x8000004A;
    for (int i = 0; i < 2; i++) {
        lists[i][2] = 16, reinterpret_cast<uint32_t*>(lists[i])[(0x28 + 8) / 4] = 0x11 + i;
        dicts[i][0] = reinterpret_cast<uint64_t>(rec), dicts[i][2] = reinterpret_cast<uint64_t>(lists[i]), dicts[i][3] = 1;
        state[3 + i] = reinterpret_cast<uint64_t>(dicts[i]);
    }
    runner[1] = reinterpret_cast<uint64_t>(state), runner[4] = 1;
    char b[64];
    snprintf(b, sizeof(b), "runner 0x%llX  state\n", static_cast<unsigned long long>(reinterpret_cast<uint64_t>(runner)));
    return b;
}

// One step every 200 ms. Only Safe Word is finished.
static void step(int n) {
    static std::string names;
    switch (n) {
        case 0: key(VK_F5); break;
        case 1: expect(shows("Favorites") && shows("Chapter 3") && !shows("Send scene names") && shows("Update scene names"), "the menu opens on the chapters"); key('Q'); break;
        case 2: expect(shows("No favorite moments yet"), "the favorites are empty"); shot("favorites-empty"); key('E'); break;
        case 3: key(VK_RETURN); break;
        case 4: expect(shows("Safe Word"), "the mission is in the list"); key(VK_RETURN); break;
        case 5: expect(shows("From the beginning"), "the parts"); for (int i = 0; i < 2; i++) key(VK_DOWN); key(VK_RIGHT); break;
        case 6: expect(shows("\xE2\x98\x85") && file("favorites.txt").rfind("ban_safe ", 0) == 0, "Right marks a favorite"); key('R'); break;
        case 7: expect(shows("A name for this part"), "R asks for a name"); type("Test NAME!"); break;
        case 8: expect(shows("Test NAME!"), "typing, with Shift"); shot("name"); key(VK_BACK); key(VK_BACK); type("e, F5?"); key(VK_RETURN); break;
        case 9: expect(shows("2. Test NAMe, F5?") && file("names.txt").find(" 0 Test NAMe, F5?") != std::string::npos, "Enter saves the name"); shot("parts"); key('R'); break;
        case 10: type("xx"); key(VK_ESCAPE); break;
        case 11: expect(shows("2. Test NAMe, F5?"), "Esc keeps the old name"); key(VK_BACK); key(VK_BACK); break;
        case 12: expect(shows("Send scene names") && shows("1 new"), "the names can be sent"); shot("chapters"); key(VK_UP); key(VK_UP); key(VK_RETURN); break;
        case 13:
            names = file("send-names.url");
            expect(names.find("issues/new?template=scene-names.yml&version=") != std::string::npos && names.find("&title=%5BScene+names%5D+1+name&names=") != std::string::npos &&
                   names.find("Safe+Word%2C+part+2+%7C+Test+NAMe%2C+F5%3F%0A") != std::string::npos, "the form is filled in");
            expect(shows("all sent"), "and the names count as sent");
            key('Q');
            break;
        case 14: expect(shows("Safe Word: Test NAMe, F5?"), "the favorite has the new name"); shot("favorites"); key(VK_RETURN); break;
        case 15: expect(shows("Starts at: Test NAMe, F5?"), "a favorite opens its start page"); shot("confirm"); key(VK_BACK); break;
        case 16: expect(shows("Safe Word: Test"), "Back goes to the favorites"); key('F'), key(VK_BACK); break;
        case 17: expect(shows("Safe Word: Test") && !shows("remove it") && !file("favorites.txt").empty(), "Back keeps the favorite"); key(VK_LEFT), key(VK_RETURN); break;
        case 18: expect(shows("No favorite moments yet") && file("favorites.txt").empty(), "Left, then Enter removes a favorite"); key(VK_F5), g_pad = 0x0140; break;  // LB + LS
        case 19: g_pad = 0; break;
        case 20: expect(shows("MISSION & MOMENTS") && shows("Chapter 3"), "the controller opens the menu on the story, and LB does not change the tab"); g_pad = 0x0200; break;  // RB: the next tab
        case 21: g_pad = 0, key('Q'), key(VK_RETURN); break;  // and back to the story
        case 22: key(VK_RETURN); break;
        case 23: g_pad = 0x0008; break;  // D-pad right on "From the beginning"
        case 24: g_pad = 0; break;
        case 25: expect(file("favorites.txt") == "ban_safe 00000000\n", "a favorite with the controller"); open(1); break;
        case 26: break;
        case 33:
            expect(!shows("MISSION & MOMENTS"), "our menu closes when VISE Menu opens");
            expect(row("Favorite") == "Safe Word", "the VISE page has the favorite");
            expect(press("Mark the current moment") && press("Replay text", 2), "presses on the page");
            break;
        case 34:
            expect(row("Mission & Moments Replay").find("while you play a mission") != std::string::npos, "no mark without a replay");
            expect(file("MissionReplay.ini").find("bottom left") != std::string::npos, "the page changes a setting");
            press("Play this favorite");
            break;
        case 35: expect(row("Mission & Moments Replay").find("Close this menu") != std::string::npos && !shows("Your saves are backed up"), "it waits until VISE Menu closes"); open(0); break;
        case 38: expect(shows("Your saves are backed up") && shows("Safe Word"), "then the start page opens"); key(VK_F5); break;
        case 39: open(1); break;
        case 40: press("Open the Mission & Moments Replay menu"); break;
        case 41: open(0), g_pad = 0x2000; break;  // B closes VISE Menu and is still down
        case 43: g_pad = 0; break;
        case 46: expect(shows("Chapter 3") || shows("Safe Word"), "the page opens our menu, and the B that closed VISE Menu does not close it"); key(VK_BACK); break;
        case 47: key(VK_F5); break;
        case 48: key(VK_UP), key(VK_RETURN); break;  // "Update scene names", without a connection
        case 49: expect(shows("did not work") && shows("did not come") && file("game\\shared-names.txt").empty(), "no connection: a message, and no file"); online("FC5335B8 907EB0FA First_name\nFC5335B8 CEEF416B From_all_players\n"), key(VK_RETURN); break;
        case 50:
            expect(shows("1 of your names is different in the new list") && shows("Test NAMe, F5?") && shows("From all players") && file("game\\shared-names.txt").empty(), "another name for a named part: the player chooses first");
            shot("clash");
            break;
        case 51: key(VK_BACK); break;
        case 52: expect(shows("not changed") && file("game\\shared-names.txt").empty(), "Back changes nothing"); key(VK_RETURN); break;
        case 53: key(VK_RETURN); break;  // keep my names
        case 54:
            expect(shows("1 new scene name") && file("names.txt").find("Test NAMe, F5?") != std::string::npos && file("game\\shared-names.txt").find("First_name\n") != std::string::npos, "keep: the own name stays, the other one is new");
            online("<!DOCTYPE html>\n<html>\n"), key(VK_RETURN);
            break;
        case 55: expect(shows("did not work") && file("game\\shared-names.txt").find("First_name\n") != std::string::npos, "a wrong page does not replace the list"); online("FC5335B8 907EB0FA Better_name\nFC5335B8 CEEF416B From_all_players\n"), key(VK_RETURN); break;
        case 56: key(VK_DOWN), key(VK_DOWN), key(VK_RETURN); break;  // only parts without a name
        case 57: expect(shows("up to date") && file("game\\shared-names.txt").find("First_name\n") != std::string::npos && file("game\\shared-names.txt").find("Better") == std::string::npos, "only parts without a name: a name that is there does not change"); key(VK_RETURN); break;
        case 58: key(VK_DOWN), key(VK_RETURN); break;  // use all
        case 59:
            expect(shows("2 new scene names") && !shows("Send scene names") && file("names.txt").empty() && file("names-old.txt") == "FC5335B8 CEEF416B Test_NAMe,_F5?\n", "all: the own name is replaced, and names-old.txt has it");
            key(VK_RETURN);
            break;
        case 60: expect(shows("up to date"), "the same list again, with no question"); shot("update"), key(VK_DOWN), key(VK_RETURN); break;
        case 61: key(VK_RETURN); break;
        case 62: expect(shows("3. Better name") && shows("2. From all players"), "the parts have the new names"); for (int i = 0; i < 2; i++) key(VK_DOWN); key('R'); break;
        case 63: type("Mine"), key(VK_RETURN); break;
        case 64: expect(shows("2. Mine"), "a new own name wins again"); open(1); break;
        case 71: press("Update scene names"); break;
        case 73: expect(row("Mission & Moments Replay").find("Your own names stay") != std::string::npos && file("names.txt").find("Mine") != std::string::npos, "the VISE page updates too, and keeps the own names"); open(0); break;
        case 76: online("FC5335B8 907EB0FA Better_name\n"), key(VK_F5); break;
        case 77: key(VK_UP), key(VK_RETURN); break;
        case 78: expect(shows("Mine") && shows("Get in the Truck"), "another name than the one in stages.txt: the player chooses too"); key(VK_DOWN), key(VK_RETURN); break;
        case 79: expect(file("names.txt").empty() && file("names-old.txt").find("CEEF416B Mine\n") != std::string::npos && shows("1 new scene name"), "and the name of the mod is back"); key(VK_F5); break;
        // The saves. No step uses the real saves of this PC: main() moves APPDATA and LOCALAPPDATA to build\fake.
        case 80: g_story = true, save("CNF-Larp-Community", "SARC0001", "old runner", true), save("NewRunner", "SARC0001", "before", true), key(VK_F5); break;
        case 81: toStart(); break;
        case 83: expect(shows("Save the game by hand") && backups().empty(), "no save from this session: no backup of an old runner, and no replay"); break;
        case 84: setting("saves", "D:\\nothing\\saves"), key(VK_F5); break;
        case 85: toStart(); break;
        case 87: expect(shows("is not a saves folder") && backups().empty(), "a wrong path in the settings: no replay"); setting("saves", saves("CNF-Larp-Community").string().c_str()), key(VK_F5); break;
        case 88: toStart(); break;
        case 90: expect(g_last.size() && backups().empty() && shows("Save the game by hand"), "the folder of another runner in the settings: no replay"); setting("saves", nullptr), save("NewRunner", "SARC0002", "real"), key(VK_F5); break;
        case 91: toStart(); break;
        case 93: {
            const auto b = backups();
            expect(b.size() == 1 && b[0].filename() == "NewRunner" && fs::exists(b[0] / "saves\\1\\SARC0002\\v1\\0") && fs::exists(b[0] / "saves\\1\\SARC0001\\v1\\0"), "a runner that the mod does not know: its own saves are in the backup");
            expect(shows("The jump was refused"), "and then the replay starts");
            puts("fake game: passed"), fflush(stdout), ExitProcess(0);
        }
    }
}

API void scriptRegister(HMODULE, void (*m)()) { g_main = m; }
API void scriptUnregister(HMODULE) {}
API void runMain(const char* dir) { g_dir = dir; g_main(); }
API void scriptWait(DWORD) {
    static const ULONGLONG start = GetTickCount64();
    static int done = -1;
    Sleep(5);
    if (g_shot) fclose(g_shot), g_shot = nullptr;
    g_last.swap(g_texts), g_texts.clear();
    if (const int n = static_cast<int>((GetTickCount64() - start) / 200); n > done) step(done = n);
}
API void nativeInit(uint64_t id) { g_id = id, g_n = 0; }
API void nativePush64(uint64_t v) { g_args[g_n++] = v; }
API uint64_t* nativeCall() {
    g_ret[0] = g_ret[1] = 0;
    const uint32_t a = static_cast<uint32_t>(g_args[0]);
    if (g_id == 0x1F246A04BDDA99AE) g_ret[0] = g_args[1] == 7 && a == joaat("ban_safe");
    if (g_id == 0x9410969FAAADA3CB) g_ret[0] = 7;
    return g_ret;
}
API int flowRun(const char* line, char* out, int size) {
    const bool list = g_story && !strncmp(line, "active", 6);
    return snprintf(out, size, "%s", list ? runnerLine().c_str() : ""), list;
}
API void keyboardHandlerRegister(KeyHandler h) { g_keys = h; }
API void keyboardHandlerUnregister(KeyHandler) {}
API void showNotification(const char*) {}
API BOOL getPadState(WORD* p) { return memset(p, 0, 12), p[0] = g_pad, TRUE; }
API void* getGameBase() { return nullptr; }
API void blockGameInput(uint32_t) {}
API void drawRect(float x, float y, float w, float h, uint32_t c) { if (g_shot) fprintf(g_shot, "R\t%f\t%f\t%f\t%f\t%08X\n", x, y, w, h, c); }
API void drawText(const char* t, float x, float y, float size, uint32_t c, int align) {
    g_texts.push_back(t);
    if (g_shot) fprintf(g_shot, "T\t%f\t%f\t%f\t%d\t%08X\t%s\n", x, y, size, align, c, t);
}
API int createTexture(const char*) { return -1; }
API void drawImage(int, float, float, float, float, float) {}
#else
int main() {  // run in build\fake
    char here[MAX_PATH];
    GetCurrentDirectoryA(MAX_PATH, here);
    const std::string base = here;
    SetEnvironmentVariableA("LOCALAPPDATA", (base + "\\local").c_str());
    SetEnvironmentVariableA("APPDATA", (base + "\\roaming").c_str());
    SetEnvironmentVariableA("LARP_DATA_DIR", nullptr);
    HMODULE vh = LoadLibraryA((base + "\\ViceHook.dll").c_str());
    assert(vh && LoadLibraryA((base + "\\vise-menu.asi").c_str()) && LoadLibraryA((base + "\\MissionReplay.asi").c_str()));
    reinterpret_cast<void (*)(const char*)>(GetProcAddress(vh, "runMain"))(here);
}
#endif
