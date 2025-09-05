// AI Engine Core implementation
#include "ai_engine_core.h"
#include <iostream>
#include <sstream>
#include <algorithm>
#include <thread>
#include "lua.h" // use inline lua function pointer variables

namespace X4AI {
    
    // Global instance
    std::unique_ptr<AIEngineCore> g_aiEngine;
    
    // AIEngineCore implementation
    AIEngineCore::AIEngineCore() 
        : m_initialized(false)
        , m_running(false)
        , m_connected(false)
        , m_tickRate(10.0f) // 10 ticks per second default
        , m_lastTickTime(0.0f)
        , m_dataReceivedCallback(nullptr)
        , m_commandExecutedCallback(nullptr)
        , m_connectionCallback(nullptr)
        , m_strategicAnalyzer(nullptr)
        , m_commandGenerator(nullptr)
        , m_dataProcessor(nullptr)
    {
        std::cout << "[AI Engine Core] Constructor called" << std::endl;
    }
    
    AIEngineCore::~AIEngineCore() {
        Shutdown();
        std::cout << "[AI Engine Core] Destructor called" << std::endl;
    }
    
    void AIEngineCore::Initialize() {
        if (m_initialized) {
            std::cout << "[AI Engine Core] Already initialized" << std::endl;
            return;
        }
        
        std::cout << "[AI Engine Core] Initializing..." << std::endl;
        
        try {
            InitializeEngine();
            m_initialized = true;
            m_running = true;
            
            // Simulate connection (since we're now directly integrated)
            SimulateConnection();
            
            std::cout << "[AI Engine Core] Initialization successful" << std::endl;
            LogEvent("Engine initialized successfully");
            
        } catch (const std::exception& e) {
            std::cout << "[AI Engine Core] Initialization failed: " << e.what() << std::endl;
            m_initialized = false;
            m_running = false;
        }
    }
    
    void AIEngineCore::Tick() {
        if (!m_initialized || !m_running) {
            return;
        }
        
        auto currentTime = std::chrono::steady_clock::now();
        auto timeSinceLastTick = std::chrono::duration<float>(currentTime.time_since_epoch()).count() - m_lastTickTime;
        
        // Check if it's time for a tick
        if (timeSinceLastTick >= (1.0f / m_tickRate)) {
            ProcessTick();
            m_lastTickTime = std::chrono::duration<float>(currentTime.time_since_epoch()).count();
        }
    }
    
    void AIEngineCore::Shutdown() {
        if (!m_initialized) {
            return;
        }
        
        std::cout << "[AI Engine Core] Shutting down..." << std::endl;
        
        m_running = false;
        m_initialized = false;
        
        // Simulate disconnection
        SimulateDisconnection();
        
        // Clean up your existing engine components here
        // Deleting forward-declared implementation pointers; suppress MSVC C4150 warning
#ifdef _MSC_VER
#pragma warning(push)
#pragma warning(disable:4150)
#endif
        if (m_strategicAnalyzer) {
            delete m_strategicAnalyzer;
            m_strategicAnalyzer = nullptr;
        }

        if (m_commandGenerator) {
            delete m_commandGenerator;
            m_commandGenerator = nullptr;
        }

        if (m_dataProcessor) {
            delete m_dataProcessor;
            m_dataProcessor = nullptr;
        }
#ifdef _MSC_VER
#pragma warning(pop)
#endif
        
        std::cout << "[AI Engine Core] Shutdown complete" << std::endl;
        LogEvent("Engine shutdown complete");
    }
    
    void AIEngineCore::ProcessGameData(const std::string& data) {
        if (!m_initialized) {
            return;
        }
        
        try {
            std::cout << "[AI Engine Core] Processing game data: " << data.substr(0, 100) << "..." << std::endl;
            
            // Update game state with new data
            UpdateGameState(data);
            
            // Process strategic implications
            ProcessStrategicData();
            
            // Notify via callback if set
            if (m_dataReceivedCallback) {
                m_dataReceivedCallback(data);
            }
            
            LogEvent("Game data processed successfully");
            
        } catch (const std::exception& e) {
            std::cout << "[AI Engine Core] Error processing game data: " << e.what() << std::endl;
            LogEvent("Error processing game data: " + std::string(e.what()));
        }
    }
    
