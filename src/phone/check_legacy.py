"""Offline VISE 0.9.5 sprite and missing-glyph regression for Bird ID."""
import argparse
import hashlib
import json
from pathlib import Path
import re
import runpy
import subprocess
import tempfile
from PIL import Image

here=Path(__file__).resolve().parent
builder=runpy.run_path(str(here/"make_legacy.py"))
parser=argparse.ArgumentParser()
parser.add_argument("--game",type=Path,required=True)
parser.add_argument("--tool",type=Path,required=True)
parser.add_argument("--script",type=Path,default=Path(__file__).resolve().parents[1] / "scripts/BirdID.luau")
parser.add_argument("--luau",type=Path,default=Path("build/legacy-gta6mod/build/kf095/test-grid/luau.exe"))
parser.add_argument("--lib",type=Path,default=Path("build/deps/VISE-0.9.5/scripts/lib"))
parser.add_argument("--labels",type=Path,default=here/"key_counts.json")
parser.add_argument("--out",type=Path,default=here)
parser.add_argument("--embedded",action="store_true")
args=parser.parse_args()
meta=json.loads((args.out/"atlas.json").read_text('utf8'))
path=args.out/(meta["name"]+".png")
assert hashlib.sha256(path.read_bytes()).hexdigest()==meta["sha256"]
legacy=(args.out/"legacy.luau").read_text("utf8")
source=args.script.read_text("utf-8-sig")
if args.embedded:
    assert legacy.strip() in source,"Check the precise embedded script"
    published=here.parents[1]/'assets/fonts'/path.name
    assert published.read_bytes()==path.read_bytes(),"Generated PNG differs from the shipped atlas"
    print("PASS embedded script and published PNG",meta["sha256"])
alpha=Image.open(path)
assert alpha.size==(2048,1024) and alpha.mode=="RGBA"
assert all(c==(255,255) for c in alpha.getextrema()[:3])
alpha=alpha.getchannel("A")
chars=legacy.split('local chars = "',1)[1].split('"',1)[0]
assert len(set(chars))==len(chars)==meta["count"]
for i,code in enumerate(chars):
    x,y=(i%48)*42,(i//48)*48
    box=alpha.crop((x,y,x+42,y+48)).getbbox()
    assert box and box[0]>=1 and box[1]>=1 and box[2]<=41 and box[3]<=47,(i,code,box)
print("PASS PNG slots",len(chars),"RGBA with transparent borders")
samples=list(builder["phrases"](args))
required=set("".join(samples))-builder["BASE"]-builder["INVISIBLE"]
assert not required-set(chars),required-set(chars)
print("PASS sampled",len(samples),"strings,",len(required),"additional characters")
words=re.search(r"local function words\(.*?\nend",source,re.S)[0]
j=lambda o:json.dumps(o,ensure_ascii=False)
font=(args.lib/"ui_kit_font.luau").read_text("utf8")
draw=(args.lib/"ui_kit_draw.luau").read_text("utf8")
program="""
local atlas, chars = %s, %s
local samples = {%s}
local Kit = (function()
%s
end)()
local function load(vise, require)
%s
end
local function bind(L, Draw, g)
%s
%s
end
"""%(j(meta["name"]),j(chars),",".join(map(j,samples)),font,draw,words,legacy)
program+=(here/"check_legacy.luau").read_text("utf8")
with tempfile.TemporaryDirectory(dir=args.out) as td:
    script=Path(td)/"legacy_check.luau"
    script.write_text(program,encoding="utf8",newline="\n")
    subprocess.run([args.luau,script],check=True)
