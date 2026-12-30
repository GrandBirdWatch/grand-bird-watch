"""Build the supplemental Bird ID font for VISE 0.9.5's script render target.
The game remains the source of all translated native labels. No strings from
the decoded archives are included. See FontSources.md for build instructions.
"""
from pathlib import Path
import argparse
import hashlib
import json
import re
import struct
import subprocess
import tempfile
import zlib
from fontTools.ttLib import TTFont
from PIL import ImageFont

HERE = Path(__file__).resolve().parent
FONTS = {
    'NotoSans-Medium.ttf': '7bbe267354704c6ad18bde24b1dbc756c8e4380ca1c3f3c25c45ec5c4471510b',
    'NotoSansCJKsc-Medium.otf': 'ca094f6b0001fb048ca39ddd797a0cdb0179e1e55c6561e111c49c3e6a61d7b7',
}
# VISE 0.9.5 core/src/kit_atlas.cpp, extra_codes and the ASCII range.
BASE = set(chr(n) for n in range(32,127)) | set('\u00a0£©°·éèàçöüäñ–—‘’“”•…€×←↑→↓')
INVISIBLE = set('\u200b\u200c\u200d\ufeff')
W,H,CW,CH,PER_ROW=2048,1024,42,48,48


def native_labels(args):
    audit=json.loads(args.labels.read_text('utf8'))
    keys=audit["roster_1_60"]+audit["roster_65_71"]+list(audit["prompts"].values())
    assert len(keys)==71 and len(audit["counts"])==13
    for tag,row in audit["counts"].items():
        archive=row["archive"]
        with tempfile.TemporaryDirectory(dir=args.out) as temp:
            src=args.game / f"data.rpf/data/lang/{archive}_final.rpf/global.zldbmt"
            subprocess.run([args.tool,"convert",src,"-o",temp],capture_output=True,check=True)
            table=json.loads(next(Path(temp).rglob("*.zldbmt.json")).read_text("utf8"))
        for key in keys:
            val=table[key]
            if not val or val in ('NULL','STRING'):
                raise ValueError((tag,key))
            if set(val) & INVISIBLE:
                print("zero-width marker", tag, key)
            yield val


def phrases(args):
    script=args.script.read_text("utf-8-sig")
    ui=script.split("local L = { codes=",1)[1].split("\n}}",1)[0]
    guide=script.split("L.birds = {",1)[1].split("local descriptions",1)[0]
    roster=re.findall(r'\{\s*"([^"]+)",\s*"[^"]+",\s*"\w+",\s*0x[\dA-F]{8},\s*"[\dA-F]{16}"',script)
    assert len(roster)==75
    manual=re.findall(r'"([^"\n]*)"',ui+guide)
    assert len(manual)>=1100 and '聽聲辨鳥' in manual
    yield from manual
    yield from roster
    yield from native_labels(args)


def font(path,size):
    assert hashlib.sha256(path.read_bytes()).hexdigest()==FONTS[path.name],path
    supported=TTFont(path).getBestCmap()
    return ImageFont.truetype(path,size,layout_engine=ImageFont.Layout.BASIC),supported


def png(alpha):
    def chunk(code,data):
        return struct.pack(">I",len(data))+code+data+struct.pack(">I",zlib.crc32(code+data))
    # Truecolour RGBA8, white glyphs with straight alpha for the title's tint.
    rows=bytearray()
    for row in range(H):
        px=bytearray([255])*(W*4)
        px[3::4]=alpha[row*W:(row+1)*W]
        rows+=b"\0"+px
    return (b"\x89PNG\r\n\x1a\n"+
            chunk(b"IHDR",struct.pack(">IIBBBBB",W,H,8,6,0,0,0))+
            chunk(b"IDAT",zlib.compress(rows,9))+chunk(b"IEND",b""))


def build(args):
    fonts=[font(args.fonts/name,size) for name,size in zip(FONTS,(36,32))]
    # Retain published glyphs when a label moves to native HUD rendering.
    # Dropping unused letters would shift later UVs and change the atlas key.
    script=args.script.read_text("utf-8-sig")
    embedded=re.search(r'^[ \t]*local chars = "([^"\n]+)"',script,re.M)
    required=set("".join(phrases(args)))-BASE-INVISIBLE
    chars=sorted(required.union(embedded[1] if embedded else ""))
    assert len(chars)<=PER_ROW*(H//CH),len(chars)
    alpha=bytearray(W*H)
    widths=[]
    count=0
    for i,c in enumerate(chars):
        wide=ord(c)>=0x2e80
        ft,cmap=fonts[int(wide)]
        assert ord(c) in cmap and 127<ord(c)<=65535,c
        glyph,(left,top)=ft.getmask2(c,mode='L',anchor='ls')
        w,h=glyph.size
        hangul=0xac00<=ord(c)<=0xd7a3
        x,y=left+2+int(hangul), top+(34 if wide else 36)
        assert min(x,y,CW-x-w,CH-y-h)>=1,(c,x,y,w,h)
        pixels=bytes(glyph)
        assert max(pixels)>0
        advance=int(ft.getlength(c))
        if wide:
            assert advance==(29 if hangul else 32)
        else:
            widths.append(advance)
        offset=((i//PER_ROW)*CH+y)*W+(i%PER_ROW)*CW+x
        for j in range(h):
            pos=offset+j*W
            alpha[pos:pos+w]=pixels[j*w:(j+1)*w]
        count+=1
    identity=hashlib.sha256(alpha+"".join(chars).encode()+bytes(widths)).hexdigest()[:8]
    name="gbw_glyphs_18_"+identity
    encoded=png(alpha)
    (args.out/f"{name}.png").write_bytes(encoded)
    lua=args.template.read_text("utf8")
    lua=lua.replace("@GLYPHS@","".join(chars)).replace("@ADVANCES@",",".join(map(str,widths))).replace("@ATLAS@",name)
    (args.out/"legacy.luau").write_text(lua,encoding="utf8",newline="\n")
    info=dict(name=name,count=count,latin_cyrillic=len(widths),width=W,height=H,size=len(encoded),
              sha256=hashlib.sha256(encoded).hexdigest())
    (args.out/"atlas.json").write_text(json.dumps(info,indent=2)+"\n",encoding="utf8",newline="\n")
    print(info)


def options():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--game",type=Path,required=True)
    p.add_argument("--tool",type=Path,required=True)
    p.add_argument("--script",type=Path,default=Path(__file__).resolve().parents[1] / "scripts/BirdID.luau")
    p.add_argument("--out",type=Path,default=HERE)
    p.add_argument("--fonts",type=Path,default=HERE)
    p.add_argument("--labels",type=Path,default=HERE/"key_counts.json")
    p.add_argument("--template",type=Path,default=HERE/"legacy.template.luau")
    return p.parse_args()


if __name__=="__main__":
    build(options())
