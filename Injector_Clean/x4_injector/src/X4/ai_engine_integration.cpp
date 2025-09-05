#include "ai_engine_integration.h"
#include <iostream>
#include <chrono>
#include <algorithm>

namespace X4AI {
    
    // Global instance
    std::unique_ptr<AIEngineIntegration> g_aiIntegration;
    
    // AIEngineIntegration implementation
    AIEngineIntegration::AIEngineIntegration() 
        : m_initialized(false)
        , m_running(false)
        , m_tickRate(10.0f) // 10 ticks per second default
        , m_lastTickTime(0.0f)
        , m_dataReceivedCallback(nullptr)
        , m_commandExecutedCallback(nullptr)
    {
        std::cout << "[AI Integration] Constructor called" << std::endl;
    }
    
    AIEngineIntegration::~AIEngineIntegration() {
        Shutdown();
        std::cout << "[AI Integration] Destructor called" << std::endl;
    }
    
    void AIEngineIntegration::Initialize() {
        if (m_initialized) {
            std::cout << "[AI Integration] Already initialized" << std::endl;
            return;
        }
        
        std::cout << "[AI Integration] Initializing..." << std::endl;
        
        try {
            InitializeEngine();
            m_initialized = true;
            m_running = true;
            
            std::cout << "[AI Integration] Initialization successful" << std::endl;
            LogEvent("Integration initialized successfully");
            
        } catch (const std::exception& e) {
            std::cout << "[AI Integration] Initialization failed: " << e.what() << std::endl;
            m_initialized = false;
            m_running = false;
        }
    }
    
