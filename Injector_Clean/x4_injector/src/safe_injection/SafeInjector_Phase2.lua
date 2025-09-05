-- X4 Safe Injection Strategy - Phase 2: Progressive Data Extraction
-- Extracts data in safe increments with automatic throttling and error recovery

local DataExtractor = {}
DataExtractor.batchSize = 10  -- Start small
DataExtractor.delay = 100     -- 100ms between operations
DataExtractor.throttleLevel = 1

-- Data extraction categories (ordered by safety)
local ExtractionCategories = {
    {
        name = "player_basic",
        priority = 1,
        operations = {
            {name = "player_ship", func = function() return GetPlayerShip() end},
            {name = "player_money", func = function() return GetPlayerMoney() end},
            {name = "game_time", func = function() return GetGameTime() end},
            {name = "player_name", func = function() return GetPlayerName() end}
        }
    },
    {
        name = "player_location",
        priority = 2,
        operations = {
            {name = "player_sector", func = function() 
                local ship = GetPlayerShip()
                return ship and GetComponentData(ship, "sector") or nil
            end},
            {name = "player_position", func = function()
                local ship = GetPlayerShip()
                return ship and GetComponentData(ship, "position") or nil
            end}
        }
    },
    {
        name = "ship_data",
        priority = 3,
        operations = {
            {name = "ship_name", func = function()
                local ship = GetPlayerShip()
                return ship and GetComponentData(ship, "name") or nil
            end},
            {name = "ship_hull", func = function()
                local ship = GetPlayerShip()
                return ship and GetComponentData(ship, "hull") or nil
            end},
            {name = "ship_shield", func = function()
                local ship = GetPlayerShip()
                return ship and GetComponentData(ship, "shield") or nil
            end}
        }
    },
    {
        name = "sector_scan",
        priority = 4,
        operations = {
            {name = "sector_objects", func = function()
                local ship = GetPlayerShip()
                local sector = ship and GetComponentData(ship, "sector")
                return sector and GetComponentData(sector, "objects") or nil
            end}
        }
    }
}

-- Safe extraction with automatic throttling
function DataExtractor.safeExtract(operation)
    local startTime = GetSystemTime()
    
    -- Add artificial delay for safety
    if DataExtractor.delay > 0 then
        local targetTime = startTime + DataExtractor.delay
        while GetSystemTime() < targetTime do
            -- Busy wait (could be replaced with proper sleep if available)
        end
    end
    
    local success, result = pcall(operation.func)
    local endTime = GetSystemTime()
    local duration = endTime - startTime
    
    -- Adaptive throttling based on performance
    if duration > 500 then  -- If operation took >500ms
        DataExtractor.throttleLevel = math.min(DataExtractor.throttleLevel + 1, 5)
        DataExtractor.delay = DataExtractor.delay * 1.5
    elseif duration < 50 and DataExtractor.throttleLevel > 1 then  -- If fast and throttled
        DataExtractor.throttleLevel = math.max(DataExtractor.throttleLevel - 1, 1)
        DataExtractor.delay = math.max(DataExtractor.delay * 0.8, 50)
    end
    
    return {
        success = success,
        result = success and result or nil,
        error = not success and result or nil,
        duration = duration,
        throttleLevel = DataExtractor.throttleLevel
    }
end

-- Extract data by category with safety limits
function DataExtractor.extractCategory(categoryName, maxOperations)
    local category = nil
    for _, cat in ipairs(ExtractionCategories) do
        if cat.name == categoryName then
            category = cat
            break
        end
    end
    
    if not category then
        return {error = "Category not found: " .. categoryName}
    end
    
    local results = {}
    local operationCount = 0
    local maxOps = maxOperations or #category.operations
    
    for _, operation in ipairs(category.operations) do
        if operationCount >= maxOps then break end
        
        local extractResult = DataExtractor.safeExtract(operation)
        results[operation.name] = extractResult
        
        operationCount = operationCount + 1
        
        -- Emergency stop if errors accumulate
        if not extractResult.success then
            local errorCount = 0
            for _, r in pairs(results) do
                if not r.success then errorCount = errorCount + 1 end
            end
            if errorCount >= 3 then
                results.emergencyStop = true
                break
            end
        end
    end
    
    return {
        category = categoryName,
        results = results,
        operationCount = operationCount,
        throttleLevel = DataExtractor.throttleLevel,
        averageDelay = DataExtractor.delay
    }
end

-- Progressive extraction starting with safest data
function DataExtractor.progressiveExtract(maxCategories)
    local extractionResults = {}
    local categoriesProcessed = 0
    local maxCats = maxCategories or 2  -- Start conservative
    
    -- Sort categories by priority (safest first)
    table.sort(ExtractionCategories, function(a, b) return a.priority < b.priority end)
    
    for _, category in ipairs(ExtractionCategories) do
        if categoriesProcessed >= maxCats then break end
        
        local categoryResult = DataExtractor.extractCategory(category.name, DataExtractor.batchSize)
        extractionResults[category.name] = categoryResult
        
        categoriesProcessed = categoriesProcessed + 1
        
        -- Stop if emergency stop triggered
        if categoryResult.results.emergencyStop then
            extractionResults.emergencyStop = category.name
            break
        end
        
        -- Dynamic safety adjustment
        local successRate = 0
        local totalOps = 0
        for _, result in pairs(categoryResult.results) do
            if type(result) == "table" and result.success ~= nil then
                totalOps = totalOps + 1
                if result.success then successRate = successRate + 1 end
            end
        end
        
        if totalOps > 0 then
            successRate = successRate / totalOps
            if successRate < 0.8 then  -- Less than 80% success
                DataExtractor.batchSize = math.max(DataExtractor.batchSize - 2, 3)
                break  -- Stop extraction for safety
            elseif successRate > 0.95 then  -- Greater than 95% success
                DataExtractor.batchSize = math.min(DataExtractor.batchSize + 1, 20)
            end
        end
    end
    
    return {
        extractionResults = extractionResults,
        categoriesProcessed = categoriesProcessed,
        finalBatchSize = DataExtractor.batchSize,
        finalThrottleLevel = DataExtractor.throttleLevel
    }
end

return DataExtractor