--!strict
-- Story titles are registered by the ASI. Each optional card has a separate
-- description and picture, so missing artwork cannot block the other birds.
local SPARROW = 0x8B81E831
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
        zh = "普通翠鸟贴着水面疾飞时，蓝色的背羽一闪而过。它常在低枝上守候，发现小鱼便俯冲入水。捕到鱼后，它会飞回枝头，将鱼敲晕，再从鱼头开始吞下。",
        en = "A flash of blue just above the water often gives away a Common Kingfisher. It watches for small fish from a low branch, dives to catch one, then returns to stun it against the branch and swallow it headfirst.",
    },
    {
        code = "nightheron", description = 0x99EA2B30,
        name = "grid_gbw_nightheron_photo",
        zh = "傍晚，夜鹭常缩着脖子站在浅水边。等小鱼游近，它才猛地伸颈出击。成鸟头顶和背部乌黑，翅膀灰白，红色的眼睛十分醒目。",
        en = "At dusk, a Black-crowned Night Heron stands motionless at the water's edge, neck tucked in. When a fish swims close, it darts forward to strike. Look for the adult's black cap and back, pale gray wings and red eyes.",
    },
    {
        code = "blackbird", description = 0xB8A7A31F,
        name = "grid_gbw_blackbird_photo",
        zh = "乌鸫常在草地上跑几步，停下侧头寻找蚯蚓。清晨，雄鸟会飞到高处，仰头鸣唱。雄鸟全身乌黑，喙和眼圈橙黄。雌鸟羽色偏褐，喉胸部有浅色斑纹。",
        en = "A Chinese Blackbird runs a few steps across the grass, then cocks its head to look for worms. At dawn the male sings from a high perch. His orange-yellow bill and eye ring stand out against black plumage. Females are brown with a mottled throat.",
    },
    {
        code = "nightjar", description = 0x25CBD71C,
        name = "grid_gbw_nightjar_photo",
        zh = "白天，普通夜鹰伏在枝干或落叶间，灰褐相间的斑纹几乎和树皮融为一体。入夜后，远处会传来一串响亮的叫声。它展开修长的翅膀，在林缘追虫。喙虽短，嘴却能张得很宽。",
        en = "By day, the mottled feathers of a Grey Nightjar blend into bark or fallen leaves. At night its loud calls carry far. On long wings it twists after insects along the forest edge. Its short bill hides a surprisingly wide mouth.",
    },
}

local descriptions: {[string]: boolean} = {}
local pictures: {[string]: string} = {}
local textAttempts, pictureAttempts = 0, 0
local textDelay, pictureDelay = 0, 0
local bufferOut = buffer.create(256)

local function registerDescriptions(dt: number)
    if textAttempts >= 30 then return end
    textDelay -= dt
    if textDelay > 0 or not vise.gameui.available() or not vise.native.available() then return end
    textDelay = 1
    textAttempts += 1
    local n = vise.native.call("VISE::_GET_TEXT_LABEL", "u32,buf,i32->i32", SPARROW, bufferOut, 256)
    if n <= 0 and textAttempts < 6 then return end
    local chinese = n > 0 and buffer.readstring(bufferOut, 0, n) == "麻雀"
    local done = true
    for _, card in ipairs(CARDS) do
        if descriptions[card.code] then continue end
        local ok, err = vise.gameui.text_set(card.description, if chinese then card.zh else card.en)
        if ok then
            descriptions[card.code] = true
            vise.log("KingfisherGrid: description ready " .. (if chinese then "zh " else "en ") .. card.code)
        else
            done = false
            if textAttempts == 1 or textAttempts == 30 then
                vise.log("KingfisherGrid: description unavailable " .. card.code .. " " .. tostring(err))
            end
        end
    end
    if done then textAttempts = 30 end
end

vise.on_tick(function(dt: number)
    registerDescriptions(dt)
    if pictureAttempts >= 90 then return end
    pictureDelay -= dt
    if pictureDelay > 0 or not vise.gameui.available() then return end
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
