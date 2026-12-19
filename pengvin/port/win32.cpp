// win32/windows.h without the game: texts, files, the .ini, time and keys. The self-check of upstream links only this.
#include <windows.h>

#include <strings.h>
#include <unistd.h>

#include <chrono>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <vector>

namespace fs = std::filesystem;

WinText::WinText(const wchar_t* t) {
    for (; t && *t; t++) {
        const uint32_t c = static_cast<uint32_t>(*t);
        if (c < 0x80) s += static_cast<char>(c);
        else if (c < 0x800) s += static_cast<char>(0xC0 | c >> 6), s += static_cast<char>(0x80 | (c & 0x3F));
        else if (c < 0x10000) s += static_cast<char>(0xE0 | c >> 12), s += static_cast<char>(0x80 | (c >> 6 & 0x3F)), s += static_cast<char>(0x80 | (c & 0x3F));
        else s += static_cast<char>(0xF0 | c >> 18), s += static_cast<char>(0x80 | (c >> 12 & 0x3F)), s += static_cast<char>(0x80 | (c >> 6 & 0x3F)), s += static_cast<char>(0x80 | (c & 0x3F));
    }
}
std::wstring wide(const std::string& s) {
    std::wstring out;
    for (size_t i = 0; i < s.size();) {
        const unsigned char b = static_cast<unsigned char>(s[i++]);
        const int more = b < 0xC0 ? 0 : b < 0xE0 ? 1 : b < 0xF0 ? 2 : 3;
        uint32_t c = more ? b & (0x3F >> more) : b;
        for (int k = 0; k < more && i < s.size(); k++) c = c << 6 | (static_cast<unsigned char>(s[i++]) & 0x3F);
        out += static_cast<wchar_t>(c);
    }
    return out;
}

ULONGLONG GetTickCount64() {
    using namespace std::chrono;
    return static_cast<ULONGLONG>(duration_cast<milliseconds>(steady_clock::now().time_since_epoch()).count());
}
void GetLocalTime(SYSTEMTIME* t) {
    const std::time_t now = std::time(nullptr);
    std::tm l{};
    localtime_r(&now, &l);
    *t = {static_cast<WORD>(l.tm_year + 1900), static_cast<WORD>(l.tm_mon + 1), static_cast<WORD>(l.tm_wday), static_cast<WORD>(l.tm_mday),
          static_cast<WORD>(l.tm_hour), static_cast<WORD>(l.tm_min), static_cast<WORD>(l.tm_sec), 0};
}
FILE* _wfopen(const WinText& path, const WinText& mode) { return fopen(path.s.c_str(), (mode.s + "e").c_str()); }
int _wcsicmp(const WinText& a, const WinText& b) { return strcasecmp(a.s.c_str(), b.s.c_str()); }
BOOL CreateDirectoryW(const WinText& path, void*) {
    std::error_code e;
    fs::create_directories(path.s, e);
    return !e;
}
BOOL MoveFileExW(const WinText& from, const WinText& to, DWORD) { return rename(from.s.c_str(), to.s.c_str()) == 0; }

