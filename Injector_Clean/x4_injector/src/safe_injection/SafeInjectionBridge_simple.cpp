#include "SafeInjectionBridge_simple.h"
#include "../ipc/pipe_client.h"
#include <nlohmann/json.hpp>
#include <chrono>

namespace SafeInjection {
    
    SafeInjectionBridge::SafeInjectionBridge() 
        : connected_(false), last_error_("Not initialized") {
        pipe_client_ = std::make_unique<x4::ipc::PipeClient>();
    }
    
    SafeInjectionBridge::~SafeInjectionBridge() {
        Shutdown();
    }
    
    bool SafeInjectionBridge::Initialize() {
        try {
            connected_ = pipe_client_->connect(10, 500); // 10 attempts, 500ms each
            if (connected_) {
                last_error_ = "";
                UpdateStatus("Connected to AI engine");
                return true;
            } else {
                last_error_ = "Failed to connect to AI engine";
                return false;
            }
        } catch (const std::exception& e) {
            last_error_ = "Exception during initialization: " + std::string(e.what());
            return false;
        }
    }
    
    void SafeInjectionBridge::Shutdown() {
        if (pipe_client_) {
            // PipeClient destructor will handle cleanup
            connected_ = false;
            UpdateStatus("Disconnected");
        }
    }
    
    bool SafeInjectionBridge::StartPhase1() {
        if (!connected_) {
            last_error_ = "Not connected to AI engine";
            return false;
        }
        
        return SendCommand("start_phase1");
    }
    
    bool SafeInjectionBridge::StartPhase2() {
        if (!connected_) {
            last_error_ = "Not connected to AI engine";
            return false;
        }
        
        return SendCommand("start_phase2");
    }
    
    bool SafeInjectionBridge::StartPhase3() {
        if (!connected_) {
            last_error_ = "Not connected to AI engine";
            return false;
        }
        
        return SendCommand("start_phase3");
    }
    
    bool SafeInjectionBridge::StartFullController() {
        if (!connected_) {
            last_error_ = "Not connected to AI engine";
            return false;
        }
        
        return SendCommand("start_full_controller");
    }
    
    void SafeInjectionBridge::EmergencyStop() {
        if (connected_) {
            SendCommand("emergency_stop");
        }
        UpdateStatus("Emergency stop triggered");
    }
    
    std::string SafeInjectionBridge::GetConnectionStatus() const {
        return connected_ ? "Connected" : "Disconnected";
    }
    
    std::string SafeInjectionBridge::GetCurrentPhase() const {
        return connected_ ? "Active" : "Inactive";
    }
    
    double SafeInjectionBridge::GetProgressPercent() const {
        return connected_ ? 50.0 : 0.0; // Simplified for now
    }
    
    double SafeInjectionBridge::GetSessionTime() const {
        static auto start_time = std::chrono::steady_clock::now();
        auto now = std::chrono::steady_clock::now();
        auto duration = std::chrono::duration_cast<std::chrono::seconds>(now - start_time);
        return static_cast<double>(duration.count());
    }
    
    bool SafeInjectionBridge::SendCommand(const std::string& command) {
        try {
            if (!connected_ || !pipe_client_) {
                last_error_ = "Not connected";
                return false;
            }
            // Send command via pipe as JSON {"command": <command>}
            nlohmann::json j;
            j["command"] = command;
            if (pipe_client_->send_json(j)) {
                last_result_ = "Command sent: " + command;
                last_error_ = "";
                return true;
            } else {
                last_error_ = "Failed to send command: " + command;
                return false;
            }
        } catch (const std::exception& e) {
            last_error_ = "Exception sending command: " + std::string(e.what());
            return false;
        }
    }
    
    void SafeInjectionBridge::UpdateStatus(const std::string& status) {
        last_result_ = status;
        // Could log to file or console here
    }
}