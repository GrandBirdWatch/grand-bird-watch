local g, L = {}, {lang=1}
local attempts, provider, failure = 0, 20, 1
local active, frames = false, 0
local expected, actual, positions = {}, {}, {}
local firstSprite, lastSprite, errors = math.huge, 0, 0
local ownerKey = ""
function g.generation() return provider end
function g.picture_load(path, name)
    assert(path=="KingfisherGrid/"..atlas..".png" and name==atlas)
    attempts += 1
    if failure==1 then return false, "busy" end
    if failure==2 then error("detached") end
    ownerKey="texture_"..provider
    return ownerKey
end
function g.game_atlas()
    return {key="game",hash=2000,width=Kit.width,height=Kit.height,fonts=Kit.fonts}
end
local v = {native={}, gameui=g}
function v.joaat(name) assert(name==atlas) return 22 end
function v.log(s)
    if string.find(s, "sprite call failed",1,true) then errors+=1 print(s) end
end
function v.native.call(hash, sig, key, texture, x,y,w,h,heading,r,g,b,a,u,v,s,t)
    if hash=="0x030EFF3E882056A7" then return frames end
    assert(hash=="0x9F47B86CD5A28148" and active)
    assert(x>0 and x<1 and y>0 and y<1 and w>0 and h>0)
    assert(r==11 and g==22 and b==33 and a==255)
    if key=="game" then
        assert(texture==2000)
    else
        assert(key==ownerKey and texture==22)
        assert((s-u)*2048==42 and (t-v)*1024==48)
        assert(u>=0 and v>=0 and s<=1 and t<=1)
        local i=(v*1024/48)*48+u*2048/42
        assert(i==math.floor(i))
        table.insert(actual,i)
    end
    firstSprite=math.min(firstSprite,x-w/2)
    lastSprite=math.max(lastSprite,x+w/2)
end
local n = 0
for _,code in utf8.codes(chars) do
    assert(not positions[code])
    positions[code] = n
    n+=1
end
local D=load(v,function(name) assert(name=="ui_kit_font") return Kit end)
assert(D.need_text==nil)
local modern={lang=13}
bind(modern,{image=D.image,need_text=function() end},g)
assert(not modern.prepareLegacy and not modern.legacyWords)
bind(L,D,g)
assert(L.prepareLegacy and L.legacyWords)
L.prepareLegacy()
assert(not L.legacy and attempts==0)
L.lang=13
L.prepareLegacy()
assert(not L.legacy and attempts==1)
failure=2
L.prepareLegacy()
assert(not L.legacy and attempts==2)
failure=0
L.prepareLegacy()
assert(L.legacy and attempts==3)
for i=1,13 do L.lang=i L.prepareLegacy() end
assert(L.legacy and attempts==3)
D.use("game")
local function begin()
    active=true
    frames+=1
    firstSprite,lastSprite=math.huge,0
    D.begin_frame(1/60)
    D.set_screen(690,1206)
    assert(D.backend()=="game" and D.font_source()=="game")
    table.clear(expected)
    table.clear(actual)
end
local function finish()
    active=false
    D.end_frame()
    assert(errors==0 and D.count() < 360)
    assert(#expected==#actual, "missing or duplicate supplemental glyph")
    for i,slot in ipairs(expected) do assert(slot==actual[i]) end
end
local function row(text,room,size,face,align)
    local x=if align=="center" then 309 elseif align=="right" then 565 else 42
    for _,code in utf8.codes(text) do
        if positions[code] then table.insert(expected,positions[code]) end
    end
    local w=L.legacyWords(text,x,343,size,face,{11,22,33},align,room)
    assert(w and w>=0 and w<=room+0.0001, "width drift: "..text.." "..w)
end
local peak=0
for i,phrase in ipairs(samples) do
    begin()
    row(phrase,310,36,"bold",nil)
    row(phrase,212,20,"plain","right")
    row(phrase,520,20,"bold","center")
    finish()
    peak=math.max(peak,D.count())
end
for i=1,3 do
    provider+=1
    failure=1
    L.prepareLegacy()
    assert(not L.legacy)
    failure=0
    L.prepareLegacy()
    assert(L.legacy)
    begin()
    row("76  美洲蛇鹈  И  청",297,24,"bold",nil)
    finish()
end
assert(attempts==9)
print("PASS VISE 0.9.5",#samples,"samples, three widths and alignments, max sprites per triple",peak,"provider and failure recovery, newer API bypass")
