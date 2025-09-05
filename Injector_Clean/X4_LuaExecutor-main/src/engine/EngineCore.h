#pragma once
#include <memory>
#include <vector>
#include <unordered_map>
#include <string>
#include <chrono>
#include <functional>
#include <mutex>
#include <fstream>

namespace Engine {

    // Forward declarations
    struct Vector3;
    struct EntityData;
    struct PlayerData;
    struct ShipData;
    struct StationData;

    // Core data structures
    struct Vector3 {
        float x, y, z;
        Vector3(float x = 0, float y = 0, float z = 0) : x(x), y(y), z(z) {}
        
        float distance(const Vector3& other) const {
            float dx = x - other.x;
            float dy = y - other.y;
            float dz = z - other.z;
            return std::sqrt(dx * dx + dy * dy + dz * dz);
        }
    };

    struct EntityData {
        uint64_t id;
        std::string name;
        std::string type;
        Vector3 position;
        Vector3 velocity;
        std::chrono::steady_clock::time_point lastSeen;
        std::unordered_map<std::string, float> attributes;
        
        EntityData(uint64_t id = 0) : id(id), lastSeen(std::chrono::steady_clock::now()) {}
    };

    struct PlayerData : EntityData {
        float credits;
        std::string currentShip;
        std::string currentSector;
        
        PlayerData(uint64_t id = 0) : EntityData(id), credits(0.0f) {
            type = "player";
        }
    };

    struct ShipData : EntityData {
        std::string owner;
        std::string shipClass;
        float hull;
        float maxHull;
        float shield;
        float maxShield;
        bool isHostile;
        
        ShipData(uint64_t id = 0) : EntityData(id), hull(0), maxHull(0), 
                                   shield(0), maxShield(0), isHostile(false) {
            type = "ship";
        }
    };

    struct StationData : EntityData {
        std::string owner;
        std::string stationType;
        std::vector<std::string> products;
        std::vector<std::string> wares;
        
        StationData(uint64_t id = 0) : EntityData(id) {
            type = "station";
        }
    };

    // Extracted data structures for enhanced analysis
    struct StructTriplet {
        uint64_t root;
        int32_t base_offset;
        char kind;
        float values[3];
    };

    struct MemoryRegion {
        uint64_t start;
        uint64_t end;
        bool isActive;
    };

    struct RootInfo {
        uint64_t address;
        uint32_t count;
        float lifetime_s;
    };

    // Engine decision callbacks
    using EntityCallback = std::function<void(const EntityData&)>;
    using PlayerCallback = std::function<void(const PlayerData&)>;
    using ShipCallback = std::function<void(const ShipData&)>;
    using StationCallback = std::function<void(const StationData&)>;

    // Main engine class
    class EngineCore {
    public:
        EngineCore();
        ~EngineCore();

        // Lifecycle
        bool Initialize();
        void Shutdown();
        void Update(); // Called periodically from game thread
        
        // Data ingestion (called by GameDataExtractor)
        void OnEntityDetected(uint64_t id, const std::string& name, const std::string& type, 
                             float x, float y, float z);
        void OnPlayerUpdate(uint64_t playerId, float credits, const std::string& currentShip,
                           const std::string& sector);
        void OnShipUpdate(uint64_t shipId, const std::string& owner, const std::string& shipClass,
                         float hull, float maxHull, float shield, float maxShield, bool hostile);
        void OnStationUpdate(uint64_t stationId, const std::string& owner, const std::string& type);
        void OnMemoryValue(const std::string& category, const std::string& key, float value);
        
        // Enhanced data loading from extracted files
        bool LoadExtractedData(const std::string& basePath);
        bool LoadStructTriplets(const std::string& filePath);
        bool LoadMemoryRegions(const std::string& filePath);
        bool LoadRootData(const std::string& filePath);
        
        // Query interface
        const PlayerData* GetPlayer() const;
        const EntityData* GetEntity(uint64_t id) const;
        std::vector<const ShipData*> GetNearbyShips(const Vector3& position, float radius) const;
        std::vector<const StationData*> GetNearbyStations(const Vector3& position, float radius) const;
        
        // Enhanced analysis using extracted data
        std::vector<StructTriplet> GetTripletsForRoot(uint64_t root) const;
        bool IsInValidRegion(uint64_t address) const;
        float GetRootLifetime(uint64_t address) const;
        std::vector<uint64_t> GetHighActivityRoots(uint32_t minCount = 100) const;
        std::vector<RootInfo> GetLongLivedRoots(float minLifetime = 100.0f) const;
        
        // Decision hooks (for future AI/automation)
        void SetPlayerCallback(PlayerCallback callback) { m_playerCallback = callback; }
        void SetShipCallback(ShipCallback callback) { m_shipCallback = callback; }
        void SetStationCallback(StationCallback callback) { m_stationCallback = callback; }
        
        // Statistics
        size_t GetEntityCount() const;
        size_t GetShipCount() const;
        size_t GetStationCount() const;
        std::chrono::milliseconds GetUptime() const;
        
        // Logging
        void SetLogFile(const std::string& filename);
        void LogEvent(const std::string& event);

    private:
        // Data storage
        std::unordered_map<uint64_t, std::unique_ptr<EntityData>> m_entities;
        std::unique_ptr<PlayerData> m_player;
        mutable std::mutex m_dataMutex;
        
        // Extracted data storage
        std::vector<StructTriplet> m_structTriplets;
        std::vector<MemoryRegion> m_memoryRegions;
        std::unordered_map<uint64_t, RootInfo> m_rootData;
        mutable std::mutex m_extractedDataMutex;
        
        // Callbacks
        PlayerCallback m_playerCallback;
        ShipCallback m_shipCallback;
        StationCallback m_stationCallback;
        
        // State
        bool m_initialized;
        std::chrono::steady_clock::time_point m_startTime;
        
        // Logging
        std::unique_ptr<std::ofstream> m_logFile;
        mutable std::mutex m_logMutex;
        
        // Internal helpers
        void CleanupOldEntities();
        void ProcessEntityUpdate(EntityData* entity);
        template<typename T>
        T* GetOrCreateEntity(uint64_t id);
        void WriteLog(const std::string& message);
    };

    // Global instance access
    EngineCore& GetEngine();
    bool InitializeEngine();
    void ShutdownEngine();

} // namespace Engine