-- The VISE Luau host survives native ASI reloads. It reference-counts
-- texture_set per script/key and releases the last owner on script unload.
-- Use hex strings: Luau numbers cannot preserve 64-bit TTDB keys.
-- Registry order matches the menu. Each triplet is body, alternate, wing.
local keys = {
    "FFF6669FB5C3A36E", "FFF1E38A030E8EC2", "FFF95CC73673841A",
    "FFEFE3A4FFC0C216", "FFF73654B427BD72", "FFF8B9BE9E17EC52",
    "FFEECD31BE94F776", "FFFAB12D616FF106", "FFF00FEC9A93484E",
    "FFF7AFC4A740A776", "FFFA928902C682AE", "FFF458CC5EBE86AA",
}
for i, key in ipairs(keys) do keys[i] = "0x" .. key end
local all = 4095
local loaded = 0
local online = false
local clock, retry, attempts = 0, 0, 0
local report, last, stopped = false, nil, false
local function publish(reason)
    local value = string.format("%03X", loaded)
    local line = value .. " " .. reason
    if line ~= last then
        vise.log("KingfisherPlumage: mask=" .. line)
        last = line
    end
    vise.events.emit("gbw:plumage", value)
    report = false
end

-- Only initiate reads after the native side has observed the current
-- provider serve this exact pool. Never request a missing page past EOF
-- from a pool left behind by an unloaded provider.
vise.events.on("gbw:pool", function(active)
    if active ~= 0 and active ~= 1 then return end
    if online ~= (active == 1) then
        online = active == 1
        attempts, retry = 0, clock
    end
    report = true
end)

vise.on_tick(function(dt)
    clock += dt
    if not online then
        if report then publish("cached") end
        return
    end
    if stopped or clock < retry or not vise.native.available() then
        if report then publish(if stopped then "unsupported" elseif loaded == all then "loaded" else "pending") end
        return
    end
    if not vise.gameui or type(vise.gameui.texture_set) ~= "function" then
        stopped = true
        publish("unsupported")
        return
    end
    local previous = loaded
    local why = "pending"
    -- Poll pending keys only. Recheck ownership after a long interval,
    -- as VISE can report another client's loaded set without retaining it.
    local recheck = previous == all
    for i, key in ipairs(keys) do
        local bit = bit32.lshift(1, i-1)
        if recheck or bit32.band(previous, bit) == 0 then
            local ok, ready, err = pcall(vise.gameui.texture_set, key)
            if ok and ready == true then
                loaded = bit32.bor(loaded, bit)
            else
                loaded = bit32.band(loaded, bit32.bnot(bit))
                if not ok or ready == nil then
                    why = if ok then tostring(err) else "error"
                    if not ok or why == "internal" or why == "not_supported" or why == "invalid_arg" then
                        stopped = true
                        break
                    end
                    if why == "out_of_memory" or why == "unavailable" then break end
                end
            end
        end
    end
    attempts = if loaded == all or loaded ~= previous then 0 else attempts+1
    retry = clock + (if loaded == all then 30 elseif stopped or attempts >= 20 then 10
                     elseif why ~= "pending" then 2 else 0.25)
    if report or previous ~= loaded or stopped or attempts == 1 or attempts == 20 then
        publish(if stopped then "unsupported" elseif loaded == all then "loaded" else why)
    end
end)
vise.log("KingfisherPlumage: ready")
