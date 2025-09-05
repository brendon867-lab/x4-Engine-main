#include <filesystem>
#include <format>
#include <sstream>
#include <iostream>
#include "imgui.h"
#include "imgui_impl_win32.h"

#include "menu.h"
#include "../../utils/utils.h"
#include "../lua.h"
#include "../../safe_injection/SafeInjectionBridge_simple.h"
#include <thread>
#include <atomic>

namespace Menu
{
    LuaType GetLuaType(const std::string &type)
    {
        if (type == "nil")
            return LuaType::nil;
        if (type == "boolean")
            return LuaType::boolean;
        if (type == "lightuserdata")
            return LuaType::lightuserdata;
        if (type == "number")
            return LuaType::number;
        if (type == "string")
            return LuaType::string;
        if (type == "table")
            return LuaType::table;
        if (type == "function")
            return LuaType::function;
        if (type == "userdata")
            return LuaType::userdata;
        if (type == "thread")
            return LuaType::thread;
        if (type == "cdata")
            return LuaType::cdata;

        return LuaType::unknown;
    }

    void ParseTable(const std::string &text, bool isGlobalTable = false)
    {
        LuaTable luaTable;
        if (isGlobalTable)
        {
            luaTable.parentTable = "NONE",
            luaTable.name = "_G";
        }

        LuaTableEntry currentEntry = {
        .key = "",
        .typeString = "",
        .luaType = LuaType::unknown,
        .address = nullptr,
        };

        std::string tableEntryText = "";

        std::istringstream ss(text);
        while (std::getline(ss, tableEntryText))
        {
            std::istringstream ssline(tableEntryText);

            ssline >> currentEntry.key;

            ssline >> currentEntry.typeString;
            currentEntry.typeString.erase(currentEntry.typeString.length() - 1);
            currentEntry.luaType = GetLuaType(currentEntry.typeString);

            ssline >> currentEntry.address;

            printf("key: %s\n", currentEntry.key.c_str());
            printf("address: %p\n", currentEntry.address);
            printf("type: %d (%s)\n", currentEntry.luaType, currentEntry.typeString.c_str());
            //printf("[%s] = %d: %p (%s)\n", currentEntry.key.c_str(), currentEntry.luaType, currentEntry.address, currentEntry.typeString.c_str());

            luaTable.entries.push_back(currentEntry);
        }

        luaTables.push_back(luaTable);
        processTable = false;
    }

    void InitializeContext(HWND hwnd) {
        if (ImGui::GetCurrentContext())
            return;

        RECT window;
        GetWindowRect(Utils::GetProcessWindow(), &window);
        
        gameWidth = static_cast<float>(window.right);
        gameHeight = static_cast<float>(window.bottom);
        menuWidth = gameWidth / 2;
        menuHeight = gameHeight / 2;


        ImGui::CreateContext();
        ImGui_ImplWin32_Init(hwnd);

        ImGuiIO& io = ImGui::GetIO();
        io.IniFilename = io.LogFilename = nullptr;
        io.FontAllowUserScaling = true;
        
        // Guard against zero DisplaySize that causes ImGui assertion
        if (io.DisplaySize.x <= 0.0f || io.DisplaySize.y <= 0.0f) {
            io.DisplaySize = ImVec2(800.0f, 600.0f);  // Safe fallback size
        }
        
        ImFontConfig font_config;
        std::filesystem::path fontPath = std::filesystem::current_path() / "plugins" / "LuaExecutor" / "Fonts" / "CascadiaMono.ttf";
        io.Fonts->AddFontFromFileTTF(fontPath.string().c_str(), 16, &font_config);

        editor = TextEditor();
        editor.SetLanguageDefinition(TextEditor::LanguageDefinition::Lua());
        editor.SetTabSize(4);
        editor.SetText("");

        console = TextEditor();
        console.SetColorizerEnable(false);
        console.SetTabSize(4);
        console.SetReadOnly(true);
    }
    
    inline float SetHeightPercent(float value)
    {
        return menuHeight * value;
    }

    void ShowLuaExecutor()
    {
        editor.Render("LuaEditor", ImVec2(menuWidth, SetHeightPercent(0.45f)), true);
        if (autoExectute && editor.IsTextChanged() || ImGui::Button("Execute", ImVec2(250.0f, 50.0f)))
        {
            Lua::code = editor.GetText();
        }
        ImGui::SameLine();
        if (ImGui::Button("Clear Console", ImVec2(250.0f, 50.0f)))
        {
            console.SetText("");
        }
        ImGui::SameLine();
        ImGui::Checkbox("Auto Execute", &autoExectute);

        console.Render("Console", ImVec2(menuWidth, SetHeightPercent(0.45f)), true);
        
        // AI Engine integration note
        ImGui::Text("AI Engine Core - Ready for enhanced features!");
    }

