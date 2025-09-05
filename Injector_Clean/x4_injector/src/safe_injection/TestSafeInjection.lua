-- Test script for Safe Injection Strategy
-- Run this to test the complete safe injection process

DebugError("Starting X4 Safe Injection Test...")

-- Test Phase 1: Environment Validation
DebugError("=== PHASE 1: ENVIRONMENT VALIDATION ===")

local function testPhase1()
    local SafeInjector = {}
    SafeInjector.errorCount = 0
    SafeInjector.maxErrors = 5
    
    function SafeInjector.safeCall(func, funcName, ...)
        local success, result = pcall(func, ...)
        if not success then
            SafeInjector.errorCount = SafeInjector.errorCount + 1
            DebugError("SafeInjector." .. funcName .. " failed: " .. tostring(result))
            return nil, result
        end
        return result
    end
    
    -- Test basic X4 functions
    local tests = {
        {name = "Player", func = function() return Player ~= nil end},
        {name = "GetPlayerShip", func = function() return GetPlayerShip ~= nil end},
        {name = "GetGameTime", func = function() return GetGameTime ~= nil end},
        {name = "GetComponentData", func = function() return GetComponentData ~= nil end}
    }
    
    local results = {}
    for _, test in ipairs(tests) do
        local success, result = SafeInjector.safeCall(test.func, test.name)
        results[test.name] = {available = result or false, success = success}
        DebugError("Test " .. test.name .. ": " .. (result and "PASS" or "FAIL"))
    end
    
    return results
end

local phase1Results = testPhase1()

-- Test Phase 2: Basic Data Extraction
DebugError("=== PHASE 2: BASIC DATA EXTRACTION ===")

local function testPhase2()
    local results = {}
    
    -- Test player ship access
    local success, playerShip = pcall(GetPlayerShip)
    if success and playerShip then
        DebugError("Player ship found: " .. tostring(playerShip))
        results.playerShip = tostring(playerShip)
        
        -- Test basic ship data
        local shipTests = {"name", "sector", "position", "hull", "shield"}
        for _, property in ipairs(shipTests) do
            local propSuccess, propValue = pcall(GetComponentData, playerShip, property)
            if propSuccess then
                results["ship_" .. property] = tostring(propValue):sub(1, 100)
                DebugError("Ship " .. property .. ": " .. tostring(propValue):sub(1, 50))
            else
                DebugError("Failed to get ship " .. property)
            end
        end
    else
        DebugError("No player ship found or error accessing ship")
        results.error = "No player ship"
    end
    
    -- Test game time
    local timeSuccess, gameTime = pcall(GetGameTime)
    if timeSuccess then
        results.gameTime = tostring(gameTime)
        DebugError("Game time: " .. tostring(gameTime))
    end
    
    return results
end

local phase2Results = testPhase2()

-- Test Phase 3: Batch Operations (Simulated)
DebugError("=== PHASE 3: BATCH SIMULATION ===")

local function testPhase3()
    local batchResults = {}
    local operations = {
        {name = "player_money", func = function() return GetPlayerMoney and GetPlayerMoney() or "N/A" end},
        {name = "player_name", func = function() return GetPlayerName and GetPlayerName() or "N/A" end},
        {name = "game_state", func = function() return "active" end}
    }
    
    local successCount = 0
    local totalTime = 0
    
    for i, op in ipairs(operations) do
        local startTime = GetSystemTime and GetSystemTime() or 0
        local success, result = pcall(op.func)
        local endTime = GetSystemTime and GetSystemTime() or 0
        local duration = endTime - startTime
        
        totalTime = totalTime + duration
        
        if success then
            successCount = successCount + 1
            batchResults[op.name] = {
                success = true,
                result = tostring(result):sub(1, 100),
                duration = duration
            }
            DebugError("Batch op " .. op.name .. ": SUCCESS (" .. duration .. "ms)")
        else
            batchResults[op.name] = {
                success = false,
                error = tostring(result):sub(1, 100),
                duration = duration
            }
            DebugError("Batch op " .. op.name .. ": FAILED")
        end
    end
    
    local successRate = successCount / #operations
    return {
        operations = batchResults,
        successRate = successRate,
        totalTime = totalTime,
        averageTime = totalTime / #operations
    }
end

local phase3Results = testPhase3()

-- Final Summary
DebugError("=== INJECTION TEST SUMMARY ===")

local summary = {
    timestamp = GetSystemTime and GetSystemTime() or "unknown",
    phase1 = phase1Results,
    phase2 = phase2Results,
    phase3 = phase3Results
}

-- Count successes
local phase1Successes = 0
for _, result in pairs(phase1Results) do
    if result.available then phase1Successes = phase1Successes + 1 end
end

DebugError("Phase 1 - Environment validation: " .. phase1Successes .. " functions available")
DebugError("Phase 2 - Data extraction: " .. (phase2Results.playerShip and "SUCCESS" or "FAILED"))
DebugError("Phase 3 - Batch processing: " .. 
    string.format("%.1f%% success rate", (phase3Results.successRate or 0) * 100))

if phase1Successes >= 3 and phase2Results.playerShip then
    DebugError("OVERALL RESULT: SAFE INJECTION READY ✓")
    DebugError("Environment is suitable for full safe injection protocol")
else
    DebugError("OVERALL RESULT: INJECTION LIMITED ⚠")
    DebugError("Environment has limitations - use conservative extraction only")
end

-- Store results globally for engine access
_G.SafeInjectionTestResults = summary

return summary