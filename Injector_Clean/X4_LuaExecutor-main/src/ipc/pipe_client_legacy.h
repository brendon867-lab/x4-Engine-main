#pragma once
#include <string>
#include <windows.h>
#include "ipc_constants.h"

namespace x4::ipc {

class PipeClient {
public:
    bool connect(unsigned maxAttempts = 50, unsigned sleepMs = 100);
    bool connectWithRetry(unsigned maxAttempts = 0, unsigned initialSleepMs = 100);
    bool sendRequest(const std::string& json);
    bool sendRequestSafe(const std::string& json);
    bool readResponse(std::string& out, unsigned timeoutMs = 5000);
    bool handshake();
    void close();

private:
    HANDLE hTelemetry = INVALID_HANDLE_VALUE; // write to server
    HANDLE hCommands  = INVALID_HANDLE_VALUE; // read from server
    bool writeMessage(HANDLE hPipe, const std::string &json);
    bool readMessage(HANDLE hPipe, std::string &out, unsigned timeoutMs);
};

void run_handshake();

}
