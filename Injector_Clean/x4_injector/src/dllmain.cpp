#include <windows.h>
#include <thread>
#include <chrono>
#include "pipe_client.h"
#include "logging.h"
#include <nlohmann/json.hpp>
#include <fstream>
#include <string>
#include <ctime>

using namespace x4::ipc;

static void worker() {
    unsigned attempt = 0;
    unsigned sleepMs = 100;
    while (true) {
        PipeClient client;
        injector_log("Injector: attempting to connect to mod/engine pipes");
        if (!client.connectWithRetry(0, 100)) {
            injector_log("Injector: initial connect failed, backing off");
            std::this_thread::sleep_for(std::chrono::milliseconds(sleepMs));
            if (sleepMs < 2000) sleepMs *= 2;
            ++attempt;
            continue;
        }

        if (!client.handshake()) {
            injector_log("Injector: handshake failed, closing and retrying");
            client.close();
            std::this_thread::sleep_for(std::chrono::milliseconds(500));
            continue;
        }

        injector_log("Injector: connected and handshake succeeded — entering read loop");
        // Read-only loop: log incoming command messages from the mod/engine
        while (true) {
            std::string msg;
            bool ok = client.readResponse(msg, 1000);
            if (!ok) {
                injector_log("Injector: read failed or timed out — reconnecting");
                break;
            }
            try {
                auto j = nlohmann::json::parse(msg);
                std::string t = j.value("type", "<none>");
                injector_log(std::string("Injector: received message type: ") + t);
            } catch (const std::exception &e) {
                injector_log(std::string("Injector: received non-JSON message: ") + msg);
            }
        }

        client.close();
        std::this_thread::sleep_for(std::chrono::milliseconds(200));
    }
}

// Optional exported function to trigger the probe manually (for rundll32 testing)
extern "C" __declspec(dllexport) void RunProbe() {
    // Queue work to avoid creating threads in contexts that may be unsafe
    auto wrapper = [](LPVOID) -> DWORD { worker(); return 0; };
    QueueUserWorkItem((LPTHREAD_START_ROUTINE)wrapper, nullptr, 0);
}

BOOL APIENTRY DllMain(HMODULE hModule, DWORD ul_reason_for_call, LPVOID) {
    if (ul_reason_for_call == DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls(hModule);
        // Schedule worker on the system threadpool to avoid loader-lock issues
        auto wrapper = [](LPVOID) -> DWORD { worker(); return 0; };
        QueueUserWorkItem((LPTHREAD_START_ROUTINE)wrapper, nullptr, 0);

        // Also schedule a very small async startup log so we can detect whether
        // the injector DLL was actually loaded into the game process even if
        // enumerating modules from outside fails due to permissions/arch.
        auto logWrapper = [hModule](LPVOID) -> DWORD {
            wchar_t modPath[MAX_PATH] = {0};
            if (GetModuleFileNameW(hModule, modPath, ARRAYSIZE(modPath)) > 0) {
                std::wstring p(modPath);
                auto pos = p.find_last_of(L"\\/");
                std::wstring dir = (pos != std::wstring::npos) ? p.substr(0, pos + 1) : L"";
                std::wstring logFile = dir + L"x4_injector_startup.log";
                // Convert to UTF-8 narrow for ofstream
                int required = WideCharToMultiByte(CP_UTF8, 0, logFile.c_str(), -1, nullptr, 0, nullptr, nullptr);
                if (required > 0) {
                    std::string utf8path(required, '\0');
                    WideCharToMultiByte(CP_UTF8, 0, logFile.c_str(), -1, &utf8path[0], required, nullptr, nullptr);
                    // remove trailing null
                    if (!utf8path.empty() && utf8path.back() == '\0') utf8path.pop_back();
                    try {
                        std::ofstream ofs(utf8path, std::ios::app);
                        if (ofs) {
                            auto now = std::time(nullptr);
                            ofs << "x4_injector loaded at: " << std::asctime(std::localtime(&now));
                            ofs.close();
                        }
                    } catch(...) {}
                }
            }
            return 0;
        };
        QueueUserWorkItem((LPTHREAD_START_ROUTINE) +[](LPVOID param) -> DWORD { return ((decltype(logWrapper)*)param)->operator()(nullptr); }, &logWrapper, WT_EXECUTEDEFAULT);
    }
    return TRUE;
}
