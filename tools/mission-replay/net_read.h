// Reads one small text file from the internet. Nothing about the player is in the request.
#pragma once
#include <windows.h>
#include <winhttp.h>
#include <string>
#pragma comment(lib, "winhttp.lib")

struct NetHandle {
    HINTERNET h;
    ~NetHandle() { if (h) WinHttpCloseHandle(h); }
    operator HINTERNET() const { return h; }
};
// https://HOST/PATH into TEXT. False: no connection, another answer than 200, or more than MAX bytes. It can take some seconds.
[[maybe_unused]] static bool readWeb(const wchar_t* host, const wchar_t* path, size_t max, std::string& text) {
    text.clear();
    const NetHandle session{WinHttpOpen(L"MissionReplay", WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY, nullptr, nullptr, 0)};
    if (!session || !WinHttpSetTimeouts(session, 5000, 5000, 5000, 5000)) return false;
    const NetHandle connection{WinHttpConnect(session, host, INTERNET_DEFAULT_HTTPS_PORT, 0)};
    if (!connection) return false;
    const NetHandle request{WinHttpOpenRequest(connection, L"GET", path, nullptr, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, WINHTTP_FLAG_SECURE)};
    DWORD code = 0, size = sizeof(code);
    if (!request || !WinHttpSendRequest(request, WINHTTP_NO_ADDITIONAL_HEADERS, 0, WINHTTP_NO_REQUEST_DATA, 0, 0, 0) || !WinHttpReceiveResponse(request, nullptr) ||
        !WinHttpQueryHeaders(request, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, WINHTTP_HEADER_NAME_BY_INDEX, &code, &size, WINHTTP_NO_HEADER_INDEX) || code != 200)
        return false;
    char part[4096];
    for (DWORD got = 0;;) {
        if (!WinHttpReadData(request, part, sizeof(part), &got)) return false;
        if (!got) return true;
        text.append(part, got);
        if (text.size() > max) return false;
    }
}