    void AIEngineCore::SendCommandToGame(const std::string& command) {
        if (!m_initialized) {
            return;
        }
        
        try {
            std::cout << "[AI Engine Core] Sending command to game: " << command.substr(0, 100) << "..." << std::endl;
            
            // Add command to pending commands
            m_gameState.pendingCommands.push_back(command);
            
            // This is where you'd send commands back to the game
            // Instead of using named pipes, execute Lua commands directly
            
            // Notify via callback if set
            if (m_commandExecutedCallback) {
                m_commandExecutedCallback(true);
            }
            
            LogEvent("Command sent to game successfully");
            
        } catch (const std::exception& e) {
            std::cout << "[AI Engine Core] Error sending command: " << e.what() << std::endl;
            
            if (m_commandExecutedCallback) {
                m_commandExecutedCallback(false);
            }
            
            LogEvent("Error sending command: " + std::string(e.what()));
        }
    }
    
    bool AIEngineCore::ExecuteScript(const std::string& script) {
        if (!m_initialized) {
            return false;
        }
        
        try {
            std::cout << "[AI Engine Core] Executing script: " << script.substr(0, 100) << "..." << std::endl;
            
            // This replaces your named pipe script sending
            // The script will be executed directly in the game's Lua state
            
            // For now, we'll just log it
            LogEvent("Script execution requested: " + script.substr(0, 50) + "...");
            
            return true;
            
        } catch (const std::exception& e) {
            std::cout << "[AI Engine Core] Error executing script: " << e.what() << std::endl;
            return false;
        }
    }
    
    void AIEngineCore::OnScriptResult(const std::string& result) {
        if (!m_initialized) {
            return;
        }
        
        std::cout << "[AI Engine Core] Script result received: " << result.substr(0, 100) << "..." << std::endl;
        
        // Process the script result
        ProcessGameData(result);
        
        LogEvent("Script result processed");
    }
    
    void AIEngineCore::UpdateGameState(const std::string& data) {
        // Update game state based on processed data
        m_gameState.lastUpdate = std::chrono::steady_clock::now();
        
        // Parse the data and update your game state model
        // This is where your existing engine's data processing logic would go
        
        // Example: Parse faction data
        if (data.find("faction_data:") != std::string::npos) {
            // Parse faction information
            m_gameState.factionData["last_update"] = data;
        }
        
        // Example: Parse economic data
        if (data.find("economic_data:") != std::string::npos) {
            // Parse economic information
            m_gameState.economicData["last_update"] = data;
        }
        
        std::cout << "[AI Engine Core] Game state updated at " 
                  << std::chrono::duration_cast<std::chrono::milliseconds>(
                      m_gameState.lastUpdate.time_since_epoch()).count() 
                  << "ms" << std::endl;
    }
    
    void AIEngineCore::GenerateStrategicCommands() {
        if (!m_strategicAnalyzer) {
            return;
        }
        
        std::cout << "[AI Engine Core] Generating strategic commands..." << std::endl;
        
        // This is where your strategic AI logic would go
        // Analyze faction relationships, economic conditions, threats, etc.
        // Generate commands based on analysis
        
        // Example: Generate commands based on game state
        if (!m_gameState.factionData.empty()) {
            // Generate faction-related commands
            std::string command = "strategic_command:faction_analysis_complete";
            m_gameState.pendingCommands.push_back(command);
        }
        
        if (!m_gameState.economicData.empty()) {
            // Generate economic commands
            std::string command = "strategic_command:economic_analysis_complete";
            m_gameState.pendingCommands.push_back(command);
        }
    }
    
    void AIEngineCore::ExecuteStrategicCommands() {
        if (!m_commandGenerator) {
            return;
        }
        
        std::cout << "[AI Engine Core] Executing strategic commands..." << std::endl;
        
        // Execute any pending strategic commands
        for (const auto& command : m_gameState.pendingCommands) {
            SendCommandToGame(command);
        }
        
        // Clear pending commands
        m_gameState.pendingCommands.clear();
    }
    
