#pragma once

#include <string>
#include <vector>
#include <memory>
#include <chrono>
#include <unordered_map>

// Forward declarations
struct lua_State;

namespace X4AI {
    
    /**
     * @brief Core AI Engine for X4 Foundations
     * 
     * This engine runs directly inside the game process and provides:
     * - Real-time game state analysis
     * - Strategic decision making
     * - Command generation and execution
     * - Performance optimization
     */
    class AIEngine {
    public:
        AIEngine();
        ~AIEngine();
        
        // Core engine functions
        void Initialize();
        void Tick();
        void Shutdown();
        
        // Game data processing
        void ProcessLuaData(const std::string& data);
        void UpdateGameState();
        void AnalyzeStrategicData();
        
        // Command generation
        void GenerateCommands();
        void ExecuteCommands();
        
        // Configuration
        void SetTickRate(float ticksPerSecond);
        void EnableFeature(const std::string& feature, bool enabled);
        
        // Status
        bool IsInitialized() const { return m_initialized; }
        bool IsRunning() const { return m_running; }
        float GetPerformanceMetrics() const { return m_performanceMetrics; }
        
    private:
        // Engine state
        bool m_initialized;
        bool m_running;
        float m_tickRate;
        float m_lastTickTime;
        float m_performanceMetrics;
        
        // Game state data
        struct GameState {
            std::unordered_map<std::string, std::string> playerData;
            std::unordered_map<std::string, std::string> factionData;
            std::unordered_map<std::string, std::string> economicData;
            std::chrono::steady_clock::time_point lastUpdate;
        } m_gameState;
        
        // AI components
        class StrategicAnalyzer* m_strategicAnalyzer;
        class CommandGenerator* m_commandGenerator;
        class DataProcessor* m_dataProcessor;
        
        // Internal functions
        void InitializeComponents();
        void ProcessTick();
        void UpdatePerformanceMetrics();
        void LogEngineEvent(const std::string& event);
    };
    
    // Global instance
    extern std::unique_ptr<AIEngine> g_aiEngine;
    
    // Lua integration functions
    namespace LuaIntegration {
        int InitializeAIEngine(lua_State* L);
        int TickAIEngine(lua_State* L);
        int GetAIStatus(lua_State* L);
        int SetAIConfig(lua_State* L);
        int ProcessGameData(lua_State* L);
    }
    
} // namespace X4AI
