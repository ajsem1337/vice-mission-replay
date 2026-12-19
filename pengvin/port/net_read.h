// In place of upstream's WinHTTP: PengVIn cuts the title off from the network, and starts curl for a mod that asks.
#pragma once
#include <windows.h>
#include "host.h"
[[maybe_unused]] static bool readWeb(const wchar_t* host, const wchar_t* path, size_t max, std::string& text) {
    return mrhost::readWeb("https://" + WinText(host).s + WinText(path).s, max, text);
}
