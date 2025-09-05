-- X4 Safe Injection Strategy - Phase 1: Connection Validation
-- This script establishes safe connection and validates environment before data extraction

local SafeInjector = {}
SafeInjector.version = "1.0"
SafeInjector.status = "initializing"
SafeInjector.errorCount = 0
SafeInjector.maxErrors = 5
SafeInjector.connected = false

-- Safety wrapper for all operations
function SafeInjector.safeCall(func, funcName, ...)
    local success, result = pcall(func, ...)
    if not success then
        SafeInjector.errorCount = SafeInjector.errorCount + 1
        DebugError("SafeInjector." .. funcName .. " failed: " .. tostring(result))
        if SafeInjector.errorCount >= SafeInjector.maxErrors then
            SafeInjector.status = "error_limit_exceeded"
            return nil, "Too many errors, stopping injection"
        end
        return nil, result
    end
    return result
end

-- Validate X4 environment is safe for injection
function SafeInjector.validateEnvironment()
    local checks = {
        {name = "Player", test = function() return Player ~= nil end},
        {name = "GetComponentData", test = function() return GetComponentData ~= nil end},
        {name = "GetGameTime", test = function() return GetGameTime ~= nil end},
        {name = "DebugError", test = function() return DebugError ~= nil end},
        {name = "ConvertStringTo64Bit", test = function() return ConvertStringTo64Bit ~= nil end}
    }
    
    local results = {}
    for _, check in ipairs(checks) do
        local success, isAvailable = SafeInjector.safeCall(check.test, "validate_" .. check.name)
        results[check.name] = {available = isAvailable or false, success = success}
    end
    
    return results
end

-- Test basic game state access
function SafeInjector.testBasicAccess()
    local tests = {}
    
    -- Test player access (safest)
    local playerShip = SafeInjector.safeCall(GetPlayerShip, "GetPlayerShip")
    tests.playerShip = {result = playerShip ~= nil, value = tostring(playerShip)}
    
    -- Test time access (very safe)
    local gameTime = SafeInjector.safeCall(GetGameTime, "GetGameTime")
    tests.gameTime = {result = gameTime ~= nil, value = tostring(gameTime)}
    
    -- Test player sector (safe)
    if playerShip then
        local sector = SafeInjector.safeCall(GetComponentData, "GetPlayerSector", playerShip, "sector")
        tests.playerSector = {result = sector ~= nil, value = tostring(sector)}
    end
    
    return tests
end

-- Initialize safe injection
function SafeInjector.initialize()
    SafeInjector.status = "validating"
    
    -- Step 1: Validate environment
    local envValidation = SafeInjector.validateEnvironment()
    
    -- Step 2: Test basic access
    local basicTests = SafeInjector.testBasicAccess()
    
    -- Step 3: Determine safety level
    local safetyLevel = "unknown"
    if envValidation.Player and envValidation.Player.available and 
       envValidation.GetComponentData and envValidation.GetComponentData.available then
        if basicTests.playerShip and basicTests.playerShip.result then
            safetyLevel = "safe"
        else
            safetyLevel = "limited"
        end
    else
        safetyLevel = "unsafe"
    end
    
    SafeInjector.status = "initialized"
    SafeInjector.safetyLevel = safetyLevel
    
    return {
        status = SafeInjector.status,
        safetyLevel = safetyLevel,
        errorCount = SafeInjector.errorCount,
        validation = envValidation,
        basicTests = basicTests
    }
end

return SafeInjector