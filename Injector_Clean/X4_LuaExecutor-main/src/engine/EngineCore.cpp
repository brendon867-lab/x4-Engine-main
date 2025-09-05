#include "EngineCore.h"
#include <iostream>
#include <sstream>
#include <iomanip>
#include <algorithm>
#include <cmath>
#include <fstream>
#include <windows.h> // For SEH

namespace Engine {

    // Safe string validation helper
    static bool IsValidString(const char* str) {
        if (!str) return false;
        
        // Check if we can safely read the first few characters
        __try {
            volatile char test = str[0];
            if (test == 0) return false; // Empty string
            
            // Check for reasonable length by scanning up to 1000 chars
            for (size_t i = 0; i < 1000; ++i) {
                volatile char ch = str[i];
                if (ch == 0) return true; // Found null terminator within reasonable range
                if (ch < 0 || ch > 127) return false; // Non-ASCII character (likely corrupted)
            }
            return false; // String too long or no null terminator found
        }
        __except(EXCEPTION_EXECUTE_HANDLER) {
            return false; // Memory access violation
        }
    }

    static std::string SafeStringCopy(const std::string& input, const std::string& fallback = "unknown") {
        // First check if the input string's internal pointer is valid
        if (!IsValidString(input.c_str())) {
            return fallback;
        }
        
        // Additional size validation
        if (input.size() > 1000) {
            return fallback;
        }
        
        // Try to copy character by character to catch corruption
        try {
            std::string result;
            result.reserve(input.size());
            
            for (size_t i = 0; i < input.size(); ++i) {
                char ch = input[i];
                if (ch == 0) break; // Early null terminator
                if (ch < 0 || ch > 127) return fallback; // Non-ASCII
                result += ch;
            }
            
            return result.empty() ? fallback : result;
        } catch (...) {
            return fallback;
        }
    }

    // Global instance
    static std::unique_ptr<EngineCore> g_engine;
    static std::mutex g_engineMutex;

    EngineCore::EngineCore() 
        : m_initialized(false)
        , m_startTime(std::chrono::steady_clock::now())
    {
    }

    EngineCore::~EngineCore() {
        Shutdown();
    }

    bool EngineCore::Initialize() {
        std::lock_guard<std::mutex> lock(m_dataMutex);
        
        if (m_initialized) {
            return true;
        }

        // Initialize log file
        SetLogFile("engine_core.log");
        
        LogEvent("EngineCore initializing...");
        
        // Reset state
        m_entities.clear();
        m_player = std::make_unique<PlayerData>();
        m_startTime = std::chrono::steady_clock::now();
        
        // Load extracted data if available
        std::string basePath = "C:\\Users\\brend\\Documents\\GitHub\\Injector\\temp\\json";
        if (LoadExtractedData(basePath)) {
            LogEvent("Successfully loaded extracted data");
        } else {
            LogEvent("No extracted data found or failed to load - continuing without it");
        }
        
        m_initialized = true;
        LogEvent("EngineCore initialized successfully");
        
        return true;
    }

    void EngineCore::Shutdown() {
        std::lock_guard<std::mutex> lock(m_dataMutex);
        
        if (!m_initialized) {
            return;
        }

        LogEvent("EngineCore shutting down...");
        
        m_entities.clear();
        m_player.reset();
        
        // Clear callbacks
        m_playerCallback = nullptr;
        m_shipCallback = nullptr;
        m_stationCallback = nullptr;
        
        m_initialized = false;
        
        LogEvent("EngineCore shutdown complete");
        
        // Close log file
        if (m_logFile) {
            m_logFile->close();
            m_logFile.reset();
        }
    }

    void EngineCore::Update() {
        if (!m_initialized) {
            return;
        }

        // Clean up old entities (older than 30 seconds)
        CleanupOldEntities();
    }

