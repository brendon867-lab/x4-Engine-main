#include "../include/config.h"
#include <Windows.h>
#include <mutex>

namespace injector::config {

static Settings s;
static std::once_flag initFlag;

static std::wstring widen(const std::string &s) {
    if (s.empty()) return std::wstring();
    int needed = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), (int)s.size(), nullptr, 0);
    std::wstring out(needed, 0);
    MultiByteToWideChar(CP_UTF8, 0, s.c_str(), (int)s.size(), &out[0], needed);
    return out;
}

static std::string trim(const std::string &in) {
    size_t a = in.find_first_not_of(" \t\r\n");
    if (a == std::string::npos) return std::string();
    size_t b = in.find_last_not_of(" \t\r\n");
    return in.substr(a, b - a + 1);
}

const Settings& load() {
    std::call_once(initFlag, [](){
        wchar_t buf[MAX_PATH];
        // look next to DLL for Injector.ini
        if (GetModuleFileNameW(nullptr, buf, MAX_PATH) > 0) {
            std::wstring path(buf);
            auto pos = path.find_last_of(L"\\/");
            if (pos != std::wstring::npos) path = path.substr(0, pos + 1) + L"Injector.ini";
            else path = L"Injector.ini";
            s.injector_ini_path = path;
        }

        // read simple keys
        wchar_t vbuf[256];
        if (GetPrivateProfileStringW(L"Injector", L"ProbeEnabled", L"1", vbuf, (DWORD)std::size(vbuf), s.injector_ini_path.c_str())) {
            s.probe_enabled = (vbuf[0] != L'0');
        }
        if (GetPrivateProfileStringW(L"Injector", L"AllowWrites", L"0", vbuf, (DWORD)std::size(vbuf), s.injector_ini_path.c_str())) {
            s.allow_writes = (vbuf[0] != L'0');
        }
        if (GetPrivateProfileStringW(L"Injector", L"VerboseJson", L"0", vbuf, (DWORD)std::size(vbuf), s.injector_ini_path.c_str())) {
            s.verbose_json = (vbuf[0] != L'0');
        }
    });
    return s;
}

} // namespace injector::config
