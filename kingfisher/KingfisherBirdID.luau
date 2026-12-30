-- GBW Bird ID. Adapted from ViceGarage v0.6.0 src/app.luau (MIT).
--[[
MIT License

Copyright (c) 2026 ViceGarage

Permission is hereby granted, free of charge, to any person obtaining a copy
of this software and associated documentation files (the "Software"), to deal
in the Software without restriction, including without limitation the rights
to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all
copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
SOFTWARE.
]]
local g = vise.gameui
local function say(s: string) vise.log("KingfisherBirdID: " .. s) end
local hasKit, UI = pcall(require, "ui_kit")
if not hasKit then UI = nil end
local Draw: any, Input: any = UI and UI.draw, UI and UI.input
local hasGame, Game = pcall(require, "ui_kit_game")

-- ViceGarage: in-hand surface and both phone hands.
local W, H = 690, 1206
local NATIVE = {
    model = "0xC9C4698B309482AE", right = "0x562E4C2A72A20A2F", left = "0xECDA45FE2912BC38", make = "0x1C97BB4B57671734", drop = "0xB349B42239365CDF",
    -- The setter executes but always returns 1. Verify with the independent getter.
    put = "0x8322B5196D98C143", -- vise-validate: ignore
    shown = "0x05DB53CE80F94EE6", into = "0xD72A98A81AAF321E", modelOf = "0x6DEF2C9A2589560C",
    dead = "0x18AFB44582A4E077", dying = "0x8056C6514B649B62", exists = "0xD1F0E9882BD42914",
    ped = "0x6471F11FF69D8A77", off = "0xF863094301664992", enable = "0xA29B3EAACAEDDFDA",
    voice = "0xA05C61368D6F8DCA", ambient = "0x66F840526F8D374B", timer = "0x582C0998B0981713",
    task = "0x79CD772A880E4147", anim = "0x593B6EB7211B62A3", bone = "0x3893EDB145357016",
    context = "0x56C92433B5671DD7", previous = "0x897996699400483D",
}
local function call(name: string, sig: string, ...: any): any
    local ok, r = pcall(vise.native.call, NATIVE[name], sig, ...)
    return if ok then r else nil
end
local function alive(h: any): boolean
    if not h then return false end
    local ok, valid = pcall(vise.native.handle_valid, h)
    return ok and valid == true
end

local surface, phone, before, drawn = -1, nil :: any, nil :: any, 0
local confirmed, readback, submitted = false, nil :: any, false
local retry, problem, toldPaint, pendingFrames = 0, "", false, 0

local function phoneInHand(): any
    local me = call("ped", "->h")
    if not alive(me) then return nil end
    local model = call("model", "h->u32", me)
    for _, hand in ipairs({ "right", "left" }) do
        local e = call(hand, "h->h", me)
        if alive(e) and type(model) == "number" and model ~= 0 and call("modelOf", "h->u32", e) == model then return e end
    end
    return nil
end
local function status()
    return " frames=" .. drawn .. " target=" .. surface .. " original=" .. tostring(before)
        .. " readback=" .. tostring(readback)
end
local function giveBack(yielded: boolean?)
    if submitted and alive(phone) then
        local now = call("shown", "h,i32->i32", phone, 0)
        -- Revoke a delayed submission too, but never write over a new owner.
        if now == surface or (not yielded and (now == before or now == nil or now < 0)) then
            call("put", "h,i32,i32->i32", phone, 0, before)
        end
    end
    if surface > 0 then call("drop", "i32->", surface) end
    surface, phone, before, drawn = -1, nil, nil, 0
    confirmed, readback, submitted, retry, pendingFrames = false, nil, false, 0, 0
end

-- The game binds asynchronously. Keep drawing after submission. A stale
-- getter must not tear down the app before the phone can present a frame.
local function show(e: any, now: number, paint: () -> ()): string
    if e == nil then return "no handset" end
    if surface < 0 then
        if now < retry then return problem end
        local id = call("make", "i32,i32,i32,b->i32", W, H, 28, false)
        -- 0 is the main script HUD on 1.0.2.1. Never draw our page there.
        if type(id) ~= "number" or id <= 0 then
            retry = now + 0.25
            return "allocate " .. tostring(id)
        end
        surface, phone, drawn = id, e, 0
    end
    if submitted then
        readback = call("shown", "h,i32->i32", e, 0)
        if readback == surface then
            if not confirmed then say("display bound" .. status()) end
            confirmed, pendingFrames = true, 0
        elseif confirmed and type(readback) == "number" and readback > 0 and readback ~= before then
            -- Only a previously confirmed binding can be lost to a new
            -- target. During startup the phone may report a third buffer.
            return "another target"
        else
            if confirmed then say("display pending" .. status()) end
            confirmed = false
        end
    end
    if not pcall(vise.native.call, NATIVE.into, "i32->", surface) then return "select target" end
    local ok, why = pcall(paint)
    call("into", "i32->", 0) -- GET_DEFAULT_SCRIPT_RENDERTARGET_RENDER_ID is constant 0 in this build.
    if not ok then
        if not toldPaint then toldPaint = true say("drawing failed: " .. tostring(why)) end
        return "paint"
    end
    drawn += 1
    if drawn < 3 then return "warming up" end
    if not submitted then
        before = call("shown", "h,i32->i32", e, 0)
        if type(before) ~= "number" or before < 0 or before == surface then return "no original target" end
        submitted = call("put", "h,i32,i32->i32", e, 0, surface) == 1
        if not submitted then return "submit failed" end
        say("display submitted" .. status())
    elseif not confirmed then
        -- An old target (observed 35) can outlive the first write. Only
        -- resubmit a painted frame to that target while we own this session.
        pendingFrames += 1
        if readback == before and (pendingFrames==3 or pendingFrames==9 or pendingFrames==22) then
            local ok = call("put","h,i32,i32->i32",e,0,surface) == 1
            say("display retry=" .. tostring(ok) .. status())
        end
    end
    return if confirmed then "bound" else "awaiting readback"
end

local function words(t: string, x: number, y: number, cap: number, face: string, c: any, align: string?, room: number?): number
    local size = Draw.cap_size(cap, face)
    local w = Draw.measure(t, size, face)
    if room and w > room then
        size *= room / w
        -- The scaled size can select a different atlas face.
        w = Draw.measure(t, size, face)
        if w > room then size *= room / w end
        w = math.min(room,w)
    end
    Draw.text(t, x, y, { size = size, face = face, color = c, align = align, capline = true })
    return w
end

local PHONE_KEYS = {
    up = {0x911CB09E, 0x0DC15ADD, 0x6319DB71},
    down = {0x4403F97F, 0xB1DA5574, 0x05CA7C52},
    left = {0xAD7FCC5B, 0x1AF81D9E, 0xA65EBAB4},
    right = {0x65F9EC5B, 0x82A9B758, 0xDEB34313},
    accept = {0x43DBF61F, 0x37933367, 0xC7B5340A},
    alt = {0xFBD7B3E6, 0xA4DB0458, 0x6DB8C62F},
    extra = {0xD596CFB0, 0x771D6E13, 0x7C0162C0},
    back = {0x308588E6, 0x22A3B800, 0x156F7119},
}
-- End ViceGarage helpers.

if not (Draw and Input and hasGame and g and g.phone and g.phone.app_add and g.phone.app_remove
        and g.phone.app_poll and g.phone.is_open and g.phone.screen_state and g.phone.overlay_set and g.picture_load) then
    say("VISE phone events or UI kit unavailable")
    return
end

-- Use the game's mapped GAME_MENU, SCRIPT_PAD and FRONTEND actions. The
-- title owns keyboard translation, device switching and all button glyphs.
Game.install(UI)
Input.keyboard(false)
for action in pairs(PHONE_KEYS) do Input.bind(action, nil, {}) end

local observed, masked = {}, {}
local reading, backHeld, returning = false, false, nil
-- An overlay holds VISE page turns, but the title still dispatches Accept
-- to the tile underneath. Intercept only Home's LaunchFocusedApp Select.
-- The watch is shared by hash. Never poll or drain another owner's count.
local Home = {held=false, retry=0}
function Home.capture(active,dt)
    if not active then Home.retry=0 end
    if active==Home.held or not g.phone.select_watch then return end
    if active and Home.retry>0 then
        Home.retry-=dt
        return
    end
    local ok,result=pcall(g.phone.select_watch,0xE15DE0A1,active)
    if ok and result==true then
        Home.held,Home.retry=active,0
        say("scanner=20 home launch blocked="..tostring(active))
    elseif active then
        if Home.retry==0 then say("home launch watch unavailable, using phone controls") end
        Home.retry=2
    end
end
local function forgetControls()
    -- Masks are frame-local. Never enable a control outside our own phone
    -- tick: the next owner may have deliberately disabled that same action.
    reading, backHeld, returning = false, false, nil
    Home.capture(false)
    table.clear(masked)
end
local function debounceBack()
    -- Consume the release edge too. The native home below us can close on
    -- that edge even if the application handled the press itself.
    for _, h in ipairs(PHONE_KEYS.back) do
        pcall(vise.native.call, "0xDD8467BEF78551EA", "i32,u32->", 0, h)
    end
end
local function returningHome(dt)
    -- We still own this handset. Only sample the native Back actions,
    -- never the next app's confirmation, navigation or gameplay actions.
    local down = false
    for _, h in ipairs(PHONE_KEYS.back) do
        call("enable", "i32,u32->", 0, h)
        local ok, held = pcall(vise.native.call, "0x6A8DA5B50C5DE432", "i32,u32->b", 0, h)
        if ok and held == true then down = true end
        call("off", "i32,u32,b->", 0, h, false)
    end
    returning -= dt
    if down and returning > 0 then return false end
    debounceBack()
    return true
end
local function readControls(dt, settle)
    Home.capture(true,dt)
    Game.next_tick()
    -- Revisit only the phone actions that this app owned last frame.
    for _, h in ipairs(masked) do call("enable", "i32,u32->", 0, h) end
    table.clear(masked)
    if settle or not reading then Input.settle() else Input.poll(dt) end
    reading = true
end
local function maskControls()
    -- ViceGarage's phoneDeaf covers the entire phone grid, even on idle
    -- and release frames. An edge can arrive after this tick's input poll.
    for _, hashes in pairs(PHONE_KEYS) do
        for _, h in ipairs(hashes) do
            if pcall(vise.native.call, NATIVE.off, "i32,u32,b->", 0, h, false) then
                table.insert(masked, h)
            end
        end
    end
    if backHeld and not Input.held("back") then debounceBack() end
    backHeld = Input.held("back")
end

-- 1.0.2.1. Discovery order, then birds outside the story list. 64-bit
-- identifiers stay strings from GET_ENTITY_MODEL all the way to the lookup.
-- Model IDs from VISE ped_catalog_data.hpp, derived from ACDevkit/Kerosene
-- (MIT, see THIRD_PARTY.md). Last 4 kinds are catalogue-only in build 930.
local birds = {
    { "美洲蛇鹈", "Anhinga", "water", 0x73FC7C74, "20637CADD3E166C4" }, -- anhinga_anhinga
    { "美洲仓鸮", "American Barn Owl", "owl", 0xF50C5205, "06AE53F9F9416B58" }, -- owl_barnamerican
    { "美洲鸦", "American Crow", "harsh", 0x5596EC3D, "1EB9238F686A8FFC" }, -- crow_american
    { "美洲红鹳", "American Flamingo", "honk", 0x250B3F7A, "F54FE917BD4C3602" }, -- flamingo_american
    { "美洲金翅雀", "American Goldfinch", "chirp", 0x29B9DFD5, "50781DF9655BC276" }, -- finch_goldamerican
    { "美式北京鸭", "American Pekin Duck", "duck", 0x251BB470, "F85DA27F7CF047AE" }, -- duck_pekinamerican
    { "美洲知更鸟", "American Robin", "song", 0xF2913183, "4AA229ACA02A13CB" }, -- robin_american
    { "美洲白鹮", "American White Ibis", "water", 0xD2BB603F, "B778A297C781F9F8" }, -- ibis_whiteamerican
    { "美洲白鹈鹕", "American White Pelican", "water", 0xA25587D6, "BA88840521297B20" }, -- pelican_whiteamerican
    { "白头海雕", "Bald Eagle", "hawk", 0x70032674, "417BD40508A721A1", "30DC2BA6D8C7D817", "440C3D008AEB6DAF", "D0EC2CA8803C2C63" }, -- eagle_bald
    { "卡罗来纳山雀", "Carolina Chickadee", "chirp", 0xCACA9025, "F4023397EF3B54C1" }, -- chickadee_carolina
    { "美洲黑鹫", "Black Vulture", "hiss", 0x82536152, "5A35DA930DAC25E3" }, -- vulture_black
    { "佛罗里达蓝松鸦", "Florida Blue Jay", "harsh", 0x37B83A0A, "756FFE347C563523" }, -- jay_blueflorida
    { "蓝黄金刚鹦鹉", "Blue-and-Yellow Macaw", "parrot", 0x574144C5, "E6BB03754CFEC831" }, -- parrot_macawblueyellow
    { "红嘴巨燕鸥", "Caspian Tern", "gull", 0xE992EE83, "2F357042A15FAD2D" }, -- tern_caspian
    { "普通潜鸟", "Common Loon", "long", 0x7A8B913F, "94C42965DC9945D4" }, -- loon_common
    { "凤头卡拉鹰", "Crested Caracara", "harsh", 0x0266FDF6, "CB7E79FB88843E3B" }, -- caracara_crestednorthern
    { "古巴鸡", "Cubalaya Chicken", "hen", 0x07CEA999, "389F3B73FB0A0D87", "502A0DAC6F986643" }, -- chicken_cubalaya
    { "双冠鸬鹚", "Double-crested Cormorant", "water", 0x35837F52, "CF12CC90403B0EC9" }, -- cormorant_doublecrested
    { "东部褐鹈鹕", "Eastern Brown Pelican", "water", 0x23703141, "D955E0D015E02B62" }, -- pelican_browneastern
    { "东部大雕鸮", "Eastern Great Horned Owl", "owl", 0xCD829785, "428AC324A19BFBBA" }, -- owl_hornedgreateastern
    { "彩鹮", "Glossy Ibis", "water", 0x4EC70A32, "C9F1FF591AA8C2E2" }, -- ibis_glossy
    { "金雕", "Golden Eagle", "hawk", 0x7C7681E7, "03BB33360683F90B" }, -- eagle_golden
    { "大蓝鹭", "Great Blue Heron", "water", 0xC76702D8, "EC7925849ED0145C" }, -- heron_bluegreat
    { "大白鹭", "Great Egret", "water", 0x1F5018C9, "66AF9CE05E7DB99C" }, -- egret_great
    { "美洲银鸥", "American Herring Gull", "gull", 0x0B5AFFDA, "F531FC253EC0DCAA" }, -- gull_herringamerican
    { "家朱雀", "House Finch", "song", 0x9C1FD4CC, "6380BA3264E90DFF" }, -- finch_house
    { "麻雀", "House Sparrow", "chirp", 0x8B81E831, "984A14C449F3CDB2" }, -- sparrow_house
    { "蓝孔雀", "Indian Peafowl", "long", 0x31043138, "5346443AEC578397" }, -- peafowl_indian
    { "双领鸻", "Killdeer", "whistle", 0x7E11FCBC, "0972600D7E9EA1EC" }, -- killdeer_generic
    { "笑鸥", "Laughing Gull", "gull", 0x4F586774, "2804EC5DF4CCB358" }, -- gull_laughing
    { "来航鸡", "Leghorn Chicken", "hen", 0xC412574D, "D4B6BD5542F359A2", "3851359D5123190C" }, -- chicken_leghorn
    { "丽色军舰鸟", "Magnificent Frigatebird", "water", 0xC1717516, "C5B27CA43A97C6F4" }, -- frigatebird_magnificent
    { "和尚鹦鹉", "Monk Parakeet", "parrot", 0xFBAFEB0D, "698E5BAC8D94EA77" }, -- parakeet_monk
    { "橙腹拟鹂", "Baltimore Oriole", "song", 0xCB9E409A, "BA83FD7BCC9015C9" }, -- oriole_baltimore
    { "北美红雀", "Northern Cardinal", "whistle", 0x1543A59F, "79B88D477D9BB0D3" }, -- cardinal_northern
    { "北方塘鹅", "Northern Gannet", "water", 0xA6ED44DA, "794B7CF4C221BC3C" }, -- gannet_northern
    { "北美嘲鸫", "Northern Mockingbird", "song", 0x9C02E9F5, "7FAA4948BF9821A5" }, -- mockingbird_northern
    { "圃拟鹂", "Orchard Oriole", "song", 0xD70829B9, "C4E07D71B2C0169C" }, -- oriole_orchard
    { "美洲游隼", "American Peregrine Falcon", "hawk", 0x5B723672, "47848F158B3BCBB2" }, -- falcon_peregrineamerican
    { "美洲紫水鸡", "American Purple Gallinule", "water", 0xDAA2F025, "A89CE0D2D897711A" }, -- gallinule_purpleamerican
    { "红腹啄木鸟", "Red-bellied Woodpecker", "drum", 0x86E79B81, "0A7F85B3E3323FAE" }, -- woodpecker_redbellied
    { "红顶啄木鸟", "Red-cockaded Woodpecker", "drum", 0x0032EC29, "46BD640CDD63D62D" }, -- woodpecker_cockadedred
    { "红冠亚马逊鹦鹉", "Red-crowned Amazon", "parrot", 0x6B0D5E1B, "86D61B446B73A0F8" }, -- parrot_amazonredcrowned
    { "红肩鵟", "Red-shouldered Hawk", "hawk", 0xD191726A, "1B875A15A0B28457" }, -- hawk_shoulderedred
    { "红尾鵟", "Red-tailed Hawk", "hawk", 0x9107C3C0, "2921491F2AC19A7B" }, -- hawk_tailedredeastern
    { "岩鸽", "Rock Pigeon", "coo", 0x333AD4E7, "C938B3B02E22482C" }, -- pigeon_rock
    { "玫瑰琵鹭", "Roseate Spoonbill", "water", 0xB38B403F, "D5A1FD9B84AE619A" }, -- spoonbill_roseate
    { "三趾滨鹬", "Sanderling", "chirp", 0xC0705A06, "147405EB1BD01145" }, -- sanderling_generic
    { "绯红金刚鹦鹉", "Scarlet Macaw", "parrot", 0xB0CD019E, "EFF1C667AF06119D" }, -- parrot_macawscarlet
    { "佛罗里达灌丛鸦", "Florida Scrub Jay", "harsh", 0xC9216F81, "A069DB761A405E2F" }, -- jay_scrubflorida
    { "斑胸拟鹂", "Spot-breasted Oriole", "song", 0x9F93FE80, "0C667DA1D98DF38F" }, -- oriole_breastedspot
    { "斑腹矶鹬", "Spotted Sandpiper", "whistle", 0xE054F679, "CCE78F4460AAE5DE" }, -- sandpiper_spotted
    { "三色鹭", "Tricolored Heron", "water", 0x5BF9F6CF, "654A68ABE90DC342" }, -- heron_tricolored
    { "黑嘴天鹅", "Trumpeter Swan", "honk", 0xA32F6045, "FF86739986095A63" }, -- swan_trumpeter
    { "红头美洲鹫", "Turkey Vulture", "hiss", 0x2B8CB794, "BFD0011105057E26" }, -- vulture_turkey
    { "西方鹗", "Western Osprey", "hawk", 0x8D4EC948, "1C0F8062993A5CE7" }, -- osprey_western
    { "美洲鹤", "Whooping Crane", "long", 0x19156725, "23FB60934E938F92" }, -- crane_whooping
    { "林鹳", "Wood Stork", "drum", 0x5EA27276, "F0BB751A736358B5" }, -- stork_wood
    { "小葵花凤头鹦鹉", "Yellow-crested Cockatoo", "parrot", 0x444188B1, "8E247A08E7E47EFC" }, -- cockatoo_crestedyellow
    { "普通翠鸟", "Common Kingfisher", "whistle", 0x2EB683EA, "735D8FC33BE110F2" }, -- kingfisher
    { "夜鹭", "Black-crowned Night Heron", "water", 0xD05A4137, "3505E3E4C14CE080" }, -- nightheron
    { "乌鸫", "Chinese Blackbird", "song", 0x5A265625, "76FCE38A4C4DFF9C" }, -- blackbird
    { "普通夜鹰", "Grey Nightjar", "long", 0xCD698790, "1523406BFA6EAF5F" }, -- nightjar
    { "加拿大雁", "Canada Goose", "honk", 0x00000000, "19C29F14560B5178" }, -- goose_canada
    { "佛罗里达野火鸡", "Florida Wild Turkey", "hen", 0x00000000, "B8D81A56022438CD", "A13F54B1AF590A18" }, -- turkey_wildflorida
    { "渡渡鸟", "Dodo", "low", 0x00000000, "B63445F9AC41BF1A", "F57BB1C97ED148F6", "2DA2039A58ECB543" }, -- dodo_generic
    { "斑驳鸭", "Mottled Duck", "duck", 0x00000000, "13ABF047DDA07FBD" }, -- duck_mottled
    { "变异鸭", "Mutated Duck", "duck", 0x00000000, "C8075BDF1823F37E" }, -- duck_mutated
    { "变异海鸥", "Mutated Gull", "gull", 0x00000000, "36AFAD903A6373FB" }, -- gull_mutated
    { "变异鹈鹕", "Mutated Pelican", "water", 0x00000000, "FF5E4870D8D101D6" }, -- pelican_mutated
    { "原型鸟", "Bird Prototype", "low", 0x00000000, "C0ED404234110767" }, -- bird_prototype
    { "鹭", "Heron", "water", 0x00000000, "47A5CCE1B8B37FBF" }, -- heron_common
    { "派对鸽", "Party Dove", "coo", 0x00000000, "0AA3E2E476FA97F0" }, -- party_dove
    { "异色鸭", "Rare Colored Duck", "duck", 0x00000000, "269141C438965D23" }, -- duck_rarecolored
}
local byModel = {}
-- VISE rejects a second name for a registered path. The Tequila build
-- already has a mandatory Grid provider and borrows its four existing keys
-- without acquiring/releasing pictures owned by the Progress page.
local gridOwnsPictures = false
local photos = {
    [61] = { "kingfisher", "grid_kf_bird_photo", "0x5d98ec369243f54e" }, -- vise-validate: model-hash
    [62] = { "nightheron", "grid_gbw_nightheron_photo", "0x2d05a8a63dc48189" }, -- vise-validate: model-hash
    [63] = { "blackbird", "grid_gbw_blackbird_photo", "0x217de04c046c6392" }, -- vise-validate: model-hash
    [64] = { "nightjar", "grid_gbw_nightjar_photo", "0x28341599271ebd9e" }, -- vise-validate: model-hash
}
for i, species in ipairs(birds) do
    for j = 5, #species do byModel[species[j]] = i end