    void EngineCore::OnEntityDetected(uint64_t id, const std::string& name, const std::string& type, 
                                     float x, float y, float z) {
        // TEMPORARILY DISABLED TO PREVENT CRASHES
        // The game memory scanner is passing corrupted string data that causes crashes
        // We'll re-enable this once the memory scanner is fixed
        return;
        
        /*
        std::lock_guard<std::mutex> lock(m_dataMutex);
        
        if (!m_initialized) {
            return;
        }

        try {
            EntityData* entity = GetOrCreateEntity<EntityData>(id);
            if (!entity) {
                return;
            }
            
            // Safe string assignment with robust validation
            entity->name = SafeStringCopy(name, "unknown_entity");
            entity->type = SafeStringCopy(type, "unknown_type");
            
            // Validate coordinates
            entity->position = Vector3(
                std::isfinite(x) ? x : 0.0f,
                std::isfinite(y) ? y : 0.0f,
                std::isfinite(z) ? z : 0.0f
            );
            entity->lastSeen = std::chrono::steady_clock::now();
            
            ProcessEntityUpdate(entity);
            
            // Simplified logging to avoid crashes
            try {
                std::string logMsg = "Entity detected: ID=" + std::to_string(id) + 
                                   " name=" + entity->name + 
                                   " type=" + entity->type;
                LogEvent(logMsg);
            } catch (...) {
                LogEvent("Entity detected: ID=" + std::to_string(id));
            }
            
        } catch (const std::exception& e) {
            LogEvent("Error in OnEntityDetected: " + std::string(e.what()));
        } catch (...) {
            LogEvent("Unknown error in OnEntityDetected");
        }
        */
    }

    void EngineCore::OnPlayerUpdate(uint64_t playerId, float credits, const std::string& currentShip,
                                   const std::string& sector) {
        // TEMPORARILY DISABLED TO PREVENT CRASHES
        // The game memory scanner is passing corrupted string data that causes crashes
        // We'll re-enable this once the memory scanner is fixed
        return;
        
        /*
        std::lock_guard<std::mutex> lock(m_dataMutex);
        
        if (!m_initialized) {
            return;
        }

        try {
            if (!m_player) {
                m_player = std::make_unique<PlayerData>(playerId);
            }
            
            m_player->id = playerId;
            m_player->credits = std::isfinite(credits) ? credits : 0.0f;
            m_player->currentShip = SafeStringCopy(currentShip, "unknown_ship");
            m_player->currentSector = SafeStringCopy(sector, "unknown_sector");
            m_player->lastSeen = std::chrono::steady_clock::now();
            
            if (m_playerCallback) {
                m_playerCallback(*m_player);
            }
            
            // Simplified logging
            try {
                std::string logMsg = "Player update: credits=" + std::to_string(m_player->credits) + 
                                   " ship=" + m_player->currentShip + 
                                   " sector=" + m_player->currentSector;
                LogEvent(logMsg);
            } catch (...) {
                LogEvent("Player update: credits=" + std::to_string(m_player->credits));
            }
        } catch (const std::exception& e) {
            LogEvent("Error in OnPlayerUpdate: " + std::string(e.what()));
        } catch (...) {
            LogEvent("Unknown error in OnPlayerUpdate");
        }
        */
    }

