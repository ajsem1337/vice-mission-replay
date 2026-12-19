// What upstream's self-check (MR_SELFTEST) links beside win32.cpp: there is no game.
#include <windows.h>
#include "host.h"
BOOL ReadProcessMemory(HANDLE, const void*, void*, SIZE_T, SIZE_T*) { return FALSE; }
bool mrhost::readWeb(const std::string&, size_t, std::string&) { return false; }