    void AIEngineIntegration::Tick() {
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
    
    void AIEngineIntegration::Shutdown() {
        if (!m_initialized) {
            return;
        }
        
        std::cout << "[AI Integration] Shutting down..." << std::endl;
        
        m_running = false;
        m_initialized = false;
        
        // Clean up your existing engine components here
        // if (m_engine) {
        //     delete m_engine;
        //     m_engine = nullptr;
        // }
        
        std::cout << "[AI Integration] Shutdown complete" << std::endl;
        LogEvent("Integration shutdown complete");
    }
    
    void AIEngineIntegration::ProcessGameData(const std::string& data) {
        if (!m_initialized) {
            return;
        }
        
        try {
            std::cout << "[AI Integration] Processing game data: " << data.substr(0, 100) << "..." << std::endl;
            
            // This is where you'd process the data with your existing engine
            // Instead of sending it over named pipes, process it directly
            
            // Example: Parse the data and update your engine's state
            // m_engine->UpdateGameState(data);
            
            // Notify via callback if set
            if (m_dataReceivedCallback) {
                m_dataReceivedCallback(data);
            }
            
            LogEvent("Game data processed successfully");
            
        } catch (const std::exception& e) {
            std::cout << "[AI Integration] Error processing game data: " << e.what() << std::endl;
            LogEvent("Error processing game data: " + std::string(e.what()));
        }
    }
    
    void AIEngineIntegration::SendCommandToGame(const std::string& command) {
        if (!m_initialized) {
            return;
        }
        
        try {
            std::cout << "[AI Integration] Sending command to game: " << command.substr(0, 100) << "..." << std::endl;
            
            // This is where you'd send commands back to the game
            // Instead of using named pipes, execute Lua commands directly
            
            // Example: Execute the command in the game's Lua state
            // This will be handled by the Lua integration layer
            
            // Notify via callback if set
            if (m_commandExecutedCallback) {
                m_commandExecutedCallback(true);
            }
            
            LogEvent("Command sent to game successfully");
            
        } catch (const std::exception& e) {
            std::cout << "[AI Integration] Error sending command: " << e.what() << std::endl;
            
            if (m_commandExecutedCallback) {
                m_commandExecutedCallback(false);
            }
            
            LogEvent("Error sending command: " + std::string(e.what()));
        }
    }
    
    void AIEngineIntegration::SetTickRate(float ticksPerSecond) {
        m_tickRate = std::max(0.1f, std::min(100.0f, ticksPerSecond));
        std::cout << "[AI Integration] Tick rate set to " << m_tickRate << " ticks/second" << std::endl;
    }
    
    void AIEngineIntegration::EnableFeature(const std::string& feature, bool enabled) {
        std::cout << "[AI Integration] Feature '" << feature << "' " 
                  << (enabled ? "enabled" : "disabled") << std::endl;
        
        // Implement feature toggles for your existing engine
        // if (m_engine) {
        //     m_engine->EnableFeature(feature, enabled);
        // }
    }
    
    void AIEngineIntegration::SetDataReceivedCallback(std::function<void(const std::string&)> callback) {
        m_dataReceivedCallback = callback;
        std::cout << "[AI Integration] Data received callback set" << std::endl;
    }
    
    void AIEngineIntegration::SetCommandExecutedCallback(std::function<void(bool)> callback) {
        m_commandExecutedCallback = callback;
        std::cout << "[AI Integration] Command executed callback set" << std::endl;
    }
    
    void AIEngineIntegration::InitializeEngine() {
        std::cout << "[AI Integration] Initializing engine components..." << std::endl;
        
        // Initialize your existing engine components here
        // This replaces the named pipe server initialization
        
        // Example:
        // m_engine = new YourExistingEngine();
        // m_engine->Initialize();
        
        // Set up callbacks for your existing engine
        // m_engine->SetDataCallback([this](const std::string& data) {
        //     ProcessGameData(data);
        // });
        
        std::cout << "[AI Integration] Engine components initialized" << std::endl;
    }
    
    void AIEngineIntegration::ProcessTick() {
        // Main tick processing
        // This is where your existing engine's tick logic would go
        
        // Example:
        // if (m_engine) {
        //     m_engine->Tick();
        // }
        
        // Process any pending data or commands
        // Generate new commands if needed
    }
    
    void AIEngineIntegration::LogEvent(const std::string& event) {
        std::cout << "[AI Integration] Event: " << event << std::endl;
        // You can add more sophisticated logging here
    }
    
    // Lua integration functions
    namespace LuaIntegration {
        
        int InitializeAIEngine(lua_State* L) {
            if (!g_aiIntegration) {
                g_aiIntegration = std::make_unique<AIEngineIntegration>();
            }
            
            g_aiIntegration->Initialize();
            
            lua_pushboolean(L, g_aiIntegration->IsInitialized());
            return 1;
        }
        
        int TickAIEngine(lua_State* L) {
            if (g_aiIntegration) {
                g_aiIntegration->Tick();
            }
            return 0;
        }
        
        int GetAIStatus(lua_State* L) {
            if (!g_aiIntegration) {
                lua_pushnil(L);
                return 1;
            }
            
            lua_newtable(L);
            
            lua_pushstring(L, "initialized");
            lua_pushboolean(L, g_aiIntegration->IsInitialized());
            lua_settable(L, -3);
            
            lua_pushstring(L, "running");
            lua_pushboolean(L, g_aiIntegration->IsRunning());
            lua_settable(L, -3);
            
            return 1;
        }
        
        int SetAIConfig(lua_State* L) {
            if (!g_aiIntegration) {
                lua_pushboolean(L, false);
                return 1;
            }
            
            if (lua_gettop(L) >= 2 && lua_isstring(L, 1) && lua_isnumber(L, 2)) {
                std::string config = lua_tostring(L, 1);
                float value = static_cast<float>(lua_tonumber(L, 2));
                
                if (config == "tickrate") {
                    g_aiIntegration->SetTickRate(value);
                    lua_pushboolean(L, true);
                } else {
                    lua_pushboolean(L, false);
                }
            } else {
                lua_pushboolean(L, false);
            }
            
            return 1;
        }
        
        int ProcessGameData(lua_State* L) {
            if (!g_aiIntegration) {
                lua_pushboolean(L, false);
                return 1;
            }
            
            if (lua_gettop(L) >= 1 && lua_isstring(L, 1)) {
                std::string data = lua_tostring(L, 1);
                g_aiIntegration->ProcessGameData(data);
                lua_pushboolean(L, true);
            } else {
                lua_pushboolean(L, false);
            }
            
            return 1;
        }
        
        int SendAICommand(lua_State* L) {
            if (!g_aiIntegration) {
                lua_pushboolean(L, false);
                return 1;
            }
            
            if (lua_gettop(L) >= 1 && lua_isstring(L, 1)) {
                std::string command = lua_tostring(L, 1);
                g_aiIntegration->SendCommandToGame(command);
                lua_pushboolean(L, true);
            } else {
                lua_pushboolean(L, false);
            }
            
            return 1;
        }
        
    } // namespace LuaIntegration
    
} // namespace X4AI