    void ShowTableViewer()
    {
        std::string entryText;
        for (const auto& table : luaTables)
        {
            for (auto entry : table.entries)
            {
                entryText = std::format("[{0}] = {1}: {2} ({1})", entry.key, entry.typeString, entry.address);
                if (entry.luaType == LuaType::table)
                {
                    if (ImGui::TreeNodeEx(entryText.c_str(), ImGuiTreeNodeFlags_SpanFullWidth))
                    {
                        ImGui::TreePop();
                    }
                }
                else
                {
                    ImGui::Text(entryText.c_str());
                }
            }
        }
    }

    void Render()
    {
        if (!bShowMenu)
            return;
        
        ImGui::SetNextWindowSize(ImVec2(menuWidth, menuHeight), ImGuiCond_FirstUseEver);
        ImGui::Begin("Lua Tools");
        
        // Docking functionality removed for ImGui compatibility

        if (HandleWindowResize() == false)
        {
            ImGui::End();
            return;
        }

        //ImGui::ShowDemoWindow();

        if (ImGui::BeginTabBar("tabs"))
        {
            if (ImGui::BeginTabItem("Code Editor"))
            {
                ShowLuaExecutor();
                mode = LuaExecutor;
                ImGui::EndTabItem();

            }
            if (ImGui::BeginTabItem("Safe Injection"))
            {
                RenderSafeInjectionPanel();
                mode = SafeInjection;
                ImGui::EndTabItem();
            }
            //if (ImGui::BeginTabItem("Table Viewer"))
            //{
            //    mode = TableViewer;
            //    ShowTableViewer();
            //    ImGui::EndTabItem();
            //}
            ImGui::EndTabBar();
        }

        ImGui::End();
    }

    bool HandleWindowResize()
    {
        ImVec2 view = ImGui::GetContentRegionAvail();

        if (view.x != menuWidth || view.y != menuHeight)
        {
            if (view.x == 0 || view.y == 0)
            {
                return false;
            }

            menuWidth = view.x;
            menuHeight = view.y;

            return true;
        }

        return true;
    }
    
    // Safe Injection Implementation
    // Atomic flag used to indicate whether background initialization has been scheduled
    static std::atomic<bool> s_safeInjectionInitScheduled{false};

    // Helper to read delay from environment (ms)
    static unsigned int read_safe_injection_delay_ms() {
        unsigned int delayMs = 1000; // default 1s
        char buf[64] = {0};
        DWORD read = GetEnvironmentVariableA("X4_SAFE_INJECTION_DELAY_MS", buf, sizeof(buf));
        if (read > 0) {
            try {
                unsigned long v = std::stoul(buf);
                if (v <= 120000) delayMs = static_cast<unsigned int>(v);
            } catch(...) {}
        }
        return delayMs;
    }

    void InitializeSafeInjection() {
        // Only schedule the background init once
        bool expected = false;
        if (!s_safeInjectionInitScheduled.compare_exchange_strong(expected, true))
            return;

        // Create the bridge object early (lightweight) but defer heavy init
        try {
            if (!safeInjectionBridge) {
                safeInjectionBridge = std::make_unique<SafeInjection::SafeInjectionBridge>();
            }
        } catch (const std::exception& e) {
            std::cerr << "[Menu] Exception creating SafeInjectionBridge: " << e.what() << std::endl;
            return;
        } catch (...) {
            std::cerr << "[Menu] Unknown exception creating SafeInjectionBridge" << std::endl;
            return;
        }

        // Launch background thread to perform the potentially risky Initialize() call
        std::thread initThread([delay = read_safe_injection_delay_ms()]() {
            try {
                std::this_thread::sleep_for(std::chrono::milliseconds(delay));
                // Extra short wait if OpenAL is already loaded to reduce audio-init races
                if (GetModuleHandleA("openal32.dll") != NULL) {
                    std::this_thread::sleep_for(std::chrono::milliseconds(2000));
                }

                try {
                    if (safeInjectionBridge && safeInjectionBridge->Initialize()) {
                        std::cout << "[Menu] Safe Injection Bridge initialized successfully (background)" << std::endl;
                    } else if (safeInjectionBridge) {
                        std::cout << "[Menu] Safe Injection Bridge Initialize() failed: " << safeInjectionBridge->GetLastError() << std::endl;
                    }
                } catch (const std::exception& e) {
                    std::cerr << "[Menu] Exception during SafeInjectionBridge::Initialize(): " << e.what() << std::endl;
                    // Best-effort cleanup to avoid leaving half-initialized state
                    try { safeInjectionBridge->Shutdown(); } catch(...) {}
                } catch (...) {
                    std::cerr << "[Menu] Unknown exception during SafeInjectionBridge::Initialize()" << std::endl;
                    try { safeInjectionBridge->Shutdown(); } catch(...) {}
                }
            } catch (const std::exception& e) {
                std::cerr << "[Menu] Safe injection init thread exception: " << e.what() << std::endl;
            } catch (...) {
                std::cerr << "[Menu] Safe injection init thread unknown exception" << std::endl;
            }
        });
        initThread.detach();
    }

