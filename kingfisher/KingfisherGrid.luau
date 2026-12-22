--!strict
-- Only the new Birds row refers to this picture. Never alias the Animals cover.
local NAME = "grid_kf_bird_photo"
local PHOTO = "KingfisherGrid/kingfisher.jpg"
local ASSET_HASH = {
    grid_kf_bird_photo = "0x5d98ec369243f54e",
}
-- The unlocked card reads this label independently of its title and picture.
local DESCRIPTION = 0x86452858 -- PROG_DISC_ANIMALS_KINGFISHER_DETAIL
local SPARROW = 0x8B81E831 -- use the same game language probe as the species name
local ZH = "普通翠鸟贴着水面疾飞时，蓝色的背羽一闪而过。它常在低枝上守候，发现小鱼便俯冲入水。捕到鱼后，它会飞回枝头，将鱼敲晕，再从鱼头开始吞下。"
local EN = "A flash of blue just above the water often gives away a Common Kingfisher. It watches for small fish from a low branch, dives to catch one, then returns to stun it against the branch and swallow it headfirst."
local descriptionReady = false
local textAttempts = 0
local textDelay = 0
local bufferOut = buffer.create(256)

local function registerDescription(dt: number)
    if descriptionReady or textAttempts >= 30 then return end
    textDelay -= dt
    if textDelay > 0 or not vise.gameui.available() then return end
    textDelay = 1
    textAttempts += 1
    local n = vise.native.call("VISE::_GET_TEXT_LABEL", "u32,buf,i32->i32", SPARROW, bufferOut, 256)
    if n <= 0 and textAttempts < 6 then return end
    local chinese = n > 0 and buffer.readstring(bufferOut, 0, n) == "麻雀"
    local ok, err = vise.gameui.text_set(DESCRIPTION, if chinese then ZH else EN)
    if ok then
        descriptionReady = true
        vise.log("KingfisherGrid: description ready " .. (if chinese then "zh" else "en"))
    elseif textAttempts == 1 or textAttempts == 30 then
        vise.log("KingfisherGrid: description unavailable " .. tostring(err))
    end
end

local key: string? = nil
local retry = 0
local attempts = 0

vise.on_tick(function(dt: number)
    registerDescription(dt)
    if key or attempts >= 90 then return end
    retry -= dt
    if retry > 0 then return end
    retry = 2
    local ui = vise.gameui
    if not ui.available() then return end
    attempts += 1
    local asset, reason = ui.picture_load(PHOTO, NAME)
    if type(asset) == "string" then
        key = asset
        if string.lower(asset) == ASSET_HASH[NAME] then
            vise.log("KingfisherGrid: picture ready " .. asset)
        else
            vise.log("KingfisherGrid: unexpected picture key " .. asset)
        end
    elseif attempts == 1 or attempts == 90 then
        vise.log("KingfisherGrid: picture unavailable " .. tostring(reason))
    end
end)

vise.on_unload(function(reason)
    if key and reason == "removed" then
        vise.gameui.picture_release(key)
    end
end)
