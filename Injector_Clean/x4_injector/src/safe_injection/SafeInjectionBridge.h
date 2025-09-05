#pragma once
#include <string>
#include <memory>

// Forward declarations
class PipeClient;

namespace SafeInjection {
    
class SafeInjectionBridge {
public:
    SafeInjectionBridge();
    ~SafeInjectionBridge();
    
    // Core functionality
    bool Initialize();
    void Shutdown();
    bool IsConnected() const;
    
    // Safe injection controls
    bool StartPhase1();
    bool StartPhase2();
    bool StartPhase3();
    bool StartFullController();
    void EmergencyStop();
    
    // Status and monitoring
    std::string GetCurrentPhase() const;
    std::string GetConnectionStatus() const;
    double GetProgressPercent() const;
    std::string GetLastError() const;
    
    // IPC communication
    bool SendLuaCommand(const std::string& command);
    std::string GetLastResult() const;
    
    // Performance monitoring
    size_t GetMemoryUsage() const;
    double GetCPUUsage() const;
    double GetSessionTime() const;
    
private:
    std::unique_ptr<PipeClient> m_pipeClient;
    std::string m_currentPhase;
    std::string m_lastError;
    std::string m_lastResult;
    bool m_isRunning;
    double m_sessionStartTime;
    
    // Internal methods
    bool ConnectToAIEngine();
    void UpdateStatus();
    std::string ExecuteLuaFile(const std::string& filename);
};

} // namespace SafeInjection