    void AIEngineCore::SetTickRate(float ticksPerSecond) {
        m_tickRate = std::clamp(ticksPerSecond, 0.1f, 100.0f);
        std::cout << "[AI Engine Core] Tick rate set to " << m_tickRate << " ticks/second" << std::endl;
    }
    
    void AIEngineCore::EnableFeature(const std::string& feature, bool enabled) {
        std::cout << "[AI Engine Core] Feature '" << feature << "' " 
                  << (enabled ? "enabled" : "disabled") << std::endl;
        
        // Implement feature toggles for your existing engine
        // if (m_engine) {
        //     m_engine->EnableFeature(feature, enabled);
        // }
    }
    
    void AIEngineCore::SetDataReceivedCallback(std::function<void(const std::string&)> callback) {
        m_dataReceivedCallback = callback;
        std::cout << "[AI Engine Core] Data received callback set" << std::endl;
    }
    
    void AIEngineCore::SetCommandExecutedCallback(std::function<void(bool)> callback) {
        m_commandExecutedCallback = callback;
        std::cout << "[AI Engine Core] Command executed callback set" << std::endl;
    }
    
    void AIEngineCore::SetConnectionCallback(std::function<void(bool)> callback) {
        m_connectionCallback = callback;
        std::cout << "[AI Engine Core] Connection callback set" << std::endl;
    }
    
    void AIEngineCore::InitializeEngine() {
        std::cout << "[AI Engine Core] Initializing engine components..." << std::endl;
        
        // Initialize your existing engine components here
        // This replaces the named pipe server initialization
        
        // Example:
        // m_strategicAnalyzer = new StrategicAnalyzer();
        // m_commandGenerator = new CommandGenerator();
        // m_dataProcessor = new DataProcessor();
        
        // Set up callbacks for your existing engine
        // m_strategicAnalyzer->SetDataCallback([this](const std::string& data) {
        //     ProcessGameData(data);
        // });
        
        std::cout << "[AI Engine Core] Engine components initialized" << std::endl;
    }
    
    void AIEngineCore::ProcessTick() {
        // Main tick processing
        // This is where your existing engine's tick logic would go
        
        // Example:
        // if (m_strategicAnalyzer) {
        //     m_strategicAnalyzer->Tick();
        // }
        
        // Process any pending data or commands
        ProcessStrategicData();
        GenerateStrategicCommands();
        ExecuteStrategicCommands();
    }
    
    void AIEngineCore::ProcessStrategicData() {
        if (!m_strategicAnalyzer) {
            return;
        }
        
        // Perform strategic analysis
        std::cout << "[AI Engine Core] Performing strategic analysis..." << std::endl;
        
        // This is where your strategic AI logic would go
        // Analyze faction relationships, economic conditions, threats, etc.
    }
    
    void AIEngineCore::GenerateCommands() {
        if (!m_commandGenerator) {
            return;
        }
        
        // Generate AI commands based on analysis
        std::cout << "[AI Engine Core] Generating commands..." << std::endl;
        
        // This is where you'd generate commands for ships, stations, etc.
    }
    
    void AIEngineCore::ExecuteCommands() {
        if (!m_commandGenerator) {
            return;
        }
        
        // Execute generated commands
        std::cout << "[AI Engine Core] Executing commands..." << std::endl;
        
        // This is where you'd send commands back to the game
    }
    
    void AIEngineCore::SimulateConnection() {
        m_connected = true;
        std::cout << "[AI Engine Core] Connection simulated (direct integration)" << std::endl;
        
        if (m_connectionCallback) {
            m_connectionCallback(true);
        }
    }
    
    void AIEngineCore::SimulateDisconnection() {
        m_connected = false;
        std::cout << "[AI Engine Core] Disconnection simulated" << std::endl;
        
        if (m_connectionCallback) {
            m_connectionCallback(false);
        }
    }
    