end

-- Simulated calls. Pulse spacing and envelopes distinguish voice families.
-- No microphone access, mixing, playback, or modification of a bird.
local voices = {
    water = { 1.8, 3 },
    owl = { 1.2, 2 },
    harsh = { 2.8, 4 },
    honk = { 1.4, 3 },
    chirp = { 5.1, 6 },
    duck = { 3, 4 },
    song = { 3.8, 5 },
    hawk = { 1.7, 2 },
    hiss = { 1.1, 4 },
    parrot = { 3.1, 4 },
    gull = { 2.2, 3 },
    long = { 1.3, 2 },
    hen = { 4.1, 5 },
    whistle = { 3.3, 3 },
    drum = { 7.3, 7 },
    coo = { 2, 3 },
    low = { 1.6, 3 },
}
local RADIUS, STRIDE = 250, 64
local LEAD_IN = 10
local rows, focus, detail = {}, nil, false
local heard, nearbyRows, candidates = {}, {}, false
local watch, cursor, checkAt, pulses = {}, 1, 0, {}
local tracked, idleAt = {}, 0
local pictures, app, opened = {}, nil, false
local wait, lost, localeAttempts, reported = 0, 0, 0, nil
local host, stopped, claimed = nil, false, false
local label = buffer.create(256)
local time, started, due, last = 0, 0, 0, nil
local backend, batch = nil, nil
local yaw = 0
-- Columns follow the game's text archives, with separate Spanish and Chinese editions.
local L = { codes={"en","fr","de","it","es","pt","pl","ru","ko","zh-TW","ja","es-MX","zh-CN"},
    lang=1, checked=false, due=0, tile=0, names={}, retry={}, keys={}, compass={}, ui={
    title = {"Bird ID", "Chant d’oiseau", "Vogelstimmen", "Canti di uccelli", "Cantos de aves", "Cantos de aves", "Głosy ptaków", "Голоса птиц", "새소리 도감", "聽聲辨鳥", "鳥の声", "Cantos de aves", "听声辨鸟"},
    call = {"Bird call", "Cri d’oiseau", "Vogelruf", "Richiamo", "Reclamo", "Canto de ave", "Głos ptaka", "Крик птицы", "새소리", "鳥鳴", "鳴き声", "Canto de ave", "鸟鸣"},
    last = {"Last call", "Dernier cri", "Letzter Ruf", "Ultimo richiamo", "Último canto", "Último canto", "Ostatni głos", "Последний крик", "마지막 울음", "上次鳴叫", "最後の鳴き声", "Último canto", "最后鸣叫"},
    locating = {"Locating", "Localisation", "Wird geortet", "Ricerca", "Localizando", "Localizando", "Szukanie", "Поиск", "위치 탐색 중", "重新定位", "再検索中", "Localizando", "重新定位"},
    tracking = {"Tracking", "Suivi", "Ortung", "Inseguimento", "Siguiendo", "Rastreando", "Śledzenie", "Слежение", "추적 중", "追蹤中", "追跡中", "Rastreando", "追踪中"},
    saved = {"Saved", "Enregistré", "Gespeichert", "Salvato", "Guardado", "Salvo", "Zapisano", "Сохранено", "저장됨", "已儲存", "保存済み", "Guardado", "已保存"},
    hours = {"%sh ago", "Il y a %s h", "vor %s Std.", "%s h fa", "Hace %s h", "Há %s h", "%s godz. temu", "%s ч назад", "%s시간 전", "%s 小時前", "%s時間前", "Hace %s h", "%s 小时前"},
    mins = {"%sm ago", "Il y a %s min", "vor %s Min.", "%s min fa", "Hace %s min", "Há %s min", "%s min temu", "%s мин назад", "%s분 전", "%s 分鐘前", "%s分前", "Hace %s min", "%s 分前"},
    secs = {"%ss ago", "Il y a %s s", "vor %s Sek.", "%s s fa", "Hace %s s", "Há %s s", "%s s temu", "%s с назад", "%s초 전", "%s 秒前", "%s秒前", "Hace %s s", "%s 秒前"},
    strong = {"Strong", "Fort", "Stark", "Forte", "Fuerte", "Forte", "Silny", "Сильный", "강함", "強", "強", "Fuerte", "强"},
    medium = {"Medium", "Moyen", "Mittel", "Medio", "Medio", "Médio", "Średni", "Средний", "보통", "中", "中", "Media", "中"},
    weak = {"Weak", "Faible", "Schwach", "Debole", "Débil", "Fraco", "Słaby", "Слабый", "약함", "弱", "弱", "Débil", "弱"},
    back = {"Back", "Retour", "Zurück", "Indietro", "Atrás", "Voltar", "Wstecz", "Назад", "뒤로", "返回", "戻る", "Atrás", "返回"},
    list = {"List", "Liste", "Liste", "Elenco", "Lista", "Lista", "Lista", "Список", "목록", "清單", "リスト", "Lista", "列表"},
    details = {"Details", "Détails", "Details", "Dettagli", "Detalles", "Detalhes", "Szczegóły", "Подробности", "상세 정보", "詳細資料", "詳細", "Detalles", "详情"},
    previous = {"Previous bird", "Oiseau précédent", "Vorheriger Vogel", "Uccello precedente", "Ave anterior", "Ave anterior", "Poprzedni ptak", "Предыдущая птица", "이전 새", "上一隻", "前の鳥", "Ave anterior", "上一只"},
    next = {"Next bird", "Oiseau suivant", "Nächster Vogel", "Uccello successivo", "Ave siguiente", "Próxima ave", "Następny ptak", "Следующая птица", "다음 새", "下一隻", "次の鳥", "Ave siguiente", "下一只"},
    cancel = {"Cancel", "Annuler", "Abbrechen", "Annulla", "Cancelar", "Cancelar", "Anuluj", "Отмена", "취소", "取消", "キャンセル", "Cancelar", "取消"},
    confirm = {"Clear list", "Confirmer la suppression", "Löschen bestätigen", "Conferma eliminazione", "Confirmar borrado", "Confirmar exclusão", "Potwierdź usunięcie", "Подтвердить очистку", "삭제 확인", "確認清空", "消去を確定", "Confirmar borrado", "确认清空"},
    clear = {"Clear list", "Vider la liste", "Liste leeren", "Svuota elenco", "Vaciar lista", "Limpar lista", "Wyczyść listę", "Очистить список", "목록 비우기", "清空清單", "リストを消去", "Borrar lista", "清空列表"},
    clearAsk = {"Clear list?", "Vider la liste ?", "Liste leeren?", "Svuotare l’elenco?", "¿Vaciar lista?", "Limpar lista?", "Wyczyścić listę?", "Очистить список?", "목록을 비울까요?", "清空清單？", "リストを消去しますか？", "¿Borrar lista?", "清空列表？"},
    oneRecord = {"Delete 1 record", "Supprimer 1 entrée", "1 Eintrag löschen", "Elimina 1 voce", "Borrar 1 registro", "Excluir 1 registro", "Usuń 1 wpis", "Удалить 1 запись", "기록 1개 삭제", "將刪除 1 筆紀錄", "記録を1件削除", "Borrar 1 registro", "将删除全部 1 条记录"},
    records = {"Delete all %s records", "Supprimer les %s entrées", "Alle %s Einträge löschen", "Elimina tutte le %s voci", "Borrar los %s registros", "Excluir os %s registros", "Liczba wpisów do usunięcia – %s", "Будет удалено записей – %s", "기록 %s개 모두 삭제", "將刪除全部 %s 筆紀錄", "記録を全%s件削除", "Borrar los %s registros", "将删除全部 %s 条记录"},
    willStop = {"Tracking will stop", "Le suivi prendra fin", "Die Ortung wird beendet", "Il tracciamento verrà interrotto", "Se dejará de seguir al ave", "O rastreamento será interrompido", "Śledzenie zostanie przerwane", "Слежение прекратится", "추적이 중지됩니다", "也會停止追蹤", "追跡も停止します", "Se detendrá el rastreo", "同时停止追踪"},
    failed = {"Clear failed. Records kept.", "Échec. Entrées conservées.", "Löschen fehlgeschlagen. Einträge behalten.", "Eliminazione fallita. Voci conservate.", "Error al vaciar. Se conservan los registros.", "Falha ao limpar. Registros mantidos.", "Błąd usuwania. Zachowano wpisy.", "Ошибка очистки. Записи сохранены.", "삭제 실패. 기록이 유지됩니다.", "清空失敗，已保留紀錄", "消去できません。記録は保持されます", "Error al borrar. Se conservaron los registros.", "清空失败，记录已保留"},
    ready = {"Ready to track", "Suivi possible", "Ortung möglich", "Puoi seguirlo", "Seguimiento listo", "Pronto para rastrear", "Można śledzić", "Можно отследить", "추적 가능", "可追蹤", "追跡可能", "Listo para rastrear", "可追踪"},
    nearby = {"Nearby", "À proximité", "In der Nähe", "Nelle vicinanze", "Cerca", "Por perto", "W pobliżu", "Рядом", "주변", "附近候選", "周辺の候補", "Cerca", "附近候选"},
    first = {"1 / 2 calls", "1 / 2 cris", "1 / 2 Rufe", "1 / 2 richiami", "1 / 2 cantos", "1 / 2 cantos", "Głosy 1 / 2", "Крики 1 / 2", "울음 1 / 2회", "1 / 2 聲", "鳴き声 1 / 2", "1 / 2 cantos", "1 / 2 声"},
    connecting = {"Connecting", "Connexion", "Verbinden", "Connessione", "Conectando", "Conectando", "Łączenie", "Подключение", "연결 중", "連線中", "接続中", "Conectando", "等待连接"},
    listening = {"Listening", "À l’écoute", "Lauschen", "In ascolto", "Escuchando", "Escutando", "Nasłuchiwanie", "Слушаю", "듣는 중", "聆聽中", "聞き取り中", "Escuchando", "正在听"},
    unconfirmed = {"Call unconfirmed", "Cri non confirmé", "Ruf unbestätigt", "Richiamo incerto", "Canto sin confirmar", "Canto não confirmado", "Głos niepotwierdzony", "Крик не подтверждён", "울음 미확인", "尚未確認鳴聲", "鳴き声未確認", "Canto sin confirmar", "未确认鸣声"},
    alarm = {"Alarm call", "Cri d’alarme", "Warnruf", "Grido d’allarme", "Alarma", "Alerta", "Głos alarmowy", "Крик тревоги", "경계음", "警戒聲", "警戒声", "Alarma", "警戒声"},
    distant = {"Distant call", "Cri lointain", "Ferner Ruf", "Richiamo lontano", "Canto lejano", "Canto distante", "Odległy głos", "Далёкий крик", "먼 울음소리", "遠處鳴聲", "遠くの鳴き声", "Canto lejano", "远处鸣声"},
    oneBird = {"1 bird", "1 oiseau", "1 Vogel", "1 uccello", "1 ave", "1 ave", "1 ptak", "1 птица", "1마리", "1 隻", "1羽", "1 ave", "1 只"},
    birds = {"%s birds", "%s oiseaux", "%s Vögel", "%s uccelli", "%s aves", "%s aves", "Ptaki %s", "Птиц %s", "%s마리", "%s 隻", "%s羽", "%s aves", "%s 只"},
    empty = {"No birds nearby", "Aucun oiseau à proximité", "Keine Vögel in der Nähe", "Nessun uccello nelle vicinanze", "No hay aves cerca", "Nenhuma ave por perto", "Brak ptaków w pobliżu", "Поблизости нет птиц", "주변에 새가 없습니다", "附近暫時沒看到鳥", "周辺に鳥がいません", "No hay aves cerca", "附近暂未看到鸟"},
    silent = {"No calls yet", "Aucun cri détecté", "Keine Rufe erkannt", "Nessun richiamo rilevato", "Aún no se oyen cantos", "Nenhum canto detectado", "Nie słychać ptaków", "Пока птиц не слышно", "아직 새소리가 없습니다", "附近暫時沒聽到鳥鳴", "まだ鳴き声が聞こえません", "Aún no se oyen cantos", "附近暂未听到鸟鸣"},
    search = {"Listening for calls", "À l’écoute des oiseaux", "Suche nach Vogelrufen", "In ascolto di richiami", "Buscando cantos", "Escutando as aves", "Nasłuchiwanie ptaków", "Слушаю голоса птиц", "새소리를 듣는 중", "正在聆聽鳥鳴", "鳴き声を探しています", "Buscando cantos", "正在寻找声音"},
    hint = {"Try the water or a woodland edge", "Approchez-vous de l’eau ou d’un bois", "Versuche es am Wasser oder am Waldrand", "Avvicinati all’acqua o ai margini di un bosco", "Acércate al agua o al borde de un bosque", "Tente perto da água ou da mata", "Podejdź nad wodę lub na skraj lasu", "Подойдите к воде или к опушке леса", "물가나 숲 가장자리로 이동하세요", "試著到水邊或林地邊緣", "水辺や森のそばに移動しましょう", "Acércate al agua o a la orilla del bosque", "移步到水边或林缘"},
    nearbyBirds = {"Nearby birds", "Oiseaux à proximité", "Vögel in der Nähe", "Uccelli vicini", "Aves cercanas", "Aves próximas", "Ptaki w pobliżu", "Птицы рядом", "주변의 새", "附近候選", "周辺の鳥", "Aves cercanas", "附近候选"},
    other = {"Other birds", "Autres oiseaux", "Andere Vögel", "Altri uccelli", "Otras aves", "Outras aves", "Inne ptaki", "Другие птицы", "기타 조류", "其他鳥類", "その他の鳥", "Otras aves", "其他鸟类"},
    possible = {"Possible", "Possible", "Möglich", "Possibile", "Posible", "Possível", "Możliwy", "Возможно", "후보", "候選", "候補", "Posible", "候选"},
    identified = {"Identified", "Identifiés", "Erkannt", "Identificati", "Identificadas", "Identificadas", "Rozpoznane", "Опознано", "식별됨", "已辨識", "識別済み", "Identificadas", "已识别"},
    liveDirection = {"Live direction", "Direction en direct", "Aktuelle Richtung", "Direzione attuale", "Dirección actual", "Direção atual", "Bieżący kierunek", "Текущее направление", "현재 방향", "即時方向", "現在の方角", "Dirección actual", "实时方向"},
    direction = {"Direction", "Direction", "Richtung", "Direzione", "Dirección", "Direção", "Kierunek", "Направление", "방향", "方向", "方角", "Dirección", "方向"},
    source = {"Direction", "Direction du cri", "Rufrichtung", "Direzione del richiamo", "Origen del canto", "Direção do canto", "Kierunek głosu", "Откуда слышно", "소리 방향", "聲源方向", "鳴き声の方角", "Origen del canto", "声源方向"},
    elevation = {"Elevation", "Dénivelé", "Höhenunterschied", "Dislivello", "Desnivel", "Desnível", "Różnica wysokości", "Перепад высот", "고도차", "高度差", "高低差", "Desnivel", "高差"},
    left = {"Time left", "Temps restant", "Restzeit", "Tempo rimasto", "Tiempo restante", "Tempo restante", "Pozostały czas", "Осталось", "남은 시간", "追蹤剩餘", "残り時間", "Tiempo restante", "追踪剩余"},
    limits = {"Tracking limits", "Limites du suivi", "Ortungslimits", "Limiti di inseguimento", "Límites de seguimiento", "Limites de rastreio", "Limity śledzenia", "Пределы слежения", "추적 한도", "追蹤上限", "追跡の上限", "Límites de rastreo", "追踪上限"},
    signal = {"Signal", "Signal", "Signal", "Segnale", "Señal", "Sinal", "Sygnał", "Сигнал", "신호", "訊號", "信号", "Señal", "信号"},
    newCall = {"New call  %s", "Nouveau cri  %s", "Neuer Ruf  %s", "Nuovo richiamo  %s", "Nuevo canto  %s", "Novo canto  %s", "Nowy głos  %s", "Новый крик  %s", "새 울음  %s", "新的鳴聲  %s", "新しい鳴き声  %s", "Nuevo canto  %s", "新鸣叫  %s"},
    meters = {"%s m", "%s m", "%s m", "%s m", "%s m", "%s m", "%s m", "%s м", "%sm", "%s 公尺", "%sm", "%s m", "%s 米"},
    within = {"%s m", "%s m", "%s m", "%s m", "%s m", "%s m", "%s m", "%s м", "%sm 이내", "%s 公尺內", "%sm以内", "%s m", "%s 米内"},
    minutes = {"%s min", "%s min", "%s Min.", "%s min", "%s min", "%s min", "%s min", "%s мин", "%s분", "%s 分鐘", "%s分", "%s min", "%s 分钟"},
    compass = {"N NE E SE S SW W NW", "N NE E SE S SO O NO", "N NO O SO S SW W NW", "N NE E SE S SO O NO", "N NE E SE S SO O NO", "N NE L SE S SO O NO", "N NE E SE S SW W NW", "С СВ В ЮВ Ю ЮЗ З СЗ", "북 북동 동 남동 남 남서 서 북서", "北 東北 東 東南 南 西南 西 西北", "北 北東 東 南東 南 南西 西 北西", "N NE E SE S SO O NO", "北 东北 东 东南 南 西南 西 西北"},
    water = {"Raspy croak", "Cri rauque", "Heiseres Krächzen", "Verso rauco", "Graznido ronco", "Grunhido rouco", "Ochrypły krzyk", "Хриплый крик", "쉰 울음", "低啞短聲", "しわがれ声", "Graznido ronco", "低哑短声"},
    owl = {"Night call", "Cri nocturne", "Nachtruf", "Richiamo notturno", "Canto nocturno", "Canto noturno", "Nocny głos", "Ночной крик", "밤 울음", "夜間長鳴", "夜の鳴き声", "Canto nocturno", "夜间长鸣"},
    harsh = {"Raucous calls", "Cris stridents", "Raue Rufe", "Grida rauche", "Graznidos ásperos", "Gritos roucos", "Skrzek", "Резкие крики", "거친 울음", "粗啞連叫", "激しい鳴き声", "Graznidos ásperos", "粗哑连叫"},
    honk = {"Honk", "Cri de trompette", "Trompetenruf", "Starnazzo", "Graznido fuerte", "Grasno forte", "Gęganie", "Гогот", "우렁찬 울음", "嘹亮號聲", "ラッパのような声", "Graznido fuerte", "嘹亮号声"},
    chirp = {"Chirps", "Gazouillis", "Zwitschern", "Cinguettii", "Píos", "Pios", "Ćwierkanie", "Щебет", "지저귐", "輕快啁啾", "さえずり", "Trinos", "轻快啁啾"},
    duck = {"Quacks", "Coin-coin", "Quaken", "Qua qua", "Cuac cuac", "Quá-quá", "Kwakanie", "Кряканье", "꽥꽥거림", "嘎嘎聲", "ガーガー声", "Cuac cuac", "嘎嘎声"},
    song = {"Song", "Chant", "Gesang", "Canto", "Canto", "Canto", "Śpiew", "Пение", "노랫소리", "婉轉鳴唱", "美しいさえずり", "Canto", "婉转鸣唱"},
    hawk = {"High whistle", "Sifflement aigu", "Hohes Pfeifen", "Fischio acuto", "Silbido agudo", "Assobio agudo", "Wysoki gwizd", "Высокий свист", "높은 휘파람", "高空長哨", "甲高い笛声", "Silbido agudo", "高空长哨"},
    hiss = {"Hiss", "Sifflement sourd", "Zischen", "Sibilo", "Siseo", "Sibilo", "Syczenie", "Шипение", "쉿 소리", "低沉嘶聲", "威嚇音", "Siseo", "低沉嘶声"},
    parrot = {"Squawks", "Piaillements", "Kreischen", "Strida", "Chillidos", "Guinchos", "Wrzaski", "Визг", "날카로운 울음", "尖聲呼喊", "鋭い叫び声", "Chillidos", "尖声呼喊"},
    gull = {"Rising calls", "Cris montants", "Ansteigende Rufe", "Versi crescenti", "Gritos ascendentes", "Gritos ascendentes", "Wznoszące się tony", "Нарастающие крики", "높아지는 울음", "起伏長叫", "抑揚のある鳴き声", "Gritos ascendentes", "起伏长叫"},
    long = {"Long call", "Cri prolongé", "Langer Ruf", "Richiamo lungo", "Canto largo", "Canto longo", "Długi głos", "Протяжный крик", "긴 울음", "悠長鳴聲", "長い鳴き声", "Canto largo", "悠长鸣声"},
    hen = {"Clucks", "Gloussements", "Gackern", "Chiocciare", "Cacareo", "Cacarejo", "Gdakanie", "Кудахтанье", "꼬꼬댐", "咯咯聲", "コッコッという声", "Cacareo", "咯咯声"},
    whistle = {"Short whistle", "Sifflement bref", "Kurzer Pfiff", "Fischio breve", "Silbido corto", "Assobio curto", "Krótki gwizd", "Короткий свист", "짧은 휘파람", "清脆短哨", "短い笛声", "Silbido corto", "清脆短哨"},
    drum = {"Drumming", "Tambourinage", "Trommeln", "Tamburellio", "Tamborileo", "Tamborilar", "Bębnienie", "Стук", "두드리는 소리", "連續敲擊", "連打音", "Tamborileo", "连续敲击"},
    coo = {"Cooing", "Roucoulement", "Gurren", "Tubare", "Arrullo", "Arrulho", "Gruchanie", "Воркование", "구구거림", "咕咕聲", "クークー声", "Arrullo", "咕咕声"},
    low = {"Low call", "Cri grave", "Tiefer Ruf", "Richiamo basso", "Canto grave", "Canto grave", "Niski głos", "Низкий крик", "낮은 울음", "低鳴", "低い鳴き声", "Canto grave", "低鸣"},
}}
-- HUD only. The title renders the prompt text and binding together, using
-- the same locale as the handset. The stock Stop label hides the mode.
L.trackingPrompts = {
    pin = {"Track last call (fixed)", "Suivre le cri (point fixe)", "Ruf markieren (fest)", "Segui richiamo (fisso)", "Seguir canto (punto fijo)", "Rastrear canto (ponto fixo)", "Śledź głos (stały punkt)", "Отметить место крика", "울음 위치 추적 (고정)", "靜態追蹤 · 鳴叫點", "鳴き声の位置を追跡（固定）", "Rastrear canto (punto fijo)", "静态追踪 · 鸣叫点"},
    track = {"Track bird (live)", "Suivre l’oiseau en direct", "Vogel verfolgen (live)", "Segui uccello in tempo reale", "Seguir ave en tiempo real", "Rastrear ave em tempo real", "Śledź ptaka na żywo", "Следить за птицей в движении", "새 추적 (실시간)", "動態追蹤 · 即時位置", "鳥を追跡（リアルタイム）", "Rastrear ave en tiempo real", "动态追踪 · 实时位置"},
    switchPin = {"Switch to fixed point", "Changer de point fixe", "Zu festem Rufort wechseln", "Passa al punto fisso", "Cambiar a punto fijo", "Mudar para ponto fixo", "Zmień na stały punkt", "Переключить на точку крика", "고정 위치로 전환", "切換靜態追蹤", "固定位置に追跡を切り替え", "Cambiar a punto fijo", "切换静态追踪"},
    switch = {"Switch live target", "Changer de suivi en direct", "Live-Ziel wechseln", "Cambia bersaglio in tempo reale", "Cambiar objetivo en vivo", "Trocar alvo em tempo real", "Zmień cel śledzony na żywo", "Сменить движущуюся цель", "실시간 추적 대상 변경", "切換動態追蹤", "リアルタイムの追跡対象を変更", "Cambiar objetivo en vivo", "切换动态追踪"},
    unpin = {"Stop fixed tracking", "Arrêter le suivi du point fixe", "Feste Markierung entfernen", "Interrompi il tracciamento fisso", "Dejar de seguir el punto fijo", "Parar de rastrear o ponto fixo", "Przestań śledzić stały punkt", "Убрать отметку места крика", "고정 추적 중지", "停止靜態追蹤", "固定位置の追跡をやめる", "Dejar de rastrear el punto fijo", "停止静态追踪"},
    stop = {"Stop live tracking", "Arrêter le suivi en direct", "Live-Verfolgung beenden", "Interrompi il tracciamento in tempo reale", "Dejar de seguir en vivo", "Parar de rastrear em tempo real", "Zakończ śledzenie na żywo", "Прекратить слежение за птицей", "실시간 추적 중지", "停止動態追蹤", "リアルタイム追跡をやめる", "Dejar de rastrear en vivo", "停止动态追踪"},
}
-- Generated by locale_hashes.py. Indices are one-based.
do
    local ids = {
        -- en
        [0x08659ED8]=1, [0xE6ED6ABD]=1, [0x742DDC13]=1, [0x68FEA2E5]=1,
        [0xDDF224D2]=1, [0x35B3AE24]=1, [0x2FA33D33]=1, [0x8B63CF8F]=1,
        [0xDD6A9F8B]=1, [0xE9A6117E]=1, [0x091A7C7A]=1, [0x03A24EAE]=1,
        [0x4EA6040C]=1, [0x049149A0]=1, [0xEECF456C]=1, [0xCE3A6073]=1,
        [0xBA606ACF]=1, [0xBD19CD1E]=1, [0x1650935A]=1, [0xEE2A1CCE]=1,
        [0xCC0D8E25]=1, [0x02CC5882]=1, [0x42E5FEE4]=1, [0x084F64C0]=1,
        [0x8DE079DC]=1, [0xAC7C91C4]=1, [0xF44D4F54]=1, [0x81724360]=1,
        [0x1DE3204F]=1, [0x075E4CE6]=1, [0x20B72937]=1, [0x245D8CB8]=1,
        [0x14F01FED]=1, [0x71BAB665]=1, [0x42A96E3B]=1, [0x279D11F3]=1,
        -- fr
        [0xAA176149]=2, [0xE112CDA9]=2, [0xBFEAB481]=2, [0x5173ED6E]=2,
        [0xBB542388]=2, [0xBF755177]=2, [0x4760BEF3]=2, [0xE10791BB]=2,
        [0x2D0786ED]=2, [0xDA330732]=2,
        -- de
        [0x64CB58DA]=3, [0x81EAE46E]=3, [0x2FCD635A]=3, [0xB7D9E054]=3,
        [0x466C13BB]=3, [0x600C33EA]=3, [0xB8AA75F2]=3, [0x6E18CDC7]=3,
        -- it
        [0x16E0B732]=4, [0x85F57482]=4, [0x7C717A3D]=4, [0xCEF14343]=4,
        [0x5E09BB3E]=4, [0xB7E592F0]=4,
        -- es
        [0xC15B10C4]=5, [0x5B7CF369]=5, [0x4500CA9A]=5, [0xA681E664]=5,
        -- pt
        [0xBCC4F740]=6, [0x9C65EF2B]=6, [0x6FCDF60B]=6, [0xE66C9271]=6,
        [0xCA775CAC]=6, [0xA435EA86]=6, [0x454A94A9]=6, [0x49F909ED]=6,
        -- pl
        [0x0FFE1DB5]=7, [0x696D7DC1]=7, [0x659E0E4E]=7, [0x4CA78A65]=7,
        -- ru
        [0xCF079985]=8, [0x89E75E52]=8, [0xCC6E55BC]=8, [0xB99EC452]=8,
        -- ko
        [0x05EB1317]=9, [0x1958CCE3]=9, [0x25504CE8]=9, [0xB2FD8C40]=9,
        -- zh-TW
        [0xC74B7D3D]=10, [0x583FC1DB]=10, [0x341D1DC5]=10, [0xC6F42CE2]=10,
        [0x5893481F]=10, [0x49CEB189]=10, [0x6F917B8B]=10, [0x1A5A82DA]=10,
        [0x9F3BBEE4]=10, [0xD257CED5]=10, [0x090DBB57]=10, [0x15E4BF82]=10,
        [0xDEAC9FE1]=10, [0x14B939CF]=10, [0xBBA95B23]=10,
        -- ja
        [0x8CC421EB]=11, [0xD35BB5BA]=11, [0x6B11CE27]=11, [0x3B95B53C]=11,
        -- es-MX
        [0xA39448F0]=12, [0x98647C32]=12, [0x79A3D40B]=12, [0xDD3ECFEF]=12,
        [0xE43A1A7A]=12, [0x256BFB31]=12, [0xC4064D13]=12, [0x3B979511]=12,
        [0xC5EECB88]=12, [0x82C61C51]=12, [0x034C4642]=12, [0x84FC20BD]=12,
        [0x98A308E9]=12, [0xE71981BD]=12, [0x8547E8CB]=12, [0x5554E4DE]=12,
        [0xE0F793F1]=12, [0x00CA31EE]=12, [0x97D8F03D]=12, [0x75D384D8]=12,
        [0xEC0E969F]=12, [0x0880A934]=12, [0x55C4032C]=12, [0x2F0F11DB]=12,
        [0x3620ABEA]=12, [0xF7FE86CC]=12, [0x51E77B7B]=12, [0x6572FE6E]=12,
        [0x3DC27F8A]=12, [0xDDBC04EC]=12, [0xB446EDD9]=12, [0x0E7E328B]=12,
        [0xC26D5A49]=12, [0x98E9633E]=12, [0x5AC9851F]=12, [0x1DF469CE]=12,
        [0x9AC57502]=12, [0x9F3A58B5]=12, [0x603A181C]=12, [0xB5261E0B]=12,
        -- zh-CN
        [0x137FA7AC]=13, [0xAE8E7348]=13, [0xA55EF860]=13, [0xFD3F6CF4]=13,
        [0x306BAA1C]=13, [0xC0EF6F61]=13, [0xB45136C5]=13, [0xD34726DE]=13,
        [0xC8AAB413]=13, [0xDD830229]=13, [0xD43338A4]=13, [0xCAD14B62]=13,
    }
    function L.index(hash)
        return ids[hash]
    end