    void EngineCore::OnShipUpdate(uint64_t shipId, const std::string& owner, const std::string& shipClass,
                                 float hull, float maxHull, float shield, float maxShield, bool hostile) {
        // TEMPORARILY DISABLED TO PREVENT CRASHES
        // The game memory scanner is passing corrupted string data that causes crashes
        // We'll re-enable this once the memory scanner is fixed
        return;
        
        /*
        std::lock_guard<std::mutex> lock(m_dataMutex);
        
        if (!m_initialized) {
            return;
        }

        // Validate input parameters to prevent crashes
        try {
            ShipData* ship = GetOrCreateEntity<ShipData>(shipId);
            if (!ship) {
                return;
            }
            
            // Safe string assignment with robust validation
            ship->owner = SafeStringCopy(owner, "unknown_owner");
            ship->shipClass = SafeStringCopy(shipClass, "unknown_class");
            
            // Validate numeric values
            ship->hull = std::isfinite(hull) ? hull : 0.0f;
            ship->maxHull = std::isfinite(maxHull) ? maxHull : 0.0f;
            ship->shield = std::isfinite(shield) ? shield : 0.0f;
            ship->maxShield = std::isfinite(maxShield) ? maxShield : 0.0f;
            ship->isHostile = hostile;
            ship->lastSeen = std::chrono::steady_clock::now();
            
            ProcessEntityUpdate(ship);
            
            if (m_shipCallback) {
                m_shipCallback(*ship);
            }
            
            // Simplified logging to avoid string stream crashes
            try {
                std::string logMsg = "Ship update: ID=" + std::to_string(shipId) + 
                                   " owner=" + ship->owner + 
                                   " class=" + ship->shipClass + 
                                   " hull=" + std::to_string(ship->hull);
                LogEvent(logMsg);
            } catch (...) {
                // If logging fails, just log basic info
                LogEvent("Ship update: ID=" + std::to_string(shipId));
            }
            
        } catch (const std::exception& e) {
            LogEvent("Error in OnShipUpdate: " + std::string(e.what()));
        } catch (...) {
            LogEvent("Unknown error in OnShipUpdate");
        }
        */
    }

    void EngineCore::OnStationUpdate(uint64_t stationId, const std::string& owner, const std::string& type) {
        std::lock_guard<std::mutex> lock(m_dataMutex);
        
        if (!m_initialized) {
            return;
        }

        StationData* station = GetOrCreateEntity<StationData>(stationId);
        station->owner = owner;
        station->stationType = type;
        station->lastSeen = std::chrono::steady_clock::now();
        
        ProcessEntityUpdate(station);
        
        if (m_stationCallback) {
            m_stationCallback(*station);
        }
        
        std::ostringstream oss;
        oss << "Station update: " << station->name << " (" << type << ") owner=" << owner;
        LogEvent(oss.str());
    }

    void EngineCore::OnMemoryValue(const std::string& category, const std::string& key, float value) {
        std::lock_guard<std::mutex> lock(m_dataMutex);
        
        if (!m_initialized) {
            return;
        }

        // Store generic memory values in player attributes for now
        if (m_player) {
            std::string fullKey = category + "." + key;
            m_player->attributes[fullKey] = value;
        }
        
        // Only log interesting values to avoid spam
        if (category == "player" || category == "ship" || category == "combat") {
            std::ostringstream oss;
            oss << "Memory value: " << category << "." << key << " = " << value;
            LogEvent(oss.str());
        }
    }

    const PlayerData* EngineCore::GetPlayer() const {
        std::lock_guard<std::mutex> lock(m_dataMutex);
        return m_player.get();
    }

    const EntityData* EngineCore::GetEntity(uint64_t id) const {
        std::lock_guard<std::mutex> lock(m_dataMutex);
        auto it = m_entities.find(id);
        return (it != m_entities.end()) ? it->second.get() : nullptr;
    }

    std::vector<const ShipData*> EngineCore::GetNearbyShips(const Vector3& position, float radius) const {
        std::lock_guard<std::mutex> lock(m_dataMutex);
        std::vector<const ShipData*> result;
        
        for (const auto& pair : m_entities) {
            if (pair.second->type == "ship") {
                const ShipData* ship = static_cast<const ShipData*>(pair.second.get());
                if (ship->position.distance(position) <= radius) {
                    result.push_back(ship);
                }
            }
        }
        
        return result;
    }

    std::vector<const StationData*> EngineCore::GetNearbyStations(const Vector3& position, float radius) const {
        std::lock_guard<std::mutex> lock(m_dataMutex);
        std::vector<const StationData*> result;
        
        for (const auto& pair : m_entities) {
            if (pair.second->type == "station") {
                const StationData* station = static_cast<const StationData*>(pair.second.get());
                if (station->position.distance(position) <= radius) {
                    result.push_back(station);
                }
            }
        }
        
        return result;
    }

