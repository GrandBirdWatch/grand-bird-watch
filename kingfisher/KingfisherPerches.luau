-- The ASI supplies stable species-specific keys and one page of candidate sites. Luau owns
-- these blips so their cleanup can continue across native plugin reloads.
local ui = require("game_ui")
local visible, wanted = {}, {}
local receivedAt
local verify = 0
local lastCount, lastError
-- Stock waypoint style keeps the debug pins out of custom pause-map filters.
local waypoint = 0x85C4987B
local roostColor = vise.joaat("COLOR_GREEN")
local activityColor = vise.joaat("COLOR_YELLOW")
local function replace(rows)
    local upcoming = {}
    for _, row in ipairs(rows) do
        upcoming[row[1]] = row
    end
    wanted = upcoming
    receivedAt = nil
end
vise.events.on("kingfisher:perches", replace)
vise.on_tick(function(dt)
    if not next(wanted) and not next(visible) then return end
    if not vise.native.available() then return end
    ui.update()
    if next(wanted) then
        if not next(visible) and not vise.native.call("CAMERA::IS_SCREEN_FADED_IN", "->b") then return end
        -- The ASI sends updates on game time. Don't expire blips in a paused map.
        local now = vise.native.call("MISC::GET_GAME_TIMER", "->u32")
        receivedAt = receivedAt or now
        if (now-receivedAt)%4294967296 > 5000 then wanted = {} end
    end
    verify += dt
    local count = 0
    for key, id in visible do
        local row = wanted[key]
        if not row then
            ui.remove_blip(id)
            visible[key] = nil
        elseif verify >= 2 then
            local ok, x, y = pcall(vise.native.call, "MAP::GET_BLIP_COORDS", "i32->v3", id)
            if ok and math.abs(x-row[2]) < 0.5 and math.abs(y-row[3]) < 0.5 then
                count += 1
            elseif ok and x==0 and y==0 then
                ui.remove_blip(id)
                visible[key] = nil
            end
        end
    end
    if verify >= 2 then
        if count ~= lastCount then
            vise.log("KingfisherPerches: verified map positions " .. tostring(count))
            lastCount = count
        end
        verify = 0
    end
    local added = 0
    for key, row in wanted do
        if not visible[key] then
            local id, why = ui.blip({
                coords = {row[2], row[3], row[4]},
                style = waypoint,
                color = if row[5] == 1 then roostColor else activityColor,
            })
            if not id then
                if why~=lastError then vise.log("KingfisherPerches: blip failed " .. tostring(why)) end
                lastError=why
                return
            end
            lastError=nil
            visible[key] = id
            added += 1
            if added >= 3 then return end
        end
    end
end)
vise.on_unload(function(reason)
    if reason ~= "shutdown" then ui.close_all() end
end)
vise.log("KingfisherPerches: ready")
