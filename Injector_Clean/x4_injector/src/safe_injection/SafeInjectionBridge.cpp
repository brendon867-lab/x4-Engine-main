#include "SafeInjectionBridge.h"
#include "../ipc/pipe_client.h"
#include <iostream>
#include <fstream>
#include <filesystem>
#include <chrono>

namespace SafeInjection {

SafeInjectionBridge::SafeInjectionBridge() 
    : m_pipeClient(nullptr)
    , m_currentPhase("not_started")
    , m_isRunning(false)
    , m_sessionStartTime(0.0)
{
}

SafeInjectionBridge::~SafeInjectionBridge() {
    Shutdown();
}

bool SafeInjectionBridge::Initialize() {
    std::cout << "[SafeInjectionBridge] Initializing..." << std::endl;
    
    try {
        m_pipeClient = std::make_unique<PipeClient>();
        
        if (ConnectToAIEngine()) {
            std::cout << "[SafeInjectionBridge] Successfully connected to AI Engine" << std::endl;
            m_sessionStartTime = std::chrono::duration_cast<std::chrono::milliseconds>(
                std::chrono::steady_clock::now().time_since_epoch()).count() / 1000.0;
            return true;
        } else {
            m_lastError = "Failed to connect to AI Engine";
            std::cout << "[SafeInjectionBridge] " << m_lastError << std::endl;
            return false;
        }
    } catch (const std::exception& e) {
        m_lastError = std::string("Initialization error: ") + e.what();
        std::cout << "[SafeInjectionBridge] " << m_lastError << std::endl;
        return false;
    }
}

void SafeInjectionBridge::Shutdown() {
    if (m_isRunning) {
        EmergencyStop();
    }
    
    if (m_pipeClient) {
        m_pipeClient.reset();
    }
    
    m_currentPhase = "shutdown";
    std::cout << "[SafeInjectionBridge] Shutdown complete" << std::endl;
}

bool SafeInjectionBridge::IsConnected() const {
    return m_pipeClient && m_pipeClient->IsConnected();
}

bool SafeInjectionBridge::StartPhase1() {
    if (!IsConnected()) {
        m_lastError = "Not connected to AI Engine";
        return false;
    }
    
    std::cout << "[SafeInjectionBridge] Starting Phase 1 - Basic Validation" << std::endl;
    m_currentPhase = "phase1_running";
    
    std::string result = ExecuteLuaFile("safe_injection/SafeInjector_Phase1.lua");
    if (!result.empty() && result.find("error") == std::string::npos) {
        m_currentPhase = "phase1_complete";
        std::cout << "[SafeInjectionBridge] Phase 1 completed successfully" << std::endl;
        return true;
    } else {
        m_lastError = "Phase 1 failed: " + result;
        m_currentPhase = "phase1_failed";
        return false;
    }
}

bool SafeInjectionBridge::StartPhase2() {
    if (m_currentPhase != "phase1_complete") {
        m_lastError = "Phase 1 must complete successfully before Phase 2";
        return false;
    }
    
    std::cout << "[SafeInjectionBridge] Starting Phase 2 - Structured Extraction" << std::endl;
    m_currentPhase = "phase2_running";
    
    std::string result = ExecuteLuaFile("safe_injection/SafeInjector_Phase2.lua");
    if (!result.empty() && result.find("error") == std::string::npos) {
        m_currentPhase = "phase2_complete";
        std::cout << "[SafeInjectionBridge] Phase 2 completed successfully" << std::endl;
        return true;
    } else {
        m_lastError = "Phase 2 failed: " + result;
        m_currentPhase = "phase2_failed";
        return false;
    }
}

bool SafeInjectionBridge::StartPhase3() {
    if (m_currentPhase != "phase2_complete") {
        m_lastError = "Phase 2 must complete successfully before Phase 3";
        return false;
    }
    
    std::cout << "[SafeInjectionBridge] Starting Phase 3 - Bulk Extraction" << std::endl;
    m_currentPhase = "phase3_running";
    
    std::string result = ExecuteLuaFile("safe_injection/SafeInjector_Phase3.lua");
    if (!result.empty() && result.find("error") == std::string::npos) {
        m_currentPhase = "phase3_complete";
        std::cout << "[SafeInjectionBridge] Phase 3 completed successfully" << std::endl;
        return true;
    } else {
        m_lastError = "Phase 3 failed: " + result;
        m_currentPhase = "phase3_failed";
        return false;
    }
}

bool SafeInjectionBridge::StartFullController() {
    if (!IsConnected()) {
        m_lastError = "Not connected to AI Engine";
        return false;
    }
    
    std::cout << "[SafeInjectionBridge] Starting Full Safe Injection Controller" << std::endl;
    m_currentPhase = "controller_running";
    m_isRunning = true;
    
    std::string result = ExecuteLuaFile("safe_injection/SafeInjectionController.lua");
    if (!result.empty() && result.find("error") == std::string::npos) {
        std::cout << "[SafeInjectionBridge] Safe Injection Controller started" << std::endl;
        return true;
    } else {
        m_lastError = "Controller failed to start: " + result;
        m_currentPhase = "controller_failed";
        m_isRunning = false;
        return false;
    }
}

void SafeInjectionBridge::EmergencyStop() {
    std::cout << "[SafeInjectionBridge] EMERGENCY STOP ACTIVATED" << std::endl;
    
    if (IsConnected()) {
        // Send emergency stop command
        SendLuaCommand("if SafeInjectionController then SafeInjectionController:emergencyStop() end");
    }
    
    m_isRunning = false;
    m_currentPhase = "emergency_stopped";
    m_lastError = "Emergency stop activated";
}

std::string SafeInjectionBridge::GetCurrentPhase() const {
    return m_currentPhase;
}

std::string SafeInjectionBridge::GetConnectionStatus() const {
    if (!m_pipeClient) return "No client";
    if (IsConnected()) return "Connected";
    return "Disconnected";
}

double SafeInjectionBridge::GetProgressPercent() const {
    if (m_currentPhase == "not_started") return 0.0;
    if (m_currentPhase == "phase1_complete") return 33.3;
    if (m_currentPhase == "phase2_complete") return 66.6;
    if (m_currentPhase == "phase3_complete") return 100.0;
    if (m_currentPhase.find("running") != std::string::npos) {
        if (m_currentPhase.find("phase1") != std::string::npos) return 16.6;
        if (m_currentPhase.find("phase2") != std::string::npos) return 50.0;
        if (m_currentPhase.find("phase3") != std::string::npos) return 83.3;
    }
    return 0.0;
}

std::string SafeInjectionBridge::GetLastError() const {
    return m_lastError;
}

bool SafeInjectionBridge::SendLuaCommand(const std::string& command) {
    if (!IsConnected()) {
        m_lastError = "Not connected";
        return false;
    }
    
    try {
        bool success = m_pipeClient->SendMessage(command);
        if (success) {
            m_lastResult = m_pipeClient->ReceiveMessage();
        }
        return success;
    } catch (const std::exception& e) {
        m_lastError = std::string("Send command error: ") + e.what();
        return false;
    }
}

std::string SafeInjectionBridge::GetLastResult() const {
    return m_lastResult;
}

size_t SafeInjectionBridge::GetMemoryUsage() const {
    // TODO: Implement actual memory monitoring
    return 0;
}

double SafeInjectionBridge::GetCPUUsage() const {
    // TODO: Implement actual CPU monitoring
    return 0.0;
}

double SafeInjectionBridge::GetSessionTime() const {
    if (m_sessionStartTime == 0.0) return 0.0;
    
    double currentTime = std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::steady_clock::now().time_since_epoch()).count() / 1000.0;
    return currentTime - m_sessionStartTime;
}