end
do
    -- The game has species titles even for these birds outside the Progress list.
    -- 66 groups a hen and a tom. All three dodo models share a single title.
    L.extraKeys = {
        [65] = 0xA986D6EC, [66] = 0x17B919F4, [67] = 0xC491966E, [68] = 0x6D96DC11,
        [69] = 0xDE6B234D, [70] = 0xAABFB011, [71] = 0xD2281996,
    }
    -- 61..64 are GBW's own species. 65..71 use the stock labels above when
    -- available. 72..75 have no species title in the base metaped records.
    L.birds = {
        { -- English
            "Common Kingfisher", "Black-crowned Night Heron", "Chinese Blackbird", "Grey Nightjar",
            "Canada Goose", "Leonida Wild Turkey", "Dodo", "Mottled Duck",
            "Mutated Mottled Duck", "Mutated American Herring Gull", "Mutated Eastern Brown Pelican",
            "Bird Prototype", "Heron", "Party Dove", "Rare Colored Duck",
        },
        { -- French
            "Martin-pêcheur d'Europe", "Bihoreau gris", "Merle de Chine", "Engoulevent jotaka",
            "Bernache du Canada", "Dindon sauvage de Leonida", "Dodo", "Canard brun",
            "Canard brun mutant", "Goéland d'Amérique mutant", "Pélican brun de l'Est mutant",
            "Prototype d'oiseau", "Héron", "Colombe de fête", "Canard au plumage rare",
        },
        { -- German
            "Eisvogel", "Nachtreiher", "Mandarinamsel", "Graunachtschwalbe",
            "Kanadagans", "Leonida-Wildtruthuhn", "Dodo", "Floridaente",
            "Mutierte Floridaente", "Mutierte Kanadamöwe", "Mutierter östlicher Braunpelikan",
            "Vogelprototyp", "Reiher", "Partytaube", "Ente mit seltener Färbung",
        },
        { -- Italian
            "Martin pescatore comune", "Nitticora", "Merlo cinese", "Succiacapre grigio",
            "Oca del Canada", "Tacchino selvatico di Leonida", "Dodo", "Germano maculato",
            "Germano maculato mutante", "Gabbiano reale americano mutante", "Pellicano bruno orientale mutante",
            "Prototipo di uccello", "Airone", "Colomba da festa", "Anatra dal piumaggio raro",
        },
        { -- Spanish
            "Martín pescador común", "Martinete común", "Mirlo chino", "Chotacabras yotaka",
            "Barnacla canadiense", "Pavo salvaje de Leonida", "Dodo", "Ánade moteado",
            "Ánade moteado mutante", "Gaviota argéntea americana mutante", "Pelícano pardo oriental mutante",
            "Prototipo de ave", "Garza", "Paloma de fiesta", "Pato de plumaje inusual",
        },
        { -- Brazilian Portuguese
            "Guarda-rios-comum", "Savacu", "Melro-chinês", "Noitibó-cinzento",
            "Ganso-do-canadá", "Peru-selvagem de Leonida", "Dodô", "Pato-manchado",
            "Pato-manchado mutante", "Gaivota-prateada-americana mutante", "Pelicano-pardo-oriental mutante",
            "Protótipo de ave", "Garça", "Pomba de festa", "Pato de cor rara",
        },
        { -- Polish
            "Zimorodek zwyczajny", "Ślepowron zwyczajny", "Drozd okopcony", "Lelek mandżurski",
            "Bernikla kanadyjska", "Dziki indyk z Leonidy", "Dront dodo", "Krzyżówka plamista",
            "Zmutowana krzyżówka plamista", "Zmutowana mewa popielata", "Zmutowany pelikan brunatny",
            "Prototyp ptaka", "Czapla", "Gołąb imprezowy", "Kaczka o rzadkim ubarwieniu",
        },
        { -- Russian
            "Обыкновенный зимородок", "Обыкновенная кваква", "Китайский чёрный дрозд", "Большой козодой",
            "Канадская казарка", "Дикая индейка из Леониды", "Додо", "Пятнистая кряква",
            "Пятнистая кряква-мутант", "Американская серебристая чайка-мутант", "Бурый пеликан-мутант",
            "Прототип птицы", "Цапля", "Праздничный голубь", "Утка редкой окраски",
        },
        { -- Korean
            "물총새", "해오라기", "대륙검은지빠귀", "쏙독새",
            "캐나다기러기", "레오니다 야생 칠면조", "도도새", "얼룩오리",
            "돌연변이 얼룩오리", "돌연변이 미국재갈매기", "돌연변이 동부갈색사다새",
            "새 시제품", "왜가리", "파티 비둘기", "희귀한 깃털색의 오리",
        },
        { -- Traditional Chinese
            "翠鳥", "夜鷺", "烏鶇", "灰夜鷹",
            "加拿大雁", "雷奧奈達野火雞", "渡渡鳥", "斑鴨",
            "變異斑鴨", "變異美洲銀鷗", "變異褐鵜鶘",
            "原型鳥", "鷺", "派對鴿", "異色鴨",
        },
        { -- Japanese
            "カワセミ", "ゴイサギ", "クロウタドリ", "ヨタカ",
            "カナダガン", "レオナイダの野生シチメンチョウ", "ドードー", "マダラガモ",
            "変異したマダラガモ", "変異したアメリカセグロカモメ", "変異したカッショクペリカン",
            "鳥の試作モデル", "サギ", "パーティー用のハト", "珍しい羽色のカモ",
        },
        { -- Mexican Spanish
            "Martín pescador común", "Garza nocturna corona negra", "Mirlo chino", "Chotacabras yotaka",
            "Ganso canadiense", "Guajolote silvestre de Leonida", "Dodo", "Pato moteado",
            "Pato moteado mutante", "Gaviota plateada americana mutante", "Pelícano café oriental mutante",
            "Prototipo de ave", "Garza", "Paloma de fiesta", "Pato de color poco común",
        },
        { -- Simplified Chinese
            "普通翠鸟", "夜鹭", "乌鸫", "普通夜鹰",
            "加拿大大雁", "雷奥奈达野火鸡", "嘟嘟鸟", "斑鸭",
            "变异斑鸭", "变异美洲银鸥", "变异褐鹈鹕",
            "原型鸟", "鹭", "派对鸽", "异色鸭",
        },
    }
    -- GBW discovery entries use the same name and description hashes as
    -- Kingfisher.cpp and KingfisherGrid. Each label fits 255 UTF-8 bytes.
    local descriptions = {
        { -- English
            "A flash of blue just above the water often gives away a Common Kingfisher. It watches for small fish from a low branch, dives to catch one, then returns to stun it against the branch and swallow it headfirst.",
            "At dusk, a Black-crowned Night Heron stands motionless at the water's edge, neck tucked in. When a fish swims close, it darts forward to strike. Look for the adult's black cap and back, pale gray wings and red eyes.",
            "A Chinese Blackbird runs a few steps across the grass, then cocks its head to look for worms. At dawn the male sings from a high perch. His orange-yellow bill and eye ring stand out against black plumage. Females are brown with a mottled throat.",
            "By day, the mottled feathers of a Grey Nightjar blend into bark or fallen leaves. At night its loud calls carry far. On long wings it twists after insects along the forest edge. Its short bill hides a surprisingly wide mouth.",
        },
        { -- French
            "Un éclair bleu au ras de l'eau trahit le martin-pêcheur d'Europe. Perché sur une branche basse, il guette les petits poissons. Il plonge, puis revient assommer sa prise contre la branche avant de l'avaler la tête la première.",
            "Au crépuscule, le bihoreau gris se tient au bord de l'eau, le cou rentré. Dès qu'un poisson approche, il détend le cou pour le saisir. L'adulte a la calotte et le dos noirs, les ailes gris pâle et les yeux rouges.",
            "Le merle de Chine court dans l'herbe et penche la tête pour repérer les vers. À l'aube, le mâle chante en hauteur. Son bec et son cercle oculaire jaune orangé se détachent sur son plumage noir. La femelle est brune, la gorge tachetée.",
            "Le jour, le plumage moucheté de l'engoulevent jotaka se fond dans l'écorce ou les feuilles mortes. La nuit, ses cris portent loin. Il chasse les insectes en lisière de forêt, son bec court grand ouvert.",
        },
        { -- German
            "Ein blauer Blitz über dem Wasser verrät den Eisvogel. Von einem niedrigen Ast aus hält er nach kleinen Fischen Ausschau. Nach dem Tauchgang schlägt er seine Beute gegen den Ast und schluckt sie mit dem Kopf voran.",
            "In der Dämmerung lauert der Nachtreiher mit eingezogenem Hals am Ufer. Kommt ein Fisch nah genug, stößt er blitzschnell zu. Altvögel haben einen schwarzen Scheitel und Rücken, hellgraue Flügel und rote Augen.",
            "Die Mandarinamsel läuft durchs Gras und legt den Kopf schief, um Würmer zu suchen. Frühmorgens singt das schwarze Männchen hoch oben im Baum. Schnabel und Augenring sind orangegelb. Das Weibchen ist braun mit gefleckter Kehle.",
            "Tagsüber ist die gesprenkelte Graunachtschwalbe auf Rinde oder im Laub kaum zu sehen. Nachts hört man ihre Rufe von Weitem. Auf langen Flügeln jagt sie am Waldrand Insekten. Ihr kurzer Schnabel lässt sich erstaunlich weit öffnen.",
        },
        { -- Italian
            "Un lampo blu a pelo d'acqua tradisce il martin pescatore comune. Da un ramo basso scruta i pesciolini e si tuffa per catturarli. Torna sul ramo, stordisce la preda sbattendola sul legno e la ingoia dalla testa.",
            "Al crepuscolo la nitticora resta immobile sulla riva con il collo ritratto. Appena si avvicina un pesce, scatta in avanti per afferrarlo. Gli adulti hanno il dorso e la sommità del capo neri, le ali grigio chiaro e gli occhi rossi.",
            "Il merlo cinese corre nell'erba, poi inclina il capo in cerca di lombrichi. All'alba il maschio canta da un ramo alto. Il becco e l'anello attorno all'occhio spiccano giallo arancio sul piumaggio nero. La femmina è bruna con la gola maculata.",
            "Di giorno le piume screziate del succiacapre grigio si confondono con la corteccia o le foglie morte. Di notte il suo richiamo si sente da lontano. Caccia insetti ai margini del bosco, spalancando il becco corto.",
        },
        { -- Spanish
            "Un destello azul a ras del agua delata al martín pescador común. Desde una rama baja vigila a los pececillos y se zambulle para atraparlos. Al volver, golpea a su presa contra la rama para aturdirla y se la traga de cabeza.",
            "Al anochecer, el martinete común espera en la orilla con el cuello encogido. En cuanto se acerca un pez, estira el cuello para atraparlo. El adulto tiene el píleo y el dorso negros, las alas de color gris claro y los ojos rojos.",
            "El mirlo chino corre por la hierba y ladea la cabeza en busca de lombrices. Al alba, el macho canta desde lo alto. El pico y el anillo ocular de color amarillo anaranjado resaltan sobre el plumaje negro. La hembra es parda con la garganta moteada.",
            "De día, el plumaje jaspeado del chotacabras yotaka se confunde con la corteza y la hojarasca. De noche, su canto llega lejos. Con sus largas alas persigue insectos al borde del bosque. Su corto pico se abre de par en par.",
        },
        { -- Brazilian Portuguese
            "Um clarão azul rente à água denuncia o guarda-rios-comum. De um galho baixo, ele observa os peixinhos e mergulha para pegar um deles. Na volta, bate a presa contra o galho para atordoá-la e a engole pela cabeça.",
            "Ao anoitecer, o savacu fica imóvel à beira da água, com o pescoço encolhido. Assim que um peixe se aproxima, estica o pescoço num bote. O adulto tem o alto da cabeça e o dorso pretos, asas cinza-claras e olhos vermelhos.",
            "O melro-chinês corre pela grama e inclina a cabeça em busca de minhocas. Ao amanhecer, o macho canta do alto de uma árvore. O bico e o anel ao redor dos olhos têm um tom alaranjado que realça a plumagem preta. A fêmea é marrom.",
            "De dia, as penas malhadas do noitibó-cinzento se confundem com a casca das árvores e as folhas secas. À noite, seu canto vai longe. Ele caça insetos na borda da mata com as asas longas e o bico curto bem aberto.",
        },
        { -- Polish
            "Błękitny błysk tuż nad wodą zdradza zimorodka. Z niskiej gałęzi wypatruje małych ryb. Nurkuje po zdobycz, po czym wraca na gałąź i uderza o nią rybą, żeby ją ogłuszyć. Połyka ją od głowy.",
            "O zmierzchu ślepowron stoi nad wodą z wciągniętą szyją. Gdy podpłynie ryba, błyskawicznie wyciąga szyję i chwyta ją dziobem. Dorosły ptak ma czarny wierzch głowy i grzbiet, jasnoszare skrzydła i czerwone oczy.",
            "Drozd okopcony podbiega po trawie i przechyla głowę, szukając dżdżownic. O świcie samiec śpiewa wysoko na drzewie. Na tle czarnych piór widać żółtopomarańczowy dziób i obrączkę wokół oka. Samica jest brązowa.",
            "W dzień pstre pióra lelka mandżurskiego zlewają się z korą i opadłymi liśćmi. W nocy jego głos niesie się daleko. Na długich skrzydłach ściga owady na skraju lasu, szeroko otwierając krótki dziób.",
        },
        { -- Russian
            "Синий блеск над водой выдаёт зимородка. С ветки он ныряет за рыбой, оглушает её ударом о ветку и глотает с головы.",
            "В сумерках кваква замирает у воды, втянув шею. При виде рыбы она резко бьёт клювом. У взрослых птиц чёрная спина и красные глаза.",
            "Китайский чёрный дрозд ищет червей в траве. На рассвете самец поёт на дереве. У него яркий оранжевый клюв. Самка бурая.",
            "Днём пёстрый козодой сливается с корой и листвой. Ночью его крик слышен издалека. На опушке он ловит насекомых на лету.",
        },
        { -- Korean
            "물 위로 파란빛이 번쩍인다면 물총새일 수 있다. 낮은 가지에서 물고기를 노리다 물속으로 뛰어든다. 잡은 물고기는 가지에 내리쳐 기절시킨 뒤 머리부터 삼킨다.",
            "해 질 무렵 해오라기는 목을 움츠린 채 물가에 서 있다. 물고기가 다가오면 재빨리 목을 뻗어 낚아챈다. 다 자라면 정수리와 등은 검고 날개는 연회색이며 눈은 붉다.",
            "대륙검은지빠귀는 풀밭을 달리다 고개를 갸웃하며 지렁이를 찾는다. 새벽에 높은 곳에서 노래하는 수컷은 검은 깃털에 주황빛 부리와 눈테가 돋보인다. 암컷은 갈색이다.",
            "낮에는 쏙독새의 얼룩무늬 깃털이 나무껍질이나 낙엽과 어우러져 눈에 잘 띄지 않는다. 밤이면 울음소리가 멀리 퍼진다. 긴 날개를 펼치고 숲 가장자리에서 곤충을 쫓는다.",
        },
        { -- Traditional Chinese
            "翠鳥貼著水面疾飛時，藍色的背羽一閃而過。牠常在低矮的樹枝上守候，一發現小魚就俯衝入水。捕到魚後，牠會回到枝頭，把魚敲昏，再從魚頭開始吞下。",
            "傍晚，夜鷺常縮著脖子，靜靜站在淺水邊。等小魚游近，牠才猛然伸長脖子捕食。成鳥的頭頂和背部烏黑，翅膀淺灰，紅色的眼睛十分醒目。",
            "烏鶇常在草地上跑幾步，再歪著頭找蚯蚓。清晨，雄鳥會飛到高處，仰頭鳴唱。雄鳥全身烏黑，鳥喙和眼圈呈橙黃色。雌鳥羽色偏褐，喉部和胸前有淺色斑紋。",
            "白天，灰夜鷹伏在枝幹或落葉間，灰褐相間的斑紋幾乎與樹皮融為一體。入夜後，遠處會傳來一連串響亮的叫聲。牠展開修長的翅膀，在林緣追捕昆蟲。喙雖短，嘴卻能張得很大。",
        },
        { -- Japanese
            "水面すれすれを青い光が走ったら、カワセミかもしれない。低い枝から小魚を狙い、水に飛び込んで捕らえる。枝に戻ると魚をたたきつけ、頭から丸のみにする。",
            "夕暮れ時、ゴイサギは首を縮めて水辺にたたずむ。魚が近づくと一気に首を伸ばして捕らえる。成鳥は頭頂と背が黒く、薄い灰色の翼と赤い目が目立つ。",
            "クロウタドリは草地を少し走っては首をかしげ、ミミズを探す。夜明けに高い枝でさえずる雄は全身が黒く、くちばしと目の周りは橙黄色。雌は褐色で喉に斑点がある。",
            "昼間のヨタカはまだら模様の羽で樹皮や落ち葉に溶け込む。夜になると大きな鳴き声が遠くまで響く。長い翼で林の縁を飛び、短いくちばしを大きく開けて虫を捕る。",
        },
        { -- Mexican Spanish
            "Un destello azul sobre el agua delata al martín pescador común. Desde una rama baja acecha a los peces pequeños y se clava en el agua para atraparlos. De vuelta en la rama, golpea a su presa para aturdirla y se la traga de cabeza.",
            "Al caer la tarde, la garza nocturna corona negra espera en la orilla con el cuello encogido. Cuando se acerca un pez, lo atrapa de un picotazo. Los adultos tienen la coronilla y el lomo negros, las alas gris claro y los ojos rojos.",
            "El mirlo chino corre por el pasto y ladea la cabeza en busca de lombrices. Al amanecer, el macho canta desde lo alto. El tono anaranjado del pico y del aro que rodea el ojo resalta sobre el plumaje negro. La hembra es café con la garganta moteada.",
            "De día, las plumas moteadas del chotacabras yotaka se confunden con la corteza y las hojas secas. Por la noche, su canto se oye a lo lejos. Persigue insectos a la orilla del bosque, con las alas largas y el pico corto bien abierto.",
        },
        { -- Simplified Chinese
            "普通翠鸟贴着水面疾飞时，蓝色的背羽一闪而过。它常在低枝上守候，发现小鱼便俯冲入水。捕到鱼后，它会飞回枝头，将鱼敲晕，再从鱼头开始吞下。",
            "傍晚，夜鹭常缩着脖子站在浅水边。等小鱼游近，它才猛地伸颈出击。成鸟头顶和背部乌黑，翅膀灰白，红色的眼睛十分醒目。",
            "乌鸫常在草地上跑几步，停下侧头寻找蚯蚓。清晨，雄鸟会飞到高处，仰头鸣唱。雄鸟全身乌黑，喙和眼圈橙黄。雌鸟羽色偏褐，喉胸部有浅色斑纹。",
            "白天，普通夜鹰伏在枝干或落叶间，灰褐相间的斑纹几乎和树皮融为一体。入夜后，远处会传来一串响亮的叫声。它展开修长的翅膀，在林缘追虫。喙虽短，嘴却能张得很宽。",
        },
    }
    local descriptionKeys = {0x86452858, 0x99EA2B30, 0xB8A7A31F, 0x25CBD71C}
    local accepted, elapsed, lastCount = {}, 0, nil
    function L.guide(index, changed)
        if not L.birds[index] or not g or type(g.text_set) ~= "function" then return end
        if changed then
            table.clear(accepted)
            elapsed, lastCount = 0, nil
        end
        elapsed += 1
        local count = 0
        for slot = 1, 8 do
            local n = (slot - 1) % 4 + 1
            local key = if slot <= 4 then birds[60+n][4] else descriptionKeys[n]
            local value = if slot <= 4 then L.birds[index][n] else descriptions[index][n]
            -- Older Grid and ASI builds can publish a late English or Chinese
            -- label. When VISE only exposes stock titles, refresh our existing
            -- eight slots every four polls. No stock label is ever overwritten.
            local due = accepted[slot] ~= value
            if not due then
                local actual = L.lookup(key)
                due = if actual then actual ~= value else elapsed % 4 == 0
            end
            if due then
                local ok, saved = pcall(g.text_set, key, value)
                accepted[slot] = if ok and saved == true then value else nil
            end
            if accepted[slot] then count += 1 end
        end
        if count ~= lastCount then
            lastCount = count
            say("scanner=20 guide language=" .. tostring(index-1) .. " accepted=" .. tostring(count) .. "/8")
        end
    end
