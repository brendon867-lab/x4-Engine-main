#pragma once
#include <cstddef>

namespace x4::injector {

struct TelemetryConfig {
    // Connection settings
    static constexpr unsigned CONNECT_RETRY_ATTEMPTS = 10;
    static constexpr unsigned CONNECT_RETRY_DELAY_MS = 100;
    static constexpr unsigned HANDSHAKE_TIMEOUT_MS = 5000;
    
    // Batching settings
    static constexpr size_t DEFAULT_BATCH_SIZE = 32;
    static constexpr size_t DEFAULT_MAX_QUEUE_SIZE = 1000;
    static constexpr unsigned DEFAULT_FLUSH_INTERVAL_MS = 200;
    
    // Performance settings
    static constexpr size_t MAX_MESSAGE_SIZE = 5 * 1024 * 1024; // 5MB
    static constexpr unsigned MAX_BATCH_DELAY_MS = 1000;
    
    // Logging settings
    static constexpr bool ENABLE_VERBOSE_LOGGING = true;
    static constexpr bool LOG_DROPPED_ITEMS = true;
    static constexpr bool LOG_CONNECTION_EVENTS = true;
    
    // Security settings
    static constexpr bool VALIDATE_JSON_SCHEMA = true;
    static constexpr bool SANITIZE_INPUT = true;
};

} // namespace x4::injector
