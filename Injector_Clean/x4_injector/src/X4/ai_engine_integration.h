#pragma once

#include <string>
#include <memory>
#include <functional>

// Forward declarations
struct lua_State;

namespace X4AI {
    
    /**
     * @brief Integration layer for your existing AI engine
     * 
     * This converts your external named pipe architecture to direct
     * integration within the LuaExecutor DLL
     */
    class AIEngineIntegration {
    public:
        AIEngineIntegration();
        ~AIEngineIntegration();
        
        // Core functions
        void Initialize();
        void Tick();
        void Shutdown();
        
        // Data processing (replaces named pipe communication)
        void ProcessGameData(const std::string& data);
        void SendCommandToGame(const std::string& command);
        
        // Configuration
        void SetTickRate(float ticksPerSecond);
        void EnableFeature(const std::string& feature, bool enabled);
        
        // Status
        bool IsInitialized() const { return m_initialized; }
        bool IsRunning() const { return m_running; }
        
        // Callbacks (replaces named pipe callbacks)
        void SetDataReceivedCallback(std::function<void(const std::string&)> callback);
        void SetCommandExecutedCallback(std::function<void(bool)> callback);
        
    private:
        // Engine state
        bool m_initialized;
        bool m_running;
        float m_tickRate;
        float m_lastTickTime;
        
        // Callbacks (replaces named pipe callbacks)
        std::function<void(const std::string&)> m_dataReceivedCallback;
        std::function<void(bool)> m_commandExecutedCallback;
        
        // Your existing engine components can go here
        // class YourExistingEngine* m_engine;
        
        // Internal functions
        void InitializeEngine();
        void ProcessTick();
        void LogEvent(const std::string& event);
    };
    
    // Global instance
    extern std::unique_ptr<AIEngineIntegration> g_aiIntegration;
    
    // Lua integration functions
    namespace LuaIntegration {
        int InitializeAIEngine(lua_State* L);
        int TickAIEngine(lua_State* L);
        int GetAIStatus(lua_State* L);
        int SetAIConfig(lua_State* L);
        int ProcessGameData(lua_State* L);
        int SendAICommand(lua_State* L);
    }
    
} // namespace X4AI
