#pragma once

#include <string>
#include <memory>
#include <functional>
#include <vector>
#include <unordered_map>
#include <chrono>

// Forward declarations
struct lua_State;

namespace X4AI {
    
    /**
     * @brief Core AI Engine - Direct Integration Version
     * 
     * This replaces your named pipe server with direct integration
     * while maintaining your existing engine architecture
     */
    class AIEngineCore {
    public:
        AIEngineCore();
        ~AIEngineCore();
        
        // Core engine functions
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
        bool IsConnected() const { return m_connected; }
        
        // Callbacks (replaces named pipe callbacks)
        void SetDataReceivedCallback(std::function<void(const std::string&)> callback);
        void SetCommandExecutedCallback(std::function<void(bool)> callback);
        void SetConnectionCallback(std::function<void(bool)> callback);
        
        // Script execution (replaces named pipe script sending)
        bool ExecuteScript(const std::string& script);
        void OnScriptResult(const std::string& result);
        
        // Engine state management
        void UpdateGameState(const std::string& data);
        void GenerateStrategicCommands();
        void ExecuteStrategicCommands();
        
    private:
        // Engine state
        bool m_initialized;
        bool m_running;
        bool m_connected;
        float m_tickRate;
        float m_lastTickTime;
        
        // Callbacks (replaces named pipe callbacks)
        std::function<void(const std::string&)> m_dataReceivedCallback;
        std::function<void(bool)> m_commandExecutedCallback;
        std::function<void(bool)> m_connectionCallback;
        
        // Game state data (your existing engine's data structures)
        struct GameState {
            std::unordered_map<std::string, std::string> playerData;
            std::unordered_map<std::string, std::string> factionData;
            std::unordered_map<std::string, std::string> economicData;
            std::vector<std::string> pendingCommands;
            std::chrono::steady_clock::time_point lastUpdate;
        } m_gameState;
        
        // AI engine components (your existing logic)
        struct StrategicAnalyzer;
        struct CommandGenerator;
        struct DataProcessor;
        
        // Pointers to engine components
        StrategicAnalyzer* m_strategicAnalyzer;
        CommandGenerator* m_commandGenerator;
        DataProcessor* m_dataProcessor;
        
        // Internal functions
        void InitializeEngine();
        void ProcessTick();
        void LogEvent(const std::string& event);
        void ProcessStrategicData();
        void GenerateCommands();
        void ExecuteCommands();
        
        // Connection management (simulated for compatibility)
        void SimulateConnection();
        void SimulateDisconnection();
    };
    
    // Global instance
    extern std::unique_ptr<AIEngineCore> g_aiEngine;
    
    // Lua integration functions
    namespace LuaIntegration {
        int InitializeAIEngine(lua_State* L);
        int TickAIEngine(lua_State* L);
        int GetAIStatus(lua_State* L);
        int SetAIConfig(lua_State* L);
        int ProcessGameData(lua_State* L);
        int SendAICommand(lua_State* L);
        int ExecuteAIScript(lua_State* L);
        int GetAIEngineState(lua_State* L);
    }
    
} // namespace X4AI
