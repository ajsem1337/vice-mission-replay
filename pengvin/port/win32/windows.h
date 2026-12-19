// The part of Win32 that MissionReplay.cpp uses, on PengVIn's mod ABI and POSIX, so that upstream's file builds almost
// unchanged (upstream.patch has the rest). What touches the game or the player is in ../host.cpp.
#pragma once
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

#include <strings.h>

using BOOL = int;
using BYTE = uint8_t;
using WORD = uint16_t;
using SHORT = int16_t;
using DWORD = uint32_t;
using ULONGLONG = uint64_t;
using LONG64 = int64_t;
using SIZE_T = size_t;
using LPVOID = void*;
using HANDLE = void*;
using HMODULE = void*;
using HWND = void*;
using LPCWSTR = const wchar_t*;
#define WINAPI
#define APIENTRY
#define TRUE 1
#define FALSE 0
#define MAX_PATH 4096
#define DLL_PROCESS_DETACH 0
#define DLL_PROCESS_ATTACH 1
#define MEM_COMMIT 0x1000
#define PAGE_READWRITE 4
#define PAGE_EXECUTE_READWRITE 0x40
#define GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS 4
#define MOVEFILE_REPLACE_EXISTING 1
#define SW_SHOWNORMAL 1

#define INVALID_HANDLE_VALUE nullptr
#define FILE_MAP_ALL_ACCESS 0

#define VK_BACK 0x08
#define VK_RETURN 0x0D
#define VK_SHIFT 0x10
#define VK_ESCAPE 0x1B
#define VK_PRIOR 0x21
#define VK_NEXT 0x22
#define VK_LEFT 0x25
#define VK_UP 0x26
#define VK_RIGHT 0x27
#define VK_DOWN 0x28
#define VK_F5 0x74

struct SYSTEMTIME { WORD wYear, wMonth, wDayOfWeek, wDay, wHour, wMinute, wSecond, wMilliseconds; };
struct RECT { int left, top, right, bottom; };
struct MODULEINFO { void* lpBaseOfDll; DWORD SizeOfImage; void* EntryPoint; };
struct MEMORY_BASIC_INFORMATION { void *BaseAddress, *AllocationBase; SIZE_T RegionSize; DWORD State, Protect; };
struct SRWLOCK { int unused; };  // only for VISE Menu's callbacks, and there is no such menu here
#define SRWLOCK_INIT {0}
inline void AcquireSRWLockExclusive(SRWLOCK*) {}
inline void ReleaseSRWLockExclusive(SRWLOCK*) {}

// A text as either kind of Windows string, or as a path on Linux, where fs::path::c_str() is char.
struct WinText {
    std::string s;
    WinText(std::nullptr_t) {}
    WinText(const char* t) : s(t ? t : "") {}
    WinText(const wchar_t* t);
};
std::wstring wide(const std::string& s);

// The list of message cards that Windows mods share. No such mods here, so this mod keeps its own list.
inline HANDLE CreateFileMappingW(HANDLE, void*, DWORD, DWORD, DWORD, LPCWSTR) { return nullptr; }
inline void* MapViewOfFile(HANDLE, DWORD, DWORD, DWORD, SIZE_T) { return nullptr; }
inline LONG64 InterlockedCompareExchange64(volatile LONG64* at, LONG64 now, LONG64 old) { return __sync_val_compare_and_swap(at, old, now); }

DWORD GetCurrentProcessId();
ULONGLONG GetTickCount64();
void GetLocalTime(SYSTEMTIME* t);
FILE* _wfopen(const WinText& path, const WinText& mode);
int _wcsicmp(const WinText& a, const WinText& b);
#define _stricmp strcasecmp
#define _strtoui64 strtoull
#define _strtoi64 strtoll

BOOL CreateDirectoryW(const WinText& path, void*);
BOOL MoveFileExW(const WinText& from, const WinText& to, DWORD);

// The .ini of the mod: [section], key=value. Nothing else writes to it while the game runs.
DWORD GetPrivateProfileStringA(const char* section, const char* key, const char* missing, char* out, DWORD size, const char* file);
DWORD GetPrivateProfileStringW(const WinText& section, const WinText& key, const WinText& missing, wchar_t* out, DWORD size, const WinText& file);
int GetPrivateProfileIntA(const char* section, const char* key, int missing, const char* file);
int GetPrivateProfileIntW(const WinText& section, const WinText& key, int missing, const WinText& file);
BOOL WritePrivateProfileStringA(const char* section, const char* key, const char* value, const char* file);
BOOL WritePrivateProfileStringW(const WinText& section, const WinText& key, const WinText& value, const WinText& file);

// The game's memory, through PengVIn's guarded access.
inline HANDLE GetCurrentProcess() { return reinterpret_cast<HANDLE>(~uintptr_t{0}); }
BOOL ReadProcessMemory(HANDLE, const void* at, void* out, SIZE_T n, SIZE_T* got);
BOOL WriteProcessMemory(HANDLE, void* at, const void* in, SIZE_T n, SIZE_T* put);
SIZE_T VirtualQuery(const void* at, MEMORY_BASIC_INFORMATION* mi, SIZE_T);
BOOL K32GetModuleInformation(HANDLE, HMODULE, MODULEINFO* m, DWORD);

// "ViceHook.dll" is ../host.cpp; every other module is not there.
HMODULE GetModuleHandleW(const WinText& name);
void* GetProcAddress(HMODULE, const char* name);
DWORD GetModuleFileNameW(HMODULE, wchar_t* out, DWORD size);

// The window: only its shape counts. One key as the character of a US keyboard: names have ASCII only.
inline HWND GetForegroundWindow() { return nullptr; }
BOOL GetClientRect(HWND, RECT* r);
int ToUnicode(DWORD vk, DWORD scan, const BYTE* down, wchar_t* out, int size, DWORD flags);

// The thread of "Update scene names", which the mod waits for before it unloads.
BOOL GetModuleHandleExW(DWORD, LPCWSTR, HMODULE* out);
HANDLE CreateThread(void*, SIZE_T, DWORD (*run)(void*), void* arg, DWORD, DWORD*);
inline BOOL CloseHandle(HANDLE) { return TRUE; }
inline BOOL FreeLibrary(HMODULE) { return TRUE; }
#define FreeLibraryAndExitThread(module, code) return code  // the last call of the thread

void* ShellExecuteW(HWND, LPCWSTR verb, LPCWSTR url, LPCWSTR, LPCWSTR, int);