    void AIEngineCore::LogEvent(const std::string& event) {
        std::cout << "[AI Engine Core] Event: " << event << std::endl;
        // You can add more sophisticated logging here
    }
    
    // Lua integration functions
    namespace LuaIntegration {
        
        int InitializeAIEngine(lua_State* L) {
            if (!g_aiEngine) {
                g_aiEngine = std::make_unique<AIEngineCore>();
            }
            
            g_aiEngine->Initialize();
            
            _lua_pushboolean(L, g_aiEngine->IsInitialized());
            return 1;
        }
        
        int TickAIEngine(lua_State* L) {
            if (g_aiEngine) {
                g_aiEngine->Tick();
            }
            return 0;
        }
        
        int GetAIStatus(lua_State* L) {
            if (!g_aiEngine) {
                _lua_pushnil(L);
                return 1;
            }
            
            _lua_newtable(L);
            
            _lua_pushstring(L, "initialized");
            _lua_pushboolean(L, g_aiEngine->IsInitialized());
            _lua_settable(L, -3);
            
            _lua_pushstring(L, "running");
            _lua_pushboolean(L, g_aiEngine->IsRunning());
            _lua_settable(L, -3);
            
            _lua_pushstring(L, "connected");
            _lua_pushboolean(L, g_aiEngine->IsConnected());
            _lua_settable(L, -3);
            
            return 1;
        }
        
        int SetAIConfig(lua_State* L) {
            if (!g_aiEngine) {
                _lua_pushboolean(L, false);
                return 1;
            }
            
            if (_lua_gettop(L) >= 2 && _lua_isstring(L, 1) && _lua_isnumber(L, 2)) {
                std::string config = _lua_tostring(L, 1);
                float value = static_cast<float>(_lua_tonumber(L, 2));
                
                if (config == "tickrate") {
                    g_aiEngine->SetTickRate(value);
                    _lua_pushboolean(L, true);
                } else {
                    _lua_pushboolean(L, false);
                }
            } else {
                _lua_pushboolean(L, false);
            }
            
            return 1;
        }
        
        int ProcessGameData(lua_State* L) {
            if (!g_aiEngine) {
                _lua_pushboolean(L, false);
                return 1;
            }
            
            if (_lua_gettop(L) >= 1 && _lua_isstring(L, 1)) {
                std::string data = _lua_tostring(L, 1);
                g_aiEngine->ProcessGameData(data);
                _lua_pushboolean(L, true);
            } else {
                _lua_pushboolean(L, false);
            }
            
            return 1;
        }
        
        int SendAICommand(lua_State* L) {
            if (!g_aiEngine) {
                _lua_pushboolean(L, false);
                return 1;
            }
            
            if (_lua_gettop(L) >= 1 && _lua_isstring(L, 1)) {
                std::string command = _lua_tostring(L, 1);
                g_aiEngine->SendCommandToGame(command);
                _lua_pushboolean(L, true);
            } else {
                _lua_pushboolean(L, false);
            }
            
            return 1;
        }
        
        int ExecuteAIScript(lua_State* L) {
            if (!g_aiEngine) {
                _lua_pushboolean(L, false);
                return 1;
            }
            
            if (_lua_gettop(L) >= 1 && _lua_isstring(L, 1)) {
                std::string script = _lua_tostring(L, 1);
                bool result = g_aiEngine->ExecuteScript(script);
                _lua_pushboolean(L, result);
            } else {
                _lua_pushboolean(L, false);
            }
            
            return 1;
        }
        
        int GetAIEngineState(lua_State* L) {
            if (!g_aiEngine) {
                _lua_pushnil(L);
                return 1;
            }
            
            _lua_newtable(L);
            
            _lua_pushstring(L, "status");
            GetAIStatus(L);
            _lua_settable(L, -3);
            
            // Add more engine state information here
            _lua_pushstring(L, "version");
            _lua_pushstring(L, "1.0.0");
            _lua_settable(L, -3);
            
            return 1;
        }
        
    } // namespace LuaIntegration
    
} // namespace X4AI
