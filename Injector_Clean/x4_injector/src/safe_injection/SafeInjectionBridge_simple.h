#pragma once

#include <string>
#include <memory>

// Forward declaration to avoid complex includes
namespace x4::ipc {
    class PipeClient;
}

namespace SafeInjection {
    
    class SafeInjectionBridge {
    private:
        std::unique_ptr<x4::ipc::PipeClient> pipe_client_;
        bool connected_;
        std::string last_error_;
        std::string last_result_;
        
    public:
        SafeInjectionBridge();
        ~SafeInjectionBridge();
        
        // Core functionality
        bool Initialize();
        void Shutdown();
        bool IsConnected() const { return connected_; }
        
        // Safe injection phases (simplified)
        bool StartPhase1();
        bool StartPhase2();
        bool StartPhase3();
        bool StartFullController();
        
        // Emergency control
        void EmergencyStop();
        
        // Status reporting
        std::string GetConnectionStatus() const;
        std::string GetCurrentPhase() const;
        double GetProgressPercent() const;
        std::string GetLastError() const { return last_error_; }
        std::string GetLastResult() const { return last_result_; }
        double GetSessionTime() const;
        
    private:
        bool SendCommand(const std::string& command);
        void UpdateStatus(const std::string& status);
    };
}