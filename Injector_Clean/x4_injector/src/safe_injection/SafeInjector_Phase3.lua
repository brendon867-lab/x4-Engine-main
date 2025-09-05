-- X4 Safe Injection Strategy - Phase 3: High-Efficiency Batch Processor
-- Maximizes data extraction efficiency while maintaining safety

local BatchProcessor = {}
BatchProcessor.config = {
    maxBatchSize = 50,
    minBatchSize = 5,
    adaptiveThrottling = true,
    errorThreshold = 0.1,  -- 10% error rate threshold
    performanceWindow = 100,  -- Track last 100 operations
    memoryLimit = 1024 * 1024,  -- 1MB memory limit for batch data
}

BatchProcessor.stats = {
    totalOperations = 0,
    successfulOperations = 0,
    totalTime = 0,
    recentPerformance = {},
    memoryUsage = 0
}

-- Memory-efficient data serialization
function BatchProcessor.serializeData(data, maxDepth)
    maxDepth = maxDepth or 3
    if maxDepth <= 0 then return "[max_depth_reached]" end
    
    local dataType = type(data)
    if dataType == "nil" then return "nil"
    elseif dataType == "boolean" or dataType == "number" then return tostring(data)
    elseif dataType == "string" then return string.sub(data, 1, 200)  -- Limit string length
    elseif dataType == "table" then
        local result = {}
        local count = 0
        for k, v in pairs(data) do
            count = count + 1
            if count > 20 then  -- Limit table entries
                result["...truncated"] = "[" .. (count - 20) .. " more entries]"
                break
            end
            result[tostring(k)] = BatchProcessor.serializeData(v, maxDepth - 1)
        end
        return result
    else
        return "[" .. dataType .. ": " .. tostring(data):sub(1, 50) .. "]"
    end
end

-- High-performance data extraction operations
local HighEfficiencyOperations = {
    -- Player data (very fast)
    player_comprehensive = function()
        local ship = GetPlayerShip()
        return {
            ship = ship,
            money = GetPlayerMoney(),
            name = GetPlayerName(),
            time = GetGameTime(),
            sector = ship and GetComponentData(ship, "sector"),
            position = ship and GetComponentData(ship, "position")
        }
    end,
    
    -- Ship status (fast)
    ship_status = function()
        local ship = GetPlayerShip()
        if not ship then return nil end
        return {
            name = GetComponentData(ship, "name"),
            hull = GetComponentData(ship, "hull"),
            shield = GetComponentData(ship, "shield"),
            speed = GetComponentData(ship, "speed"),
            mass = GetComponentData(ship, "mass")
        }
    end,
    
    -- Sector overview (medium speed)
    sector_overview = function()
        local ship = GetPlayerShip()
        local sector = ship and GetComponentData(ship, "sector")
        if not sector then return nil end
        return {
            name = GetComponentData(sector, "name"),
            objects = GetComponentData(sector, "objects"),
            class = GetComponentData(sector, "class")
        }
    end,
    
    -- Universe state (slower, high value)
    universe_state = function()
        return {
            factions = GetFactions(),
            time = GetGameTime(),
            player_reputation = GetPlayerReputation and GetPlayerReputation(),
            economy_state = GetEconomyState and GetEconomyState()
        }
    end
}

-- Batch execution with performance monitoring
function BatchProcessor.executeBatch(operationNames, batchSize)
    local startTime = GetSystemTime()
    local results = {}
    local errors = {}
    local operations = 0
    
    batchSize = math.min(batchSize or BatchProcessor.config.maxBatchSize, BatchProcessor.config.maxBatchSize)
    
    for _, opName in ipairs(operationNames) do
        if operations >= batchSize then break end
        
        local operation = HighEfficiencyOperations[opName]
        if operation then
            local opStartTime = GetSystemTime()
            local success, result = pcall(operation)
            local opEndTime = GetSystemTime()
            
            if success then
                results[opName] = BatchProcessor.serializeData(result)
                BatchProcessor.stats.successfulOperations = BatchProcessor.stats.successfulOperations + 1
            else
                errors[opName] = tostring(result):sub(1, 200)  -- Limit error message length
            end
            
            operations = operations + 1
            BatchProcessor.stats.totalOperations = BatchProcessor.stats.totalOperations + 1
            
            -- Track performance
            local opDuration = opEndTime - opStartTime
            table.insert(BatchProcessor.stats.recentPerformance, {
                operation = opName,
                duration = opDuration,
                success = success
            })
            
            -- Maintain performance window
            if #BatchProcessor.stats.recentPerformance > BatchProcessor.config.performanceWindow then
                table.remove(BatchProcessor.stats.recentPerformance, 1)
            end
        end
    end
    
    local endTime = GetSystemTime()
    local totalDuration = endTime - startTime
    BatchProcessor.stats.totalTime = BatchProcessor.stats.totalTime + totalDuration
    
    return {
        results = results,
        errors = errors,
        operations = operations,
        duration = totalDuration,
        averageOpTime = operations > 0 and totalDuration / operations or 0,
        errorRate = operations > 0 and #errors / operations or 0
    }