end
function L.lookup(key)
    local ok, n = pcall(vise.native.call, "VISE::_GET_TEXT_LABEL", "u32,buf,i32->i32", key, label, 256)
    if ok and type(n) == "number" and n > 0 and n < 256 then
        local s = buffer.readstring(label, 0, n)
        if s ~= "NULL" and s ~= "INVALID" and s ~= "STRING" and not string.find(s, "%z") then
            return (string.gsub(s, "\226\128\139", ""))
        end
    end
    return nil
end
-- Only the script thread requests glyphs or reads labels. The debug HUD
-- consumes the same cached strings, even during a language change.
function L.warm(s)
    if Draw.need_text then pcall(Draw.need_text, s) end
end
-- Standard VISE 0.9.5 has no supplemental glyph service. Use the native
-- handset sprite target for missing characters only. Newer UI kits use
-- their own glyph service and never load this picture.
if not Draw.need_text and Draw.image and g.picture_load then
    local atlas = "gbw_glyphs_18_f7539447"
    local picture, generation
    local supplemental = {}
    function L.prepareLegacy()
        local owner = if g.generation then g.generation() else 0
        if owner ~= generation then
            -- A detached provider has returned all of its picture holds.
            generation, picture, L.legacy = owner, nil, false
        end
        if picture or L.lang == 1 then return end
        local ok, key = pcall(g.picture_load, "KingfisherGrid/" .. atlas .. ".png", atlas)
        if not ok or type(key) ~= "string" or key == "" then return end
        if not next(supplemental) then
            -- Generated by make_legacy.py. Only the supplemental glyphs
            -- have UVs here. The game supplies the remaining letters.
            local chars = "¿ÀÁÉÍÚßáãêíïóôùúąĆćęŁłńŚśźŻżАБВГДЗИКЛМНОПРСТУХЦЧШЩЮабвгдежзийклмнопрстуфхцчшщыьюяё。あいうえかがきくこさしすずせそただてでとなにのはばびまみめもやょよりるれわをんアィイウエオカガキギクグケゲコゴサシジスズセソタダチッツヅテデトドナニヌネノハバパヒビフブヘベペホボマミムメモャヤュユョヨラリルレロワンー䴉一七三上下世丛东中主丽乌也五亚亞亨京亮仓他以件伏位低余佛作來保信倉候停儲內全公其内再军冠凤击分切列刚删別刪别到削前剛剩加動北华南卡印即原去双反取变叢古只叫可号同后向听周呼和咕咯哑哨唱啁啄啞啾喊單嘎嘟嘲嘴嘶嘹嚇回圃園在地型塘声处変夜大天失头奈奥奧威婉孔存定实家对寻対将將對小尖尚尺尾山岩巨差已巴度异式弱強强录彩待後快悠情戒或戻打找抑拉拟拿持换探接揚換擊敗敲斑料新方时時普暂暫更最會木未朱条来東松枕林果森検橙次歐止正步残水沉沒洲派海消清済渡游源滨潛潜激濱灌火灰烈烏燕玫珍現琵瑰生用甲界留異白的看知短矶确確磯秃秒移種空突笑笛筆等米类粉粗系紀紅索紫細続緋線緣續红纳续绯缘罗美羽翅翠聆聞聲聽肩胸能脆脊腹舌航舰艦色花著葵蓝藍處號蛇表裏補褐西角訊記試詳認識警變认记识详象資败赤起趾跡踪蹤軍輕轉转轻辨边辺达近返远连追选逊通連遊達遜遠選邊部里重野金銀鋭錄録鐘钟银長长間间附限除隻隼雀雁雅雕雙雞雷面音領頭類顶领额餘馬马驳高魚鰹鱼鳥鳳鳴鴉鴞鴨鴴鴿鵜鵝鵟鵡鵰鶇鶏鶘鶴鶿鷗鷲鷸鷹鷺鸕鸚鸛鸝鸟鸡鸣鸥鸦鸫鸬鸭鸮鸻鸽鹂鹅鹈鹉鹕鹗鹚鹤鹦鹫鹬鹭鹮鹰鹳麗麻黃黄黑가간갈감강개거검결경계고골공과관구국군귀귐그금기긴깃까깨꼬꽥나날남낮내넷노높뉴는능니다닭대댐덤도독돌동됨됩두둘뒤드듣디따딱똥라락란람랑랫러렁레로록루룩류륙르를리림마막말매머먼메멕면모목무물미밍박발밤방배백베벼변별보부북분불붉비빛빠빼뿔사삭삼상새색생서세소송쇠수숲쉰쉿스슬슴습시식신실쏙아앵야약양어얼없엉에연옅오올왜외요우운울웃원월위유은을음의이인자작장재저적전점정제조종주줏중지직진집징짧찌차찬참청초총추취치친칠카캐커컨코콘쿠퀘크큰키킬타탐터털통투티파팔패펠품플피하한함해향현호혼홍확황회후휘흉희흰，？"
            local widths = {16,24,24,20,13,27,24,21,21,21,10,10,22,22,23,23,21,23,18,21,19,10,23,20,17,17,21,17,24,22,24,19,26,22,28,23,26,33,27,28,26,22,23,20,23,22,27,25,38,38,38,21,22,21,16,22,21,28,18,24,24,20,22,28,23,22,23,22,18,18,19,27,20,23,23,33,33,29,22,31,20,21}
            local slot = 0
            for c in string.gmatch(chars, "[\194-\244][\128-\191]+") do
                local x, y = slot % 48 * 42, slot // 48 * 48
                slot += 1
                supplemental[c] = {
                    width = widths[slot] or 32,
                    uv = {x/2048, y/1024, (x+42)/2048, (y+48)/1024},
                }
            end
        end
        -- The script owns this one reference until detach or unload.
        picture, L.legacy = {key=key, name=atlas}, true
    end

    local parts, advances = {}, {}
    local function measure(cap, face)
        local size, width = Draw.cap_size(cap, face), 0
        for i, part in ipairs(parts) do
            local step = if type(part) == "string" then Draw.measure(part, size, face) else part.width * cap / 26
            advances[i] = step
            width += step
        end
        return width, size
    end

    function L.legacyWords(t, x, y, cap, face, c, align, room)
        if not picture or not string.find(t, "[\128-\255]") then
            return words(t, x, y, cap, face, c, align, room)
        end
        table.clear(parts)
        local pos = 1
        for first, code, after in string.gmatch(t, "()([\194-\244][\128-\191]+)()") do
            local glyph = supplemental[code]
            if glyph or code == "\226\128\139" then
                if pos < first then table.insert(parts, string.sub(t, pos, first-1)) end
                if glyph then table.insert(parts, glyph) end
                pos = after
            end
        end
        if pos == 1 then return words(t, x, y, cap, face, c, align, room) end
        if pos <= #t then table.insert(parts, string.sub(t, pos)) end
        local w, size = measure(cap, face)
        if room and w > room then
            cap *= room/w
            w, size = measure(cap, face)
            if w > room then
                cap *= room/w
                w, size = measure(cap, face)
            end
        end
        if align == "center" then x -= w/2 elseif align == "right" then x -= w end
        local scale = cap / 26
        local opts = {size=size, face=face, color=c, capline=true}
        for i, part in ipairs(parts) do
            if Draw.full() then break end
            if type(part) == "string" then
                Draw.text(part, x, y, opts)
            else
                Draw.image(picture, x-2*scale, y-10*scale, 42*scale, 48*scale, c, part.uv)
            end
            x += advances[i]
        end
        return w
    end
end
-- End standard glyph support.
function L.font(s, fallback)
    if L.legacy or L.lang == 1 then return s end
    if Draw.text_ready and Draw.text_ready(s) then return s end
    return fallback
end
function L.word(key)
    return (L.ui[key] or L.trackingPrompts[key])[L.lang]
end
local function text(key, value)
    local row = L.ui[key]
    local s = L.font(row[L.lang], row[1])
    return if value == nil then s else string.format(s, tostring(value))
end
function L.fallback(id)
    if id > 60 then return L.birds[L.lang][id-60] end
    return birds[id][if L.lang == 13 then 1 else 2]
end
local function name(id)
    local key = if id <= 60 then birds[id][4] else L.extraKeys[id]
    if key and time >= (L.retry[id] or 0) then
        local native = L.lookup(key)
        -- A text archive can lag behind the language native. Recheck a
        -- successful first read once, and keep retrying unavailable keys.
        if native then
            L.retry[id] = if L.names[id] == native then math.huge else time + 2
            L.names[id] = native
        else
            L.retry[id] = time + 0.75
        end
    end
    local s = L.names[id] or L.fallback(id)
    if not L.warmed[id] or L.warmed[id] ~= s then
        L.warm(s)
        L.warmed[id] = s
    end
    return s
end
local function distance(r)
    return text("meters", math.floor(r.meters + 0.5))
end
local function bearing(r)
    local i = math.floor(math.atan2(r.x,r.y)*4/math.pi + 0.5) % 8 + 1
    return L.font(L.compass[i], L.englishCompass[i])
end
function L.axes(value)
    local axes = {}
    for word in string.gmatch(value,"%S+") do table.insert(axes,word) end
    return axes
end
L.englishCompass = L.axes(L.ui.compass[1])
L.compass, L.warmed = L.englishCompass, {}

local Track
local history = {limit=30,byKey={},species={},kinds=0,browseUntil=0}
local function rowKey(r) return r.key or r.id end
local function selected()
    if not focus then return 1 end
    if candidates then
        for i,r in ipairs(rows) do if rowKey(r)==focus then return i end end
    else
        local r=history.byKey[focus]
        if r then return r.index end
    end
    return 1
