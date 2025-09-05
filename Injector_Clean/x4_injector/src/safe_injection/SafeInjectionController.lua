-- X4 Safe Injection Master Controller
-- Orchestrates the entire safe injection process with automatic progression

-- Load all phases
local SafeInjector = require('SafeInjector_Phase1')
local DataExtractor = require('SafeInjector_Phase2')
local BatchProcessor = require('SafeInjector_Phase3')

local MasterController = {}
MasterController.version = "1.0"
MasterController.currentPhase = 0
MasterController.sessionId = tostring(GetSystemTime())

-- Safety configuration
MasterController.config = {
    maxSessionTime = 300000,  -- 5 minutes max session
    maxMemoryUsage = 2 * 1024 * 1024,  -- 2MB max memory
    autoProgression = true,
    requireManualApproval = false,
    emergencyStopOnError = true
}

MasterController.session = {
    startTime = 0,
    phase1Results = nil,
    phase2Results = nil,
    phase3Results = nil,
    emergencyStops = 0,
    status = "not_started"
}

-- Initialize complete safe injection session
function MasterController.initialize()
    MasterController.session.startTime = GetSystemTime()
    MasterController.session.status = "initializing"
    
    DebugError("MasterController: Starting safe injection session " .. MasterController.sessionId)
    
    -- Phase 1: Environment validation
    MasterController.currentPhase = 1
    MasterController.session.status = "phase1_running"
    
    local phase1Result = SafeInjector.initialize()
    MasterController.session.phase1Results = phase1Result
    
    if phase1Result.safetyLevel == "unsafe" then
        MasterController.session.status = "aborted_unsafe"
        return {
            success = false,
            reason = "Environment validation failed - unsafe to proceed",
            phase1Results = phase1Result
        }
    end
    
    DebugError("MasterController: Phase 1 complete - Safety level: " .. phase1Result.safetyLevel)
    return phase1Result
end

-- Execute progressive data extraction
function MasterController.executePhase2(maxCategories)
    if MasterController.currentPhase < 1 then
        return {success = false, reason = "Must complete Phase 1 first"}
    end
    
    MasterController.currentPhase = 2
    MasterController.session.status = "phase2_running"
    
    maxCategories = maxCategories or (MasterController.session.phase1Results.safetyLevel == "safe" and 4 or 2)
    
    DebugError("MasterController: Starting Phase 2 - Progressive extraction (max categories: " .. maxCategories .. ")")
    
    local phase2Result = DataExtractor.progressiveExtract(maxCategories)
    MasterController.session.phase2Results = phase2Result
    
    if phase2Result.emergencyStop then
        MasterController.session.emergencyStops = MasterController.session.emergencyStops + 1
        MasterController.session.status = "phase2_emergency_stop"
        DebugError("MasterController: Phase 2 emergency stop at category: " .. phase2Result.emergencyStop)
        return phase2Result
    end
    
    DebugError("MasterController: Phase 2 complete - Categories processed: " .. phase2Result.categoriesProcessed)
    return phase2Result
end

-- Execute high-efficiency batch processing
function MasterController.executePhase3(cycles, operations)
    if MasterController.currentPhase < 2 then
        return {success = false, reason = "Must complete Phase 2 first"}
    end
    
    MasterController.currentPhase = 3
    MasterController.session.status = "phase3_running"
    
    -- Determine optimal parameters based on previous phases
    local safetyLevel = MasterController.session.phase1Results.safetyLevel
    local phase2Success = not MasterController.session.phase2Results.emergencyStop
    
    cycles = cycles or (safetyLevel == "safe" and phase2Success and 5 or 2)
    operations = operations or (safetyLevel == "safe" and 
        {"player_comprehensive", "ship_status", "sector_overview", "universe_state"} or
        {"player_comprehensive", "ship_status"})
    
    DebugError("MasterController: Starting Phase 3 - Batch processing (cycles: " .. cycles .. ")")
    
    local phase3Result = BatchProcessor.optimizedExtraction(cycles, operations)
    MasterController.session.phase3Results = phase3Result
    
    if phase3Result.results.emergencyStop then
        MasterController.session.emergencyStops = MasterController.session.emergencyStops + 1
        MasterController.session.status = "phase3_emergency_stop"
        DebugError("MasterController: Phase 3 emergency stop at cycle: " .. phase3Result.results.emergencyStop)
        return phase3Result
    end
    
    MasterController.session.status = "completed"
    DebugError("MasterController: Phase 3 complete - Session finished successfully")
    return phase3Result
end

-- Get comprehensive session summary
function MasterController.getSessionSummary()
    local currentTime = GetSystemTime()
    local sessionDuration = currentTime - MasterController.session.startTime
    
    local summary = {
        sessionId = MasterController.sessionId,
        version = MasterController.version,
        duration = sessionDuration,
        currentPhase = MasterController.currentPhase,
        status = MasterController.session.status,
        emergencyStops = MasterController.session.emergencyStops
    }
    
    -- Phase 1 summary
    if MasterController.session.phase1Results then
        summary.phase1 = {
            safetyLevel = MasterController.session.phase1Results.safetyLevel,
            errorCount = MasterController.session.phase1Results.errorCount,
            validationsPassed = 0
        }
        for _, validation in pairs(MasterController.session.phase1Results.validation) do
            if validation.available then
                summary.phase1.validationsPassed = summary.phase1.validationsPassed + 1
            end
        end
    end
    
    -- Phase 2 summary
    if MasterController.session.phase2Results then
        summary.phase2 = {
            categoriesProcessed = MasterController.session.phase2Results.categoriesProcessed,
            finalBatchSize = MasterController.session.phase2Results.finalBatchSize,
            throttleLevel = MasterController.session.phase2Results.finalThrottleLevel
        }
    end
    
    -- Phase 3 summary
    if MasterController.session.phase3Results then
        summary.phase3 = {
            totalOperations = MasterController.session.phase3Results.overallStats.totalOperations,
            successRate = MasterController.session.phase3Results.overallStats.successRate,
            throughput = MasterController.session.phase3Results.overallStats.throughput
        }
    end
    
    return summary
end

-- Execute full automated session
function MasterController.executeFullSession(config)
    config = config or {}
    
    -- Override default config if provided
    for k, v in pairs(config) do
        if MasterController.config[k] ~= nil then
            MasterController.config[k] = v
        end
    end
    
    local results = {}
    
    -- Phase 1: Initialize and validate
    results.phase1 = MasterController.initialize()
    if not results.phase1 or results.phase1.safetyLevel == "unsafe" then
        return {
            success = false,
            results = results,
            summary = MasterController.getSessionSummary()
        }
    end
    
    -- Phase 2: Progressive extraction
    results.phase2 = MasterController.executePhase2()
    if results.phase2 and results.phase2.emergencyStop and MasterController.config.emergencyStopOnError then
        return {
            success = false,
            results = results,
            summary = MasterController.getSessionSummary(),
            reason = "Phase 2 emergency stop"
        }
    end
    
    -- Phase 3: High-efficiency extraction
    results.phase3 = MasterController.executePhase3()
    
    local summary = MasterController.getSessionSummary()
    
    return {
        success = summary.status == "completed",
        results = results,
        summary = summary
    }
end

-- Export for use
_G.SafeInjectionController = MasterController

DebugError("SafeInjectionController loaded - Ready for safe X4 data extraction")

return MasterController