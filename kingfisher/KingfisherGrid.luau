--!strict
-- Bird ID publishes all localized title and description hashes on its script
-- tick, before launch. This script owns the Progress photos independently.
local ASSET_HASH: {[string]: string} = {
    grid_kf_bird_photo = "0x5d98ec369243f54e",
    grid_gbw_nightheron_photo = "0x2d05a8a63dc48189",
    grid_gbw_blackbird_photo = "0x217de04c046c6392",
    grid_gbw_nightjar_photo = "0x28341599271ebd9e",
}
local CARDS = {
    {
        code = "kingfisher", description = 0x86452858,
        name = "grid_kf_bird_photo",
    },
    {
        code = "nightheron", description = 0x99EA2B30,
        name = "grid_gbw_nightheron_photo",
    },
    {
        code = "blackbird", description = 0xB8A7A31F,
        name = "grid_gbw_blackbird_photo",
    },
    {
        code = "nightjar", description = 0x25CBD71C,
        name = "grid_gbw_nightjar_photo",
    },
}

local pictures: {[string]: string} = {}
local pictureAttempts, pictureDelay = 0, 0
local generation = nil

vise.on_tick(function(dt: number)
    if not vise.gameui.available() then return end
    local provider = if vise.gameui.generation then vise.gameui.generation() else 0
    if generation ~= provider then
        table.clear(pictures)
        generation, pictureAttempts, pictureDelay = provider, 0, 0
    end
    if pictureAttempts >= 90 then return end
    pictureDelay -= dt
    if pictureDelay > 0 then return end
    pictureDelay = 2
    pictureAttempts += 1
    local done = true
    for _, card in ipairs(CARDS) do
        if pictures[card.code] then continue end
        local asset, reason = vise.gameui.picture_load("KingfisherGrid/" .. card.code .. ".jpg", card.name)
        if type(asset) == "string" then
            pictures[card.code] = asset
            if string.lower(asset) == ASSET_HASH[card.name] then
                vise.log("KingfisherGrid: picture ready " .. asset .. " " .. card.code)
            else
                vise.log("KingfisherGrid: unexpected picture key " .. asset .. " " .. card.code)
            end
        else
            done = false
            if pictureAttempts == 1 or pictureAttempts == 90 then
                vise.log("KingfisherGrid: picture unavailable " .. card.code .. " " .. tostring(reason))
            end
        end
    end
    if done then pictureAttempts = 90 end
end)

vise.on_unload(function(reason)
    if reason == "removed" then
        for _, key in pairs(pictures) do
            vise.gameui.picture_release(key)
        end
    end
end)