end
local function windowStart(index)
    return math.clamp(index-1,1,math.max(1,#rows-2))
end
local function current(r) return not r.candidate and not r.archived and time - r.seen < 0.85 end
local function recent(seen)
    -- VISE supplies fractional seconds. Include the exact 10 s boundary
    -- even after accumulated tick rounding, but never extend it by a frame.
    return time-seen <= LEAD_IN + 1e-6
end

local function finite(x)
    return type(x) == "number" and math.abs(x) < 32768
end
local function position(h)
    local ok, x, y, z = pcall(vise.native.call, "0x6C660BB25792A0F9", "h,b->v3", h, true)
    if ok and finite(x) and finite(y) and finite(z) and math.abs(z) < 2700 then return x,y,z end
    return nil
end
-- The selected sound source is independent of the
-- phone display and of the fixed last-call coordinates used on the radar.
local Focus = (function()
    local F = {}
    local target, lit, delay, clock = nil, nil, 0, 0
    local function paint(h, on)
        -- GRAPHICS::_SET_HIGHLIGHT_FOR_ENTITY, native RGB vector, priority 5.
        -- VISE flattens v3 to three scalar Luau arguments.
        return pcall(vise.native.call,"0xD770CEF9B796C4AF","h,b,v3->",h,on,0.05,0.88,1.0)
    end
    local function identity(t)
        -- An API failure is unknown, distinct from a retired generation.
        local present = call("exists","h->b",t.h)
        if present ~= true then
            t.missing=t.missing or clock
            if present==false and clock-t.missing>=5 then return false end
            return nil
        end
        local model = call("modelOf","h->u64",t.h)
        if type(model) ~= "string" then return nil end
        model = string.upper(string.sub(model,3))
        if model=="0000000000000000" or model=="FFFFFFFFFFFFFFFF" then return nil end
        t.missing=nil
        if byModel[model] ~= t.id or (t.model and model ~= t.model) then return false end
        t.model = model
        return true
    end
    local function release()
        if not lit then return true end
        local same = identity(lit)
        if same == nil or (same and not paint(lit.h,false)) then
            delay = 0.15
            return false
        end
        lit = nil
        return true
    end
    function F.clear()
        target, delay = nil, 0
        release()
    end
    function F.focus(r)
        if not r or r.candidate or not r.id or not alive(r.handle) then
            if target then F.clear() end
            return
        end
        if target and target.h == r.handle and target.id == r.id then return end
        target, delay = {h=r.handle,id=r.id,model=r.model}, 0
        release()
    end
    local function active(me,slot)
        -- IS_SPECIAL_ABILITY_ACTIVE takes a player ped, not a player index.
        local ok,on = pcall(vise.native.call,"0x82569A0F4E9DDC34","h,i32->b",me,slot)
        return ok and on == true
    end
    local function closeEnough(t,me)
        local h = t.h
        if h == me or call("dead","h->b",h) ~= false or call("dying","h->b",h) ~= false then return false end
        local x,y,z = position(me)
        local a,b,c = position(h)
        return x and a and (x-a)^2+(y-b)^2+(z-c)^2 <= 900
    end
    function F.tick(dt,enabled)
        if not (target or lit) then return end
        clock+=dt
        delay -= dt
        if enabled == false then
            if lit and delay <= 0 then release() end
            return
        end
        if delay > 0 then return end
        if lit ~= target and not release() then return end
        if not target then return end
        delay = if lit then 0 else 0.08
        local me = call("ped","->h")
        if not alive(me) or not (active(me,0) or active(me,1)) then release() return end
        local valid = identity(target)
        if valid == false then
            -- Never substitute the nearest bird of the same species.
            target, lit = nil, nil
            return
        end
        if not valid then delay=0.1 return end
        if not closeEnough(target,me) then release() return end
        if not lit then
            if paint(target.h,true) then
                lit, delay = target, 0
                say("focus submitted bird=" .. target.id)
            else
                delay = 1
            end
        end
    end
    function F.shutdown(reason)
        -- VISE permits native calls on watched removal and script swap.
        if reason ~= "shutdown" then F.clear() end
        target,lit = nil,nil
    end
    return F
end)()

-- Keep confirmed contacts separate from the short pre-open buffer. Only the
-- species and its fixed world point survive a script/session change. Old
-- entity handles, player-relative vectors, live flags and UI state never do.
local journal = (function()
    local J = {}
    local store, key = vise.storage, "gbw_calls_v1"
    local pending, retryAt, writable = false, 0, false
    local lastTotal,lastArchived=0,0
    local function restore()
        local blocks = store.get(key)
        if blocks == nil then return end
        assert(type(blocks)=="table" and #blocks>0)
        local count=0
        for k in pairs(blocks) do
            assert(type(k)=="number" and k%1==0 and k>=1 and k<=#blocks)
            count+=1
        end
        assert(count==#blocks)
        local saved,byKey,species,kinds={},{},{},0
        for _,block in ipairs(blocks) do
            assert(type(block)=="string" and #block<=16384 and string.sub(block,-1)=="\n"
                and string.sub(block,1,1)~="\n" and not string.find(block,"\n\n",1,true))
            local consumed=0
            for line,a,b,c,d in string.gmatch(block,"((%d%d?),([^,\n]+),([^,\n]+),([^,\n]+)\n)") do
                consumed+=#line
                local id,x,y,z=tonumber(a),tonumber(b),tonumber(c),tonumber(d)
                assert(birds[id] and x and x>-32768 and x<32768 and y and y>-32768 and y<32768
                    and z and z>-2700 and z<2700)
                -- Validate the complete legacy save, including any omitted tail.
                if #saved==history.limit then pending=true continue end
                local n=#saved+1
                local r={id=id,key="saved:"..n,index=n,wx=x,wy=y,wz=z,kind="saved",line=line,
                    live=false,seen=-n,archived=true,count=1,x=0,y=0,z=0,meters=0}
                saved[n],byKey[r.key]=r,r
                if not species[id] then species[id]=true kinds+=1 end
            end
            assert(consumed==#block)
        end
        heard,history.byKey,history.species,history.kinds=saved,byKey,species,kinds
        lastTotal,lastArchived=#saved,#saved
        if #saved>0 then say("restored bird locations="..#saved.." scanner=20") end
    end
    if store and store.get and store.set then
        writable=pcall(restore)
        if not writable then
            pending=false
            say("invalid saved locations, retaining previous storage")
        end
    end
    function J.changed(r)
        if not writable then return end
        local line=string.format("%d,%.9g,%.9g,%.9g\n",r.id,r.wx,r.wy,r.wz)
        if r.line~=line or r.index~=1 then r.line,pending=line,true end
    end
    function J.erase()
        -- VISE's set(key,nil) removes only this key and accepts an absent key.
        -- Clear the UI only after storage accepts the change.
        if store then
            if not writable then return false end
            local ok,removed=pcall(store.set,key,nil)
            if not ok or removed~=true then return false end
        end
        pending,retryAt=false,0
        lastTotal,lastArchived=0,0
        return true
    end
    function J.flush()
        if not pending or time<retryAt then return end
        -- Coalesce changes in this frame. VISE flushes dirty storage before
        -- building a replacement VM and freezes the outgoing VM on swap.
        local blocks, lines, bytes, archived = {},{},0,0
        for _,r in ipairs(heard) do
            if r.archived then archived+=1 end
            if bytes+#r.line>12288 then
                table.insert(blocks,table.concat(lines))
                lines,bytes={},0
            end
            table.insert(lines,r.line)
            bytes+=#r.line
        end
        if bytes>0 then table.insert(blocks,table.concat(lines)) end
        local ok,saved=pcall(store.set,key,blocks)
        if ok and saved==true then
            pending,retryAt=false,0
            -- During a handoff the player may already be adding new calls.
            -- The publisher can verify the remaining prefix without logging coordinates.
            if lastTotal~=#heard or lastArchived~=archived then
                lastTotal,lastArchived=#heard,archived
                say("saved bird locations="..lastTotal.." archived="..archived.." scanner=20")
            end
        else
            -- Never evict a contact or truncate a previous save on failure.
            if retryAt==0 then say("bird locations retained in memory, storage unavailable or full") end
            retryAt=time+60
        end
    end
    return J
end)()

-- Debug candidates are individual birds. Keep the species count for
-- display, but never let a nearer sibling inherit a tap or a live lock.
local function found(b, id, h, hash, dx, dy, dz)
    local meters = math.sqrt(dx*dx + dy*dy + dz*dz)
    if not (meters <= RADIUS) then return end
    local model = string.upper(string.sub(hash,3))
    b.counts[id] = (b.counts[id] or 0)+1
    table.insert(b.nearby,{id=id,handle=h,model=model,key=model..h,
        meters=meters,x=dx,y=dy,z=dz,candidate=true,live=true})
end

local function ahead(a,b)
    if a.live ~= b.live then return a.live end
    if not a.live and a.seen ~= b.seen then return a.seen > b.seen end
    if a.meters ~= b.meters then return a.meters < b.meters end
    if a.id ~= b.id then return a.id < b.id end
    return (a.key or "") < (b.key or "")
end
local function commit(b)
    -- Presence alone never creates a detection or refreshes its timestamp.
    local list = b.nearby
    for _, r in ipairs(list) do r.count, r.seen = b.counts[r.id], time end
    table.sort(list,ahead)
    if opened and not last then say("scan ready via " .. backend .. " watched=" .. #b.watch .. " radius=" .. RADIUS) end
    -- Stable tie-break keeps the rotating part of the watch list fair.
    if #b.watch>8 then
        table.sort(b.watch,function(a,b)
            if a.range2~=b.range2 then return a.range2<b.range2 end
            return a[1]<b[1]
        end)
    end
    nearbyRows, watch, tracked, last = list, b.watch, b.tracked, time
    due = time + (if opened then 0.22 else 0.9)
    if cursor > #watch then cursor = 1 end
end

-- GBWCalls7 follows the active Tequila .5 shadow copy. These are short
-- playback snapshots, not samples of the system audio or fixed addresses.
local voiceSeen, voicePacket, packetAt, voiceOnline = nil, nil, 0, false
local function receiveVoice(data)
    if stopped then return end
    if data == false then
        voiceSeen, voicePacket = nil, nil
    elseif data == true then
        voiceSeen = time -- retain the final unconsumed event until the next poll
    elseif type(data) == "string" and #data == 240 and not string.find(data, "[^0-9a-f]") then
        local bytes = buffer.create(120)
        for i = 0,119 do
            buffer.writeu8(bytes,i,tonumber(string.sub(data,2*i+1,2*i+2),16))
        end
        voiceSeen, voicePacket, packetAt = time, bytes, time
    end
end
if gridOwnsPictures and vise.events and vise.events.on then
    local ok = pcall(vise.events.on,"gbw:bird_calls_7",receiveVoice)
    if not ok then say("GBW voice subscription unavailable") end
end

local lastCueLog, lastPacketLog, lastScanLog = {}, -10, -10
-- Keep the full generation-bearing handle. "preview" and "distant" cannot collide with a 16-byte entity.
local function pulse(source,id,wx,wy,wz,kind,stamp,sampled,model)
    if not (finite(wx) and finite(wy) and finite(wz)) or math.abs(wz)>=2700 then return end
    local p = pulses[source]
    if p and p.id~=id then p=nil end
    -- A slow pool can revisit a continuously calling bird after the live
    -- indicator has faded. A prior silent sample distinguishes that gap.
    local gap = p and time-p.seen>=0.85
    local start = not p or (if stamp~=nil then stamp~=p.stamp and (p.stamp~=nil or gap)
        else gap and (not sampled or sampled>p.seen))
    if start then
        local key=tostring(id)..":"..source
        local row=history.byKey[key]
        local lastStamp=(p and p.lastStamp) or (row and row.lastStamp)
        if stamp~=nil and stamp==lastStamp then return end
        p = {id=id, key=key, model=model, first=time, wx=wx, wy=wy, wz=wz,
            previous=p and not p.ignored and p.seen, lastStamp=stamp or lastStamp,
            resume=if not stamp and p and p.stamp then p else nil,
            kind=kind, stamp=stamp, handle=if source=="preview" or source=="distant" then nil else source}
        pulses[source] = p
        if not lastCueLog[id] or time-lastCueLog[id] >= 4 then
            say("scanner=20 cue=" .. kind .. " bird=" .. id .. " open=" .. tostring(opened))
            lastCueLog[id] = time
        end
    elseif stamp~=nil and not p.stamp then
        -- The first typed packet can follow an ordinary voice observation.
        -- Attach it to this onset without moving the source or counting twice.
        if stamp==p.lastStamp then
            -- A newly sampled generic cue may precede this frame's packet.
            -- Rejoin the original playback before the provisional cue settles.
            if not p.resume or time-p.first>=0.28 then return end
            p=p.resume
            pulses[source]=p
        else
            p.stamp,p.lastStamp,p.kind,p.resume=stamp,stamp,kind,nil
        end
    end
    -- Evidence can extend a call. Never move its first observed origin.
    p.seen = time
end

local function relative(r,x,y,z)
    local dx,dy,dz = r.wx-x,r.wy-y,r.wz-z
    r.x,r.y,r.z,r.meters = dx,dy,dz,math.sqrt(dx*dx+dy*dy+dz*dz)
end
-- One persistent slot per caller. A new onset moves that same slot forward.
-- Movement, including live map tracking, does not affect the order.
function history.newer(a,b)
    local ta,tb=a.first or a.seen,b.first or b.seen
    if ta~=tb then return ta>tb end
    if a.atCall~=b.atCall then return a.atCall<b.atCall end
    if a.id~=b.id then return a.id<b.id end
    return a.key<b.key
end
function history.ignore(p)
    p.ignored,p.previous,p.resume=true,nil,nil
end
function history.order()
    table.sort(heard,history.newer)
    while #heard>history.limit do
        -- Never strand a live lock without a visible Stop action.
        local i=if heard[#heard]==Track.target then #heard-1 else #heard
        local old=table.remove(heard,i)
        history.byKey[old.key]=nil
        if history.incoming==old then history.incoming=nil end
        local p=old.source and pulses[old.source]
        if p and p.key==old.key and p.first==old.first then history.ignore(p) end
    end
    table.clear(history.species)
    history.kinds=0
    for i,r in ipairs(heard) do
        r.index=i
        if not history.species[r.id] then
            history.species[r.id]=true
            history.kinds+=1
        end
    end
end
local function refreshHistory(x,y,z)
    -- Pulses retain only the last ten seconds of unclaimed evidence. A
    -- recognised row is a separate object and never expires with its pulse.
    local moved = x ~= nil and (x~=history.x or y~=history.y or z~=history.z)
    if x then history.x,history.y,history.z = x,y,z end
    local dirty,caught = false,0
    for handle,p in pairs(pulses) do
        if not recent(p.seen) then
            pulses[handle] = nil
        elseif not p.ignored and (opened or history.byKey[p.key]) and history.x and time-p.first >= 0.28 and p.stored ~= p.seen then
            local r = history.byKey[p.key]
            if not r then
                r = {id=p.id,key=p.key,source=handle,handle=p.handle,model=p.model,count=1,calls=1}
                history.byKey[p.key] = r
                table.insert(heard,r)
            end
            p.stored = p.seen
            local newCall = r.first~=p.first
            if r.handle and newCall and r.calls~=2 then
                -- The second onset may still be settling when the app opens.
                -- Judge the previous one at launch, not .28 seconds later.
                if r.first or (p.previous and (recent(p.previous) or
                    (opened and started>=p.first and started-p.previous<=LEAD_IN+1e-6))) then
                    r.calls=2
                end
            end
            r.lastStamp=p.lastStamp
            r.first,r.seen,r.kind = p.first,p.seen,p.kind
            r.wx,r.wy,r.wz = p.wx,p.wy,p.wz
            relative(r,history.x,history.y,history.z)
            if newCall then
                r.atCall=r.meters
                journal.changed(r)
                dirty=true
                -- Only a new onset requests a scroll. Do not leave an open
                -- detail or follow repeated samples of the same sound.
                if opened and not candidates and focus and focus~=r.key then
                    local old=history.incoming
                    if not old or r.first>old.first or (r.first==old.first and r.key<old.key) then
                        history.incoming=r
                    end
                end
            end
            r.live = current(r)
            caught+=1
        end
    end
    if moved then
        for _,r in ipairs(heard) do relative(r,history.x,history.y,history.z) end
    end
    for _,r in ipairs(heard) do
        if r.live and not current(r) then r.live=false end
    end
    if dirty then history.order() end
    return if opened then caught else 0
end

-- Task and clip identifiers are resolved in the same hash domain as the
-- native API. Do not trigger any behaviour or play anything on the ped.
local warnTask, crowing = nil, {}
if vise.joaat then
    warnTask = vise.joaat("SCRIPT_TASK_COMBAT_ANIMAL_WARN")
    local root = "ambient@scenarios@creatures@air@bird@chicken@land@crowing@"
    for _,pair in ipairs({{"base","base"},{"base@lod","base"},{"idle","idle_a"},{"idle","idle_b"},{"idle","idle_c"}}) do
        table.insert(crowing,{vise.joaat(root..pair[1]),vise.joaat(pair[2])})
    end
end
-- Read-only motion proxy for birds whose calls bypass pedestrian speech.
-- ZXY (order 2), radians. Removing head rotation leaves the local jaw pose.
local function rotation(h,joint)
    local ok,x,y,z = pcall(vise.native.call,"0x8D09B8C0C54C5889","h,i32,b,i32->v3",h,joint,false,2)
    if not ok or not finite(x) or not finite(y) or not finite(z)
        or math.max(math.abs(x),math.abs(y),math.abs(z))>6.29 then return nil end
    local a,b,c = math.sin(x/2),math.sin(y/2),math.sin(z/2)
    local d,e,f = math.cos(x/2),math.cos(y/2),math.cos(z/2)
    return d*e*f-a*b*c,a*e*f-b*c*d,b*d*f+a*c*e,c*d*e+a*b*f
end
local function billCue(w)
    if w[2]==61 or w[2]==63 or w[2]==64 then return nil end
    if w.nextBill and time<w.nextBill then return nil end
    w.nextBill = time + 0.023
    local h=w[1]
    if w.sampled~=time and (not alive(h) or call("exists","h->b",h)~=true) then
        w.base,w.head,w.jaw=nil,nil,nil
        return nil
    end
    if not w.head then
        local a,b = call("bone","h,u32->i32",h,0x34C53E77),call("bone","h,u32->i32",h,0xBF347EB6)
        if not a or not b or a==b or a<=0 or b<=0 or a>=256 or b>=256 then w.nextBill=time+2 return nil end
        w.head,w.jaw = a,b
    end
    local a,b,c,d = rotation(h,w.head)
    local e,f,g1,j = rotation(h,w.jaw)
    if not a or not e then
        w.base,w.head,w.jaw=nil,nil,nil
        return nil
    end
    -- Keep all four components of inverse(head) * jaw. A fixed bind
    -- rotation about another axis can hide motion in the angle alone.
    local r,s,t,u = a*e+b*f+c*g1+d*j,a*f-b*e-c*j+d*g1,a*g1+b*j-c*e-d*f,a*j-b*g1+c*f-d*e
    local dot = if w.base then math.abs(r*w.base+s*w.bx+t*w.by+u*w.bz) else 0
    local reset = not w.base or time-w.at>0.32 or dot<math.cos(0.96/2) or (w.raised and time-w.raised>0.42)
    w.at = time
    if reset then
        w.base,w.bx,w.by,w.bz,w.raised,w.closed = r,s,t,u,nil,nil
    elseif dot < math.cos(0.075/2) and not w.raised then
        w.raised=time
    elseif dot > math.cos(0.037/2) and w.raised then
        local previous = w.closed
        w.raised,w.closed = nil,time
        -- Two short open/close cycles. A static pose, a single yawn, or
        -- a head turn with a closed beak cannot start a pulse.
        if previous and time-previous<=0.75 then return "bill" end
    end
    return nil
end

-- The last context survives silence. Only an observed change on the same
-- live bird can bridge a short call that began and ended between polls.
local function gameCue(w)
    local h = w[1]
    local lastKey = call("previous","h->u32",h)
    local changed = type(lastKey) == "number" and lastKey ~= 0 and lastKey ~= 0xFFFFFFFF
        and w.lastKey ~= nil and w.lastKey ~= lastKey and time-w.sampled <= 1
    w.lastKey, w.sampled = lastKey, time
    if call("voice","h->b",h) == true or call("ambient","h->b",h) == true then return "game" end
    local key = call("context","h->u32",h)
    if type(key) == "number" and key ~= 0 and key ~= 0xFFFFFFFF then return "context" end
    if changed then return "recent" end
    if warnTask and call("task","h,u32,b->i32",h,warnTask,false)==1 then return "warning" end
    if w[2]==18 or w[2]==32 then
        for _,clip in ipairs(crowing) do
            if call("anim","h,u32,u32,i32->b",h,clip[1],clip[2],1)==true then return "crow" end
        end
    end
    if not w.at then return billCue(w) end
    return nil
end
local function checkBird(h,id,x,y,z,recording,w,stamp)
    if not alive(h) or call("exists","h->b",h) ~= true then return end
    local sampled=w and w.sampled
    local cue = recording or gameCue(w)
    if not cue then return end
    local key = call("modelOf","h->u64",h)
    if type(key) ~= "string" then return end
    local model = string.upper(string.sub(key,3))
    if byModel[model] ~= id
        or call("dead","h->b",h) ~= false or call("dying","h->b",h) == true then return end
    local a,b,c = position(h)
    if not a then return end
    local dx,dy,dz = a-x,b-y,c-z
    if dx*dx+dy*dy+dz*dz <= RADIUS*RADIUS then
        pulse(h,id,a,b,c,cue,stamp,sampled,model)
    end
end

local function alarmPreview(x,y,z,stamp)
    -- The controller plays its manual alarm four metres ahead of the
    -- final camera. This voice alone has no bird handle.
    local ok,a,b,c=pcall(vise.native.call,"0x13D4BE90ACAD1FDA","->v3")
    local got,pitch,_,heading=pcall(vise.native.call,"0x7A22D9359FD97A42","i32->v3",2)
    if not (ok and got and finite(a) and finite(b) and finite(c) and finite(pitch) and finite(heading)) then return end
    local d = 4*math.cos(pitch)
    local dx,dy,dz = a-x-d*math.sin(heading),b-y+d*math.cos(heading),c-z+4*math.sin(pitch)
    if dx*dx+dy*dy+dz*dz<=RADIUS*RADIUS then pulse("preview",63,x+dx,y+dy,z+dz,"alarm",stamp) end
end
local function recordings(x,y,z)
    local data = voicePacket
    voicePacket = nil
    if not data or time-packetAt > 0.35 then return end
    local now = call("timer","->u32")
    if type(now) ~= "number" then return end
    if time-lastPacketLog>=5 then
        lastPacketLog = time
        say("scanner=20 playback packet timer=" .. now .. " radius=" .. RADIUS)
    end
    local function ageMs(off) return (now-buffer.readu32(data,off)) % 4294967296 end
    local voice = buffer.readu32(data,36)
    local duration = if voice == 1 then 890 elseif voice == 0 then
        ({[2]=535,[3]=805,[4]=1090})[buffer.readu32(data,28)] else nil
    if duration and ageMs(16) < duration then
        checkBird(buffer.readstring(data,0,16),61,x,y,z,"kingfisher",nil,buffer.readu32(data,16))
    end
    if buffer.readu8(data,60) == 1 then
        local kind, take = buffer.readu32(data,56), buffer.readu32(data,76)+1
        local lengths = if kind==4 then {1700,1400,1100} elseif kind==3 then {4900,2500,3600,5300} else {}
        if lengths[take] and ageMs(64) < lengths[take] then
            local h = buffer.readstring(data,40,16)
            if kind==4 and h==string.rep("\0",16) then alarmPreview(x,y,z,buffer.readu32(data,64))
            else checkBird(h,63,x,y,z,if kind==4 then "alarm" else "song",nil,buffer.readu32(data,64)) end
        end
    end
    if buffer.readu8(data,112) == 1 and ageMs(116) < 5100 then
        local source = buffer.readstring(data,80,16)
        if source == string.rep("\0",16) then
            -- Distant nightjar recordings have a real world position but no ped.
            local dx,dy,dz = buffer.readf32(data,96)-x,buffer.readf32(data,100)-y,buffer.readf32(data,104)-z
            if dx*dx+dy*dy+dz*dz <= RADIUS*RADIUS then pulse("distant",64,x+dx,y+dy,z+dz,"distant",buffer.readu32(data,116)) end
        else
            checkBird(source,64,x,y,z,"nightjar",nil,buffer.readu32(data,116))
        end
    end
end

-- A short open/close can fit between the slower background voice polls.
-- Only sample cached joints here. Revalidate the model, life and current
-- player distance on a hit before letting it through the normal pulse gate.
function history.billTick(x,y,z)
    if #watch==0 then return end
    local dt = time-(history.billAt or (time-1/60))
    if dt<0.015 then return end
    history.billAt=time
    -- Keep the nearest eight on a short cadence. Aim for 78 ms for the
    -- rest and cap the work on a slow tick or a very large pool.
    local first = math.min(8,#watch)
    local frames = math.max(1,math.floor(0.078/dt))
    local budget = math.min(28,math.ceil((#watch-first)/frames))
    local nextBird = history.billCursor or 1
    for i=1,first+budget do
        local w
        if i<=first then
            w=watch[i]
        else
            if nextBird<=first or nextBird>#watch then nextBird=first+1 end
            w=watch[nextBird]
            nextBird+=1
        end
        if billCue(w) then
            if not x then
                local me=call("ped","->h")
                if not alive(me) then return end
                x,y,z=position(me)
                if not x then return end
            end
            checkBird(w[1],w[2],x,y,z,"bill",w)
        end
    end
    history.billCursor=nextBird
end
local function updateCalls(historyOnly)
    if time < checkAt then
        if not historyOnly then history.billTick() end
        return
    end
    checkAt = time + (if opened then 0.015 else 0.08)
    local me = if historyOnly then nil else call("ped","->h")
    local x,y,z
    if alive(me) then x,y,z = position(me) end
    if x then
        -- An explicit playback start is the authoritative cue for this frame.
        if voicePacket then recordings(x,y,z) end
        for _=1,math.min(if opened then 24 else 12,#watch) do
            local w = watch[cursor]
            checkBird(w[1],w[2],x,y,z,nil,w)
            cursor = cursor % #watch + 1
        end
        history.billTick(x,y,z)
    end
    refreshHistory(x,y,z)
    if opened and time-lastScanLog>=8 then
        lastScanLog=time
        local poses,cycles=0,0
        for _,w in ipairs(watch) do
            if w.base and time-w.at<=0.32 then poses+=1 end
            if w.closed and time-w.closed<=LEAD_IN then cycles+=1 end
        end
        say("scanner=20 radius=" .. RADIUS .. " watched=" .. #watch .. " heard=" .. #heard .. " source=" .. tostring(voiceOnline)
            .. " jawSamples=" .. poses .. " recentClosures=" .. cycles)
    end
end

-- VISE 0.9.5 predates _POOL_SNAPSHOT. Mirror the managed array reader
-- in Kingfisher.cpp/nearby, copying all handles before the next native.
local out = buffer.create(64)
local function nearby(me)
    if not vise.memory or not vise.memory.read then return nil end
    buffer.fill(out, 0, 0)
    if not pcall(vise.native.call, "0x8173B594DC070A03", "h,buf,i32->", me, out, -1) then return nil end
    local ptr = buffer.readu32(out, 0) + buffer.readu32(out, 4)*4294967296
    if ptr < 65536 or ptr >= 2^47 or ptr%8 ~= 0 then return nil end
    local header = vise.memory.read(ptr, 24)
    if not header then return nil end
    local count, cap = buffer.readu32(header,8), buffer.readu32(header,12)
    local stride, flags = buffer.readu32(header,16), buffer.readu32(header,20)
    if stride ~= 16 or flags%2 ~= 0 or count > cap or cap > 2048 then
        if cap ~= 0 or flags ~= 0 or stride > 64 or count ~= 0 then return nil end
        count = stride
    end
    local list = {}
    for offset = 0, count-1, 256 do
        local len = math.min(256, count-offset)*16
        local chunk = vise.memory.read(ptr+40+offset*16, len)
        if not chunk then return nil end
        for i = 0, len-1, 16 do table.insert(list, buffer.readstring(chunk, i, 16)) end
    end
    return list
end

local function sample(b, h)
    if h == b.me or not alive(h) or b.seen[h] then return end
    b.seen[h] = true
    if b.handles and call("exists", "h->b", h) ~= true then return end
    local hash = call("modelOf", "h->u64", h)
    local id = if type(hash) == "string" then byModel[string.upper(string.sub(hash, 3))] else nil
    if not id or call("dead", "h->b", h) ~= false
        or call("dying", "h->b", h) == true then return end
    local x,y,z = position(h)
    if x then
        local dx,dy,dz = x-b.x,y-b.y,z-b.z
        if candidates then found(b,id,h,hash,dx,dy,dz) end
        if dx*dx+dy*dy+dz*dz <= RADIUS*RADIUS then
            local w = tracked[h]
            if not w or w[2] ~= id then
                w = {h,id}
                -- Catch a call on the very first slice of a large pool.
                if #b.watch < 24 then checkBird(h,id,b.x,b.y,b.z,nil,w) end
            end
            w.range2 = dx*dx+dy*dy+dz*dz
            b.tracked[h] = w
            table.insert(b.watch,w)
        end
    end
end

local function listen()
    if opened then
        local ok, _, _, heading = pcall(vise.native.call, "0xA7D6A859FDAD2D4A", "i32->v3", 2)
        if ok and finite(heading) then yaw = heading end
    end
    if time < due then return end
    local me = call("ped", "->h")
    if not alive(me) then batch, due = nil, time + 0.4 return end
    if not backend then
        local resolved, hash = pcall(vise.native.resolve, "VISE::_POOL_SNAPSHOT")
        backend = if resolved and hash then "VISE" else "nearby"
    end
    -- Based on VISE world_helpers.get_pool_entities. A pool snapshot belongs
    -- only to this tick. Reacquire it for each slice, and deduplicate full
    -- generation-bearing handles across slices when the population changes.
    local n
    if backend == "VISE" then
        local got, count = pcall(vise.native.call, "VISE::_POOL_SNAPSHOT", "i32->i32", 0)
        if not got or type(count) ~= "number" or not (count >= 1 and count <= 16384) then
            batch, due = nil, time + 0.4
            return
        end
        n = count
    end
    if not batch or batch.me ~= me then
        local x,y,z = position(me)
        if not x then due = time + 0.4 return end
        local handles
        if backend == "nearby" then
            handles = nearby(me)
            if not handles then due = time + 0.4 return end
            n = #handles
        end
        batch = { me=me, x=x, y=y, z=z, seen={}, counts={}, nearby={}, watch={}, tracked={}, offset=0, limit=n, handles=handles }
    end
    local b = batch
    local limit = math.min(b.limit, n or b.limit)
    local stop = math.min(limit, b.offset + (if opened then STRIDE else 32))
    for i = b.offset, stop-1 do
        if b.handles then
            sample(b,b.handles[i+1])
        else
            local read, h = pcall(vise.native.call, "VISE::_POOL_SNAPSHOT_AT", "i32,i32->h", 0, i)
            if not read then batch, due = nil, time + 0.4 return end
            sample(b,h)
        end
    end
    b.offset = stop
    if stop >= limit then
        batch = nil
        commit(b)
    end
end

local bg, panel, accent, white, muted, line, warm =
    { 1, 3, 5 }, { 3, 13, 16 }, { 39, 200, 142 }, { 220, 234, 230 }, { 86, 120, 126 }, { 9, 29, 31 }, { 245, 127, 33 }

-- VISE docs/ui/map.md and enhanced-trucks/transport/TransportMarker.inc.
-- Use the same long-range contact parent and the existing phone artwork.
-- One portrait, two separately held sizes. Keep the tracking style as
-- the default so a readiness check cannot accidentally prime the quiet one.
local BirdLook = (function()
    local api = g.map
    local B = {ready=type(api)=="table" and type(api.sprite_add)=="function"
        and type(api.sprite_remove)=="function" and type(api.style_add)=="function"
        and type(api.style_remove)=="function"}
    local owner, sprite, trackingStyle, callStyle
    local function sync()
        -- VISE releases the old provider's holds before changing generation.
        -- A hash from that provider must never be released through the next.
        local generation = if g.generation then g.generation() else 0
        if owner~=generation then owner,sprite,trackingStyle,callStyle=generation,nil,nil,nil end
        return B.ready and g.available()
    end
    local function add(fn,name,options)
        local ok,id,err=pcall(fn,name,options)
        if not ok then return nil,tostring(id) end
        if type(id)~="number" or id<=0 or id>0xFFFFFFFF or id%1~=0 then
            return nil,err or "invalid map hash"
        end
        return id
    end
    function B.get(tracking)
        if not sync() then return nil,"map sprite service unavailable" end
        local live=tracking~=false
        local style=if live then trackingStyle else callStyle
        if style then return style end
        local err
        if not sprite then
            sprite,err=add(api.sprite_add,"gbw_blackbird_20",{
                image="KingfisherGrid/blackbird.jpg",shape="circle",fit="cover",rim=7,rim_color=0xFFFFFF,
            })
            if not sprite then return nil,"portrait: "..tostring(err) end
        end
        -- Retain one sprite across retries, including a temporarily missing
        -- sizing hook. The default-size retry keeps the same bird and parent.
        local key=if live then "gbw_bird_contact_20" else "gbw_bird_last_call_20"
        local opts={parent=0x3010C163,sprite=sprite,size=if live then 1.2 else 0.65}
        style,err=add(api.style_add,key,opts)
        if not style and (err=="not_supported" or err=="unavailable") then
            opts.size=nil
            style,err=add(api.style_add,key,opts)
        end
        if not style then return nil,"bird style: "..tostring(err) end
        if live then trackingStyle=style else callStyle=style end
        say(string.format("bird portrait style=%08X sprite=%08X size=%.2f tracking=%s",
            style,sprite,opts.size or 1,tostring(live)))
        return style
    end
    local function remove(fn,id)
        local ok,removed,err=pcall(fn,id)
        return ok and (removed==true or err=="not_found")
    end
    -- Only Radar can confirm that the final marker has gone.
    function B.release()
        if not sync() then return not (trackingStyle or callStyle or sprite) end
        if callStyle and remove(api.style_remove,callStyle) then callStyle=nil end
        if trackingStyle and remove(api.style_remove,trackingStyle) then trackingStyle=nil end
        if callStyle or trackingStyle then return false end
        if sprite and not remove(api.sprite_remove,sprite) then return false end
        sprite=nil
        return true
    end
    return B
end)()

-- One bird avatar on the radar and pause map. Static calls and temporary
-- signal loss use coordinates. A live lock first asks the title to follow
-- the whole generation-bearing entity handle.
local Radar = (function()
    local loaded, ui = pcall(require, "game_ui")
    local R = {ready=loaded and type(ui)=="table" and type(vise.native)=="table"
        and type(vise.native.call)=="function" and type(vise.native.available)=="function"
        and BirdLook.ready==true and type(BirdLook.get)=="function"}
    if not R.ready then
        function R.focus() end
        R.clear, R.tick, R.shutdown = R.focus, R.focus, R.focus
        return R
    end
    local label = vise.joaat and vise.joaat("GBW_BIRDID_LAST_CALL_V20")
    local clock, inspect, sampleAt, rebuildAt = 0,0,0,0
    local goal, source, mark, words, caption
    local lost, byCoords = false,false
    local reports = {}
    local function note(event, extra, seconds)
        if clock<(reports[event] or 0) then return end
        reports[event]=clock+(seconds or 5)
        say("radar "..event.." id="..tostring(mark and mark.id or 0)
            .." bird="..tostring(goal and goal.id or 0).." "..extra)
    end
    local function xyz(p)
        return string.format("xyz=%.1f,%.1f,%.1f",p.x,p.y,p.z)
    end
    local function clearLabel()
        if caption and g.text_clear then pcall(g.text_clear,label) end
        caption, words = nil,nil
    end
    function R.clear()
        if source then note("stopped","clear",0) end
        goal, source, inspect = nil,nil,clock
        if not mark then clearLabel() end
    end
    local function snapshot(r,tracking)
        return {key=r.key,id=r.id,handle=r.handle,x=r.wx,y=r.wy,z=r.wz,tracking=tracking}
    end
    local function valid(r)
        return r and r.key and not r.candidate and finite(r.wx) and finite(r.wy) and finite(r.wz)
    end
    function R.focus(r, live, tracking)
        if not valid(r) or (live and (not r.handle or not r.id or r.archived)) then return end
        local nextSource=if live then r else nil
        if source~=nextSource then
            if source then note("stopped","switch or last call",0) end
            reports, byCoords, lost = {},false,false
        end
        source, goal = nextSource,snapshot(r,tracking)
        inspect, sampleAt = clock,clock
    end
    local function follow()
        if not source then return end
        local validSource=valid(source) and source.key==goal.key and source.id==goal.id and source.handle==goal.handle
        local absent=not validSource or source.lost==true
        if absent~=lost then
            lost, inspect, sampleAt, byCoords = absent,clock,clock,false
            note(if lost then "hold" else "resume",xyz(goal))
        end
        if not absent and (source.wx~=goal.x or source.wy~=goal.y or source.wz~=goal.z) then
            goal=snapshot(source,true)
            if mark and not mark.removing then inspect=clock end
        end
    end
    local function sample()
        if not goal or clock<sampleAt then return end
        sampleAt = clock+0.4
        local me = call("ped","->h")
        if not alive(me) then return end
        local x,y,z = position(me)
        if not x then return end
        local dx,dy,dz = goal.x-x,goal.y-y,goal.z-z
        local rr = dx*dx+dy*dy
        -- One private VISE key. Free-text blip labels would consume a new,
        -- session-long text slot on every change of distance.
        if label and g.text_set and g.text_clear then
            local d = {x=dx,y=dy,z=dz,meters=math.sqrt(rr+dz*dz)}
            local state = L.word(if not source then "last" elseif lost then "locating" else "tracking")
            local axis = math.floor(math.atan2(d.x,d.y)*4/math.pi + 0.5) % 8 + 1
            local range = string.format(L.word("meters"),tostring(math.floor(d.meters + 0.5)))
            local s = state .. "  " .. name(goal.id) .. "  " .. L.compass[axis] .. "  " .. range
            if s~=words then
                local ok, set = pcall(g.text_set,label,s)
                if ok and set==true then words, caption = s,label end
            end
        end
    end
    local function close(p,x,y,z,eps)
        -- A planar map provider may return zero altitude for an elevated call.
        return p and math.abs(p.x-x)<eps and math.abs(p.y-y)<eps
            and (math.abs(p.z-z)<eps or (z==0 and (x~=0 or y~=0)))
    end
    local function generation()
        if g.generation then
            local ok,n=pcall(g.generation)
            if ok then return n end
        end
    end
    local function attached(m)
        if not m.handle or not alive(m.handle) then return false end
        local ok,id=pcall(vise.native.call,"MAP::GET_BLIP_FROM_ENTITY","h,u32->i32",m.handle,m.style)
        return ok and id==m.id
    end
    local function location(m)
        local ok,x,y,z=pcall(vise.native.call,"MAP::GET_BLIP_COORDS","i32->v3",m.id)
        if not ok or not (finite(x) and finite(y) and finite(z)) then
            note("read failed",if ok then "invalid coordinates" else tostring(x))
            return nil
        end
        if x==0 and y==0 and z==0 then
            -- A non-owner script reports DOES_BLIP_EXIST false even if a
            -- marker is live. Consult it only after the zero-vector sentinel.
            local got,present=pcall(vise.native.call,"MAP::DOES_BLIP_EXIST","i32->b",m.id)
            if not got or type(present)~="boolean" then return nil end
            if not present and not attached(m) then return "gone" end
            -- A fresh, positively owned id can still be at the origin.
            if present and not m.verified then return "ours",{x=x,y=y,z=z} end
        end
        local p={x=x,y=y,z=z}
        if m.handle then
            local ref=if goal and source==m.owner then goal else m.placed
            -- The entity native may be one world tick ahead of the 10 Hz
            -- proxy. A positive id lookup corroborates a larger discrepancy.
            if close(ref,x,y,z,1.5) or close(m.placed,x,y,z,0.45) or attached(m) then
                return "ours",p
            end
        elseif close(m.pending,x,y,z,0.25) or close(m.placed,x,y,z,0.25) then
            return "ours",p
        end
        return "other",p
    end
    local function remove(m)
        -- Never put a stale/recycled id in the library's deferred-removal
        -- list. Recheck ownership on each retry from the current game script.
        m.removing=true
        local cell=buffer.create(4)
        buffer.writei32(cell,0,m.id)
        local ok,why=pcall(vise.native.call,"MAP::REMOVE_BLIP","buf->",cell)
        if ok and buffer.readi32(cell,0)==0 and location(m)=="gone" then
            note("removed",if m.tracking then "tracking" else "preview",0)
            mark=nil
            return true
        end
        inspect=clock+0.06
        note("remove pending",if ok then "waiting for owner or readback" else tostring(why))
        return false
    end
    local function bindLabel(m)
        if caption and not m.labelled then
            m.labelled=pcall(vise.native.call,"MAP::_BLIP_SET_TEXT_BY_HASH","i32,u32->",m.id,caption)
        end
    end
    local function wanted()
        return source and not lost and not byCoords and goal.handle or nil
    end
    local function spawn()
        if not goal then clearLabel() return end
        -- An explicit pin uses the large portrait too, but never attaches
        -- it to an entity. Merely browsing shows the small call preview.
        local tracking=goal.tracking
        local got,style,why=pcall(BirdLook.get,tracking)
        if not got or type(style)~="number" or style==0 then
            inspect=clock+1
            note("avatar failed",tostring(if got then why else style))
            return
        end
        local ok,id
        local handle=wanted()
        if handle then
            -- Native ABI and entity modifier used by the title's scripts.
            -- No destination, route, global style swap, or colour override.
            ok,id=pcall(vise.native.call,"MAP::BLIP_ADD_FOR_ENTITY","u32,h,u32,i32,v3,b->i32",
                style,handle,0xEA2BE367,0,0,0,0,true)
            if not ok or type(id)~="number" or id<=0 then
                note("entity failed","result="..tostring(id).." fallback=coords")
                handle,byCoords=nil,true
            end
        end
        if not handle then
            ok,id=pcall(vise.native.call,"MAP::BLIP_ADD_FOR_COORDS","u32,v3->i32",style,goal.x,goal.y,goal.z)
        end
        if not ok or type(id)~="number" or id<=0 then
            inspect=clock+1
            note("add failed","result="..tostring(id).." "..xyz(goal))
            return
        end
        mark={id=id,style=style,tracking=tracking,handle=handle,owner=source,placed=goal,generation=generation()}
        bindLabel(mark)
        local mode=if handle then "entity" else "coords"
        note("created "..mode,string.format("style=%08X ",style)..xyz(goal))
        inspect=clock+0.06
    end
    local function maintain(m,p)
        local gen=generation()
        if m.removing or not goal or m.tracking~=goal.tracking or m.handle~=wanted()
            or (m.generation and gen and m.generation~=gen) then
            return remove(m)
        end
        bindLabel(m)
        local unset=p.x==0 and p.y==0 and p.z==0 and not close(goal,0,0,0,0.25)
        if unset then
            note("empty position","awaiting initial coordinates")
            if not m.handle then m.placed=p end
        elseif not m.verified then
            m.verified=true
            note(if m.handle then "read entity" else "read coords",xyz(p))
        end
        if m.handle then
            if not unset and not close(m.placed,p.x,p.y,p.z,0.25) then
                if not m.motion and close(goal,p.x,p.y,p.z,1.5) then note("entity moved",xyz(p)) m.motion=true end
                m.placed=p
                m.stalled=nil
            end
            if close(goal,p.x,p.y,p.z,1.5) then
                m.stalled=nil
            else
                m.stalled=m.stalled or clock
                if clock-m.stalled>=0.65 then
                    note("entity stalled",xyz(p).." wanted "..xyz(goal).." fallback=coords")
                    byCoords=true
                    return remove(m)
                end
            end
            return false
        end
        if m.pending then
            if close(m.pending,p.x,p.y,p.z,0.25) then
                m.placed,m.pending=m.pending,nil
                if not m.motion then note("coords moved",xyz(p)) m.motion=true end
            elseif clock-m.sent<1 or clock<rebuildAt then
                return false
            else
                -- A positive setter result is not evidence of motion.
                -- Rebuild at most once per second, and only after deletion.
                note("coords stalled",xyz(p).." wanted "..xyz(goal).." action=rebuild")
                rebuildAt=clock+1
                return remove(m)
            end
        end
        if not close(m.placed,goal.x,goal.y,goal.z,0.01) then
            local ok,moved=pcall(vise.native.call,"MAP::SET_BLIP_COORDS","i32,v3->b",
                m.id,goal.x,goal.y,goal.z)
            m.pending,m.sent=goal,clock
            if not ok or moved~=true then note("move failed","result="..tostring(moved)) end
        else
            inspect=clock+0.8
        end
        return false
    end
    local function step(dt)
        clock+=dt
        if not (goal or mark) or not vise.native.available() then return end
        follow()
        sample()
        if clock<inspect then return end
        inspect=clock+0.1
        local m=mark
        if m then
            local state,p=location(m)
            if not state then return end
            if state=="gone" then
                if not m.missing then m.missing=true return end
                if m.removing then note("removed","deferred",0) end
                if m.handle and source==m.owner and not lost then
                    byCoords=true
                    note("entity disappeared","fallback=coords")
                end
                mark=nil
            elseif state=="other" then
                -- Wait out late reads. Never move or delete a replacement.
                m.unknown=m.unknown or clock
                if clock-m.unknown<1 then return end
                note("id changed",xyz(p).." action=abandon")
                mark=nil
            else
                m.missing,m.unknown=nil,nil
                if not maintain(m,p) then return end
            end
        end
        spawn()
    end
    function R.tick(dt)
        local ok,err=pcall(step,dt)
        if not ok then inspect=clock+1 note("unavailable",tostring(err)) end
    end
    function R.shutdown(reason)
        if reason=="shutdown" then return end
        if mark then
            local state=location(mark)
            if state=="ours" then remove(mark)
            elseif state=="gone" or state=="other" then mark=nil end
        end
        clearLabel()
        R.clear()
        if not mark then
            if BirdLook.release then pcall(BirdLook.release) end
        else note("release pending","no confirmed removal") end
    end
    return R
end)()

local guiding, lastOrigin
local function dropGuidance()
    guiding,lastOrigin=nil,nil
    Radar.clear()
    Focus.clear()
end

-- A pin owns a history row, never its moving entity. Only an explicit
-- live tracking action can acquire a separate moving position.
Track = (function()
    local T = {radius=300,seconds=180,hoverPaused=false}
    local checked, checkedCall, eligible, nextCheck, pollAt = nil,nil,nil,0,0
    local startTick, clockAt, elapsed, missingAt
    local arrivedAt, arrivedCall
    local function timer()
        local now=call("timer","->u32")
        return if type(now)=="number" then now else nil
    end
    local function fixedRange(r)
        if r.candidate or not (finite(r.wx) and finite(r.wy) and finite(r.wz)) then return false end
        local me=call("ped","->h")
        if not alive(me) then return nil end
        local x,y,z=position(me)
        if not x then return nil end
        local planar=(r.wx-x)^2+(r.wy-y)^2
        return planar+(r.wz-z)^2<=T.radius*T.radius,planar
    end
    local function inspect(r,previous)
        if not r or r.archived or (not r.candidate and r.calls~=2) or not alive(r.handle) then return false,"invalid" end
        local me=call("ped","->h")
        if not alive(me) then return nil,"player" end
        local px,py,pz=position(me)
        if not px then return nil,"player position" end
        local function inRange(x,y,z)
            return (x-px)^2+(y-py)^2+(z-pz)^2<=T.radius*T.radius
        end
        local h=r.handle
        if call("exists","h->b",h)~=true then
            if previous and not inRange(previous.wx,previous.wy,previous.wz) then return false,"distance" end
            return nil,"entity missing"
        end
        local key=call("modelOf","h->u64",h)
        if type(key)~="string" then return nil,"model unavailable" end
        local model=string.upper(string.sub(key,3))
        if model=="0000000000000000" or model=="FFFFFFFFFFFFFFFF" then return nil,"model unavailable" end
        if byModel[model]~=r.id or (r.model and r.model~=model) or (previous and previous.model~=model) then
            return false,"model changed"
        end
        local dead,dying=call("dead","h->b",h),call("dying","h->b",h)
        if dead or dying then return false,"dead" end
        if dead~=false or dying~=false then return nil,"life unavailable" end
        local x,y,z=position(h)
        if not x then return nil,"position unavailable" end
        if not inRange(x,y,z) then return false,"distance" end
        if not previous and r.candidate and (x-px)^2+(y-py)^2+(z-pz)^2>RADIUS*RADIUS then
            return false,"outside search"
        end
        return true,x,y,z,model,px,py,pz
    end
    function T.matches(r)
        return r and (r==T.target or (T.live and r.handle==T.live.handle and r.model==T.live.model and r.id==T.live.id))
    end
    function T.focusKey()
        if not T.target then return nil end
        if candidates then return T.live and T.live.model..T.live.handle end
        return T.target.key
    end
    function T.rows()
        if not candidates then return heard end
        if not T.live then return nearbyRows end
        for _,r in ipairs(nearbyRows) do if T.matches(r) then return nearbyRows end end
        -- A smaller search radius or a temporary pool gap must not hide
        -- Stop. This live-only row is never put into history or storage.
        local list = table.clone(nearbyRows)
        local pin = table.clone(T.live)
        pin.key,pin.candidate,pin.pinned,pin.seen = T.focusKey(),true,true,time
        table.insert(list,1,pin)
        return list
    end
    function T.action(r)
        if not r or not Radar.ready or (r.candidate==true)~=candidates then return nil end
        -- A new call must not change a visible Stop into a live lock.
        if T.matches(r) then return if T.live then "stop" else "unpin" end
        if r.pinned then return nil end
        if checked~=r or checkedCall~=r.first or time>=nextCheck then
            checked,checkedCall,nextCheck=r,r.first,time+0.25
            eligible=if inspect(r)==true then "track" elseif fixedRange(r) then "pin" else nil
        end
        if not T.target or not eligible then return eligible end
        return if eligible=="pin" then "switchPin" else "switch"
    end
    function T.stop(reason)
        if T.target then say("tracking stopped bird="..T.target.id.." reason="..reason) end
        local fixed=T.target and not T.live
        T.target,T.live,T.remaining,checked=nil,nil,nil,nil
        arrivedAt,arrivedCall=nil,nil
        missingAt,startTick,clockAt,elapsed=nil,nil,nil,nil
        pollAt=0
        -- Never replace a dismissed or completed pin with a hover marker.
        if reason=="button" or reason=="list cleared" or reason=="nearby disabled" or fixed then
            T.hoverPaused=true
            dropGuidance()
        end
    end
    local function move(x,y,z,px,py,pz)
        local point=T.live
        point.wx,point.wy,point.wz=x,y,z
        relative(point,px,py,pz)
        pollAt=time+0.10
    end
    function T.toggle(r)
        local mode=T.action(r)
        if not mode then return false end
        if T.matches(r) then T.stop("button") return true end
        -- Recheck the exact action on the input edge. Never turn a stale
        -- live prompt into a pin or attach a pin to a moving entity.
        checked=nil
        if mode=="pin" or mode=="switchPin" then
            if not fixedRange(r) then return false end
            T.live,pollAt=nil,0
        else
            local valid,x,y,z,model,px,py,pz=inspect(r)
            if not valid then return false end
            T.live={id=r.id,key=r.key,handle=r.handle,model=model}
            move(x,y,z,px,py,pz)
        end
        startTick,clockAt,elapsed,missingAt=timer(),time,0,nil
        arrivedAt,arrivedCall,lastOrigin=nil,nil,nil
        T.target,T.remaining,T.hoverPaused=r,T.seconds,false
        say("tracking started bird="..r.id.." scanner=20 range="..T.radius.." seconds="..T.seconds
            .." mode="..(if T.live then "live" else "fixed"))
        return true
    end
    function T.poll()
        if not T.target then return end
        local online=vise.native.available()
        local now=online and startTick and timer()
        -- A missed timer read falls back to time since the last sample.
        -- VISE clamps dt across hitches, so never swap the two time origins.
        elapsed=if now then math.max(elapsed,((now-startTick)%4294967296)/1000) else elapsed+time-clockAt
        clockAt=time
        if elapsed+1e-6>=T.seconds then T.stop("time") return end
        T.remaining=math.ceil(T.seconds-elapsed)
        if not online or time<pollAt then return end
        if not T.live then
            pollAt=time+0.1
            local valid,planar=fixedRange(T.target)
            -- Use ground distance for arrival even under a tall tree.
            -- A newer call restarts the dwell, never the tracking timer.
            if valid==false then T.stop("distance")
            elseif not valid or planar>8*8 then arrivedAt=nil
            elseif not arrivedAt or arrivedCall~=T.target.first then
                arrivedAt,arrivedCall=time,T.target.first
            elseif time-arrivedAt+1e-6>=3 then T.stop("arrived") end
            return
        end
        local valid,x,y,z,_,px,py,pz=inspect(T.target,T.live)
        if valid==false then
            T.stop(x)
        elseif valid then
            if missingAt then say("tracking resumed bird="..T.target.id) end
            missingAt,T.live.lost=nil,nil
            move(x,y,z,px,py,pz)
        else
            -- A streaming gap must not clear the marker or make a nearby
            -- bird of the same species take over the lock.
            if not missingAt then
                say("tracking interrupted bird="..T.target.id.." reason="..x)
                missingAt,T.live.lost=elapsed,true
            end
            if elapsed-missingAt>=5 then T.stop("lost for 5s") end
            pollAt=time+0.15
        end
    end
    return T
end)()

local function age(r)
    if r.archived then return text("saved") end
    local elapsed = math.max(0, time-r.seen)
    if elapsed >= 3600 then return text("hours",math.floor(elapsed/3600)) end
    if elapsed >= 60 then return text("mins",math.floor(elapsed/60)) end
    return text("secs",math.floor(elapsed))
end
local function strength(r)
    return if r.meters <= 60 then text("strong") elseif r.meters <= 200 then text("medium") else text("weak")
end

local kingfisherUV = nil
local function picture(i)
    local spec = photos[i]
    if not spec then return nil end
    if pictures[i] == nil then
        local key = spec[3]
        if not gridOwnsPictures then
            local loaded, reason = g.picture_load("KingfisherGrid/" .. spec[1] .. ".jpg", spec[2])
            if type(loaded) ~= "string" or string.lower(loaded) ~= key then
                return nil, reason or "wrong picture key"
            end
        end
        pictures[i] = { key=key, name=spec[2], uv=if i == 61 then kingfisherUV else nil }
    end
    return pictures[i]
end
local function dial(Draw, r, ink)
    local cx,cy = 143,251
    Draw.shape("circle",cx-89,cy-89,178,178,bg)
    for _,d in ipairs({ 158, 100, 48 }) do Draw.shape("ring",cx-d/2,cy-d/2,d,d,line) end
    Draw.line(cx,cy-82,cx,cy+82,2,line)
    Draw.line(cx-82,cy,cx+82,cy,2,line)
    Draw.shape("tri_down",cx-6,cy-84,12,9,white)
    Draw.shape("circle",cx-5,cy-5,10,10,white)
    local angle = math.atan2(r.x,r.y) + yaw
    local d = 20 + math.sqrt(math.min(1,r.meters/RADIUS))*48
    local x,y = cx+math.sin(angle)*d, cy-math.cos(angle)*d
    Draw.shape("soft",x-19,y-19,38,38,ink)
    Draw.shape("circle",x-7,y-7,14,14,ink)
end
local function wave(Draw, r, ink, shift)
    local voice = r and not r.candidate and voices[birds[r.id][3]]
    local phase = if r and not current(r) then r.seen else time
    for i = 1, 36 do
        local t = phase + i*0.043
        local h = 4
        if voice then
            local p = t*voice[1] + r.id*0.37
            local burst = math.max(0, math.sin(p*math.pi)) ^ 1.7
            local trill = 0.42 + 0.58*math.abs(math.cos(p*voice[2]+i*0.81))
            h += math.floor((136-83*math.min(1,r.meters/RADIUS))*burst*trill)
        else
            h = 3
        end
        Draw.rect(42 + 15*(i-1), 437+shift-h/2, 8, h, if r and h > 5 then ink elseif r then muted else line)
    end
end
local fallback, hudAt, hudError, hudReady = false, nil, nil, false

-- Mirror VISE game_ui.cpp prompt_create_impl. Context-free standard
-- prompts use the stock lower-right HUD stack. Register a game action and
-- a localized label only. No key names, device checks or sprite fallback.
local PROMPT = {
    begin = "0xA5AE6BE6FB06821B", kind = "0x6406DC4E0B5A3BAF",
    action = "0x6B5F7DA74ACAD48B", standard = "0x66888BE43399A986",
    label = "0x62CFE87AB90C8339", finish = "0x5DD527460855D969",
    pressed = "0xE2C0533AD878339E", valid = "0x22EA7656CB8B9604", delete = "0xB2EC30A6FF121772",
    priority = "0x2F2E9D7635DB0AD7", attribute = "0x1D1E7FC0A9F1892A",
}
local prompts, promptRetry, promptCheck, promptMode = {}, 0, 0, nil
-- Only a fresh press on the displayed bird and action may change the lock.
local TrackKey = (function()
    local T = {}
    local shown, mode, view
    local lastAccept, lastExtra, lastAlt
    function T.reset()
        shown, mode, view = nil, nil, nil
        lastAccept, lastExtra, lastAlt = true, true, true
        T.asking,T.failed,T.released,T.cancelBack=false,false,false,false
    end
    function T.show()
        local r = rows[selected()]
        mode = if r and not T.asking then Track.action(r) else nil
        shown, view = if mode then rowKey(r) else nil, detail
        -- Do not let a quiet/live resort move the row under an offered tap.
        if shown and not focus then focus=shown end
        return mode
    end
    function T.available(r,includeFixed)
        return r and shown==rowKey(r) and view==detail and (mode=="track" or mode=="switch"
            or (includeFixed and (mode=="pin" or mode=="switchPin")))
    end
    local function edge(action)
        local prompt=prompts[action]
        if not prompt or time-started<0.18 then return nil end
        local ok,valid=pcall(vise.native.call,PROMPT.valid,"i32->b",prompt.id)
        if not ok or not valid then promptCheck=0 return nil end
        -- The prompt manager and PAD can both see taps between samples.
        local read,pressed=pcall(vise.native.call,PROMPT.pressed,"i32->b",prompt.id)
        if read and pressed==true then return "hud" end
        if Input.pressed(action) then return "game" end
        for _,hash in ipairs(PHONE_KEYS[action]) do
            local got,down=pcall(vise.native.call,"0xE224B6D0A7FBE8EF","i32,u32->b",0,hash)
            if got and down==true then return "pad" end
        end
        return nil
    end
    function T.poll()
        local accept,extra,alt=Input.held("accept"),Input.held("extra"),Input.held("alt")
        local priorAccept,priorExtra,priorAlt=lastAccept,lastExtra,lastAlt
        lastAccept,lastExtra,lastAlt=accept,extra,alt
        if T.cancelBack then
            -- The native press can trail the HUD cancel edge by one tick.
            T.cancelBack=Input.held("back")
            if T.cancelBack then return true end
        end
        local moving=Input.pressed("up") or Input.pressed("down") or Input.pressed("left") or Input.pressed("right")
        if T.asking then
            -- A held opener, a stale HUD handle, or a press on the frame
            -- that focus changes must never confirm a destructive action.
            local cancel=edge("back") or Input.pressed("back")
            local yes=edge("accept")
            if yes then lastAccept=true end
            if cancel or candidates or detail or #rows==0 then
                T.cancelBack=cancel~=nil and cancel~=false
                T.asking,T.failed=false,false
            elseif not accept and not alt and not extra and not yes and not Input.held("back") then
                T.released=true
            elseif yes and T.released and not priorAccept and not moving and not alt and not extra
                    and not Input.held("back") and promptMode=="clear" then
                T.released=false
                T.failed=not history.erase()
                T.asking=T.failed
            end
            return true
        end

        local r=rows[selected()]
        if not r then return false end
        -- The native top face action owns tracking in both views.
        local action="extra"
        local prompt=prompts[action]
        local source=if shown and view==detail and rowKey(r)==shown and prompt and prompt.label==mode
            then edge(action) else nil
        local clear=not candidates and not detail and edge("alt")
        if clear then lastAlt=true end
        if source then lastExtra=true end
        if not moving and not Input.held("back") then
            if clear and not priorAlt and not accept and not extra and not source then
                T.asking,T.released,T.failed=true,false,false
                return true
            end
            if source and not priorExtra and not alt and not clear and not accept
                and Track.action(r)==mode and Track.toggle(r) then
                focus=shown
                say("tracking input bird="..r.id.." action="..action.." source="..source.." mode="..mode)
            end
        end
        return false
    end
    return T
end)()

local function removePrompt(row)
    if row.id then pcall(vise.native.call, PROMPT.delete, "i32->", row.id) end
    if row.text then pcall(g.text_key_release, row.text) end
end
local function clearPrompts()
    TrackKey.reset()
    for _, row in pairs(prompts) do removePrompt(row) end
    table.clear(prompts)
    promptMode, promptCheck = nil, 0
end
-- These labels already belong to the game. Never release a stock hash.
L.stock = {back=0x30E1321B, cancel=0x34B5C157, details=0x249059B1}
local function addPrompt(action, label)
    local row = {label=label}
    local ok, err = pcall(function()
        local key = L.stock[label]
        if not key or not L.lookup(key) then
            key = g.text_key(L.word(label))
            if type(key) ~= "number" or key == 0 then error("text key") end
            row.text = key
        end
        row.lang = L.lang
        local id = vise.native.call(PROMPT.begin, "->i32")
        if type(id) ~= "number" or id == 0 or id == -1 then error("begin") end
        row.id = id
        vise.native.call(PROMPT.kind, "i32,i32->", id, 7)
        vise.native.call(PROMPT.kind, "i32,i32->", id, 17)
        vise.native.call(PROMPT.action, "i32,u32->i32", id, PHONE_KEYS[action][1])
        if action=="alt" then
            -- Priority is a five-value native enum. Only our list action
            -- competes with the phone's Reminders prompt.
            pcall(vise.native.call,PROMPT.priority,"i32,i32->",id,4)
        end
        -- Attribute 61 keeps our HUD prompts visible when their underlying
        -- phone controls are disabled. Only handles created above are touched.
        pcall(vise.native.call,PROMPT.attribute,"i32,i32,b->",id,61,true)
        vise.native.call(PROMPT.standard, "i32,i32->", id, 0)
        vise.native.call(PROMPT.label, "i32,i32->", id, if key >= 2^31 then key-2^32 else key)
        vise.native.call(PROMPT.finish, "i32->", id)
        if not vise.native.call(PROMPT.valid, "i32->b", id) then error("invalid") end
    end)
    if not ok then
        removePrompt(row)
        promptRetry = time + 2
        say("native prompt unavailable action=" .. action .. " " .. tostring(err))
        return false
    end
    prompts[action] = row
    return true
end
local function updatePrompts()
    local mode = if #rows == 0 then "empty" elseif detail then "detail" else "list"
    if #rows > 1 then mode ..= "+move" end
    local action = TrackKey.show()
    if action then mode ..= "+" .. action end
    local canClear=not candidates and not detail and #rows>0
    if TrackKey.asking then mode="clear" elseif canClear then mode..="+clear" end
    if promptMode == mode and time < promptCheck then return end
    local wanted = {back="back", extra=action}
    if #rows > 0 then
        wanted.accept = if detail then "list" else "details"
    end
    if #rows > 1 then wanted.up, wanted.down = "previous", "next" end
    if TrackKey.asking then
        wanted={back="cancel",accept="confirm"}
    elseif canClear then
        wanted.alt="clear"
    end
    for action, row in pairs(prompts) do
        local ok, valid = pcall(vise.native.call, PROMPT.valid, "i32->b", row.id)
        if ok and valid == false then row.id = nil end
        if row.label ~= wanted[action] or (row.text and row.lang ~= L.lang) or not ok or not valid then
            removePrompt(row)
            prompts[action] = nil
            promptMode = nil
        end
    end
    if time < promptRetry then return end
    for _, action in ipairs({"back","accept","up","down","extra","alt"}) do
        if wanted[action] and not prompts[action] and not addPrompt(action, wanted[action]) then
            promptMode = nil
            return
        end
    end
    if promptMode ~= mode then say("native prompts valid mode=" .. mode) end
    promptMode, promptCheck = mode, time + 0.5
end

local function paint(Draw, words)
    local function displayName(id)
        local s = if Draw.image then name(id) else L.names[id] or L.fallback(id)
        return L.font(s, birds[id][2])
    end
    local function pair(y, left, right)
        words(left, 42, y, 21, "plain", muted, nil, 209)
        words(right, 574, y, 22, "bold", white, "right", 310)
    end
    local index = selected()
    local r = rows[index]
    local active = Track.matches(r)
    local point = if active and Track.live then Track.live else r
    local online = last and time-last <= 2.5
    local connecting = not online and time-started > 2.5
    local ink = if active or (r and current(r)) then accent else muted
    Draw.rect(0, 0, 618, 1080, bg)
    for i, height in ipairs({ 15, 32, 44, 24, 10 }) do
        Draw.rect(21 + 10*i, 72-height/2, 6, height, accent)
    end
    words(text("title"), 99, 56, 31, "bold", white, nil, 252)
    if TrackKey.asking then
        Draw.round_rect(28,290,562,430,23,panel)
        words(text("clearAsk"),309,350,34,"bold",white,"center",490)
        local count = if #heard==1 then text("oneRecord") else text("records",#heard)
        words(count,309,454,25,"plain",white,"center",490)
        if Track.target then
            words(text("willStop"),309,518,23,"plain",warm,"center",490)
        end
        if TrackKey.failed then
            words(text("failed"),309,610,22,"bold",warm,"center",490)
        end
        return
    end
    local mode = if active and not Track.live then text("last")
        elseif active and Track.live.lost then text("locating")
        elseif active then text("tracking")
        elseif TrackKey.available(r) then text("ready")
        elseif candidates then text("nearby")
        elseif r and r.handle and r.calls==1 and not r.archived then text("first")
        elseif r then text("saved")
        elseif connecting then text("connecting") else text("listening")
    words(mode, 580, 61, 20, "bold", if connecting and not active then warm else accent, "right", 212)
    local shift = if not r and not candidates then 176 else 0
    Draw.round_rect(28, 139+shift, 562, 385, 23, panel)
    if r then
        local pic = pictures[r.id]
        if pic and Draw.image and not detail then
            Draw.image(pic, 53, 162, 178, 178, { 236, 236, 236 }, pic.uv)
        else
            dial(Draw, point, ink)
        end
        words(displayName(r.id), 255, 178, 36, "bold", white, nil, 310)
        local description = if candidates then text("unconfirmed")
            elseif r.archived then text("saved")
            elseif r.kind == "alarm" then text("alarm")
            elseif r.kind == "distant" then text("distant") else text(birds[r.id][3])
        words(description, 255, 242, 24, "bold", ink, nil, 310)
        words(bearing(point) .. "  /  " .. distance(point) .. (if not candidates or not r.count then "" else "  /  " .. (if r.count == 1 then text("oneBird") else text("birds",r.count))),
            255, 300, 20, "plain", muted, nil, 310)
    else
        words(if candidates then text("empty") elseif online then text("silent") elseif connecting then
            text("connecting") else text("search"),
            309, 228+shift, 32, "bold", white, "center", 494)
        words(text("hint"), 309, 309+shift, 20, "plain", muted, "center", 494)
    end
    wave(Draw, r, ink, shift)
    if not r then
        if candidates then pair(617, text("nearbyBirds"), text("meters",RADIUS)) end
    elseif detail then
        local key = if r.id <= 64 then string.format("GBW  /  %02d", r.id) else text("other")
        words(key, 42, 574, 21, "bold", accent, nil, 267)
        words(if candidates then text("possible") elseif current(r) then text("identified") else age(r), 574, 574, 20, "bold", muted, "right", 245)
        words(displayName(r.id), 42, 634, 25, "bold", white, nil, 532)
        Draw.rect(42, 701, 532, 2, line)
        pair(744, if active and Track.live then text("liveDirection") elseif candidates then text("direction") else text("source"), bearing(point) .. "  /  " .. distance(point))
        pair(818, text("elevation"), text("meters",string.format("%+.1f", point.z)))
        if active then
            local seconds=Track.remaining
            pair(892,text("left"),string.format("%d:%02d  /  ",math.floor(seconds/60),seconds%60)..text("within",Track.radius))
        elseif TrackKey.available(r,true) then
            pair(892,text("limits"),text("meters",Track.radius).."  /  "..text("minutes",Track.seconds/60))
        else
            pair(892, text("signal"), if current(r) then strength(r) else "-")
        end
    else
        words(if candidates then text("nearbyBirds") else text("identified"), 36, 570, 21, "bold", muted, nil, 389)
        words(tostring(index) .. " / " .. tostring(#rows), 582, 570, 20, "bold", muted, "right")
        local first = windowStart(index)
        if #rows>3 then
            local thumb=math.max(26,352*3/#rows)
            Draw.rect(594,640,7,352,line)
            Draw.rect(594,640+(352-thumb)*(first-1)/(#rows-3),7,thumb,accent)
        end
        for i = first, math.min(first+2,#rows) do
            local item = rows[i]
            local y = 640 + (i-first)*128
            local on = i == index
            if on then
                Draw.round_rect(28, y, 562, 96, 14, line)
                Draw.rect(28, y+23, 6, 50, accent)
            end
            words(tostring(i) .. "  " .. displayName(item.id), 53, y+34, 24, "bold", if on then accent else white, nil, 297)
            local locked = Track.matches(item)
            words(bearing(if locked and Track.live then Track.live else item), 410, y+36, 19, "plain", muted, "center", 82)
            words(if locked then text("tracking") elseif candidates or item.archived or current(item) then distance(item) else age(item),
                565, y+36, 19, "bold", if locked then accent elseif current(item) then white else muted, "right", 100)
        end
    end
    local pending=history.incoming
    if pending and not candidates then
        words(text("newCall",displayName(pending.id)),309,1018,20,"bold",accent,"center",520)
    end
end

-- VISE's phone_app supplies the same calibrated phone rectangle used by
-- its own apps. Only draw in the HUD callback, under a phone-sized scissor.
-- This path shares all list, detail, dial, waveform and input state.
local hasPhoneApp, PhoneApp = pcall(require, "phone_app")
local ui = vise.ui
local hudBird, hudReported = nil, nil
local function drawClipped(rect)
    local sx, sy = rect.w / 618, rect.h / 1080
    local scale = math.min(sx, sy)
    local function box(x,y,w,h,rad,c)
        ui.draw_rect(rect.x+x*sx, rect.y+y*sy, w*sx, h*sy, c[1]/255,c[2]/255,c[3]/255,1,rad*scale)
    end
    local function linePx(x,y,xx,yy,d,c)
        ui.draw_line(rect.x+x*sx, rect.y+y*sy, rect.x+xx*sx, rect.y+yy*sy,
            c[1]/255,c[2]/255,c[3]/255,1, math.max(1,d*scale))
    end
    local function shape(kind,x,y,w,h,c)
        if kind == "ring" then
            ui.draw_rect_outline(rect.x+x*sx,rect.y+y*sy,w*sx,h*sy,
                c[1]/255,c[2]/255,c[3]/255,1, w*scale/2, 1)
        elseif kind == "tri_down" then
            linePx(x,y,x+w/2,y+h,3,c)
            linePx(x+w/2,y+h,x+w,y,3,c)
        elseif kind ~= "soft" then
            box(x,y,w,h,w/2,c)
        end
    end
    local function write(t,x,y,cap,face,c,align,room)
        local weight = if face == "bold" then 2 else 0
        local size = cap * scale * 1.28
        local limit = room and room*sx
        if limit then
            local width = ui.measure_text_px(t,size,weight)
            if width > limit then size *= limit/width end
        end
        local a = if align == "right" then 2 elseif align == "center" then 1 else 0
        if not ui.draw_text_px(rect.x+x*sx,rect.y+y*sy,t,size,c[1]/255,c[2]/255,c[3]/255,1,weight,a) then
            error("phone text unavailable")
        end
    end
    paint({rect=function(x,y,w,h,c) box(x,y,w,h,0,c) end, round_rect=box,
        line=linePx, shape=shape}, write)
end

local APP_LABEL, BRIDGE = "GBW Bird ID", 0x47421014
local clearGen, fillGen, requestUntil, wasIdle = nil, nil, nil, false
local function sameHome(state)
    return not state.home_fill_active and state.home_clear_generation == clearGen and state.home_fill_generation == fillGen
end
local function ownsPhone(state)
    return claimed and type(state) == "table" and state.home_active == true and state.native_overlay_busy == true
        and state.overlay_token == app and state.overlay_label == APP_LABEL and sameHome(state)
end
local function drawPhone()
    if not reading or not ownsPhone(g.phone.screen_state()) then return end
    local rect = PhoneApp.screen_pixels()
    local w,h = ui.viewport_size()
    if not rect.is_open or not (rect.x >= 0 and rect.y >= 0 and rect.w > 0 and rect.h > 0
        and rect.x+rect.w <= w+1 and rect.y+rect.h <= h+1) then return end
    ui.push_clip_rect(rect.x,rect.y,rect.w,rect.h)
    local ok, why = pcall(drawClipped, rect)
    ui.pop_clip_rect()
    if not ok then error(why) end
    if not hudAt then say("clipped display drawn" .. status()) end
    hudAt = time
    local row = rows[selected()]
    hudBird = if row and not candidates then row.id else nil
end

if hasPhoneApp and ui and ui.on_hud and ui.draw_text_px and ui.measure_text_px
    and ui.push_clip_rect and ui.pop_clip_rect and g.phone.screen_rect then
    hudReady = pcall(ui.on_hud, function()
        if not opened or not fallback or stopped then return end
        local ok, why = pcall(drawPhone)
        if not ok then hudError = tostring(why) end
    end)
end

-- VISE Extensions is the only way to enable diagnostics. No saved flags,
-- phone shortcuts or debug rows are exposed on the listening screen.
local debugOptions = {nearby=false, overlay=false, overlayFailed=false}
local menuBusy, menuSeen, menuData, reportAt = false, nil, nil, 0
local function debugOption(key, enabled)
    debugOptions[key] = enabled
    -- Hiding diagnostics must not leave a silent bird locked with no way
    -- to stop it in the normal list. Putting away the phone keeps the lock.
    if key=="nearby" and not enabled and Track.target and Track.target.candidate then
        Track.stop("nearby disabled")
    end
    if not opened then return end
    if key == "nearby" then
        TrackKey.reset()
        candidates, detail, batch, due = enabled, false, nil, time
        focus=Track.focusKey()
        history.incoming,history.browseUntil=nil,0
        nearbyRows = {}
        rows = if candidates then nearbyRows else heard
    else
        fallback, hudAt, hudBird, hudReported = enabled and hudReady, nil, nil, nil
    end
    say("debug " .. key .. "=" .. tostring(enabled))
end
-- Only the native Kingfisher page publishes these settings. Never create
-- an Extensions page and never poll the JSON command mailbox.
if vise.events and vise.events.on then
    pcall(vise.events.on, "gbw:bird_menu_8", function(value)
        if type(value) == "number" and value%1==0 and value>=0 and value<8192 then
            local radius = value%1024
            if radius>=25 and radius<=500 and radius%25==0 then menuData = value end
        end
    end)
end
local function pollDebug()
    if menuData then
        local value = menuData
        menuData = nil
        if not menuSeen then say("menu linked kingfisher_debug scanner=20") end
        menuSeen, menuBusy = time, value >= 4096
        local range = value % 1024
        if range ~= RADIUS then
            RADIUS = range
            batch, watch, tracked, nearbyRows, cursor = nil, {}, {}, {}, 1
            due, checkAt, reportAt = time, 0, 0
            rows = if candidates then nearbyRows else heard
            say("radius=" .. range)
        end
        local a, b = bit32.btest(value,1024),bit32.btest(value,2048)
        if a ~= debugOptions.nearby then debugOption("nearby",a) end
        if not b then debugOptions.overlayFailed = false end
        if not debugOptions.overlayFailed and b ~= debugOptions.overlay then debugOption("overlay",b) end
    elseif menuSeen and time-menuSeen > 2.5 then
        menuBusy, menuSeen = false, nil
        debugOption("nearby",false)
        debugOption("overlay",false)
    end
    if menuSeen and time >= reportAt and vise.events.emit then
        reportAt = time + 0.5
        pcall(vise.events.emit,"gbw:bird_status_8",
            math.min(#watch,9999) + history.kinds*10000 + (if voiceOnline then 1000000 else 0))
    end
end
local stage, notified = "idle", false
local handingOver = false
local function cancelHandoff()
    if handingOver then
        handingOver = false
        pcall(g.phone.overlay_set, BRIDGE, false)
    end
end
function history.erase()
    if not journal.erase() then
        say("clear failed, saved locations unchanged")
        return false
    end
    Track.stop("list cleared")
    -- Keep the current onsets as suppressed until actual silence or a new
    -- playback stamp. Dropping the samples would immediately repopulate.
    for _,p in pairs(pulses) do history.ignore(p) end
    -- A half-completed pair before Clear cannot combine with the next tap.
    for _,w in ipairs(watch) do w.base,w.raised,w.closed=nil,nil,nil end
    if batch then
        for _,w in ipairs(batch.watch) do w.base,w.raised,w.closed=nil,nil,nil end
    end
    voicePacket=nil
    table.clear(heard)
    table.clear(history.byKey)
    table.clear(history.species)
    history.kinds,history.incoming,history.browseUntil=0,nil,0
    rows,focus,detail=heard,nil,false
    reported,hudBird,hudReported=nil,nil,nil
    say("cleared bird locations scanner=20")
    return true
end
local function resetListener()
    Track.stop("reset")
    dropGuidance()
    table.clear(pulses)
    batch, last, backend, voicePacket = nil, nil, nil, nil
    nearbyRows, watch, tracked = {}, {}, {}
    cursor, checkAt, due = 1, 0, time
    history.billCursor,history.billAt=nil,nil
end
local homeTap, nestedLaunch = nil, false
local function close(reason)
    homeTap = nil
    if requestUntil and app and reason ~= "another app" then pcall(g.phone.overlay_set,app,false) end
    requestUntil, clearGen, fillGen = nil, nil, nil
    forgetControls()
    clearPrompts()
    cancelHandoff()
    if reason=="unload" or reason=="provider changed" or reason=="exception" then
        resetListener()
    else
        -- Losing phone ownership does not invalidate a recent world sound.
        -- Keep the original observation time, including across a rapid reopen.
        batch, due, idleAt = nil, time, time
    end
    if not opened then return end
    say("display closed reason=" .. reason .. " stage=" .. stage .. status() .. " scanner=20 input=off")
    opened, detail, focus = false, false, nil
    history.incoming,history.browseUntil=nil,0
    fallback, hudAt, candidates, rows = false, nil, false, {}
    hudBird, hudReported = nil, nil
    giveBack(reason == "another target" or reason == "another app")
    if claimed and reason ~= "another app" then
        pcall(g.phone.overlay_set, app, false)
        -- A duplicate tap while claimed starts a newer page-navigation hold.
        -- Release that exact tile only after the previous claim has gone.
        if nestedLaunch then
            local ok, state = pcall(g.phone.screen_state)
            if ok and state and state.overlay_token==0 and not state.native_overlay_busy then
                pcall(g.phone.overlay_set,app,false)
            end
        end
    end
    claimed, nestedLaunch = false, false
end
local function inCall()
    if not g.phone.call_state then return false end
    local state = g.phone.call_state()
    return type(state) == "table" and (state.is_on_call or state.state == "ringing" or state.state == "connected")
end
local function listenBeforeLaunch()
    -- Listen independently of the desktop and other apps. This path only
    -- samples world cues, never the handset, HUD, or any control flags.
    if time < idleAt then
        if #watch>0 and vise.native.available() and not inCall() then history.billTick() end
        return
    end
    idleAt = time + 0.08
    local paused = not vise.native.available() or inCall()
    if not paused then listen() end
    updateCalls(paused)
    if last and time-last>4 then
        -- A stale pool is not evidence that previously heard calls stopped
        -- existing. Drop its handles, retaining the independent sound history.
        nearbyRows, watch, tracked, cursor, last = {}, {}, {}, 1, nil
    end
end
local function otherOwner(state)
    return type(state)=="table" and (state.overlay_token or 0)~=0
        and not (state.overlay_label==APP_LABEL and (state.overlay_token==app or (handingOver and state.overlay_token==BRIDGE)))
end
local function interrupted()
    local state = g.phone.screen_state()
    if otherOwner(state) then return "another app" end
    if not g.phone.is_open() then return "phone closed" end
    if inCall() then return "call" end
    if type(state) ~= "table" or state.home_active ~= true then return "no home state" end
    if not sameHome(state) then return "home rebuilt" end
    if not ownsPhone(state) then return "focus lost" end
    return nil
end
-- LOCALIZATION::GET_CURRENT_LANGUAGE is a 32-bit language name hash.
-- A transient unavailable native does not discard a known language.
function L.refresh(force)
    if (not force and time < L.due) or not vise.native.available() then return end
    L.due = time + 0.5
    local ok, hash = pcall(vise.native.call,"0x397CA033246E825A","->u32")
    local index = if ok and type(hash)=="number" then L.index(hash % 2^32) else nil
    if not index and not L.checked then
        localeAttempts += 1
        if localeAttempts < 6 then return end
    end
    local changed = not L.checked or (index ~= nil and (index ~= L.lang or not L.native)) or L.reset
    if changed then
        if index then L.native = true end
        L.lang, L.checked, L.reset = index or L.lang, true, false
        L.names, L.retry, L.warmed = {}, {}, {}
        L.compass = L.axes(L.word("compass"))
        local warm = {}
        for key in pairs(L.ui) do table.insert(warm, L.word(key)) end
        L.warm(table.concat(warm))
        -- Do not cancel a confirmation or consume the current input edge.
        promptCheck, lastOrigin = 0, nil
        say("scanner=20 language=" .. L.codes[L.lang] .. " native=" .. tostring(L.native==true)
            .. " hash=" .. tostring(hash))
    end
    if L.prepareLegacy then L.prepareLegacy() end
    L.guide(L.lang, changed)
    if app and L.tile ~= L.lang then
        local screen = g.phone.screen_state()
        local icon = pictures[63]
        if not icon or not screen or screen.home_fill_active or otherOwner(screen) then return end
        -- Same name updates the existing slot. Never remove the player's app.
        local added, id = pcall(g.phone.app_add,"gbw_birdid",L.word("title"),icon.key)
        if added and id == app then
            L.tile = L.lang
            say("scanner=20 tile language=" .. L.codes[L.lang] .. " id=" .. id)
        end
    end
end
local function start()
    local state = g.phone.screen_state()
    if otherOwner(state) then close("another app") return end
    if inCall() or time >= requestUntil then
        say("launch cancelled scanner=20")
        close("launch cancelled")
        return
    end
    -- app_poll consumes the tap. Keep it across a short home refresh or
    -- a temporarily unavailable claim, never beyond a call or another app.
    if type(state)~="table" or not state.home_active or state.home_fill_active
        or not g.phone.is_open() or not vise.native.available() then return end
    if handingOver and state.overlay_token~=BRIDGE then close("handoff interrupted") return end
    if state.native_overlay_busy and state.overlay_token==0 then return end
    local ok, result = pcall(g.phone.overlay_set, app, true, APP_LABEL)
    if not ok or result~=true then return end
    claimed, requestUntil = true, nil
    clearGen, fillGen = state.home_clear_generation, state.home_fill_generation
    opened, lost, focus, detail, toldPaint, reported = true, 0, nil, false, false, nil
    history.incoming,history.browseUntil=nil,0
    started, due, last, batch, checkAt, lastScanLog = time, time, nil, nil, 0, time-8
    lastOrigin=nil
    local caught = refreshHistory()
    say("pre-roll seconds=" .. LEAD_IN .. " calls=" .. caught .. " saved=" .. #heard)
    notified, problem, hudError = false, "", nil
    table.clear(observed)
    promptRetry = 0
    candidates, fallback = debugOptions.nearby, debugOptions.overlay and hudReady
    focus=Track.focusKey()
    say("launch scanner=20 claim=true resumed=" .. tostring(handingOver))
    handingOver = false
    for i = 61, 64 do pcall(picture, i) end
    L.refresh(true)
end

local preparePortrait
local function register()
    wait = 3
    if not vise.native.available() then return end
    if g.status and not string.find(g.status() or "", "phone_app_events=ready", 1, true) then return end
    local screen = g.phone.screen_state()
    if type(screen) ~= "table" then return end
    local active = screen.overlay_token and screen.overlay_token ~= 0
    if active and (not gridOwnsPictures or screen.overlay_label ~= APP_LABEL) then return end
    if not L.checked then wait = 0.5 return end
    local icon, reason = picture(63)
    if not icon then say("waiting for blackbird.jpg: " .. tostring(reason)) return end
    local id, why = g.phone.app_add("gbw_birdid", L.word("title"), icon.key)
    if type(id) == "number" and id > 0 then
        if active then
            -- v5 can already be open with Back blocked. Only the *same*
            -- registered GBW app may yield. Let its own interruption handler
            -- release the handset before allocating ours on the next tick.
            if id ~= screen.overlay_token then return end
            local now = g.phone.screen_state()
            if type(now) ~= "table" or now.overlay_token ~= id or now.overlay_label ~= APP_LABEL
                or not now.native_overlay_busy or not g.phone.is_open() or inCall() or not phoneInHand() then return end
            if g.phone.overlay_set(BRIDGE, true, APP_LABEL) ~= true then return end
            handingOver = true
        end
        app, wasIdle, L.tile = id, false, L.lang
        -- Warm the reusable sprite independently of a map point. Wait for
        -- the next ticks so app registration and JPEG decode don't coincide.
        if Radar.ready then preparePortrait=time+0.35 end
        say("tile registered id=" .. tostring(id) .. " scanner=20 controls=game prompts=native handoff=" .. tostring(handingOver)
            .. " tracking_map=" .. tostring(Radar.ready))
        if g.phone.unlocked_apps then
            local read, home = pcall(g.phone.unlocked_apps)
            if read and type(home) == "table" then
                for _, tile in ipairs(home) do
                    if tile.custom and tile.id == id then say("home slot=" .. tostring(tile.slot)) break end
                end
            end
        end
    else
        say("waiting for tile: " .. tostring(why))
    end
end

local function paintGame()
    paint(Draw, L.legacyWords or words)
end
local function display(dt, hand)
    Draw.begin_frame(dt)
    Draw.set_screen(W,H)
    if Draw.backend() ~= "game" then return "sprite backend" end
    return show(hand, time, paintGame)
end
local function render(dt, hand)
    if hand then
        if phone and phone ~= hand then
            say("display pending hand changed" .. status())
            giveBack()
            lost, reported = 0, nil
        end
    end
    local ok, state = pcall(display, dt, hand)
    local ended, err = pcall(Draw.end_frame)
    if not ended and not toldPaint then toldPaint = true say("frame cleanup failed: " .. tostring(err)) end
    if not ok then
        if not toldPaint then toldPaint = true say("display failed: " .. tostring(state)) end
        state = "render error"
    end
    if state == "another target" then close(state) return end
    problem = state
    -- Tequila .5 can submit 32767 and keep reporting 35. A delayed
    -- acknowledgement must neither close the phone nor enable the overlay.
    local painting = state == "bound" or state == "awaiting readback" or state == "warming up"
    if state == "awaiting readback" and drawn >= 5 and not notified then
        say("display pending" .. status())
        notified = true
    end
    if hudError then
        say("clipped display failed: " .. hudError)
        hudError = nil
        debugOptions.overlayFailed = true
        debugOption("overlay", false)
        menuData = nil
    end
    local clipped = fallback and hudAt and time-hudAt < 0.5
    if clipped then
        if hudBird and hudBird ~= hudReported then say("clipped result bird=" .. hudBird .. " via " .. (backend or "history")) end
        hudReported = hudBird
    end
    lost = if painting or (clipped and hand ~= nil) then 0 else lost+dt
    if lost >= 2 then close("timeout " .. state) return end
    local item = rows[selected()]
    if painting and submitted and item and not candidates and item.id ~= reported then
        reported = item.id
        say("result bird=" .. item.id .. " via " .. (backend or "history") .. " cue=" .. item.kind)
    elseif not item or candidates then reported = nil end
end

-- A successful poll returning 0 means "nothing queued". A service error,
-- a focus event on its own, or an Accept held on entry never opens the app.
local function focusedLaunch(polled)
    local prior = homeTap
    homeTap = nil
    if polled ~= 0 or opened or claimed or requestUntil or handingOver or menuBusy
        or not menuSeen or not g.phone.selected_app or not g.phone.is_open() then return false end
    local s = g.phone.screen_state()
    if type(s)~="table" or not s.home_active or s.home_fill_active or s.native_overlay_busy or s.overlay_token~=0
        or s.focused_app_kind~="vise_app" or s.focused_app_id~=app or s.focused_tile_id~=app
        or not vise.native.available() or inCall() then return false end
    -- selected_app also validates that desktop inputs are enabled and the
    -- row's current id and label still match the phone's focus record.
    local row = g.phone.selected_app()
    if type(row)~="table" or not row.custom or row.locked~=false or row.id~=app
        or row.tile_id~=app or row.slot~=s.focused_slot then return false end
    local hand = phoneInHand()
    if not hand then return false end
    local same = prior and prior.id==app and prior.hand==hand and time-prior.at<0.25
        and prior.slot==row.slot and prior.change==s.home_change_generation
        and prior.clear==s.home_clear_generation and prior.fill==s.home_fill_generation
    if same and prior.edge then
        -- Give VISE's normal launch queue one more tick. Never synthesize
        -- a press, enqueue an app, or change a control flag on the desktop.
        say("launch recovered via focused Accept slot=" .. row.slot)
        return true
    end
    local down = false
    for _,hash in ipairs(PHONE_KEYS.accept) do
        local ok,held = pcall(vise.native.call,"0x6A8DA5B50C5DE432","i32,u32->b",0,hash)
        if not ok or type(held)~="boolean" then return false end
        if held then down=true break end
    end
    if not same then say("desktop focused slot=" .. row.slot .. " fill=" .. tostring(s.home_fill_generation)) end
    homeTap = {id=app, hand=hand, at=time, slot=row.slot, change=s.home_change_generation,
        clear=s.home_clear_generation, fill=s.home_fill_generation, down=down, edge=same and down and not prior.down}
    return false
end

local function tick(dt)
    if stopped then return end
    if Home.held and not reading then Home.capture(false) end
    stage = "provider"
    time += dt
    local online = voiceSeen ~= nil and time-voiceSeen < 2.5
    if online ~= voiceOnline then
        voiceOnline = online
        say("scanner=20 GBW voice source=" .. tostring(online))
    end
    local debugOK, problem = pcall(pollDebug)
    if not debugOK then
        debugOption("nearby", false)
        debugOption("overlay", false)
        menuBusy, menuData, menuSeen = false, nil, nil
        say("debug menu unavailable " .. tostring(problem))
    end
    if not g.available() then close("provider unavailable") return end
    local provider = if g.generation then g.generation() else 0
    if provider ~= host then
        claimed = false
        close("provider changed")
        host, app, pictures, wait, localeAttempts = provider, nil, {}, 0, 0
        L.tile, L.due, L.reset = 0, 0, true
    end
    L.refresh(false)
    if not app then
        stage = "register"
        wait -= dt
        if wait <= 0 then register() end
        listenBeforeLaunch()
        return
    end
    if preparePortrait and time>=preparePortrait then
        local ok,style,err=pcall(BirdLook.get,true)
        local loaded,preview,why=pcall(BirdLook.get,false)
        if ok and style and loaded and preview then
            preparePortrait=nil
            say("scanner=20 map avatar ready style="..tostring(style).." preview="..tostring(preview))
        else
            preparePortrait=time+5
            say("scanner=20 map avatar pending "..tostring(if not ok then style elseif not loaded then preview else err or why))
        end
    end
    -- End a stale session *before* consuming the next tap, even when the
    -- desktop was cleared and filled between two callbacks.
    if opened then
        local why = interrupted()
        if why then close(why) end
    end
    stage = "poll"
    local launched, err = g.phone.app_poll(app)
    if focusedLaunch(launched) then launched=app end
    if not launched and err == "not_found" then
        say("tile lost")
        close("tile lost")
        app, wait, wasIdle = nil, 0, false
        register()
        return
    end
    if launched == app then
        if returning then close("back") elseif opened then nestedLaunch=true end
        -- The VISE queue counts taps. Coalesce double taps into one launch.
        for _ = 1, 7 do if g.phone.app_poll(app) ~= app then break end end
    end
    stage = "launch"
    if not opened and not requestUntil and (launched==app or handingOver) then requestUntil = time+0.85 end
    if requestUntil then
        wasIdle = false
        start()
        if requestUntil then listenBeforeLaunch() return end
    end
    if not opened then
        local idle = not g.phone.is_open() and not inCall()
        if idle and not wasIdle then say("scanner=20 idle") end
        wasIdle = idle
        stage = "recent calls"
        listenBeforeLaunch()
        return
    end
    if started == time then
        local reason = interrupted()
        if reason then close(reason) return end
    end
    if not vise.native.available() then close("native unavailable") return end
    local hand = phoneInHand()
    if not hand then
        if returning then close("back") return end
        if not Track.target and guiding then dropGuidance() end
        listen()
        updateCalls()
        -- VISE's is_open only tests whether the home object still exists.
        -- Keep the rendering grace period without polling or masking input.
        forgetControls()
        clearPrompts()
        stage = "display"
        render(dt, nil)
        return
    end
    stage = "scan"
    listen()
    updateCalls()
    if last and time-last > 2.5 then nearbyRows,watch,tracked,cursor = {},{},{},1 end
    rows = Track.rows()
    if focus and (not rows[selected()] or rowKey(rows[selected()]) ~= focus) then focus, detail = nil, false end
    if menuBusy then
        if returning then close("back") return end
        forgetControls()
        clearPrompts()
        stage = "display"
        render(dt, hand)
        return
    end
    stage = "input"
    if returning then
        stage = "return home"
        if returningHome(dt) then close("back") end
        return
    end
    -- Settle the opening tap per action. A held A must never lock out B.
    readControls(dt, time-started < 0.18)
    local modal=TrackKey.poll()
    maskControls()
    for action in pairs(PHONE_KEYS) do
        if action ~= "extra" and Input.pressed(action) and not observed[action] then
            observed[action] = true
            say("input scanner=20 action=" .. action)
        end
    end
    if modal then
        -- Keep confirmation input on its own page, including its final tap.
        history.browseUntil=time+2
    elseif Input.pressed("back") then
        if detail then
            detail=false
            history.browseUntil=if history.incoming then 0 else time+2
        else
            -- Reveal the original desktop immediately. Keep our own claim
            -- only until this Back is released, with a stuck-key timeout.
            say("returning to home" .. status())
            clearPrompts()
            forgetControls()
            giveBack()
            fallback, returning = false, 1.2
            return
        end
    elseif #rows > 0 then
        local step = if Input.pressed("down") or Input.pressed("right") then 1
            elseif Input.pressed("up") or Input.pressed("left") then -1 else 0
        if step ~= 0 then
            if not candidates then Track.hoverPaused=false end
            focus = rowKey(rows[(selected()-1+step) % #rows+1])
            -- Native direction repeat extends this until browsing stops.
            history.incoming,history.browseUntil=nil,time+2
        end
        if Input.pressed("accept") then
            detail = not detail
            focus = rowKey(rows[selected()])
            if not detail then history.browseUntil=if history.incoming then 0 else time+2 end
        end
    end
    if candidates or Input.held("extra") then
        history.incoming=nil
    elseif Track.target then
        if history.incoming and time-history.incoming.first>4 then history.incoming=nil end
    elseif history.incoming and not detail and time>=history.browseUntil then
        local incoming=history.incoming
        history.incoming=nil
        local first=windowStart(selected())
        if rows[incoming.index]==incoming and (incoming.index<first or incoming.index>first+2) then
            focus=if incoming.index==1 then nil else incoming.key
            say("scroll to call bird="..incoming.id.." index="..incoming.index.." total="..#rows)
        end
    end
    -- A cursor preview belongs to the app. Only an explicit lock belongs
    -- to the player after returning to the desktop or closing the phone.
    local choice = rows[selected()]
    if candidates then
        if Track.target then guiding=nil elseif guiding then dropGuidance() end
    elseif choice and not Track.hoverPaused then
        if not Track.target and guiding ~= choice then lastOrigin=nil end
        guiding=choice
    end
    -- Resolve eligibility on the script thread. Both display paths read
    -- the same cached decision as the native prompts for this frame.
    stage = "prompts"
    updatePrompts()
    stage = "display"
    render(dt, hand)
end

local function updateGuidance(dt)
    local previous=Track.target
    Track.poll()
    if not Track.target and (previous or guiding or lastOrigin)
        and (not opened or returning or candidates or not guiding) then dropGuidance() end
    local goal=Track.live or Track.target or guiding
    local origin=Track.live or (goal and (goal.first or goal))
    if goal and origin~=lastOrigin then
        Radar.focus(goal,Track.live~=nil,Track.target~=nil)
        Focus.focus(goal)
        lastOrigin=origin
    end
    Radar.tick(dt)
    local enabled=false
    if goal and goal.handle and not goal.lost and not menuBusy and g.available() and vise.native.available() then
        local ok,busy=pcall(inCall)
        enabled=ok and not busy
    end
    Focus.tick(dt,enabled)
end
local lastError, errorAt, navigationErrorAt = nil, 0, 0
vise.on_tick(function(dt)
    local ok, err = pcall(tick, dt)
    if not ok then
        local message = "phone unavailable stage=" .. stage .. " " .. tostring(err)
        if opened or message ~= lastError or time >= errorAt then
            say(message)
            lastError, errorAt = message, time + 3
        end
        close("exception")
        wait = 3
    end
    if stopped then return end
    journal.flush()
    local worked,problem=pcall(updateGuidance,dt)
    if not worked and time>=navigationErrorAt then
        say("guidance unavailable "..tostring(problem))
        navigationErrorAt=time+5
    end
end)
vise.on_unload(function(reason)
    if stopped then return end
    stopped = true
    Radar.shutdown(reason)
    Focus.shutdown(reason)
    guiding,lastOrigin=nil,nil
    if reason~="reload" then journal.flush() end
    if reason=="shutdown" then return end
    close("unload")
    if app then pcall(g.phone.app_remove, app) end
    -- The Luau host releases this script's picture holds on unload.
    say("unloaded scanner=20")
end)