end

-- Adaptive batch sizing based on performance
function BatchProcessor.getOptimalBatchSize()
    if #BatchProcessor.stats.recentPerformance < 10 then
        return BatchProcessor.config.minBatchSize
    end
    
    -- Calculate recent success rate and average duration
    local recentSuccesses = 0
    local totalDuration = 0
    for _, perf in ipairs(BatchProcessor.stats.recentPerformance) do
        if perf.success then recentSuccesses = recentSuccesses + 1 end
        totalDuration = totalDuration + perf.duration
    end
    
    local successRate = recentSuccesses / #BatchProcessor.stats.recentPerformance
    local avgDuration = totalDuration / #BatchProcessor.stats.recentPerformance
    
    -- Adaptive sizing logic
    local optimalSize = BatchProcessor.config.minBatchSize
    
    if successRate > 0.95 and avgDuration < 50 then
        -- High success, fast operations - increase batch size
        optimalSize = BatchProcessor.config.maxBatchSize
    elseif successRate > 0.85 and avgDuration < 100 then
        -- Good performance - moderate batch size
        optimalSize = math.floor(BatchProcessor.config.maxBatchSize * 0.7)
    elseif successRate > 0.7 then
        -- Acceptable performance - conservative batch size
        optimalSize = math.floor(BatchProcessor.config.maxBatchSize * 0.4)
    else
        -- Poor performance - minimal batch size
        optimalSize = BatchProcessor.config.minBatchSize
    end
    
    return optimalSize
end

-- Main extraction cycle with automatic optimization
function BatchProcessor.optimizedExtraction(cycles, customOperations)
    local allResults = {}
    local performanceMetrics = {}
    
    cycles = cycles or 3
    local operations = customOperations or {"player_comprehensive", "ship_status", "sector_overview"}
    
    for cycle = 1, cycles do
        local batchSize = BatchProcessor.getOptimalBatchSize()
        local batchResult = BatchProcessor.executeBatch(operations, batchSize)
        
        allResults["cycle_" .. cycle] = batchResult
        
        -- Performance metrics
        performanceMetrics[cycle] = {
            batchSize = batchSize,
            duration = batchResult.duration,
            operations = batchResult.operations,
            errorRate = batchResult.errorRate,
            throughput = batchResult.operations / (batchResult.duration / 1000)  -- ops per second
        }
        
        -- Emergency brake if error rate too high
        if batchResult.errorRate > BatchProcessor.config.errorThreshold then
            allResults.emergencyStop = cycle
            break
        end
        
        -- Brief pause between cycles for system stability
        local pauseStart = GetSystemTime()
        while GetSystemTime() - pauseStart < 50 do end  -- 50ms pause
    end
    
    -- Calculate overall statistics
    local totalOps = BatchProcessor.stats.totalOperations
    local successRate = totalOps > 0 and BatchProcessor.stats.successfulOperations / totalOps or 0
    local avgTime = totalOps > 0 and BatchProcessor.stats.totalTime / totalOps or 0
    
    return {
        results = allResults,
        performanceMetrics = performanceMetrics,
        overallStats = {
            totalOperations = totalOps,
            successRate = successRate,
            averageOperationTime = avgTime,
            throughput = avgTime > 0 and 1000 / avgTime or 0
        }
    }
end

return BatchProcessor