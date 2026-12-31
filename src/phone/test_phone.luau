-- Offline VISE native fixtures. The UI kit and the phone script are unmodified.
-- Record violations outside the script VM. A protected native call or unload
-- callback can swallow an exception, but it cannot clear this observation.
local forbiddenFocus = {
    ["0XD770CEF9B796C4AF"]=true, ["GRAPHICS::_SET_HIGHLIGHT_FOR_ENTITY"]=true,
    ["0X82569A0F4E9DDC34"]=true, ["PLAYER::IS_SPECIAL_ABILITY_ACTIVE"]=true,
}
local focusViolation
local function cycle(chinese, legacy, store)
    local hand, frame, made, drops, tile, launch, front = 2, 0, 0, 0, nil, false, true
    local generation, owner, ringing, current, peak = 1, 0, false, 0, 0
    local targets, callbacks, labels, log = {}, {}, {}, {}
    local failIcon, failPaint, missing, suppressed, unexpected = true, false, false, 0, nil
    local screen, hud, hudLabels, clips, hudFrames = {}, {}, {}, 0, 0
    local showHud, badHud, alloc, stale, failFrame, inputError = true, false, nil, nil, false, false
    local badRect, extraTaps, nearHud = false, 0, false
    local v = { native = {}, events = {}, gameui = { phone = {} }, ui=screen }
    local g, p = v.gameui, v.gameui.phone
    local portrait,style,preview
    g.map={
        sprite_add=function(name,opts)
            assert(not portrait and name=="gbw_blackbird_20" and opts.image=="KingfisherGrid/blackbird.jpg" and opts.shape=="circle")
            portrait=0x7BAD0101
            return portrait
        end,
        style_add=function(name,opts)
            assert(portrait and opts.sprite==portrait and opts.parent==0x3010C163)
            if name=="gbw_bird_last_call_20" then
                assert(not preview and opts.size==0.65)
                preview=0x7BAD0103
                return preview
            end
            assert(not style and name=="gbw_bird_contact_20" and opts.size==1.2)
            style=0x7BAD0102
            return style
        end,
        style_remove=function(key)
            if key==preview then preview=nil else assert(key==style) style=nil end
            return true
        end,
        sprite_remove=function(key) assert(key==portrait and not style and not preview) portrait=nil return true end,
    }
    local published, seq = "", 0
    local menuListener, reply, range, flags, busy = nil, nil, 250, 0, false
    local filling, clears, fills, changes, releases = false, 0, 0, 0, 0
    local attempts, dismiss, rejected, muted = 0, 0, 0, false
    function v.joaat(key)
        if key=="SCRIPT_TASK_COMBAT_ANIMAL_WARN" then return 123 end
        if string.find(key,"@crowing@base",1,true) then return 234 end
        if key=="base" then return 345 end
        return 8
    end
    local function command(menu,item,value)
        seq += 1
        return string.format('{"session":"test","seq":%d,"menu_id":"%s","item_id":"%s","type":"toggle","value":%s}',
            seq,menu,item,tostring(value))
    end
    -- A saved click from the prior script must never enable diagnostics.
    local mailbox = command("gbw_phone_debug","nearby",true)
    v.menu = {
        sync = function(data) published = data return true end,
        poll_cmd = function() return mailbox end,
    }
    local locale = {hash=if chinese then 0x137FA7AC else 0x08659ED8, guide={}, reads={}, labels={},
        title=if chinese then "听声辨鸟" else "Bird ID"}
    local stock = {[0x30E1321B]=if chinese then "返回" else "Back", [0x34B5C157]=if chinese then "取消" else "Cancel",
                   [0x249059B1]=if chinese then "详情" else "Details", [0x0C26ABE4]=if chinese then "停止追踪" else "Stop tracking"}
    local keys, prompts, serial, failPrompt = {}, {}, 0, false
    function g.text_key(s)
        serial += 1
        local key = 0xF0100000 + serial
        keys[key] = s
        return key
    end
    function g.text_key_release(key)
        if not keys[key] then unexpected = "unowned label" end
        for _,row in pairs(prompts) do if row.key == key then unexpected = "released live label" end end
        keys[key] = nil
        return true
    end
    function screen.on_hud(fn) table.insert(hud,fn) end
    function screen.viewport_size() return 1920, 1080 end
    function p.screen_rect() return if badRect then 1 else 0.75, 0.4, 0.2, 0.5 end
    function screen.push_clip_rect(x,y,w,h)
        assert(front and x == 1440 and y == 432 and w == 384 and h == 540 and clips == 0)
        clips += 1
    end
    function screen.pop_clip_rect() assert(clips == 1) clips -= 1 end
    local function inside(x,y)
        if not (clips == 1 and x >= 1440 and x <= 1824 and y >= 432 and y <= 972) then
            unexpected = "outside phone"
        end
    end
    function screen.draw_rect(x,y,w,h) inside(x,y) inside(x+w,y+h) end
    screen.draw_rect_outline = screen.draw_rect
    function screen.draw_line(x,y,x2,y2) inside(x,y) inside(x2,y2) end
    function screen.measure_text_px(t,size) return size*#t/2, size end
    function screen.draw_text_px(x,y,t,size)
        inside(x,y)
        assert(size>0)
        if badHud then error("test clip cleanup") end
        table.insert(hudLabels,t)
        return true
    end
    function v.log(s)
        if not (inputError or failPaint or failFrame or badHud) and (string.find(s, "phone unavailable") or string.find(s, "drawing failed")
            or string.find(s,"display failed")) then unexpected = s end
        table.insert(log, s)
    end
    function v.on_tick(f) v.tick = f end
    function v.on_unload(f) v.unload = f end
    function v.events.on(name, cb) callbacks[name] = cb end
    function v.events.emit() end
    function g.available() return not (borrowed and failIcon) end
    function g.status() return "phone=ready; phone_app_events=ready" end
    function g.generation() return generation end
    local registered = {
        ["KingfisherGrid/kingfisher.jpg"] = { "grid_kf_bird_photo", "0x5D98EC369243F54E" },
        ["KingfisherGrid/nightheron.jpg"] = { "grid_gbw_nightheron_photo", "0x2D05A8A63DC48189" },
        ["KingfisherGrid/blackbird.jpg"] = { "grid_gbw_blackbird_photo", "0x217DE04C046C6392" },
        ["KingfisherGrid/nightjar.jpg"] = { "grid_gbw_nightjar_photo", "0x28341599271EBD9E" },
    }
    local loads = 0
    function g.picture_load(path, name)
        if string.find(path,"gbw_glyphs_18",1,true) then return false,"glyph page unavailable" end
        if failIcon and string.find(path, "blackbird") then return false, "busy" end
        if registered[path] then
            -- A loaded Grid file cannot be loaded again under another name.
            if name ~= registered[path][1] then return false, "invalid_arg" end
            loads += 1
            return registered[path][2]
        end
        return name or path
    end
    local glyphs = {}
    function g.need_text(s)
        for _, code in utf8.codes(s) do
            for _, k in ipairs({code, 0, 0, 32, 32, 0, 32}) do table.insert(glyphs, k) end
        end
        return true
    end
    function g.glyph_atlas()
        return {key="letters", hash=8, width=256, height=256,
                fonts={{size=32, line=40, cap=24, ascent=28, pad=0, glyphs=glyphs}}}
    end
    function p.app_add(name, title, icon)
        assert(name == "gbw_birdid" and icon == "0x217de04c046c6392")
        assert(title == locale.title, title .. " expected " .. locale.title)
        locale.added = title
        tile = tile or 45 + generation -- VISE uses one id per name
        return tile
    end
    function p.app_poll(id)
        if id ~= tile then return false, "not_found" end
        if launch then launch = false return tile end
        if extraTaps > 0 then extraTaps -= 1 return tile end
        return 0
    end
    function p.unlocked_apps() return {{custom=true, id=tile, slot=13}} end
    function p.is_open() return front end
    function p.call_state() return {state=if ringing then "ringing" else "idle"} end
    local ownerLabel, refuse, noState = nil, false, false
    function p.screen_state()
        if noState then return nil, "unavailable" end
        return {overlay_token=owner,overlay_label=ownerLabel,home_active=front,native_overlay_busy=owner~=0,
            home_fill_active=filling, home_clear_generation=clears, home_fill_generation=fills, home_change_generation=changes}
    end
    function p.overlay_set(id, on, label)
        if not on then releases += 1 end
        if on and refuse then return false end
        if not on and owner ~= 0 and owner ~= id then return false end
        ownerLabel = if on then label else nil
        owner = if on then id else 0
        return true
    end
    function p.app_remove(id) assert(id == tile) tile = nil end
    local pool, entities, scans, unhealthy, largest = {1}, {}, 0, false, 0
    local px,py,pz = 124,-500,10
    local frameReads = 0
    local function add(model, x, y, z, flag)
        local h = string.format("%016d", #pool+1)
        table.insert(pool, h)
        entities[h] = {key=model, x=x, y=y, z=z, flag=flag}
        return h
    end
    local function reset() pool, entities = {1}, {} end
    function v.native.available() return true end
    function v.native.resolve(k)
        if k == "VISE::_POOL_SNAPSHOT" and legacy then return nil end
        return 1
    end
    function v.native.handle_valid(h) return (type(h) == "number" and h > 0) or entities[h] ~= nil end
    local base = 0x100002000
    local pressed, voiceTick, gbwTest, badge = nil, 50000, {}, true
    local action = {up=0x911CB09E, down=0xB1DA5574, left=0xA65EBAB4, right=0x65F9EC5B,
        accept=0x37933367, back=0x156F7119, alt=0xFBD7B3E6, extra=0x771D6E13,
        tab_left=0xCBD5B26E, tab_right=0x110AD1D2}
    local blocked, raw, buttons = {}, {}, {}
    local gameplay = { [0xB73BCA77]=true, [0xF19BE385]=true, [0xF6BB7378]=true, [0x424BD2D2]=true }
    local writes, reads, debounce = 0, 0, {}
    v.input = {
        is_down=function(key) reads += 1 return raw.key == key end,
        pad_is_down=function(button) reads += 1 return raw.pad == button end,
        pad_axis=function(axis) reads += 1 return raw[axis] or 0 end,
    }
    local voiceListener
    function v.events.on(topic,fn)
        if topic=="gbw:bird_calls_7" then voiceListener=fn end
        if topic=="gbw:bird_menu_8" then menuListener=fn end
        return 1
    end
    function v.events.emit(topic,value)
        assert(topic=="gbw:bird_status_8")
        reply=value
    end
    local function sendVoices()
        if menuListener and not muted then menuListener(range+flags+(if busy then 4096 else 0)) end
        if not voiceListener then return end
        if not badge then voiceListener(false) return end
        if gbwTest.packet then voiceListener(gbwTest.packet) return end
        if not next(gbwTest) then voiceListener(true) return end
        local data = buffer.create(120)
        if gbwTest.k then
            buffer.writestring(data,0,gbwTest.k)
            buffer.writeu32(data,16,voiceTick-50)
            buffer.writeu32(data,28,3)
        end
        if gbwTest.b then
            buffer.writestring(data,40,gbwTest.b)
            buffer.writeu32(data,56,4)
            buffer.writeu8(data,60,1)
            buffer.writeu32(data,64,voiceTick-(gbwTest.age or 100))
            buffer.writeu32(data,76,1)
        end
        if gbwTest.j then
            buffer.writeu8(data,112,1)
            buffer.writeu32(data,116,voiceTick-gbwTest.j)
            buffer.writef32(data,96,gbwTest.jx or 144)
            buffer.writef32(data,100,-500)
            buffer.writef32(data,104,10)
        end
        local hex = string.gsub(buffer.tostring(data),".",function(c) return string.format("%02x",string.byte(c)) end)
        voiceListener(hex)
    end
    v.memory = {}
    function v.memory.read(ptr,n)
        -- VISE 1.1 returns nil for the old controller's unreadable tag.
        if retired[ptr-0x54E004] then return nil end
        assert(legacy and n <= 4096)
        if unhealthy == "read" then return nil end
        local data = buffer.create(n)
        if ptr == base then
            assert(n == 24)
            buffer.writeu32(data,8,#pool-1)
            buffer.writeu32(data,12,math.max(1,#pool-1))
            buffer.writeu32(data,16,if unhealthy == "stride" then 8 else 16)
        else
            for i=0,n-1,16 do buffer.writestring(data,i,pool[2+(ptr-base-40+i)/16]) end
        end
        return data
    end
    function v.native.call(k, sig, a, b, c)
        if forbiddenFocus[string.upper(k)] then
            focusViolation = "Bird ID touched native Focus: " .. k
            return
        end
        if nearHud then unexpected = "native called during HUD" end
        if (k == "0xF863094301664992" or k == "0xA29B3EAACAEDDFDA") and gameplay[b] then
            unexpected = "touched gameplay context or interaction"
        end
        if k == "0xA5AE6BE6FB06821B" then
            assert(front and owner == tile and not missing and sig == "->i32" and current == 0)
            serial += 1
            prompts[serial] = {}
            return serial
        elseif k == "0x6406DC4E0B5A3BAF" then
            prompts[a][b] = true
        elseif k == "0x6B5F7DA74ACAD48B" then
            assert(sig == "i32,u32->i32" and not gameplay[b])
            prompts[a].action = b
            return 1
        elseif k == "0x2F2E9D7635DB0AD7" then
            if not prompts[a] or prompts[a].action~=0xFBD7B3E6 or b~=4 or sig~="i32,i32->" then unexpected="foreign priority" end
            prompts[a].priority=b
        elseif k == "0x1D1E7FC0A9F1892A" then
            if not prompts[a] or not prompts[a].action or prompts[a].finished or b~=61 or c~=true or sig~="i32,i32,b->" then unexpected="foreign attribute" end
            prompts[a].retain=true
        elseif k == "0x66888BE43399A986" then
            assert(b == 0)
            prompts[a].standard = true
        elseif k == "0x62CFE87AB90C8339" then
            if failPrompt then error("label service down") end
            assert((stock[b%2^32] or keys[b%2^32]) and sig=="i32,i32->")
            prompts[a].key = b%2^32
        elseif k == "0x5DD527460855D969" then
            local row = prompts[a]
            assert(row[7] and row[17] and row.action and row.key and row.standard)
            row.finished = true
        elseif k == "0x22EA7656CB8B9604" then
            return prompts[a] ~= nil and prompts[a].finished == true
        elseif k == "0xE2C0533AD878339E" then
            assert(sig=="i32->b" and prompts[a] and prompts[a].finished and owner==tile and front and not busy and not missing)
            return raw.hudAction==prompts[a].action
        elseif k == "0xE224B6D0A7FBE8EF" then
            assert(sig=="i32,u32->b" and a==0 and owner==tile and front and not busy and not missing)
            return raw.padEdge==b
        elseif k == "0xB2EC30A6FF121772" then
            if not prompts[a] then unexpected = "wrong native prompt delete" end
            prompts[a] = nil
        elseif k == "VISE::_POOL_SNAPSHOT" then
            assert(not legacy and a == 0 and sig == "i32->i32")
            scans += 1
            if unhealthy then error("pool temporarily unavailable") end
            return #pool
        elseif k == "VISE::_POOL_SNAPSHOT_AT" then
            assert(not legacy and sig == "i32,i32->h" and a == 0 and b < #pool)
            frameReads += 1
            return pool[b+1]
        elseif k == "0x8173B594DC070A03" then
            assert(legacy and sig == "h,buf,i32->" and a == 1 and c == -1)
            scans += 1
            buffer.writeu32(b,0,8192)
            buffer.writeu32(b,4,1)
        elseif k == "0xDD8467BEF78551EA" then
            if sig~="i32,u32->" or a~=0 or blocked[b]~=frame or
                (b~=0x308588E6 and b~=0x22A3B800 and b~=0x156F7119) then unexpected="invalid Back debounce" end
            debounce[b]=frame
        elseif k == "0xA29B3EAACAEDDFDA" then
            assert(a == 0 and sig == "i32,u32->")
            writes += 1
            blocked[b] = nil
        elseif k == "0x6A8DA5B50C5DE432" then
            reads += 1
            -- A previous game-frame mask can still apply at the next script tick.
            return (pressed == b or (raw.also ~= nil and action[raw.also] == b)) and (blocked[b] or -2) < frame-1
        elseif k == "0x79CD772A880E4147" then
            assert(sig=="h,u32,b->i32" and b==123 and c==false)
            return entities[a].task or 7
        elseif k == "0x593B6EB7211B62A3" then
            assert(sig=="h,u32,u32,i32->b")
            return entities[a].crow and b==234 and c==345
        elseif k == "0x3893EDB145357016" then
            if not entities[a].motion then return -1 end
            return if b==0x34C53E77 then 3 else 7
        elseif k == "0x8D09B8C0C54C5889" then
            assert(sig=="h,i32,b,i32->v3" and (b==3 or b==7))
            return (if b==7 then entities[a].motion else 0),
                (if b==7 then entities[a].bindY or 0 else 0),entities[a].heading or 0
        elseif k == "0x13D4BE90ACAD1FDA" then return 124,-500,10
        elseif k == "0x7A22D9359FD97A42" then return 0,0,0
        elseif k == "0x582C0998B0981713" then return voiceTick
        elseif k == "0xA05C61368D6F8DCA" then return entities[a] and entities[a].flag == "call"
        elseif k == "0x66F840526F8D374B" then return entities[a] and entities[a].flag == "ambient"
        elseif k == "0x56C92433B5671DD7" then
            assert(sig == "h->u32")
            return entities[a].context or 0
        elseif k == "0x897996699400483D" then
            assert(sig == "h->u32")
            return entities[a].previous or 0
        elseif k == "0xD1F0E9882BD42914" then return entities[a] ~= nil
        elseif k == "0x6DEF2C9A2589560C" and sig == "h->u64" then
            return "0x" .. entities[a].key
        elseif k == "0x6C660BB25792A0F9" then
            assert(sig == "h,b->v3" and b)
            if a == 1 then return px,py,pz end
            local e = entities[a]
            return 124+e.x, -500+e.y, 10+e.z
        elseif k == "0xA7D6A859FDAD2D4A" then return 0,0,math.pi/2
        elseif k == "0x18AFB44582A4E077" then return entities[a].flag == "dead"
        elseif k == "0x8056C6514B649B62" then return entities[a].flag == "dying"
        elseif k == "0x397CA033246E825A" then
            assert(sig=="->u32")
            return locale.hash
        elseif k == "VISE::_GET_TEXT_LABEL" then
            locale.reads[a]=(locale.reads[a] or 0)+1
            local s = locale.guide[a] or locale.labels[a] or stock[a]
            if not s and a==0x8B81E831 and not store then s = if chinese then "麻雀" else "House Sparrow" end
            if not s then return 0 end
            buffer.writestring(b, 0, s)
            return #s
        elseif k == "0x6471F11FF69D8A77" then return 1
        elseif k == "0xC9C4698B309482AE" or k == "0x6DEF2C9A2589560C" then return 38
        elseif k == "0x562E4C2A72A20A2F" and not missing and hand == 2 then return hand
        elseif k == "0xECDA45FE2912BC38" and not missing and hand == 3 then return hand
        elseif k == "0x1C97BB4B57671734" then
            if alloc then
                if alloc > 0 then made += 1 end
                return alloc
            end
            made += 1 return 90 + made
        elseif k == "0x05DB53CE80F94EE6" then
            if stale == "unavailable" then error("phone getter not ready") end
            return stale or targets[a] or 7
        elseif k == "0x8322B5196D98C143" then
            attempts += 1
            if rejected>0 then rejected-=1 return 0 end
            if dismiss>0 then dismiss-=1 return 1 end
            targets[a] = c
            return 1
        elseif k == "0x92C93F43E72CA7D7" then return 0
        elseif k == "0xD72A98A81AAF321E" then current = a
        elseif k == "0xB349B42239365CDF" then
            if a <= 0 or (a == targets[hand] and not (owner == 0x47421014 and stale == 35)) then
                unexpected = "released visible or default target"
            end
            drops += 1
        elseif k == "0x030EFF3E882056A7" then return frame
        elseif k == "0x42128CC45D5AE796" then return true
        elseif k == "0xF863094301664992" then blocked[b] = frame suppressed += 1 writes += 1 end
    end
    local font = make_font(v)
    function g.game_atlas()
        return {key="gamefont",hash=9,width=font.width,height=font.height,fonts=font.fonts}
    end
    local draw = make_draw(v, function(n) assert(n == "ui_kit_font") return font end)
    local input = make_input(v)
    local render = draw.text
    local begin = draw.begin_frame
    function draw.begin_frame(dt)
        if failFrame then error("temporary atlas failure") end
        return begin(dt)
    end
    local poll = input.poll
    function input.poll(dt)
        if inputError then error("input fixture exception") end
        poll(dt)
    end
    function draw.text(s,x,y,opts)
        if current <= 0 then unexpected = "phone on main screen" end
        if failPaint then error("deliberate paint error") end
        table.insert(labels, s)
        local w, h = render(s, x, y, opts)
        local left = if opts.align == "right" then x-w elseif opts.align == "center" then x-w/2 else x
        assert(left >= 0 and left+w <= 619 and y >= 0 and y+opts.size <= 1080, s)
        return w, h
    end
    local icon = draw.icon
    function draw.icon(name, x, y, w, h, ...)
        if string.sub(name,1,4) == "btn_" then
            assert(x>=0 and y>=0 and x+w <= 618 and y+h <= 1080)
            buttons[name] = true
        end
        return icon(name,x,y,w,h,...)
    end
    local function library(vm, keys)
        local look = make_look(vm)
        local function kit(n)
            if n == "ui_kit_draw" then return draw end
            if n == "ui_kit_look" then return look end
            assert(n == "ui_kit_input")
            return keys
        end
        local parts = make_parts(vm, kit)
        return function(name)
            if name == "menu_bridge" then return make_menu(vm) end
            if name == "phone_app" then return make_phone(vm) end
            if name == "ui_kit_game" then return make_game(vm, kit) end
            assert(name == "ui_kit")
            return { draw=draw, input=keys, hooks={}, hints=parts.hints, parts=parts, look=look }
        end
    end
    local resident, unload = {}, {}
    local oldOpen, oldYielded = false, false
    for _,make in ipairs({make_peer0,make_peer1,make_peer2,make_peer3,make_peer4}) do
        local peer=table.clone(v)
        function peer.on_tick(f) table.insert(resident,f) end
        function peer.on_unload(f) table.insert(unload,f) end
        function peer.log(s)
            if oldOpen and string.find(s,"display closed reason=another app") then oldYielded = true
            elseif not oldOpen and (string.find(s,"display ") or string.find(s,"scan ready")) then unexpected = "resident consumed launch" end
        end
        make(peer, library(peer, make_input(peer)))
        failIcon = false
        resident[#resident](0.1)
        assert(tile and owner == 0)
    end
    local obsolete = {}
    for _,s in ipairs({"图鉴","Field guide","64 种","64 species","最近记录","History","30 秒","30 seconds",
        "最近 30 秒","Last 30 seconds","图鉴外","Off-guide"}) do obsolete[s]=true end
    local function tick(n, key, seconds)
        for i = 1,n do
            frame += 1
            table.clear(labels)
            table.clear(buttons)
            raw = if type(key) == "table" then key else {}
            pressed = action[raw.native or key]
            frameReads = 0
            sendVoices()
            v.tick(seconds or .1)
            largest = math.max(largest,frameReads)
            -- A still-resident v16 keeps a 32-slot idle pre-roll of its own.
            -- Count each VM independently so it cannot mask a v18 overrun.
            for _,run in ipairs(resident) do
                frameReads=0
                run(seconds or .1)
                if not oldOpen and #resident==1 then assert(frameReads<=32,"resident scanned in foreground") end
            end
            table.clear(hudLabels)
            if showHud then
                nearHud = true
                for _,fn in ipairs(hud) do fn() end
                nearHud = false
                if #hudLabels > 0 then hudFrames += 1 end
            end
            assert(clips == 0, "leaked scissor")
            if not oldOpen then
                for _,s in ipairs(labels) do assert(not obsolete[s], "obsolete phone label "..s) end
                for _,s in ipairs(hudLabels) do assert(not obsolete[s], "obsolete HUD label "..s) end
                assert(next(buttons) == nil,"button icons rendered inside the handset")
                if owner ~= tile or missing or not front then
                    assert(not next(prompts) and not next(keys), "native prompts outlived the app")
                end
            end
            assert(not focusViolation, focusViolation)
            assert(not unexpected, unexpected)
            assert(current == 0, "render target leak")
            peak = math.max(peak, draw.count())
            assert(peak < 360, "sprite limit")
        end
    end
    local function has(cn,en)
        local s = if chinese and draw.need_text then cn else en
        assert(string.find(table.concat(labels, "|"), s, 1, true), s .. " absent: " .. table.concat(labels, "|"))
    end
    local function nativeHints(list,detail,tracking)
        local wanted = {[0x308588E6]=if chinese then "返回" else "Back"}
        if list and list > 0 then
            wanted[0x43DBF61F] = if detail then (if chinese then "列表" else "List") else (if chinese then "详情" else "Details")
        end
        if list and list>1 then
            wanted[0x911CB09E] = if chinese then "上一只" else "Previous bird"
            wanted[0x4403F97F] = if chinese then "下一只" else "Next bird"
        end
        if list>0 and not detail and not bit32.btest(flags,1024) then
            wanted[0xFBD7B3E6]=if chinese then "清空列表" else "Clear list"
        end
        if tracking then
            local modes = if chinese then {
                pin="静态追踪 · 鸣叫点",switchPin="切换静态追踪",unpin="停止静态追踪",
                track="动态追踪 · 实时位置",switch="切换动态追踪",stop="停止动态追踪",
            } else {
                pin="Track last call (fixed)",switchPin="Switch to fixed point",unpin="Stop fixed tracking",
                track="Track bird (live)",switch="Switch live target",stop="Stop live tracking",
            }
            wanted[0xD596CFB0] = assert(modes[tracking])
        end
        for _,row in pairs(prompts) do
            local value=stock[row.key] or keys[row.key]
            assert(row.finished and wanted[row.action] and wanted[row.action]==value,
                "wrong HUD prompt: "..tostring(value)..", expected "..tostring(wanted[row.action]))
            assert(row.retain,"masked control would hide this native prompt")
            if row.action==0xFBD7B3E6 then assert(row.priority==4,"desktop option has no app override") end
            wanted[row.action] = nil
        end
        assert(not next(wanted), "missing HUD prompts " .. table.concat(log,"|"))
    end
    local function toggle(item,on)
        local bit = if item=="nearby" then 1024 else 2048
        flags = if on then bit32.bor(flags,bit) else bit32.band(flags,bit32.bnot(bit))
        tick(1)
    end
    local function noDiagnostics()
        local visible = table.concat(labels, "|") .. table.concat(hudLabels,"|")
        for _,word in ipairs({"附近候选","额外显示","Nearby","Overlay","未确认鸣声","Call unconfirmed","500 m","500 米","Shift","Backspace","Space / X"}) do
            assert(not string.find(visible,word,1,true),"exposed hidden feature: " .. word)
        end
        assert(#hudLabels == 0)
    end
    local function handsOff(n, key, scenario, dt)
        local r,w = reads,writes
        tick(n, key, dt)
        assert(reads == r and writes == w, scenario .. ": unexpected input reads=" .. (reads-r) .. " writes=" .. (writes-w))
    end
    -- Read the test host's observation hook, never a production debug action.
    local function recorded(n)
        local list,selection,now,_,kinds = v.observedHistory()
        assert(#list==n, "expected "..n.." records, got "..#list.." at "..now)
        local seen={}
        for _,r in ipairs(list) do
            assert(type(r.key)=="string" and not seen[r.key],"duplicate bird identity")
            seen[r.key]=true
        end
        return selection,list,now,kinds
    end
    local function positionAt(r,x,y,z)
        assert(r.wx==x and r.wy==y and r.wz==z,"caller location moved without a new call")
        assert(r.x==x-px and r.y==y-py and r.z==z-pz,"stale player-relative position")
        assert(math.abs(r.meters-math.sqrt(r.x*r.x+r.y*r.y+r.z*r.z))<0.0001,"wrong distance")
    end
    local function retained(n)
        local _,list,now=recorded(n)
        for _,r in ipairs(list) do assert(not r.live and now-r.seen>=30,"silent call became live") end
        if owner==tile then has("秒前","s ago") end
    end
    if store then
        -- Run the full UI and map library together, with
        -- independent script instances sharing only the saved positions.
        local rawCall, baseRequire = v.native.call, library(v,input)
        local loaded, cleanup = {}, {}
        local point, marker, caption, writes = nil,90,nil,0
        local function load(n)
            if not mapLibraries[n] then return baseRequire(n) end
            if loaded[n]==nil then loaded[n]=mapLibraries[n](v,load) end
            return loaded[n]
        end
        function v.on_unload(f) table.insert(cleanup,f) end
        v.storage={}
        function v.storage.get(k) return store[k] end
        function v.storage.set(k,data)
            assert(k=="gbw_calls_v1")
            store[k]=if data~=nil then table.clone(data) else nil
            writes+=1
            return true
        end
        function g.text_set(k,s)
            assert(#s > 0 and #s < 256)
            if k==8 then caption=s else locale.guide[k]=s end
            return true
        end
        function g.text_clear(k) assert(k==8) caption=nil return true end
        local attached,delayRemoval,blipStyle
        local function updateEntity()
            local bird=entities[attached]
            if bird then point={124+bird.x,-500+bird.y,10+bird.z} end
        end
        function v.native.call(k,sig,a,b,c,d,e,f,h,i)
            if k=="MAP::BLIP_ADD_FOR_ENTITY" then
                assert(not point and sig=="u32,h,u32,i32,v3,b->i32" and style and a==style and entities[b])
                assert(c==0xEA2BE367 and d==0 and e==0 and f==0 and h==0 and i==true)
                marker+=1
                attached,blipStyle=b,a
                updateEntity()
                return marker
            elseif k=="MAP::GET_BLIP_FROM_ENTITY" then
                return if a==attached and b==style then marker else 0
            elseif k=="MAP::BLIP_ADD_FOR_COORDS" then
                assert(not point and sig=="u32,v3->i32" and a and (a==preview or a==style))
                marker+=1
                point,blipStyle={b,c,d},a
                return marker
            elseif k=="MAP::GET_BLIP_COORDS" then
                if attached then updateEntity() end
                if a==marker and point then return table.unpack(point) end
                return 0,0,0
            elseif k=="MAP::DOES_BLIP_EXIST" then return a==marker and point~=nil
            elseif k=="MAP::SET_BLIP_COORDS" then
                assert(a==marker and point and not attached and sig=="i32,v3->b")
                point={b,c,d}
                return true
            elseif k=="MAP::REMOVE_BLIP" then
                assert(buffer.readi32(a,0)==marker and sig=="buf->")
                if delayRemoval then delayRemoval=false return end
                point,attached,blipStyle=nil,nil,nil
                buffer.writei32(a,0,0)
            elseif k=="MAP::_BLIP_SET_TEXT_BY_HASH" then assert(a==marker and b==8)
            elseif k=="MAP::_BLIP_OVERRIDE_COLOUR" then assert(a==marker and b and c==8) return true
            elseif string.sub(k,1,5)=="MAP::" then unexpected="changed a shared map feature: "..k
            else return rawCall(k,sig,a,b,c) end
        end
        local function checkPoint(x,y)
            assert(point and point[1]==x and point[2]==y and point[3]==10 and caption,table.concat(log,"|"))
        end
        failIcon=false
        make_app(v,load)
        assert(loaded.game_ui and loaded.game_ui_native and loaded.prompt_helpers and loaded.list_menu_helpers)
        tick(3)
        local a=add(roster[62][3][1],40,0,0)
        local b=add(roster[62][3][1],0,60,0)
        launch=true
        if store.locales then
            local L, name, text = v.observedLocale()
            local hashes={0x08659ED8,0xAA176149,0x64CB58DA,0x16E0B732,0xC15B10C4,0xBCC4F740,
                0x0FFE1DB5,0xCF079985,0x05EB1317,0xC74B7D3D,0x8CC421EB,0xA39448F0,0x137FA7AC}
            local titles={"Bird ID","Chant d’oiseau","Vogelstimmen","Canti di uccelli","Cantos de aves",
                "Cantos de aves","Głosy ptaków","Голоса птиц","새소리 도감","聽聲辨鳥","鳥の声","Cantos de aves","听声辨鸟"}
            local function checkLabels(ask,detail,mode)
                local triangle=L.word(mode or "stop")
                local expected = if ask then {[0x308588E6]=0x34B5C157,[0x43DBF61F]=L.word("confirm")}
                    elseif detail then {[0x308588E6]=0x30E1321B,[0x43DBF61F]=L.word("list"),[0xD596CFB0]=triangle}
                    else {[0x308588E6]=0x30E1321B,[0x43DBF61F]=0x249059B1,[0xD596CFB0]=triangle,[0xFBD7B3E6]=L.word("clear")}
                for _,row in pairs(prompts) do
                    local wanted=expected[row.action]
                    assert(wanted and (wanted==row.key or wanted==keys[row.key]),"wrong locale on prompt")
                    expected[row.action]=nil
                end
                assert(not next(expected))
            end
            entities[a].flag="call"
            tick(12)
            entities[a].flag=nil
            for i=1,13 do
                locale.hash,locale.title=hashes[i],titles[i]
                tick(14)
                assert(L.lang==i)
                local distinct={}
                for _,key in ipairs({"pin","track","switchPin","switch","unpin","stop"}) do
                    local row=L.trackingPrompts[key]
                    assert(#row==13 and #row[i]>0 and #row[i]<256 and not distinct[row[i]],key)
                    distinct[row[i]]=true
                end
                checkLabels(false,false,"pin")
                tick(1,"extra") tick(3)
                checkLabels(false,false,"unpin")
                assert(not attached and blipStyle==style and string.find(caption,L.word("last"),1,true))
                tick(1,"extra") tick(3)
                assert(not point and not caption)
            end
            tick(12)
            entities[a].flag="call"
            tick(10)
            entities[a].flag=nil
            tick(1,"extra") tick(6)
            local first=recorded(1)
            local prior,old,writeCount=store.gbw_calls_v1,tile,writes
            assert(v.observedLock()==first and attached==a)
            local function change(i,ask)
                locale.hash,locale.title=hashes[i],titles[i]
                local native = if i==2 then "Nom ASCII" elseif i==8 then string.rep("Я",35).."!" else "native "..i
                locale.labels[0x8B81E831]=native
                locale.labels[0xA986D6EC]="Canada "..i
                tick(14)
                assert(L.lang==i and locale.added==titles[i] and owner==old and tile==old,tostring(i).." title")
                assert(name(28)==native and name(65)=="Canada "..i,"lost game label")
                assert(name(62)==L.birds[i][2] and locale.guide[0xD05A4137]==name(62))
                assert(name(75)==L.birds[i][15] and #locale.guide[0x25CBD71C]>80)
                assert(v.observedLock()==first and attached==a and recorded(1)==first)
                assert(writes==writeCount and store.gbw_calls_v1==prior)
                assert(string.find(caption,L.word("tracking"),1,true) and string.find(caption,name(62),1,true))
                if draw.need_text then
                    assert(table.find(labels,titles[i]),"title absent "..tostring(i).." "..table.concat(labels,"|"))
                    assert(table.find(labels,if ask then L.word("clearAsk") else name(62)),table.concat(labels,"|"))
                end
                checkLabels(ask)
                if not ask then
                    tick(1,"accept") tick(3)
                    checkLabels(false,true)
                    tick(1,"accept") tick(3)
                    checkLabels(false)
                    assert(v.observedLock()==first and attached==a)
                end
                for key,row in pairs(L.ui) do
                    assert(#row==13 and row[i]~="" and #row[i] < 256,key)
                    if string.find(row[1],"%s",1,true) then
                        assert(string.find(text(key,42),"42",1,true),key)
                    end
                end
                assert(#L.compass==8)
            end
            for i=1,13 do change(i,false) end
            -- A late label from a previous Grid instance must not win.
            locale.guide[0xD05A4137]="old language"
            locale.hash=0
            tick(10)
            assert(L.lang==13 and locale.guide[0xD05A4137]==L.birds[13][2])
            assert(name(1)==roster[1][1])
            locale.labels[0x73FC7C74]="new\226\128\139 name"
            tick(9)
            assert(name(1)=="new name")
            tick(1,"alt") tick(4)
            for i=12,1,-1 do change(i,true) end
            tick(1,"back") tick(4)
            checkLabels(false)
            assert(v.observedLock()==first and recorded(1)==first)
            front=false tick(4)
            for _,f in ipairs(cleanup) do f() end
            assert(not next(keys) and not next(prompts) and not point)
            print("PASS native language, 13 locales, six distinct tracking prompts each, stock HUD keys, late text, tile, pin and live lock")
            return
        elseif store.distant then
            -- Two distant nightjar recordings 182 m apart, both without
            -- an entity. A new site must not move an existing fixed pin.
            tick(6)
            gbwTest={j=300,jx=144}
            tick(10)
            local first=recorded(1)
            assert(first.id==64 and not first.handle)
            tick(1,"extra") tick(4)
            local pinned=marker
            checkPoint(144,-500)
            tick(1,"back") tick(4)
            front,gbwTest=false,{}
            handsOff(110,nil,"let the first recording leave the pre-roll")
            px,voiceTick,gbwTest=134,voiceTick+15000,{j=300,jx=326}
            handsOff(10,nil,"another nightjar site while approaching the pin")
            assert(v.observedLock()==first and first.wx==144 and marker==pinned and not attached,
                "unrelated distant call moved the selected pin")
            checkPoint(144,-500)
            front,launch=true,true
            tick(9)
            local selected,list=recorded(2)
            assert(selected==first and list[1].wx==326 and not list[1].handle)
            checkPoint(144,-500)
            nativeHints(2,false,"unpin")
            tick(1,"up") tick(3)
            nativeHints(2,false,"switchPin")
            tick(1,"extra") tick(4)
            checkPoint(326,-500)
            local second=v.observedLock()
            assert(second==list[1])
            voiceTick,gbwTest.jx=voiceTick+6000,144
            tick(8)
            assert(recorded(2)==second and first.index==1 and v.observedLock()==second)
            checkPoint(326,-500)
            print("PASS distant nightjar pins survive another site, pre-roll expiry, reopen and explicit switching")
        elseif store.fixed then
            tick(6)
            entities[a].x=20
            entities[a].flag,entities[b].flag="call","call"
            tick(15)
            entities[a].flag,entities[b].flag=nil,nil
            tick(12)
            local first,list=recorded(2)
            local second=list[2]
            assert(first.handle==a and first.calls==1 and second.calls==1 and writes==1)
            -- Reproduce the v19 leak after browsing, before any pin.
            tick(1,"down") tick(3)
            tick(1,"up") tick(3)
            checkPoint(144,-500)
            assert(blipStyle==preview and not attached and not v.observedLock())
            tick(1,"back") tick(4)
            assert(not point and not caption and not attached and owner==0,
                "preview survived return to desktop")
            launch=true
            tick(8)
            checkPoint(144,-500)
            assert(blipStyle==preview and not attached)
            missing=true
            tick(1)
            assert(not point and not caption and not attached)
            missing=false
            tick(8)
            checkPoint(144,-500)
            assert(blipStyle==preview and not attached)
            ringing=true
            tick(1)
            assert(not point and not caption and not attached and owner==0)
            ringing,launch=false,true
            tick(9)
            nativeHints(2,false,"pin")
            tick(1,"extra") tick(4)
            assert(v.observedLock()==first and blipStyle==style and not attached)
            tick(1,"down") tick(4)
            nativeHints(2,false,"switchPin")
            checkPoint(144,-500)
            tick(1,"accept") tick(3)
            nativeHints(2,true,"switchPin")
            tick(1,{padEdge=action.extra}) tick(4)
            nativeHints(2,true,"unpin")
            checkPoint(124,-440)
            assert(v.observedLock()==second and not attached and blipStyle==style)
            tick(1,"back") tick(3)
            tick(1,"back") tick(5)
            front=false
            entities[b].y=400
            py=-740
            handsOff(12,nil,"silent bird moved, fixed point exactly 300 m")
            checkPoint(124,-440)
            assert(v.observedLock()==second and not attached)
            py=-740.001
            handsOff(6,nil,"past fixed 300 m")
            assert(not point and not caption and not attached and not v.observedLock())
            py=-500
            front,launch=true,true
            tick(9)
            assert(recorded(2)==first and not point and writes==1)
            local initial=voiceTick
            tick(1,"extra") tick(4)
            checkPoint(144,-500)
            voiceTick=initial+120000
            entities[a].x,entities[a].flag=50,"call"
            tick(12)
            entities[a].flag=nil
            assert(first.calls==2 and writes==2 and not attached and v.observedLock()==first)
            checkPoint(174,-500)
            nativeHints(2,false,"unpin")
            voiceTick=initial+179999
            tick(4)
            assert(v.observedLock()==first and not attached)
            voiceTick+=1
            tick(5)
            assert(not point and not caption and not attached and not v.observedLock())
            nativeHints(2,false,"track")
            tick(1,"extra") tick(5)
            assert(attached==a)
            tick(1,"down") tick(3)
            nativeHints(2,false,"switchPin")
            tick(1,"extra") tick(4)
            assert(v.observedLock()==second and blipStyle==style and not attached)
            checkPoint(124,-440)
            tick(1,"up") tick(3)
            nativeHints(2,false,"switch")
            tick(1,"extra") tick(4)
            assert(v.observedLock()==first and attached==a and writes==2)
            print("PASS preview cleanup on Back, missing handset and call, pin, switch, fixed 300 m, 180 s, new call, live switch",chinese,legacy)
        elseif store.candidates then
            tick(8)
            noDiagnostics() nativeHints(0)
            toggle("nearby",true) tick(8)
            local choice=recorded(0)
            assert(choice.handle==a and choice.candidate and not choice.calls)
            has("2 只","2 birds")
            has("未确认鸣声","Call unconfirmed")
            nativeHints(2,false,"track")
            assert(not point and not v.observedLock() and writes==0)
            -- Retain exact selection while two silent siblings exchange order.
            entities[b].y=12
            tick(9)
            assert(recorded(0).handle==a and not v.observedLock() and not point)
            -- A stale action must not start on a newly selected sibling.
            entities[a].flag="dead"
            tick(1,"extra") tick(6)
            assert(recorded(0).handle==b and not v.observedLock() and not point)
            entities[a].flag=nil
            tick(7)
            tick(1,"down") tick(3)
            assert(recorded(0).handle==a)
            tick(1,"alt") tick(3)
            nativeHints(2,false,"track")
            tick(1,{hudAction=0xD596CFB0}) tick(8,"extra")
            local target,live=v.observedLock()
            assert(target.candidate and target.handle==a and live.handle==a and attached==a and writes==0)
            checkPoint(164,-500)
            nativeHints(2,false,"stop")
            has("追踪中","Tracking")
            entities[a].x=80
            tick(9)
            checkPoint(204,-500)
            tick(1,"down") tick(3)
            nativeHints(2,false,"switch")
            assert(recorded(0).handle==b and attached==a)
            tick(1,"extra") tick(4)
            nativeHints(2,false,"stop")
            assert(attached==b and v.observedLock().handle==b)
            checkPoint(124,-488)
            tick(9,"accept") tick(3)
            nativeHints(2,true,"stop")
            tick(1,"accept") tick(3)
            nativeHints(2,false,"stop")
            assert(v.observedLock().handle==b and attached==b,"Accept in detail stopped tracking")
            tick(1,"accept") tick(3)
            nativeHints(2,true,"stop")
            tick(1,{padEdge=action.extra}) tick(6)
            assert(not v.observedLock() and not attached and not point and not caption)
            nativeHints(2,true,"track")
            tick(1,"extra") tick(4)
            nativeHints(2,true,"stop")
            assert(attached==b)
            tick(1,"back") tick(4)
            tick(1,"back") tick(4)
            front=false
            range=25
            entities[b].y=290
            handsOff(16,"extra","silent target while phone is closed")
            checkPoint(124,-210)
            front,launch=true,true
            tick(9,"extra") tick(2)
            -- Neither sibling is in the search range. The live target is
            -- still within the tracking limit and retains its Stop action.
            assert(recorded(0).handle==b and attached==b)
            nativeHints(1,false,"stop")
            tick(1,"extra") tick(6)
            nativeHints(0)
            assert(not point and not caption and not v.observedLock())
            range=500
            entities[b].y=320
            tick(8)
            assert(recorded(0).handle==a)
            tick(1,"down") tick(4)
            nativeHints(2)
            tick(1,"extra") tick(3)
            assert(not v.observedLock() and not point)
            entities[b].y=300
            tick(9)
            nativeHints(2,false,"track")
            tick(1,"extra") tick(5)
            assert(attached==b)
            entities[b].y=300.1
            tick(6)
            assert(not v.observedLock() and not point and not caption)
            entities[b].y=22
            tick(8)
            tick(1,"extra") tick(5)
            assert(attached==b)
            voiceTick+=179999
            tick(3)
            assert(attached==b)
            voiceTick+=1
            tick(5)
            assert(not v.observedLock() and not point and not caption)
            tick(1,"extra") tick(5)
            assert(attached==b)
            toggle("nearby",false) tick(4)
            noDiagnostics() nativeHints(0)
            assert(not v.observedLock() and not point and not caption and writes==0 and not store.gbw_calls_v1)
            recorded(0)
            -- Tracking a silent candidate must never make one genuine call
            -- sufficient for live tracking or change the saved location.
            entities[b].flag="call"
            tick(12)
            entities[b].flag=nil
            assert(recorded(1).calls==1 and writes==1)
            nativeHints(1,false,"pin")
            toggle("nearby",true) tick(5)
            tick(1,"extra") tick(5)
            assert(attached==b)
            entities[b].y=100
            tick(5)
            checkPoint(124,-400)
            tick(1,"back") tick(4)
            front=false
            toggle("nearby",false) tick(4)
            assert(not v.observedLock() and not point and not caption)
            front,launch=true,true
            tick(9)
            nativeHints(1,false,"pin")
            assert(not point and not caption and not attached,"disabling candidate tracking restored an old preview")
            tick(1,"down") tick(4)
            checkPoint(124,-478)
            assert(not attached and recorded(1).calls==1 and writes==1)
            -- A normal two-call lock survives a diagnostic visit. Switching
            -- to a different candidate leaves the real call record unchanged.
            entities[b].flag="call"
            tick(10)
            entities[b].flag=nil
            assert(recorded(1).calls==2 and writes==2)
            tick(1,"extra") tick(4)
            assert(attached==b)
            toggle("nearby",true) tick(5)
            nativeHints(2,false,"stop")
            assert(recorded(1).handle==b)
            toggle("nearby",false) tick(5)
            nativeHints(1,false,"stop")
            assert(attached==b)
            toggle("nearby",true) tick(6)
            tick(1,"down") tick(3)
            nativeHints(2,false,"switch")
            tick(1,"extra") tick(6)
            assert(attached==a)
            tick(1,"back") tick(4)
            front=false
            toggle("nearby",false) tick(4)
            assert(not v.observedLock() and not point and not caption and writes==2)
            print("PASS silent candidates, native list/detail tracking, exact sibling switch, reopen, stop, limits, no false calls",chinese,legacy)
        elseif store.tracking then
            -- Both callers share a species. One call permits a fixed pin.
            tick(6)
            entities[a].flag,entities[b].flag="call","call"
            tick(18)
            local first,list=recorded(2)
            local second=list[2]
            assert(first.handle==a and second.handle==b and first.calls==1 and second.calls==1)
            nativeHints(2,false,"pin")
            has("1 / 2 声","1 / 2 calls")
            entities[a].flag,entities[b].flag=nil,nil
            entities[a].x=41
            tick(12,"extra")
            checkPoint(164,-500)
            assert(blocked[action.extra]==frame and v.observedLock()==first and not attached and blipStyle==style)
            -- Holding through a second onset updates only the pinned point.
            entities[a].flag="ambient"
            tick(8,"extra")
            entities[a].flag=nil
            assert(first.calls==2 and second.calls==1 and v.observedLock()==first)
            nativeHints(2,false,"unpin")
            entities[a].x=48
            tick(10)
            checkPoint(165,-500)
            assert(not attached and string.find(caption,if chinese then "最后鸣叫" else "Last call",1,true))
            tick(1,"extra") tick(4)
            assert(not v.observedLock() and not point and not attached and not caption)
            nativeHints(2,false,"track")
            has("可追踪","Ready to track")
            -- Entering detail and holding the opener never starts a lock.
            tick(8,"accept")
            nativeHints(2,true,"track")
            assert(not v.observedLock() and not attached)
            tick(2)
            tick(1,{hudAction=0x43DBF61F})
            assert(not v.observedLock(),"a stale Accept prompt started tracking in detail")
            tick(1,{hudAction=0xD596CFB0})
            tick(8,"extra")
            nativeHints(2,true,"stop")
            assert(v.observedLock()==first and attached==a)
            assert(string.find(caption,if chinese then "追踪中" else "Tracking",1,true))
            local stoppedMarker=marker
            delayRemoval=true -- the first native removal leaves our id alive
            tick(2)
            tick(1,{padEdge=action.extra})
            tick(4)
            nativeHints(2,true,"track")
            local function noGuidance()
                assert(not point and not attached and not caption and not v.observedLock()
                    and marker==stoppedMarker,"Stop recreated the last call or left a live marker")
            end
            assert(delayRemoval==false)
            noGuidance()
            tick(1,"back") tick(3)
            nativeHints(2,false,"track")
            local saves=writes
            noGuidance()
            tick(1,"back") tick(4)
            front=false
            handsOff(12,nil,"stopped on foot")
            noGuidance()
            front,launch=true,true
            tick(10)
            assert(recorded(2)==first and first.wx==165 and writes==saves)
            noGuidance()
            tick(1,"down") tick(4)
            checkPoint(124,-440)
            tick(1,"up") tick(4)
            checkPoint(165,-500)
            assert(not attached and not v.observedLock() and writes==saves)
            tick(5,{pad="Y",key="F"}) tick(3)
            assert(not v.observedLock(),"bare pad or keyboard bypassed native input")
            tick(9,"extra")
            nativeHints(2,false,"stop")
            assert(v.observedLock()==first and blocked[action.extra]==frame)
            has("追踪中","Tracking")
            checkPoint(172,-500)
            tick(3)
            entities[a].x=80
            tick(6)
            checkPoint(204,-500)
            assert(first.wx==165 and writes==saves)
            tick(1,"accept") tick(4)
            nativeHints(2,true,"stop")
            has("实时方向","Live direction")
            tick(1,"back") tick(3)
            tick(1,"down") tick(5)
            nativeHints(2,false,"switchPin")
            assert(recorded(2)==second and v.observedLock()==first)
            checkPoint(204,-500)
            entities[b].flag="call"
            tick(10)
            entities[b].flag=nil
            assert(recorded(2)==second and second.calls==2 and second.index==1)
            assert(writes==saves+1,"new order not saved at the same coordinates")
            saves=writes
            nativeHints(2,false,"switch")
            tick(1,{native="extra",also="up"}) tick(2)
            assert(v.observedLock()==first and recorded(2)==first,"simultaneous navigation stole the lock")
            tick(1,"down") tick(3)
            nativeHints(2,false,"switch")
            tick(1,"accept") tick(3)
            nativeHints(2,true,"switch")
            tick(1,{padEdge=0x7C0162C0}) tick(5)
            nativeHints(2,true,"stop")
            tick(1,"back") tick(3)
            nativeHints(2,false,"stop")
            assert(v.observedLock()==second and attached==b and blipStyle==style)
            checkPoint(124,-440)
            -- The lock survives menu changes, calls, leaving the search
            -- radius and walking over the original position with the phone away.
            tick(1,"back") tick(4)
            front=false
            range=25
            entities[b].y=226
            handsOff(320,"extra","tracking on foot outside search radius")
            checkPoint(124,-274)
            assert(second.wy==-440 and v.observedLock()==second)
            py=-274
            handsOff(47,"extra","at the actively tracked position")
            checkPoint(124,-274)
            assert(attached==b and blipStyle==style)
            ringing=true
            handsOff(8,"extra","incoming call while tracking")
            checkPoint(124,-274)
            assert(attached==b and v.observedLock()==second)
            ringing=false
            entities[b].y=245
            handsOff(8,"extra","resume lock after call")
            checkPoint(124,-255)
            assert(blipStyle==style and attached==b)
            front,launch=true,true
            tick(7,"extra")
            assert(v.observedLock()==second and recorded(2)==second)
            stoppedMarker=marker
            nativeHints(2,false,"stop")
            tick(2)
            tick(1,"extra") tick(6)
            noGuidance()
            assert(recorded(2)==second and second.wy==-440 and writes==saves)
            nativeHints(2,false,"track")
            tick(1,"extra") tick(4)
            checkPoint(124,-255)
            assert(v.observedLock()==second)
            tick(1,"back") tick(4)
            front=false
            entities[b].flag="dead"
            handsOff(12,"extra","target death")
            assert(not attached and not point and not caption and not v.observedLock())
            assert(#v.observedHistory()==2 and writes==saves)
            front,launch=true,true
            tick(10)
            assert(recorded(2)==second)
            nativeHints(2,false,"pin")
            tick(1,"down") tick(6)
            nativeHints(2,false,"track")
            tick(1,"extra") tick(4)
            assert(v.observedLock()==first)
            entities[a].key=roster[1][3][1]
            tick(6)
            assert(not v.observedLock())
            checkPoint(165,-500)
            nativeHints(2,false,"pin")
            assert(not attached and first.wx==165 and second.wy==-440)
            print("PASS native triangle in both views, two calls, hold, switch, stop, deferred removal, reopen, resume, 32s outside radius, arrival, death and reuse",chinese,legacy)
        elseif store.clear then
            local guard=false
            function p.select_watch(hash,on)
                assert(hash==0xE15DE0A1 and guard~=on)
                assert(not on or (owner==tile and front and not busy and not missing))
                guard=on
                return true
            end
            local function confirmPage()
                assert(guard,"desktop can still launch an app from the confirmation page")
                has("清空列表？","Clear list?")
                local wanted={[0x308588E6]=if chinese then "取消" else "Cancel",
                    [0x43DBF61F]=if chinese then "确认清空" else "Clear list"}
                for _,row in pairs(prompts) do
                    assert(row.finished and wanted[row.action]==(stock[row.key] or keys[row.key]))
                    wanted[row.action]=nil
                end
                assert(not next(wanted) and blocked[action.alt]==frame)
            end
            entities[a].flag="call"
            tick(12)
            entities[a].flag=nil
            tick(14)
            -- The original incident opened Contacts and Messages behind
            -- Details after moving down/up. Check all three input families
            -- even between taps, plus the separate queued Select event.
            for _,button in ipairs({"down","up","accept","back","accept","back"}) do
                tick(1,button)
                for i=1,2 do
                    assert(guard,"desktop LaunchFocusedApp reached the stock dispatcher")
                    for _,hash in ipairs({0x911CB09E,0x0DC15ADD,0x6319DB71,0x4403F97F,0xB1DA5574,0x05CA7C52,
                        0xAD7FCC5B,0x1AF81D9E,0xA65EBAB4,0x65F9EC5B,0x82A9B758,0xDEB34313,
                        0x43DBF61F,0x37933367,0xC7B5340A,0x308588E6,0x22A3B800,0x156F7119,
                        0xFBD7B3E6,0xA4DB0458,0x6DB8C62F,0xD596CFB0,0x771D6E13,0x7C0162C0}) do
                        assert(blocked[hash]==frame,"menu control leaked to desktop")
                    end
                    tick(1)
                end
            end
            nativeHints(1,false,"pin")
            entities[a].flag="call"
            tick(10)
            tick(1,"extra") tick(3)
            local saved,w=store.gbw_calls_v1,writes
            assert(saved and point and v.observedLock()==recorded(1))
            tick(7,"alt")
            confirmPage()
            has("同时停止追踪","Tracking will stop")
            tick(2,"accept")
            confirmPage()
            tick(2)
            tick(2,"back") tick(3)
            nativeHints(1,false,"stop")
            assert(store.gbw_calls_v1==saved and writes==w and point and v.observedLock())
            tick(1,{hudAction=0xFBD7B3E6}) tick(3)
            confirmPage()
            tick(1,{padEdge=action.accept}) tick(20)
            nativeHints(0)
            recorded(0)
            assert(writes==w+1 and not store.gbw_calls_v1 and not point and not attached and not v.observedLock())
            tick(1,"back")
            assert(not guard,"desktop still blocked on return")
            tick(4)
            launch=true
            tick(9)
            assert(guard)
            nativeHints(0)
            recorded(0)
            assert(writes==w+1 and not store.gbw_calls_v1 and not point)
            entities[a].flag=nil
            tick(14)
            entities[a].flag="call"
            tick(10)
            assert(recorded(1).calls==1 and not v.observedLock())
            nativeHints(1,false,"pin")
            assert(not point and not caption and not attached,"new call undid Clear")
            tick(1,"down") tick(4)
            checkPoint(164,-500)
            assert(not attached and not v.observedLock())
            ringing=true
            tick(1)
            assert(not guard and owner==0 and not point and not caption and not attached)
            print("PASS owned phone masks 24 mappings, catches queued home launches, releases on Back and call")
            print("PASS native clear, held opener, cancel, stop tracking, reopen during same call, fresh onset",chinese,legacy)
        elseif store.scroll then
            tick(8)
            has("1 / 20","1 / 20")
            tick(1,"up") tick(2)
            local old=recorded(20)
            has("20 / 20","20 / 20")
            assert(old.archived and old.index==20)
            tick(1,"accept") tick(3)
            entities[a].flag="call"
            tick(12)
            entities[a].flag=nil
            assert(recorded(21)==old and old.index==21)
            has("新鸣叫","New call")
            tick(1,"back") tick(4)
            assert(recorded(21).handle==a)
            has("1 / 21","1 / 21")
            tick(1,"up") tick(1)
            assert(recorded(21)==old)
            entities[b].flag="call"
            tick(10)
            assert(recorded(22)==old,"new arrival took focus while scrolling")
            has("新鸣叫","New call")
            tick(16)
            assert(recorded(22).handle==b)
            local data=table.concat(store.gbw_calls_v1)
            local _,count=string.gsub(data,"\n","")
            assert(count==22 and writes==2 and not attached)
            for i=1,20 do assert(string.find(data,"28,"..i..",2,10\n",1,true)) end
            tick(1,"up") tick(1)
            assert(recorded(22)==old)
            tick(1,"down") tick(1)
            assert(recorded(22).index==1)
            print("PASS 20 saved calls, 21st in detail, 22nd while scrolling, no eviction, native wrap",chinese,legacy)
            entities[b].flag=nil
            tick(14)
            entities[b].flag="call"
            tick(12)
            entities[b].flag=nil
            nativeHints(22,false,"track")
            tick(1,"extra") tick(5)
            assert(attached==b)
            tick(1,"extra") tick(5)
            local afterStop=marker
            assert(not point and not attached and not caption and not v.observedLock())
            -- Replay a burst like the live log. Off-screen arrivals may
            -- move the selection but must never put a blip back on the map.
            for n=1,4 do
                local h=add(roster[62][3][1],20+n*8,0,0)
                entities[h].flag="call"
                tick(11)
                entities[h].flag=nil
            end
            tick(24)
            assert(recorded(26).handle~=b,"the burst did not trigger automatic scrolling")
            assert(not point and not caption and not attached and marker==afterStop,"new calls restored a stopped marker")
            tick(1,"down") tick(4)
            assert(point and caption and not attached and not v.observedLock())
            print("PASS stop survives new calls and automatic scrolling until deliberate navigation",chinese,legacy)
        elseif store.limits then
            entities[a].flag="call"
            tick(14)
            entities[a].flag=nil
            tick(14)
            entities[a].flag="call"
            tick(12)
            entities[a].flag=nil
            tick(6)
            local target=recorded(1)
            assert(target.handle==a and target.calls==2)
            local initial=voiceTick
            tick(1,"extra") tick(4)
            assert(attached==a)
            tick(1,"back") tick(4)
            front=false
            entities[a].x,entities[a].z=180,240
            handsOff(10,nil,"300 metres inclusive")
            assert(v.observedLock()==target and attached==a)
            entities[a].z=240.01
            handsOff(10,nil,"past 300 metres")
            assert(not v.observedLock() and not point)
            entities[a].x,entities[a].z=40,0
            front,launch=true,true
            tick(9)
            tick(1,"extra") tick(4)
            assert(attached==a)
            voiceTick=initial+179999
            tick(3)
            assert(v.observedLock()==target)
            voiceTick+=1
            tick(5)
            assert(not v.observedLock() and not attached and recorded(1)==target)
            checkPoint(164,-500)
            print("PASS 300 m and 180 s limits, hover restored without changing call",chinese,legacy)
        elseif store.gbw_calls_v1 then
            entities[a].x,entities[b].y=2,2
            tick(12)
            nativeHints(2,false,"pin")
            has("已保存","Saved")
            local choice,all=recorded(2)
            for _,r in ipairs(all) do assert(r.archived and r.handle==nil and not r.live) end
            checkPoint(choice.wx,choice.wy)
            tick(1,"down") tick(12)
            local other=recorded(2)
            assert(other~=choice and not attached and writes==0)
            checkPoint(other.wx,other.wy)
            tick(1,"accept") tick(3)
            nativeHints(2,true,"pin")
            tick(1,{padEdge=action.extra}) tick(3)
            nativeHints(2,true,"unpin")
            has("最后鸣叫","Last call")
            tick(1,"back") tick(3)
            tick(1,"back") tick(5)
            front=false
            handsOff(15,nil,"saved point on foot")
            assert(v.observedLock()==other and not attached and blipStyle==style and writes==0)
            checkPoint(other.wx,other.wy)
            px,py,pz=other.wx,other.wy,other.wz-40
            tick(21)
            assert(v.observedLock()==other and not attached)
            tick(15)
            assert(not point and not caption and not v.observedLock() and owner==0)
            front=true
            launch=true
            tick(8)
            choice=recorded(2)
            assert(not point and not caption and not attached)
            tick(1,"down") tick(2)
            tick(1,"up") tick(2)
            checkPoint(choice.wx,choice.wy)
            assert(blipStyle==preview and not attached)
        else
            tick(7)
            assert(not point and writes==0)
            entities[a].flag,entities[b].flag="call","call"
            tick(18)
            checkPoint(164,-500)
            nativeHints(2,false,"pin")
            assert(writes==1 and owner==tile)
            entities[a].flag,entities[b].flag=nil,nil
            tick(15)
            tick(1,"down") tick(9)
            checkPoint(124,-440)
            assert(recorded(2).handle==b and marker==91)
            py=-470
            tick(4)
            checkPoint(124,-440)
            assert(not attached and blipStyle==preview and not v.observedLock())
            tick(1,"back")
            assert(not point and not caption and not attached,"Back leaked cursor guidance onto the desktop")
            tick(4)
            front=false
            handsOff(12,nil,"browsing without a pin")
            assert(not point and not caption and not attached)
            front,launch=true,true
            tick(9)
            if recorded(2).handle~=b then tick(1,"down") tick(3) end
            nativeHints(2,false,"pin")
            tick(1,{hudAction=0xD596CFB0}) tick(5)
            nativeHints(2,false,"unpin")
            assert(v.observedLock()==recorded(2) and blipStyle==style and not attached)
            py=-500
            tick(1,"back") tick(5)
            front=false
            entities[a].x=1
            handsOff(312,"accept","guided on foot for 31 seconds")
            assert(not attached and writes==1)
            checkPoint(124,-440)
            py=-470
            handsOff(9,"accept","30 m at the boundary")
            checkPoint(124,-440)
            entities[b].y=60.001
            tick(10)
            checkPoint(124,-440)
            entities[b].y=55
            tick(10)
            checkPoint(124,-440)
            ringing=true
            tick(4) checkPoint(124,-440)
            ringing=false
            tick(8) checkPoint(124,-440)
            assert(not attached and blipStyle==style and writes==1)
            entities[b].flag="call"
            tick(18)
            entities[b].flag=nil
            checkPoint(124,-445)
            assert(writes==2)
            range=25
            py=-500
            tick(311)
            front,launch=true,true
            tick(10)
            assert(recorded(2)==v.observedLock())
            nativeHints(2,false,"unpin")
            checkPoint(124,-445)
            assert(not attached and blipStyle==style)
            tick(1,"extra") tick(4)
            assert(not point and not caption and not attached and not v.observedLock())
            nativeHints(2,false,"track")
            tick(1,"down") tick(3)
            tick(1,"up") tick(3)
            checkPoint(124,-445)
            toggle("nearby",true) tick(8)
            assert(not point and not caption and not attached)
            toggle("nearby",false) tick(12)
            checkPoint(124,-445)
            py=-470
            tick(10) checkPoint(124,-445)
            assert(blipStyle==preview and not attached)
            assert(writes==2 and #store.gbw_calls_v1==1)
            local data=store.gbw_calls_v1[1]
            assert(string.find(data,"62,124,-445,10\n",1,true) and string.find(data,"62,164,-500,10\n",1,true))
        end
        for i=#cleanup,1,-1 do cleanup[i]("reload") end
        assert(not focusViolation, focusViolation)
        assert(not unexpected and not point and not caption and not attached and owner==0 and not next(prompts))
        assert(not style and not preview and not portrait,"leaked bird marker resources")
        print("PASS integrated hover guidance, fixed call origins and saved positions",chinese,legacy,writes)
        return
    end
    if #resident >= 1 and borrowed then
        -- Repeat the v6 post-close leak with the exact resident script.
        -- Also replay a v5 handoff in the Chinese case with v6 present.
        v.tick = function() end
        oldOpen, launch = true,true
        if #resident == 5 and chinese and legacy then
            resident[1],resident[2]=resident[2],resident[1]
        end
        if #resident == 4 then
            tick(8) tick(1,"back")
            assert(owner == 0 and made == drops)
            local prior = writes
            tick(1,"accept",1/60)
            assert(writes-prior == 48, "v6 post-close mask not reproduced")
            tick(10)
            made,drops,launch = 0,0,true
        end
        alloc, targets[2], stale = 32767,35,35
        local useV5 = #resident == 3 or (chinese and #resident==4)
        if useV5 and #resident == 4 then resident[1],resident[2] = resident[2],resident[1] end
        tick(9)
        if useV5 then
            tick(1, {native="back",key="R",pad="B"})
            tick(1, {native="alt",key="SPACE",pad="X"})
            tick(1, "tab_right")
        end
        if useV5 and #resident == 4 then resident[1],resident[2] = resident[2],resident[1] end
        tick(3)
        assert(owner == tile and made == 1 and drops == 0 and not oldYielded, "expected old app still open")
        has("附近暂未听到鸟鸣", "No calls yet")
        make_app(v, library(v,input))
        tick(1)
        assert(oldYielded and owner ~= 0 and owner ~= tile and made == drops, "old display did not yield")
        oldOpen = false
        if legacy then
            owner,ownerLabel = 70,"Other app"
            tick(4)
            assert(owner == 70 and made == drops, "stole another phone")
            owner,ownerLabel = 0,nil
        else
            tick(8)
            nativeHints(0) noDiagnostics()
            assert(owner == tile and made == drops+1 and hudFrames == 0)
            assert(string.find(table.concat(log),"resumed=true",1,true))
            tick(1, "tab_right") noDiagnostics()
            tick(1, "tab_left") has("附近暂未听到鸟鸣","No calls yet")
            tick(1, "back") tick(9)
            assert(owner == 0 and made == drops and targets[2] == 35, "back failed")
        end
        alloc,targets[2],stale = nil,7,nil
        made,drops,scans,suppressed = 0,0,0,0
        print("PASS resident handoff, no overlapping surfaces", if #resident == 1 then singlePeerVersion elseif useV5 then "v5" elseif #resident==5 and not (chinese and legacy) then "v7" else "v6", if legacy then "interrupted" else "resumed")
    else
        make_app(v, library(v,input))
        -- Another app is already open. It must never be acquired or blocked.
        owner,ownerLabel = 500,"Other app"
        tick(3)
        assert(owner == 500 and suppressed == 0 and made == 0)
        owner,ownerLabel = 0,nil
    end
    tick(1) assert(#resident>0 or not tile)
    failIcon = false
    handsOff(32,"back","voice buffer before launch")
    assert(tile and suppressed == 0 and scans > 0 and not next(prompts) and made == 0)
    launch = true
    tick(4,"accept")
    assert(targets[2] == 91 and owner == tile)
    assert(loads == (if borrowed then 0 else 4))
    assert(string.find(table.concat(log), "home slot=13", 1, true))
    tick(6)
    nativeHints(0) noDiagnostics()
    has("附近暂未听到鸟鸣", "No calls yet")
    recorded(0)
    add("5E66D02043ABCD11", 0,1,1)
    add(roster[1][3][1], 0,0,1,"dead")
    add(roster[2][3][1], 0,0,1,"dying")
    add(roster[3][3][1], 0,0,500.01)
    add(roster[4][3][1], 0,0,0/0)
    tick(9)
    has("附近暂未听到鸟鸣", "No calls yet")
    -- The original field sample, a silent owl, must stay off the list.
    local owl = add(roster[21][3][1],0,6,0)
    entities[owl].previous = 501 -- stale from before discovery
    tick(20) has("附近暂未听到鸟鸣", "No calls yet")
    assert(hudFrames == 0 and not string.find(table.concat(log),"result bird="))
    assert(menuListener and reply and (#resident==5 or published==""),"missing menu events or separate page")
    mailbox = command("another_mod","nearby",true)
    local previousSerial = serial
    for _,key in ipairs({"alt","extra","tab_left","tab_right","accept",
        {key="SPACE",pad="X"},{key="F",pad="Y"},{key="TAB",pad="LB"},{key="Q",pad="RB"}}) do
        tick(1,key) tick(1)
        noDiagnostics() nativeHints(0)
        has("附近暂未听到鸟鸣","No calls yet")
    end
    assert(previousSerial==serial, "device or unused keys caused native prompt churn")
    toggle("nearby",true) tick(9)
    has("未确认鸣声","Call unconfirmed") nativeHints(1)
    has("1 只","1 bird")
    recorded(0)
    tick(1,"accept") has("GBW  /  21","GBW  /  21") nativeHints(1,true)
    tick(1,"back") tick(1)
    toggle("nearby",false)
    noDiagnostics() nativeHints(0)
    has("附近暂未听到鸟鸣","No calls yet")
    assert(not string.find(table.concat(log),"result bird="))
    entities[owl].flag = "call"
    tick(1) has("附近暂未听到鸟鸣","No calls yet")
    entities[owl].flag = nil
    tick(4) has("东部大雕鸮","Eastern Great Horned Owl")
    tick(12) has("秒前", "s ago")
    tick(293) retained(1)
    assert(recorded(1).handle==owl)
    v.resetHistoryFixture()
    -- A single short, distant call with neither speech-playing flag.
    range=150
    local far = add(roster[10][3][1],135,0,0)
    local beyond = add(roster[11][3][1],161,0,0,"call")
    entities[far].previous = 20
    tick(11) has("附近暂未听到鸟鸣","No calls yet")
    entities[far].context = 21
    tick(1) entities[far].context = nil
    tick(4) has("白头海雕","Bald Eagle") has("135 米","135 m")
    do
        local r=recorded(1)
        local first,seen=r.first,r.seen
        assert(r.handle==far)
        positionAt(r,259,-500,10)
        -- Speech, context and warning probes can all describe one call.
        entities[far].x,entities[far].flag=120,"ambient"
        tick(3)
        entities[far].flag,entities[far].task=nil,1
        tick(2)
        entities[far].task=nil
        tick(4)
        entities[far].flag="call"
        tick(3)
        entities[far].flag=nil
        assert(recorded(1)==r and r.first==first and r.seen>seen)
        positionAt(r,259,-500,10)
        seen=r.seen
        tick(305) retained(1)
        entities[beyond].flag=nil
        px,py,pz=184,-490,12
        entities[far].x=110
        tick(5)
        positionAt(r,259,-500,10)
        assert(r.seen==seen)
        -- Same full handle and a new last call, missed by both live polls.
        entities[far].previous = 22
        tick(5) has("白头海雕","Bald Eagle") nativeHints(1)
        assert(recorded(1)==r and r.first>first and r.seen>seen)
        positionAt(r,234,-500,10)
        px,py,pz=124,-500,10
        tick(305) retained(1)
        positionAt(r,234,-500,10)
        print("PASS first origin, overlapping cues, short gap, player movement, silent motion and next call")
    end
    v.resetHistoryFixture()
    entities[far],entities[beyond] = nil,nil
    range=250
    tick(1,"back")
    front = false
    handsOff(15,"accept","closed phone listening")
    do
        local function chirp()
            entities[owl].flag = "ambient"
            handsOff(1,nil,"short cue",0.125)
            entities[owl].flag = nil
            return select(3,v.observedHistory())
        end
        local function openAfter(n,expected)
            handsOff(n,nil,"silent history window",0.125)
            front,launch = true,true
            tick(1,nil,0.125)
            tick(5)
            if expected then
                has("东部大雕鸮","Eastern Great Horned Owl")
                local r,_,now=recorded(1)
                if now-expected>=3600 then has("小时前","h ago")
                elseif now-expected>=60 then has("分前","m ago")
                else has("秒前","s ago") end
                assert(r.handle==owl and r.seen==expected and not r.live)
            else
                has("附近暂未听到鸟鸣","No calls yet")
                recorded(0)
            end
            tick(1,"back")
            front=false
            tick(3)
            assert(owner==0 and made==drops)
            handsOff(15,nil,"idle after history test")
        end
        -- Only the most recent real cue should set the boundary. No
        -- sightings, relaunches or screen transitions may refresh it.
        chirp()
        handsOff(32,nil,"between distinct calls",0.125)
        local latest=chirp()
        recorded(0)
        openAfter(79,latest) -- 79 silent ticks plus launch = exactly 10 s
        openAfter(0,latest) -- confirmed history outlives the pre-roll window
        handsOff(180,nil,"phone put away for three minutes",1)
        openAfter(0,latest)
        handsOff(1,nil,"phone put away for another hour",3600)
        openAfter(0,latest)
        v.resetHistoryFixture()
        chirp()
        openAfter(80,false) -- 10.125 s
        front,owner,ownerLabel = true,501,"Other app"
        latest=chirp()
        handsOff(1,nil,"late first read after one-frame cue",1)
        handsOff(8,nil,"world listening while another app owns phone",0.125)
        assert(owner==501 and not next(prompts))
        owner,ownerLabel,front = 0,nil,false
        unhealthy="read"
        handsOff(40,nil,"lost entity pool must not clear recent calls",0.125)
        unhealthy=false
        openAfter(14,latest) -- 8.875 s including the missed update
        print("PASS exact 10 s vs 10.125 s, confirmed history, UI handoff, frame gap, 5 s unavailable pool")
    end
    entities[owl].flag = "ambient"
    handsOff(3,"accept","pre-launch call")
    entities[owl].flag = nil
    handsOff(21,"accept","pre-launch silence")
    front, launch = true,true
    tick(5) has("东部大雕鸮","Eastern Great Horned Owl") has("秒前", "s ago")
    local owlSeen=recorded(1).seen
    tick(1,"back") tick(1)
    local unseen=add(roster[21][3][1],0,28,0,"call")
    entities[owl].flag,entities[owl].y="ambient",19
    handsOff(18,"accept","known and unfamiliar birds calling in background")
    entities[owl].flag,entities[unseen].flag=nil,nil
    local _,_,newest=v.observedHistory()
    entities[owl].y=42
    handsOff(105,"accept","expired pre-roll for an unfamiliar bird")
    launch = true
    tick(5) has("东部大雕鸮","Eastern Great Horned Owl")
    assert(recorded(1).seen==newest and newest>owlSeen,"lost a known bird's later background call")
    positionAt(recorded(1),124,-481,10)
    entities[unseen]=nil
    v.resetHistoryFixture()
    do
        local active = add(roster[15][3][1],500,0,0,"call")
        local past = add(roster[2][3][1],500.01,0,0,"call")
        tick(10) has("附近暂未听到鸟鸣","No calls yet")
        range=500
        tick(10) has("红嘴巨燕鸥","Caspian Tern") has("1 / 1","1 / 1")
        assert(reply%10000==2 and math.floor(reply/10000)%100==1)
        range=25
        tick(1) has("红嘴巨燕鸥","Caspian Tern")
        assert(recorded(1).handle==active)
        entities[active],entities[past]=nil,nil
        tick(10)
        assert(recorded(1).meters==500)
        v.resetHistoryFixture()
        range=250
        local hen=add(roster[18][3][1],45,0,0)
        local warn=add(roster[10][3][1],50,0,0)
        local bill=add(roster[47][3][1],51,0,0)
        entities[bill].motion=0
        tick(8)
        for i=1,8 do
            entities[bill].heading=i/3
            tick(1)
        end
        entities[bill].motion=0.18
        tick(2)
        entities[bill].motion=0
        tick(9)
        has("附近暂未听到鸟鸣","No calls yet")
        for _,d in ipairs({0.18,0,0.18,0}) do
            entities[bill].motion=d
            tick(1)
        end
        tick(4) has("岩鸽","Rock Pigeon")
        entities[hen].crow,entities[warn].task=true,1
        tick(6)
        has("1 / 3","1 / 3")
        assert(string.find(table.concat(log),"cue=bill") and string.find(table.concat(log),"cue=crow") and string.find(table.concat(log),"cue=warning"))
        range=25
        tick(1)
        entities[hen],entities[warn],entities[bill]=nil,nil,nil
        range=250
        tick(6) recorded(3)
        v.resetHistoryFixture()
        print("PASS 25/250/500 metre filtering, animal warning, chicken crow, two bill cycles, silent head turn, status")
    end
    -- The last turkey has no speech flag. Its short beak movement is orthogonal
    -- to the bind rotation and all 62 birds share a crowded watch list.
    do
        local from=#pool
        for _=1,60 do
            local dummy=add(roster[66][3][1],120,0,0)
            entities[dummy].motion=0
        end
        local turkey=add(roster[66][3][1],170,0,0)
        local bird=entities[turkey]
        bird.motion,bird.bindY=0,0.5
        tick(1,"back")
        front=false
        handsOff(20,nil,"background scan warmup")
        local function move(angles)
            for i,a in ipairs(angles) do
                bird.motion,bird.heading=a,i/3
                handsOff(5,nil,"short movement",1/60)
            end
        end
        move({0.03,0,0.03,0,0.09,0})
        handsOff(10,nil,"one cycle is insufficient")
        local _,_,_,pulses=v.observedHistory()
        assert(not pulses[turkey],"single beak motion created a call")
        move({0.09,0,0.09,0})
        handsOff(5,nil,"let the call settle")
        recorded(0)
        front,launch=true,true
        tick(5)
        local r=recorded(1)
        assert(r.handle==turkey and r.calls==1)
        positionAt(r,294,-500,10)
        for i=#pool,from+1,-1 do entities[table.remove(pool)]=nil end
        tick(6)
        v.resetHistoryFixture()
        print("PASS 62 birds, short offset bill cycles, quiet head motion and idle capture")
    end
    if borrowed then
        assert(voiceListener and string.find(table.concat(log),"scanner=20 GBW voice source=true",1,true))
        gbwTest={b=string.rep("\0",16)}
        tick(6) has("乌鸫","Chinese Blackbird") has("4 米","4 m")
        local manual=recorded(1)
        assert(manual.handle==nil and manual.kind=="alarm")
        gbwTest={}
        tick(12)
        voiceTick+=2000
        gbwTest={b=string.rep("\0",16)}
        tick(6)
        assert(recorded(1)==manual,"duplicate preview")
        gbwTest={}
        tick(310) retained(1)
        v.resetHistoryFixture()
        if recordedEvent then
            voiceTick=50000
            reset()
            assert(add(roster[61][3][1],5,0,0) == "0000000000000002")
            assert(add(roster[63][3][1],10,0,0) == "0000000000000003")
            gbwTest = {packet=string.rep("z",240)}
            tick(8) has("附近暂未听到鸟鸣","No calls yet")
            gbwTest = {packet=recordedEvent}
            tick(8) has("1 / 3","1 / 3")
            tick(1,"down") has("警戒声","Alarm call")
            tick(1) tick(1,"down") has("远处鸣声","Distant call")
            gbwTest = {}
            tick(310) retained(3)
            v.resetHistoryFixture()
            print("PASS GBWCalls7 provider packet, three live callers, retained while silent")
        end
        tick(1,"back") tick(1)
        gbwTest = {b=add(roster[63][3][1],10,0,0)}
        handsOff(14,"accept","XC1136970-b before opening")
        gbwTest = {}
        handsOff(30,"accept","silent after alarm")
        launch = true
        tick(5) has("乌鸫","Chinese Blackbird") has("警戒声","Alarm call") has("秒前","s ago")
        tick(1,"back") tick(2)
        launch = true
        tick(4) has("乌鸫","Chinese Blackbird") has("秒前","s ago")
        tick(1,"back") tick(1) handsOff(110,"accept","confirmed alarm before provider disconnect")
        assert(#v.observedHistory()==1)
        v.resetHistoryFixture()
        launch = true
        gbwTest = {k=add(roster[61][3][1],5,0,0), b=add(roster[63][3][1],10,0,0), j=300}
        badge = false
        tick(10) has("附近暂未听到鸟鸣","No calls yet")
        badge = true
        tick(10) has("1 / 3","1 / 3")
        tick(1,"down") has("警戒声","Alarm call")
        local alarm=recorded(3)
        assert(alarm.handle==gbwTest.b)
        local onset=alarm.first
        entities[gbwTest.b].x,entities[gbwTest.b].flag=8,"call"
        tick(6)
        entities[gbwTest.b].flag=nil
        assert(alarm.kind=="alarm" and alarm.first==onset)
        positionAt(alarm,134,-500,10)
        badge=false
        tick(14)
        local lostAt=alarm.seen
        entities[gbwTest.b].x=9
        tick(5)
        assert(not alarm.live and lostAt==alarm.seen)
        badge=true
        tick(7)
        assert(recorded(3)==alarm and alarm.first==onset and alarm.seen>lostAt)
        positionAt(alarm,134,-500,10)
        voiceTick+=500
        tick(6)
        assert(alarm.first>onset)
        positionAt(alarm,133,-500,10)
        tick(1) tick(1,"down") has("远处鸣声","Distant call")
        local distant=recorded(3)
        assert(distant.handle==nil and distant.kind=="distant")
        gbwTest.jx=156
        tick(5)
        positionAt(distant,144,-500,10)
        voiceTick+=500
        tick(5)
        local _,sites=recorded(4)
        local other
        for _,r in ipairs(sites) do
            if r.kind=="distant" and r~=distant then other=r end
        end
        assert(other and not other.handle)
        positionAt(other,156,-500,10)
        positionAt(distant,144,-500,10)
        gbwTest = {j=6000,b=gbwTest.b,age=1450}
        tick(310) retained(4)
        v.resetHistoryFixture()
        gbwTest = {}
        print("PASS GBW source identity, repeated packets, disconnect, new playback and position-only source")
    end
    do
        local h = add(string.lower(roster[62][3][1]), 3,0,4,"call")
        local second = add(roster[62][3][1], 0,9,0,"ambient")
        table.insert(pool,h)
        local eagle = add(roster[10][3][1], 0,70,0,"call")
        add(roster[62][3][1], 0,500,0,"call")
        tick(16)
        has("夜鹭", "Black-crowned Night Heron")
        assert(table.find(labels,if chinese and draw.need_text then "东  /  5 米" else "E  /  5 m"))
        has("1 / 3","1 / 3") nativeHints(3) noDiagnostics()
        assert(recorded(3).handle==h)
        tick(1,"accept") has("+4.0 米", "+4.0 m")
        tick(1,"down") has("GBW  /  62","GBW  /  62")
        assert(recorded(3).handle==second)
        tick(1) tick(1,"down") has("GBW  /  10", "GBW  /  10")
        tick(1,"back")
        -- The nearer eagle must not take focus from the selected individual.
        entities[h].x = 600
        add(roster[10][3][2],0,1,0,"call")
        tick(15)
        assert(recorded(4).handle==eagle)
        has("4 / 4","4 / 4")
        assert(table.find(labels,if chinese and draw.need_text then "北  /  70 米" else "N  /  70 m"))
        tick(1,"down")
        has("1 / 4","1 / 4")
        assert(table.find(labels,if chinese and draw.need_text then "北  /  1 米" else "N  /  1 m"))
        tick(1) tick(1,"down")
        assert(recorded(4).handle==h)
        positionAt(recorded(4),127,-500,14)
        has("2 / 4","2 / 4")
    end
    reset()
    tick(20) has("秒前", "s ago")
    tick(292) retained(4)
    v.resetHistoryFixture()
    unhealthy = "stride"
    tick(30) has("等待连接", "Connecting")
    unhealthy = "read"
    tick(8) has("等待连接","Connecting")
    unhealthy = false
    -- Visit every model, in batches smaller than the rolling history. Keep
    -- the multi-slice pool and verify individual identities on both pages.
    do
        local all,seen={},{}
        for i,species in ipairs(roster) do
            for _,hash in ipairs(species[3]) do table.insert(all,{id=i,hash=hash}) end
        end
        assert(#all==83)
        for start=1,#all,20 do
            reset()
            tick(10)
            v.resetHistoryFixture()
            for i=1,282 do add("0000000000000001",1,0,1) end
            local n=math.min(20,#all-start+1)
            local ids,group,count={},{},0
            for i=start,start+n-1 do
                local spec=all[i]
                group[add(spec.hash,0,spec.id,0,"call")]=spec
                if not ids[spec.id] then ids[spec.id]=true count+=1 end
            end
            tick(26)
            for index=1,n do
                if index>1 then tick(1,"down") end
                tick(1)
                local selected,_,_,kinds=recorded(n)
                local spec=group[selected.handle]
                assert(kinds==count and spec and not seen[spec.hash] and selected.id==spec.id and entities[selected.handle].key==spec.hash)
                seen[spec.hash]=true
                local label=index.." / "..n
                has(label,label)
                if spec.id>60 then
                    local l = v.observedLocale()
                    has(l.birds[13][spec.id-60],if chinese and not draw.need_text then roster[spec.id][2] else l.birds[1][spec.id-60])
                else has(roster[spec.id][1],roster[spec.id][2]) end
                assert(table.find(labels,if chinese and draw.need_text then "北  /  "..spec.id.." 米" else "N  /  "..spec.id.." m"))
                tick(1,"accept")
                if spec.id<=64 then
                    local tag=string.format("GBW  /  %02d",spec.id)
                    has(tag,tag)
                else has("其他鸟类","Other birds") end
                tick(1,"back") tick(1)
            end
        end
        for _,spec in ipairs(all) do assert(seen[spec.hash]) end
        -- All 103 callers active at once, including 20 more of one kind.
        reset()
        tick(10)
        v.resetHistoryFixture()
        for i=1,282 do add("0000000000000001",1,0,1) end
        for _,spec in ipairs(all) do add(spec.hash,0,spec.id,0,"call") end
        for i=1,20 do add(roster[21][3][1],i,0,0,"call") end
        tick(30)
        local _,list,_,kinds=recorded(30)
        local ids,count={},0
        for i,r in ipairs(list) do
            assert(r.index==i and not r.archived)
            if not ids[r.id] then count+=1 ids[r.id]=true end
        end
        assert(count==kinds and math.floor(reply/10000)%100==count and (reply>=1000000)==borrowed)
    end
    tick(1,"left") has("30 / 30","30 / 30")
    tick(1,"right") has("1 / 30","1 / 30")
    tick(1,"left") has("30 / 30","30 / 30")
    tick(1,{key="DOWN",native="down"}) has("1 / 30","1 / 30")
    tick(1,{key="UP",native="up"}) has("30 / 30","30 / 30")
    tick(1,{key="E",native="right"}) has("1 / 30","1 / 30")
    tick(1,{key="LEFT",native="left"}) has("30 / 30","30 / 30")
    tick(1,{pad="DPAD_RIGHT",native="right"}) has("1 / 30","1 / 30")
    tick(1,{LY=0.91}) has("30 / 30","30 / 30")
    tick(1,{LX=0.91}) has("1 / 30","1 / 30")
    tick(1,"up") has("30 / 30","30 / 30")
    assert(scans > 0 and (legacy or largest == 64))
    tick(28)
    recorded(30)
    reset()
    hand = 3
    tick(5) assert(targets[2] == 7 and targets[3] == 90+made and made == drops+1)
    ringing = true
    tick(1) assert(targets[3] == 7 and owner == 0 and made == drops)
    local before = scans
    tick(20) assert(scans == before)
    ringing, launch = false, true
    tick(4)
    failPaint, showHud = true, false
    tick(22) assert(owner == 0 and targets[3] == 7 and made == drops)
    failPaint, launch, showHud = false, true, true
    tick(4)
    missing = true
    tick(22) assert(owner == 0 and targets[3] == 7 and made == drops)
    missing, launch = false, true
    tick(5) tick(1, "back") tick(5) assert(made == drops)
    launch = true
    tick(5) front = false tick(1) assert(made == drops)
    front, launch = true, true
    tick(4) owner, targets[3] = 120, 555
    tick(1) assert(owner == 120 and targets[3] == 555 and made == drops)
    owner, targets[3], tile, generation = 0, 7, nil, 2
    tick(3) assert(tile == 47)
    recorded(30)
    v.resetHistoryFixture()
    local function logged(fragment, since)
        return string.find(table.concat(log, "|", (since or 0)+1),fragment,1,true) ~= nil
    end
    local function leave()
        tick(1, "back") tick(1)
        handsOff(6, "accept", "back to home")
        assert(owner == 0 and targets[3] == 7 and made == drops and #hudLabels == 0)
    end
    do
        local physical={0x308588E6,0x22A3B800,0x156F7119}
        for _,source in ipairs(physical) do
            action.back=source
            launch=true
            tick(6)
            assert(owner==tile)
            for _,h in ipairs(physical) do assert(blocked[h]==frame,"Back not reserved before press") end
            tick(1,"back")
            assert(owner==tile and made==drops and targets[3]==7 and not next(prompts))
            local r,w=reads,writes
            tick(20,"back",1/60)
            assert(owner==tile and reads==r+60 and writes==w+120 and targets[3]==7)
            tick(1)
            assert(owner==0 and made==drops)
            for _,h in ipairs(physical) do assert(blocked[h]==frame and debounce[h]==frame,"release leaked into home") end
            handsOff(2,"accept","desktop after Back")
        end
        action.back=physical[3]
        launch=true
        tick(6) tick(1,"back")
        launch=true
        tick(6)
        assert(owner==tile and made==drops+1,"queued re-open while Back was releasing")
        tick(1,"back")
        busy=true
        handsOff(2,"back","native menu opened during Back")
        busy=false
        assert(owner==0)
        launch=true
        tick(6) tick(1,"back")
        tick(15,"back")
        assert(owner==0 and made==drops,"stuck Back timeout")
        handsOff(3,"accept","after stuck Back")
        print("PASS three native Back actions, immediate desktop, release, rapid re-entry and interruption")
    end
    -- Replay a desktop clear while the original binding still reads 35.
    -- The same callback delivers another launch as the old claim expires.
    do
        local saved = hudFrames
        targets[3],alloc,stale,launch=35,32767,35,true
        tick(5)
        for i=1,16 do
            local previous = made
            owner,ownerLabel,clears,filling,launch = 0,nil,clears+1,true,true
            handsOff(2,"accept","pending desktop fill")
            assert(targets[3]==35 and made==drops and owner==0)
            fills,filling=fills+1,false
            tick(6)
            assert(made==previous+1 and owner==tile and made==drops+1 and targets[3]==32767)
            changes+=1
            tick(1)
            assert(made==previous+1 and hudFrames==saved,"focus-only generation should not restart")
        end
        assert(logged("reason=home rebuilt"))
        tick(1,"back") tick(1)
        assert(made==drops and owner==0 and targets[3]==35)
        targets[3],alloc,stale=7,nil,nil
        for i=1,12 do
            launch,extraTaps=true,2
            tick(5)
            assert(owner==tile and made==drops+1)
            tick(1,"back") tick(1)
            assert(owner==0 and made==drops and targets[3]==7)
        end
        -- An unsuccessful write, then two silently discarded submissions.
        local count,marker=attempts,#log
        launch,dismiss,rejected=true,2,1
        tick(20)
        assert(owner==tile and attempts-count==4 and logged("display bound",marker))
        busy=true
        handsOff(4,"back","GBW menu open")
        assert(not next(prompts) and owner==tile)
        busy=false
        tick(2)
        nativeHints(0)
        leave()
        local n=releases
        launch,filling=true,true
        handsOff(11,"accept","home timeout")
        filling=false
        handsOff(4,"accept","expired tap")
        assert(releases>n and owner==0 and drops==made)
        launch,noState=true,true
        handsOff(2,"back","state unavailable")
        noState=false
        tick(5)
        assert(owner==tile)
        leave()
        launch,filling=true,true
        handsOff(1,"accept","another app arriving")
        owner,ownerLabel,filling=501,"Other",false
        handsOff(3,"accept","new owner during launch")
        assert(owner==501)
        owner,ownerLabel=0,nil
        handsOff(6,"accept","cancelled tap")
        assert(owner==0)
        launch,refuse=true,true
        handsOff(2,"accept","transient claim failure")
        refuse=false
        tick(5) assert(owner==tile)
        leave()
        print("PASS 16 rebuilds with same-tick re-entry, 12 immediate Back and open, lost writes, native menu focus and cancellations")
    end
    -- A landed icon by itself never launches. Require a native Accept edge on the verified, enabled GBW row.
    do
        local originalState, originalRow = p.screen_state, p.selected_app
        local mode = "own"
        function p.screen_state()
            local s = originalState()
            if s then
                s.focused_app_kind = if mode=="stock" then "stock_app" else "vise_app"
                s.focused_app_id = if mode=="foreign" then tile+1 else tile
                s.focused_tile_id = if mode=="clone" then tile+1 else tile
                s.focused_slot = 15
            end
            return s
        end
        function p.selected_app()
            if mode=="nil" then return nil end
            if mode=="disabled" then return false,"not_found" end
            return {custom=mode~="other", id=if mode=="wrong" then tile+1 else tile,
                tile_id=tile, slot=if mode=="moved" then 14 else 15, locked=mode=="locked"}
        end
        for _,m in ipairs({"nil","disabled","other","wrong","moved","stock","locked","foreign","clone"}) do
            mode=m
            handsOff(2,"accept","unverified GBW focus "..m)
        end
        mode="own"
        missing=true
        handsOff(2,"accept","focused GBW without handset")
        missing,ringing=false,true
        handsOff(2,"accept","call overriding GBW desktop")
        ringing,busy=false,true
        handsOff(2,"accept","menu overriding GBW desktop")
        busy=false
        owner,ownerLabel=tile,"GBW Bird ID"
        handsOff(2,"accept","stale overlay without a session")
        owner,ownerLabel=0,nil
        local w=writes
        tick(4,"accept")
        assert(owner==0 and writes==w,"held Accept on entry or desktop writes")
        tick(2) tick(1,"accept")
        clears+=1
        fills+=1
        tick(2)
        assert(owner==0 and writes==w,"old edge crossed a desktop rebuild")
        tick(1,"accept")
        mode="moved"
        handsOff(2,"accept","selection moved before second poll")
        mode="own"
        for i=1,4 do
            local n,marker=made,#log
            tick(2) tick(1,"accept")
            assert(owner==0 and writes==w,"desktop consumed controls")
            if i%2==0 then launch=true end
            tick(6)
            assert(owner==tile and made==n+1 and made==drops+1,"missing or duplicate launch")
            assert(logged("launch recovered via focused Accept",marker)==(i%2==1),"queue must win")
            tick(1,"back") tick(2)
            assert(owner==0 and made==drops and targets[3]==7,"return to home")
            w=writes
        end
        p.screen_state,p.selected_app=originalState,originalRow
        print("PASS focused Accept re-entry, queue priority, stale token, locked, moved and cross-session focus")
    end
    -- Field sample from v4: the user saw both displays while the
    -- submitted 32767 never replaced 35 in the getter. No automatic HUD.
    local saved = hudFrames
    alloc, targets[3], stale, launch = 32767, 35, 35, true
    local quiet = add(roster[21][3][1],0,5,0)
    tick(12,"extra",1/60)
    tick(180,nil,1/60)
    assert(owner == tile and targets[3] == 32767 and hudFrames == saved)
    has("附近暂未听到鸟鸣","No calls yet")
    tick(1,"extra") noDiagnostics()
    toggle("overlay",true) assert(#hudLabels > 0)
    tick(1) tick(1,"back") tick(6)
    assert(targets[3] == 35 and owner == 0 and hudFrames > saved)
    toggle("overlay",false)
    alloc, targets[3], stale = nil,7,nil
    reset()
    -- Version 3 closed on the fourth frame for each of these taps.
    add(roster[62][3][1],3,0,4,"call")
    add(roster[64][3][1],4,0,8,"call")
    for i=1,4 do
        local marker, saved, prior = #log, hudFrames, scans
        stale, launch, extraTaps = 7, true, 1
        tick(1,"accept") tick(2,"back") tick(26)
        assert(owner == tile and scans > prior and hudFrames == saved)
        toggle("overlay",true)
        assert(hudFrames > saved)
        assert(logged("display submitted", marker) and not logged("display bound", marker))
        assert(logged("debug overlay=true",marker) and not logged("display closed", marker))
        assert(table.find(hudLabels, if chinese and draw.need_text then "夜鹭" else "Black-crowned Night Heron"))
        tick(1,"down") tick(1,"accept")
        assert(table.find(hudLabels,"GBW  /  64"))
        tick(1,"back") tick(1)
        if i%2 == 0 then
            stale = nil
            toggle("overlay",false) tick(2)
            assert(#hudLabels == 0 and logged("display bound",marker))
            has("2 / 2","2 / 2")
        end
        leave()
        toggle("overlay",false)
        stale = nil
    end
    -- Different positive buffer while the phone spins up, then a delayed
    -- acknowledgement at the live host's 60 Hz tick cadence.
    launch = true
    tick(3, "accept", 1/60)
    stale = 31
    tick(2, "back", 1/60)
    tick(25, nil, 1/60)
    assert(owner == tile and #hudLabels == 0)
    stale = nil
    tick(2, nil, 1/60)
    assert(owner == tile and #hudLabels == 0)
    leave()
    launch, missing = true, true
    tick(9)
    assert(owner == tile and #hudLabels == 0)
    missing = false
    tick(6) assert(owner == tile and #hudLabels == 0)
    leave()
    for _, id in ipairs({0, -1}) do
        launch, alloc = true, id
        local n = made
        tick(12)
        assert(owner == tile and #hudLabels == 0 and made == n)
        alloc = nil
        tick(10)
        assert(owner == tile and made == n+1 and #hudLabels == 0)
        leave()
    end
    local marker = #log
    launch, stale = true, "unavailable"
    tick(12)
    assert(#hudLabels == 0 and targets[3] == 7 and not logged("display submitted", marker))
    stale = nil
    tick(6)
    assert(logged("display bound", marker))
    stale = "unavailable"
    tick(9) assert(#hudLabels == 0)
    leave()
    stale = nil
    launch, failFrame = true, true
    tick(11) assert(#hudLabels == 0 and logged("temporary atlas failure"))
    failFrame = false
    tick(6) assert(owner == tile and #hudLabels == 0)
    leave()
    launch, alloc, badHud = true, 0, true
    tick(4) toggle("overlay",true) tick(3) assert(clips == 0 and logged("test clip cleanup"))
    badHud, badRect = false, true
    tick(16) assert(owner == 0 and #hudLabels == 0 and made == drops)
    badRect, alloc = false, nil
    launch = true
    tick(5)
    targets[3] = 556
    tick(1) assert(owner == 0 and targets[3] == 556 and made == drops)
    targets[3] = 7
    launch = true
    tick(6)
    inputError = true
    tick(1)
    assert(logged("phone unavailable stage=input") and logged("input fixture exception"))
    inputError = false
    assert(owner == 0 and targets[3] == 7 and drops == made)
    launch = true
    tick(10, "accept")
    tick(1, {native="accept",also="back",pad="B"})
    tick(1)
    assert(owner == 0, "held launch button blocked Back")
    -- The underlying phone home can stay resident after Back. Other
    -- interactions must own all their actions starting on the very next tick.
    handsOff(1,{native="accept",pad="B"},"first frame after Back",1/60)
    handsOff(10,{pad="B"},"held Back after close")
    local savedBlocks = suppressed
    tick(4, {pad="B"})
    assert(suppressed == savedBlocks, "return held the phone forever")
    tick(2)
    launch = true
    tick(6, {key="SHIFT",native="accept"})
    tick(1, {key="R",pad="A",native="back",also="accept"})
    tick(1)
    assert(owner == 0 and made == drops)
    handsOff(10, {native="accept",key="R",pad="X"}, "keyboard then world interaction")
    -- Simulate stock interactions reusing the same physical buttons. This
    -- checks GBW's calls, not the game's unobservable safe minigame.
    for name in pairs(action) do
        handsOff(4, name, "idle phone " .. name, 1/60)
    end
    launch, refuse = true, true
    handsOff(8,"accept","claim refused")
    assert(owner == 0 and made == drops)
    refuse = false
    for _,reason in ipairs({"lost","renamed","unavailable","call","put away","open home"}) do
        launch = true
        tick(8)
        local idle = writes
        tick(4)
        assert(writes == idle+4*48, "reserve all 24 phone mappings even between presses")
        for _,h in ipairs({0xFBD7B3E6,0xA4DB0458,0x6DB8C62F}) do
            assert(blocked[h]==frame,"desktop Reminders action leaked into the app")
        end
        tick(1, "up")
        assert(writes == idle+5*48 and blocked[action.up] == frame and blocked[action.accept] == frame,
            "a direction reopened the desktop confirm action")
        if reason == "lost" then owner,ownerLabel = 0,nil
        elseif reason == "renamed" then ownerLabel = "Other app"
        elseif reason == "unavailable" then noState = true
        elseif reason == "call" then ringing = true
        elseif reason == "put away" then missing = true
        else front = false end
        handsOff(1,{native="accept",pad="A",key="RETURN"},reason,1/60)
        handsOff(23,"back",reason)
        if reason == "renamed" then
            assert(owner == tile and ownerLabel == "Other app")
            owner,ownerLabel = 0,nil
        end
        assert(owner == 0 and made == drops and #hudLabels == 0,reason)
        missing,ringing,noState,front = false,false,false,true
    end
    launch, missing = true,true
    handsOff(6,"extra","no handset during launch")
    missing = false
    tick(5,"extra") assert(#hudLabels == 0,"held Y escaped settle")
    tick(2) leave()
    print("PASS all phone actions reserved only in app, 0 control writes after release, interruption and missing handset")
    if #resident>0 then
        for _,retire in ipairs(unload) do retire() end
        table.clear(resident)
        assert(tile == nil)
        tick(1) assert(tile == 47)
    end
    reset()
    handsOff(105,"accept","discard lead-in before empty-list prompt test")
    recorded(2)
    v.resetHistoryFixture()
    launch = true
    failPrompt = true
    tick(5)
    assert(not next(prompts) and not next(keys) and owner == tile and logged("native prompt unavailable"))
    failPrompt = false
    tick(20) nativeHints(0)
    table.clear(prompts) -- a lost native handle must be re-created without leaking its label
    tick(7) nativeHints(0)
    v.unload() v.unload()
    assert(not next(prompts) and not next(keys))
    assert(tile == nil and owner == 0 and drops == made and targets[3] == 7)
    print("PASS 83 models, 75 species, 103 simultaneous individuals capped at 30, no obsolete UI rows, native actions, silent owl, x4 opt-in overlay, recovery, interruption, handover", chinese, legacy, "peak sprites",peak, "surfaces released", drops)
end
if borrowed and not make_peer0 then cycle(false,false,{distant=true}) end
cycle(false, false)
cycle(true, false)
cycle(true, true)
if not make_peer0 then
    cycle(false,false,{fixed=true})
    cycle(true,true,{fixed=true})
    cycle(false,false,{locales=true})
    local saved={}
    for i=1,20 do saved[i]="28,"..i..",2,10\n" end
    cycle(false,false,{scroll=true,gbw_calls_v1={table.concat(saved)}})
    cycle(true,true,{scroll=true,gbw_calls_v1={table.concat(saved)}})
    cycle(true,false,{limits=true})
    cycle(false,false,{clear=true})
    cycle(true,true,{clear=true})
    cycle(false,false,{candidates=true})
    cycle(true,true,{candidates=true})
    cycle(false,false,{tracking=true})
    cycle(true,true,{tracking=true})
    local store={}
    cycle(false,false,store)
    cycle(true,true,store)
end
assert(not focusViolation, focusViolation)
print("PASS no native Focus reads or animal highlight changes, including unload")