    void ShutdownSafeInjection() {
        if (safeInjectionBridge) {
            safeInjectionBridge->Shutdown();
            safeInjectionBridge.reset();
        }
    }

    void RenderSafeInjectionPanel() {
        if (!safeInjectionBridge) {
            InitializeSafeInjection();
        }

        ImGui::Text("Safe Injection Control Panel");
        ImGui::Separator();

        // Use a local pointer copy to avoid multiple atomic reads and to simplify nullptr checks
        auto ptr = safeInjectionBridge.get();

        // Connection Status
        if (ptr) {
            ImVec4 statusColor = ptr->IsConnected() ? ImVec4(0.0f, 1.0f, 0.0f, 1.0f) : ImVec4(1.0f, 0.0f, 0.0f, 1.0f);
            ImGui::TextColored(statusColor, "Status: %s", ptr->GetConnectionStatus().c_str());

            // Current Phase
            ImGui::Text("Phase: %s", ptr->GetCurrentPhase().c_str());

            // Progress Bar (guard divide)
            double pct = static_cast<double>(ptr->GetProgressPercent());
            float progress = static_cast<float>(std::clamp(pct / 100.0, 0.0, 1.0));
            ImGui::ProgressBar(progress, ImVec2(0.0f, 0.0f), "Progress");

            // Session Time
            ImGui::Text("Session Time: %.1fs", ptr->GetSessionTime());

            ImGui::Separator();

            // Phase Controls (wrap calls to be exception-safe)
            try {
                if (ImGui::Button("Start Phase 1", ImVec2(120, 0))) { ptr->StartPhase1(); }
                ImGui::SameLine();
                if (ImGui::Button("Start Phase 2", ImVec2(120, 0))) { ptr->StartPhase2(); }
                ImGui::SameLine();
                if (ImGui::Button("Start Phase 3", ImVec2(120, 0))) { ptr->StartPhase3(); }

                if (ImGui::Button("Start Full Controller", ImVec2(200, 0))) { ptr->StartFullController(); }

                ImGui::SameLine();
                ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(1.0f, 0.0f, 0.0f, 1.0f));
                if (ImGui::Button("EMERGENCY STOP", ImVec2(150, 0))) { ptr->EmergencyStop(); }
                ImGui::PopStyleColor();
            } catch (const std::exception& e) {
                std::cerr << "[Menu] Exception invoking SafeInjectionBridge action: " << e.what() << std::endl;
            } catch (...) {
                std::cerr << "[Menu] Unknown exception invoking SafeInjectionBridge action" << std::endl;
            }

            ImGui::Separator();

            // Error Display
            std::string lastError = ptr->GetLastError();
            if (!lastError.empty()) {
                ImGui::TextColored(ImVec4(1.0f, 0.5f, 0.0f, 1.0f), "Last Error:");
                ImGui::TextWrapped("%s", lastError.c_str());
            }

            // Result Display
            std::string lastResult = ptr->GetLastResult();
            if (!lastResult.empty()) {
                ImGui::TextColored(ImVec4(0.0f, 1.0f, 1.0f, 1.0f), "Last Result:");
                ImGui::TextWrapped("%s", lastResult.c_str());
            }
        } else {
            ImGui::TextColored(ImVec4(1.0f, 0.2f, 0.2f, 1.0f), "Status: Not initialized");
            ImGui::Text("Phase: N/A");
            ImGui::ProgressBar(0.0f, ImVec2(0.0f, 0.0f), "Progress");
            ImGui::Text("Session Time: 0.0s");
            ImGui::Separator();
            ImGui::TextWrapped("SafeInjectionBridge has not been created yet. Initialization has been scheduled in background.");
        }
    }

    bool IsSafeInjectionConnected() {
        return safeInjectionBridge && safeInjectionBridge->IsConnected();
    }
}