    size_t EngineCore::GetEntityCount() const {
        std::lock_guard<std::mutex> lock(m_dataMutex);
        return m_entities.size();
    }

    size_t EngineCore::GetShipCount() const {
        std::lock_guard<std::mutex> lock(m_dataMutex);
        return std::count_if(m_entities.begin(), m_entities.end(), 
                           [](const auto& pair) { return pair.second->type == "ship"; });
    }

    size_t EngineCore::GetStationCount() const {
        std::lock_guard<std::mutex> lock(m_dataMutex);
        return std::count_if(m_entities.begin(), m_entities.end(), 
                           [](const auto& pair) { return pair.second->type == "station"; });
    }

    std::chrono::milliseconds EngineCore::GetUptime() const {
        auto now = std::chrono::steady_clock::now();
        return std::chrono::duration_cast<std::chrono::milliseconds>(now - m_startTime);
    }

    void EngineCore::SetLogFile(const std::string& filename) {
        std::lock_guard<std::mutex> lock(m_logMutex);
        
        if (m_logFile) {
            m_logFile->close();
        }
        
        m_logFile = std::make_unique<std::ofstream>(filename, std::ios::app);
        if (!m_logFile->is_open()) {
            m_logFile.reset();
        }
    }

    void EngineCore::LogEvent(const std::string& event) {
        WriteLog(event);
    }

    void EngineCore::CleanupOldEntities() {
        auto now = std::chrono::steady_clock::now();
        auto cutoff = now - std::chrono::seconds(30);
        
        auto it = m_entities.begin();
        while (it != m_entities.end()) {
            if (it->second->lastSeen < cutoff) {
                LogEvent("Removing stale entity: " + it->second->name);
                it = m_entities.erase(it);
            } else {
                ++it;
            }
        }
    }

    void EngineCore::ProcessEntityUpdate(EntityData* entity) {
        // Future: Add decision logic here
        // - Check for threats
        // - Update trading opportunities
        // - Trigger notifications
    }

    template<typename T>
    T* EngineCore::GetOrCreateEntity(uint64_t id) {
        auto it = m_entities.find(id);
        if (it != m_entities.end()) {
            return static_cast<T*>(it->second.get());
        }
        
        auto entity = std::make_unique<T>(id);
        T* result = entity.get();
        m_entities[id] = std::move(entity);
        return result;
    }

    void EngineCore::WriteLog(const std::string& message) {
        std::lock_guard<std::mutex> lock(m_logMutex);
        
        auto now = std::chrono::system_clock::now();
        auto time_t = std::chrono::system_clock::to_time_t(now);
        auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(
            now.time_since_epoch()) % 1000;
        
        if (m_logFile && m_logFile->is_open()) {
            char timestamp[32];
            struct tm timeInfo;
            auto time_t_val = std::chrono::system_clock::to_time_t(now);
            localtime_s(&timeInfo, &time_t_val);
            std::strftime(timestamp, sizeof(timestamp), "%Y-%m-%d %H:%M:%S", &timeInfo);
            
            (*m_logFile) << "[" << timestamp << "." << std::setfill('0') << std::setw(3) 
                        << ms.count() << "] " << message << std::endl;
            m_logFile->flush();
        }
        
        // Also output to console/debugger
        std::cout << "[ENGINE] " << message << std::endl;
    }

    // Data loading functions
    bool EngineCore::LoadExtractedData(const std::string& basePath) {
        bool success = false;
        
        // Try to load struct triplets
        std::string tripletsPath = basePath + "\\struct_triplets.csv";
        if (LoadStructTriplets(tripletsPath)) {
            success = true;
        }
        
        // Try to load memory regions
        std::string regionsPath = basePath + "\\regions_useful.json";
        if (LoadMemoryRegions(regionsPath)) {
            success = true;
        }
        
        // Try to load root data
        std::string rootsPath = basePath + "\\roots.csv";
        if (LoadRootData(rootsPath)) {
            success = true;
        }
        
        return success;
    }