bool SafeInjectionBridge::ConnectToAIEngine() {
    if (!m_pipeClient) return false;
    
    try {
        // Try to connect to the AI engine pipe
        bool connected = m_pipeClient->Connect();
        if (connected) {
            // Send handshake
            return m_pipeClient->SendMessage("HANDSHAKE");
        }
        return false;
    } catch (const std::exception& e) {
        m_lastError = std::string("Connection error: ") + e.what();
        return false;
    }
}

void SafeInjectionBridge::UpdateStatus() {
    // Update connection status and handle disconnections
    if (m_pipeClient && !m_pipeClient->IsConnected() && m_isRunning) {
        std::cout << "[SafeInjectionBridge] Connection lost, attempting reconnect..." << std::endl;
        ConnectToAIEngine();
    }
}

std::string SafeInjectionBridge::ExecuteLuaFile(const std::string& filename) {
    // Load Lua file content and send it as a command
    std::filesystem::path luaPath = std::filesystem::current_path() / "src" / filename;
    
    if (!std::filesystem::exists(luaPath)) {
        return "error: Lua file not found: " + luaPath.string();
    }
    
    std::ifstream file(luaPath);
    if (!file.is_open()) {
        return "error: Failed to open Lua file: " + luaPath.string();
    }
    
    std::string content((std::istreambuf_iterator<char>(file)),
                        std::istreambuf_iterator<char>());
    file.close();
    
    // Send the Lua code for execution
    if (SendLuaCommand(content)) {
        return GetLastResult();
    } else {
        return "error: Failed to send Lua command";
    }
}

} // namespace SafeInjection