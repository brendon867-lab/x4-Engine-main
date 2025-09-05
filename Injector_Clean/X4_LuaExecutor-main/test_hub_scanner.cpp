// Simple test to validate HUB scanner compilation and basic functionality
#include "src/memory/hub_scanner_integration_v2.h"
#include <iostream>
#include <memory>

int main() {
    try {
        // Test instantiation
        auto scanner = std::make_unique<x4::memory::HubScannerIntegration>();
        std::cout << "✓ HubScannerIntegration instantiated successfully\n";
        
        // Test configuration
        scanner->EnableConsoleLogging(true);
        scanner->EnableFileLogging(true, "test_hub_scanner.log");
        scanner->EnableIPCStreaming(false);  // Don't need IPC for test
        scanner->SetMaxObjectsPerFrame(10);
        std::cout << "✓ Configuration methods called successfully\n";
        
        // Test status methods
        bool isActive = scanner->IsActive();
        uint64_t frameCount = scanner->GetFrameCount();
        uint64_t totalObjects = scanner->GetTotalObjects();
        uint64_t hookAddress = scanner->GetHookAddress();
        
        std::cout << "✓ Status methods called successfully\n";
        std::cout << "  Active: " << (isActive ? "true" : "false") << "\n";
        std::cout << "  Frame Count: " << frameCount << "\n";
        std::cout << "  Total Objects: " << totalObjects << "\n";
        std::cout << "  Hook Address: 0x" << std::hex << hookAddress << std::dec << "\n";
        
        // Test manual trigger
        scanner->TriggerTestDump();
        std::cout << "✓ Test dump triggered successfully\n";
        
        // Test shutdown
        scanner->Shutdown();
        std::cout << "✓ Shutdown called successfully\n";
        
        std::cout << "\n🎉 All HUB scanner tests passed!\n";
        return 0;
        
    } catch (const std::exception& e) {
        std::cerr << "❌ Test failed with exception: " << e.what() << "\n";
        return 1;
    } catch (...) {
        std::cerr << "❌ Test failed with unknown exception\n";
        return 1;
    }
}