    bool EngineCore::LoadStructTriplets(const std::string& filePath) {
        std::ifstream file(filePath);
        if (!file.is_open()) {
            return false;
        }
        
        std::lock_guard<std::mutex> lock(m_extractedDataMutex);
        m_structTriplets.clear();
        
        std::string line;
        // Skip header
        if (!std::getline(file, line)) {
            return false;
        }
        
        int count = 0;
        while (std::getline(file, line)) {
            std::istringstream ss(line);
            std::string token;
            
            StructTriplet triplet;
            
            // Parse root (hex)
            if (!std::getline(ss, token, ',')) continue;
            triplet.root = std::stoull(token, nullptr, 16);
            
            // Parse base_offset
            if (!std::getline(ss, token, ',')) continue;
            triplet.base_offset = std::stoi(token, nullptr, 16);
            
            // Parse kind
            if (!std::getline(ss, token, ',')) continue;
            triplet.kind = token[0];
            
            // Parse v0, v1, v2
            if (!std::getline(ss, token, ',')) continue;
            triplet.values[0] = std::stof(token);
            if (!std::getline(ss, token, ',')) continue;
            triplet.values[1] = std::stof(token);
            if (!std::getline(ss, token, ',')) continue;
            triplet.values[2] = std::stof(token);
            
            m_structTriplets.push_back(triplet);
            count++;
        }
        
        LogEvent("Loaded " + std::to_string(count) + " struct triplets");
        return count > 0;
    }

    bool EngineCore::LoadMemoryRegions(const std::string& filePath) {
        // Simple JSON parsing for regions_useful.json
        std::ifstream file(filePath);
        if (!file.is_open()) {
            return false;
        }
        
        std::string content((std::istreambuf_iterator<char>(file)),
                           std::istreambuf_iterator<char>());
        
        std::lock_guard<std::mutex> lock(m_extractedDataMutex);
        m_memoryRegions.clear();
        
        // Simple parsing - look for number pairs in ranges array
        size_t pos = content.find("\"ranges\":");
        if (pos == std::string::npos) {
            return false;
        }
        
        pos = content.find('[', pos);
        if (pos == std::string::npos) {
            return false;
        }
        
        int count = 0;
        size_t end = content.find(']', pos);
        while (pos < end) {
            // Find next array [start, end]
            size_t arrayStart = content.find('[', pos + 1);
            if (arrayStart >= end) break;
            
            size_t arrayEnd = content.find(']', arrayStart);
            if (arrayEnd >= end) break;
            
            // Extract the two numbers
            size_t comma = content.find(',', arrayStart);
            if (comma < arrayEnd) {
                try {
                    std::string startStr = content.substr(arrayStart + 1, comma - arrayStart - 1);
                    std::string endStr = content.substr(comma + 1, arrayEnd - comma - 1);
                    
                    // Remove whitespace and quotes
                    startStr.erase(0, startStr.find_first_not_of(" \t\n\r\""));
                    startStr.erase(startStr.find_last_not_of(" \t\n\r\"") + 1);
                    endStr.erase(0, endStr.find_first_not_of(" \t\n\r\""));
                    endStr.erase(endStr.find_last_not_of(" \t\n\r\"") + 1);
                    
                    MemoryRegion region;
                    region.start = std::stoull(startStr);
                    region.end = std::stoull(endStr);
                    region.isActive = true;
                    
                    m_memoryRegions.push_back(region);
                    count++;
                } catch (...) {
                    // Skip malformed entries
                }
            }
            
            pos = arrayEnd;
        }
        
        LogEvent("Loaded " + std::to_string(count) + " memory regions");
        return count > 0;
    }