static std::string trim(const std::string& s) {
    const size_t a = s.find_first_not_of(" \t\r\n"), b = s.find_last_not_of(" \t\r\n");
    return a == std::string::npos ? "" : s.substr(a, b - a + 1);
}
static std::vector<std::string> iniLines(const std::string& file) {
    std::vector<std::string> out;
    std::ifstream f(file);
    for (std::string l; std::getline(f, l);) out.push_back(trim(l));
    return out;
}
// The line of KEY in SECTION, or -1 with the place for a new one in AT (-1: the section is not there).
static int iniFind(const std::vector<std::string>& lines, const std::string& section, const std::string& key, int* at) {
    bool in = false;
    *at = -1;
    for (size_t i = 0; i < lines.size(); i++) {
        const std::string& l = lines[i];
        if (!l.empty() && l[0] == '[') {
            in = strcasecmp(l.c_str(), ("[" + section + "]").c_str()) == 0;
            if (in) *at = static_cast<int>(i) + 1;
        } else if (in && !l.empty() && l[0] != ';') {
            *at = static_cast<int>(i) + 1;
            if (const size_t eq = l.find('='); eq != std::string::npos && strcasecmp(trim(l.substr(0, eq)).c_str(), key.c_str()) == 0) return static_cast<int>(i);
        }
    }
    return -1;
}
static std::string iniGet(const std::string& section, const std::string& key, const std::string& missing, const std::string& file) {
    const auto lines = iniLines(file);
    int at = 0;
    const int i = iniFind(lines, section, key, &at);
    if (i < 0) return missing;
    std::string v = trim(lines[i].substr(lines[i].find('=') + 1));
    if (v.size() > 1 && (v[0] == '"' || v[0] == '\'') && v.back() == v[0]) v = v.substr(1, v.size() - 2);
    return v;
}
static BOOL iniSet(const std::string& section, const std::string& key, const std::string& value, const std::string& file) {
    auto lines = iniLines(file);
    int at = 0;
    if (const int i = iniFind(lines, section, key, &at); i >= 0) lines[i] = key + "=" + value;
    else if (at >= 0) lines.insert(lines.begin() + at, key + "=" + value);
    else lines.insert(lines.end(), {"[" + section + "]", key + "=" + value});
    const std::string fresh = file + ".new";
    std::ofstream f(fresh, std::ios::trunc);
    for (const auto& l : lines) f << l << '\n';
    f.close();
    return f && rename(fresh.c_str(), file.c_str()) == 0;
}
DWORD GetPrivateProfileStringA(const char* section, const char* key, const char* missing, char* out, DWORD size, const char* file) {
    const std::string v = iniGet(section, key, missing, file);
    snprintf(out, size, "%s", v.c_str());
    return static_cast<DWORD>(strlen(out));
}
DWORD GetPrivateProfileStringW(const WinText& section, const WinText& key, const WinText& missing, wchar_t* out, DWORD size, const WinText& file) {
    const std::wstring v = wide(iniGet(section.s, key.s, missing.s, file.s)).substr(0, size - 1);
    std::copy(v.begin(), v.end(), out);
    out[v.size()] = 0;
    return static_cast<DWORD>(v.size());
}
static int iniInt(const std::string& v, int missing) { return v.empty() ? missing : atoi(v.c_str()); }
int GetPrivateProfileIntA(const char* section, const char* key, int missing, const char* file) { return iniInt(iniGet(section, key, "", file), missing); }
int GetPrivateProfileIntW(const WinText& section, const WinText& key, int missing, const WinText& file) { return iniInt(iniGet(section.s, key.s, "", file.s), missing); }
BOOL WritePrivateProfileStringA(const char* section, const char* key, const char* value, const char* file) { return iniSet(section, key, value, file); }
BOOL WritePrivateProfileStringW(const WinText& section, const WinText& key, const WinText& value, const WinText& file) { return iniSet(section.s, key.s, value.s, file.s); }

int ToUnicode(DWORD vk, DWORD, const BYTE* down, wchar_t* out, int size, DWORD) {
    static const struct { DWORD vk; char plain, shift; } kKeys[] = {{0x20, ' ', ' '}, {0xBA, ';', ':'}, {0xBB, '=', '+'}, {0xBC, ',', '<'}, {0xBD, '-', '_'},
        {0xBE, '.', '>'}, {0xBF, '/', '?'}, {0xC0, '`', '~'}, {0xDB, '[', '{'}, {0xDC, '\\', '|'}, {0xDD, ']', '}'}, {0xDE, '\'', '"'}};
    const bool shift = (down[VK_SHIFT] | down[0xA0] | down[0xA1]) & 0x80, other = (down[0x11] | down[0xA2] | down[0x12] | down[0xA4] | down[0xA5]) & 0x80;
    char c = 0;
    if (vk >= 'A' && vk <= 'Z') c = static_cast<char>(shift ? vk : vk + 32);
    else if (vk >= '0' && vk <= '9') c = shift ? ")!@#$%^&*("[vk - '0'] : static_cast<char>(vk);
    else if (vk >= 0x60 && vk <= 0x69) c = static_cast<char>('0' + vk - 0x60);
    for (const auto& k : kKeys)
        if (k.vk == vk) c = shift ? k.shift : k.plain;
    if (!c || other || size < 1) return 0;
    return out[0] = static_cast<wchar_t>(c), 1;
}
DWORD GetCurrentProcessId() { return static_cast<DWORD>(getpid()); }
