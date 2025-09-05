#pragma once
#include <string>

namespace SafeInjection {
    class SafeInjectionBridge {
    public:
        SafeInjectionBridge();
        ~SafeInjectionBridge();
        
        bool Initialize();
        void Shutdown();
        bool StartPhase1();
        bool StartPhase2();
        bool StartPhase3();
        bool StartFullController();
        void EmergencyStop();
        std::string GetConnectionStatus() const;
        std::string GetCurrentPhase() const;
        double GetProgressPercent() const;
        double GetSessionTime() const;
    };
}