    bool EngineCore::LoadRootData(const std::string& filePath) {
        std::ifstream file(filePath);
        if (!file.is_open()) {
            return false;
        }
        
        std::lock_guard<std::mutex> lock(m_extractedDataMutex);
        m_rootData.clear();
        
        std::string line;
        // Skip header
        if (!std::getline(file, line)) {
            return false;
        }
        
        int count = 0;
        while (std::getline(file, line)) {
            std::istringstream ss(line);
            std::string token;
            
            RootInfo info;
            
            // Parse root (hex)
            if (!std::getline(ss, token, ',')) continue;
            info.address = std::stoull(token, nullptr, 16);
            
            // Parse count
            if (!std::getline(ss, token, ',')) continue;
            info.count = std::stoul(token);
            
            // Parse lifetime_s
            if (!std::getline(ss, token, ',')) continue;
            info.lifetime_s = std::stof(token);
            
            m_rootData[info.address] = info;
            count++;
        }
        
        LogEvent("Loaded " + std::to_string(count) + " root entries");
        return count > 0;
    }

    // Enhanced analysis functions
    std::vector<StructTriplet> EngineCore::GetTripletsForRoot(uint64_t root) const {
        std::lock_guard<std::mutex> lock(m_extractedDataMutex);
        std::vector<StructTriplet> result;
        
        for (const auto& triplet : m_structTriplets) {
            if (triplet.root == root) {
                result.push_back(triplet);
            }
        }
        
        return result;
    }

    bool EngineCore::IsInValidRegion(uint64_t address) const {
        std::lock_guard<std::mutex> lock(m_extractedDataMutex);
        
        for (const auto& region : m_memoryRegions) {
            if (region.isActive && address >= region.start && address <= region.end) {
                return true;
            }
        }
        
        return false;
    }

    float EngineCore::GetRootLifetime(uint64_t address) const {
        std::lock_guard<std::mutex> lock(m_extractedDataMutex);
        
        auto it = m_rootData.find(address);
        return (it != m_rootData.end()) ? it->second.lifetime_s : 0.0f;
    }

    std::vector<uint64_t> EngineCore::GetHighActivityRoots(uint32_t minCount) const {
        std::lock_guard<std::mutex> lock(m_extractedDataMutex);
        std::vector<uint64_t> result;
        
        for (const auto& pair : m_rootData) {
            if (pair.second.count >= minCount) {
                result.push_back(pair.first);
            }
        }
        
        // Sort by count (descending)
        std::sort(result.begin(), result.end(), [this](uint64_t a, uint64_t b) {
            auto itA = m_rootData.find(a);
            auto itB = m_rootData.find(b);
            return itA->second.count > itB->second.count;
        });
        
        return result;
    }

    std::vector<RootInfo> EngineCore::GetLongLivedRoots(float minLifetime) const {
        std::lock_guard<std::mutex> lock(m_extractedDataMutex);
        std::vector<RootInfo> result;
        
        for (const auto& pair : m_rootData) {
            if (pair.second.lifetime_s >= minLifetime) {
                result.push_back(pair.second);
            }
        }
        
        // Sort by lifetime (descending)
        std::sort(result.begin(), result.end(), [](const RootInfo& a, const RootInfo& b) {
            return a.lifetime_s > b.lifetime_s;
        });
        
        return result;
    }

    // Global functions
    EngineCore& GetEngine() {
        std::lock_guard<std::mutex> lock(g_engineMutex);
        if (!g_engine) {
            g_engine = std::make_unique<EngineCore>();
        }
        return *g_engine;
    }

    bool InitializeEngine() {
        return GetEngine().Initialize();
    }

    void ShutdownEngine() {
        std::lock_guard<std::mutex> lock(g_engineMutex);
        if (g_engine) {
            g_engine->Shutdown();
            g_engine.reset();
        }
    }

} // namespace Engine