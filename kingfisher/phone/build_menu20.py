"""Build GBW's VISE 1.1 native menu and exercise it with the actual resident plugins."""
from pathlib import Path
import argparse
import hashlib
import json
import os
import re
import runpy
import shutil
import struct
import subprocess
import tempfile

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]
LAB = ROOT / "build/birdid"
OUT = LAB / "v20/menu"
RUNTIME = HERE.parent / "runtime"
TREE = ROOT.parent / "build/tequila-native-port"
BASE = LAB / "v9"
MENU = LAB / "v18/menu"


def sha(p):
    return hashlib.sha256(p.read_bytes()).hexdigest()


def require(ok, message):
    if not ok:
        raise ValueError(message)


def compatibility(dest, prev):
    # Reuse the definitions, read-only generation checks, menu lease and fixture
    # pinned by the previous release. No second entry point or input handler.
    prev["headers"](dest)
    src = prev["fragment"](HERE / "GBWLocale18.cpp",
        "7f4781503611931898c519f0b89312837c5eaf0858df78191ec8ef76924000b0")
    take = prev["between"]
    base = dest / "locale18_pins.inc"
    s = base.read_text("utf8")
    require(s.count("gbw:menu_locale_18")==1, "old event topic")
    (dest/"menu20_pins.inc").write_text(s.replace("gbw:menu_locale_18","gbw:menu_pages_20"),encoding="utf8")
    # The status readers have already been verified against these exact .5
    # snapshots. Send every locale through them so that localized info rows
    # never show the controller's unfiltered text during a font change.
    info = take(src,"const char* resultText(", "void releaseLog(")
    old_set = 'auto set=[&](unsigned n,const char* text){if(visible(page,n,s)) m->set_info_text(s.row(n),text);};'
    for old,new in (
        ('    if(l==12&&(page==Page::Phone||page==Page::Service||page==Page::Clips)) return;', ''),
        (old_set, 'auto set=[&](unsigned n,const char* text){writeInfo(m,n,text,l);};'),
        ('if(kind&&l!=12) set(54,t::periods[kind-1][l]);',''),
        ('if(page==Page::Service) {','if(page==Page::Service) {\n        if(kind) set(54,t::periods[kind-1][l]);'),
        ('        if(l==12) return;', ''),
        ('if(l!=12&&read(script,','if(read(script,'),
        ('return text; // Preserve unexpected diagnostics without claiming success.', 'return t::unavailable[l];'),
    ):
        require(info.count(old)==1,old)
        info=info.replace(old,new)
    (dest/"menu20_status.inc").write_text(take(src,"void VISE_CALL receive(", "const char* resultText(")+info,encoding="utf8")
    # Linker map and code prefixes come from *our own* pinned controller.
    # No game addresses. Maintenance and phone entries keep their VISE handles.
    linker = prev["fragment"](BASE/"make.map", "cffd29f1b9bb1997553d041363ac7d0e6e9b3300922f50fe1580fa764260aa0f")
    image = (BASE/"Kingfisher.dll").read_bytes()
    coff = struct.unpack_from("<I",image,0x3c)[0]
    section = coff+24+struct.unpack_from("<H",image,coff+20)[0]
    size,va,_,raw = struct.unpack_from("<4I",image,section+8)
    def address(s):
        hits=re.findall(re.escape(s)+r"\s+000000018([0-9a-fA-F]{7})\s+Kingfisher.obj",linker)
        require(len(hits)==1,s)
        return int(hits[0],16)
    def code(s):
        offset=address(s)
        require(va<=offset<=va+size-16,s)
        prefix=",".join(map(str,image[raw+offset-va:raw+offset-va+16]))
        return f"0x{offset:X},{{{prefix}}}"
    actions={2:1,3:64,4:16,8:8,9:256,10:1048576,11:8192,12:2097152,13:4194304,
             14:33554432,15:8388608,16:262144,17:524288,18:67108864,38:16384,42:65536,43:32}
    callbacks={n:f"menuL7requestILNS_7CommandE{value}EEEvPv" for n,value in actions.items()}
    callbacks.update({5+i:f"previewMenuL9fishStageILj{i}EEEvPv" for i in range(3)})
    callbacks.update({1:"selectSpeciesEPvi",19:"previewMenuL6chooseEPvi",20:"previewMenuL6numberEPvi",
                      37:"previewMenuL4playEPv",40:"previewMenuL6orientEPvi",41:"previewMenuL7setModeEPvi",
                      49:"shoreL10mapChangedEPvi",50:"shoreL11zoomChangedEPvi",51:"shoreL4nextEPv",
                      52:"shoreL13heightChangedEPvi"})
    entries=["{%d,%s},"%(n,code(symbol)) for n,symbol in sorted(callbacks.items())]
    (dest/"menu20_inputs.inc").write_text("\n".join(entries), encoding="ascii")
    for name,value in {"selectedSpeciesE":0x550314,"groupE.0":0x5503dc,"variantE":0x550390,
                       "angleE.0":0x5503d8,"holdE":0x5503d4,"mapModeE.0":0x550310,
                       "mapViewE.0":0x550380,"elevatedE.0":0x550388,"commandsE":0x55036c}.items():
        require(address(name)==value,name)
    fixture=prev["fragment"](HERE/"test_locale18.cpp",
        "222f640a8e0a388e478720c4f8993cfe2ff83ab7f9c0848829c709900a3e5514")
    host=take(fixture,"constexpr auto topic=", "static void frame(")
    (dest/"menu20_hosts.inc").write_text(
        "namespace previous {\n"+host+"}\nnamespace candidate {\n"+
        host.replace("GBWLocale18","KingfisherMenu20").replace("gbw:menu_locale_18","gbw:menu_pages_20")+
        "}\n", encoding="utf8")


def build():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--zig",default=ROOT.parent/"npc-insults-to-compliments/build/zig-0.14.1/ziglang/zig.exe")
    parser.add_argument("--include",type=Path,default=TREE/"bird-grid/official110/sdk/include")
    args=parser.parse_args()
    require(OUT.resolve()==OUT and BASE.resolve()==BASE,"Only use the GBW workspace")
    OUT.mkdir(exist_ok=True,parents=True)
    require(sha(HERE/"build_locale18.py")=="061151da2f4913731d6d2413e4b8ff238c6f1e23770d78c59a79327ecce687db","Fixture tool changed")
    prev=runpy.run_path(str(HERE/"build_locale18.py"))
    prior=json.loads((MENU/"tested.json").read_bytes())
    sdk=args.include/"vise.h"
    abi=LAB/"v8/menu_abi.inc"
    require(sha(sdk)==prior["sdk"] and sha(abi)==prior["abi"],"Native ABI changed")
    inputs={s:HERE/s for s in ("KingfisherMenu20.cpp","test_menu20.cpp","build_menu20.py",
                              "MenuText20.h","GlyphCompat20.h","Language18.h","MenuText18.h",
                              "../runtime/StandardText.h","GBWLocale18.cpp","build_locale18.py","test_locale18.cpp")}
    inputs.update({p.name:p for p in HERE.glob("Glyph*20*.inc")})
    deps={**prev["PINS"],"KingfisherMenu17.dll":prior["KingfisherMenu17.dll"],
          "GBWLocale18.dll":"a5cbe081475fc5b70a2dee7e4dda70fde2591f77ce21f2cfda639b9e1b3ec4f0"}
    folders={"KingfisherMenu17.dll":LAB/"v17","GBWLocale18.dll":MENU,"GBWSections10.dll":LAB/"v10/sections"}
    for n,pin in deps.items():
        require(sha(folders.get(n,BASE)/n)==pin,n)
    refs=BASE/"menu-ref"
    tree=json.loads((TREE/"bird/tree110.json").read_bytes())
    index={e["path"]:e["sha"] for e in tree["tree"]}
    for p in refs.glob("*.hpp"):
        data=p.read_bytes()
        require(hashlib.sha1(b"blob "+str(len(data)).encode()+b"\0"+data).hexdigest()==
                index["plugins/vise-menu/src/"+p.name],p.name)
    sources={k:sha(v) for k,v in inputs.items()}
    with tempfile.TemporaryDirectory(dir=OUT) as folder:
        dest=Path(folder)
        compatibility(dest,prev)
        flags=[args.zig,"c++","-std=c++20","-I",args.include,"-I",dest,"-I",RUNTIME,"-O2",
               "-fno-rtti","-Wall","-Wextra","-Werror"]
        binary=dest/"KingfisherMenu20.dll"
        subprocess.run([*flags,"-fno-exceptions","-I",abi.parent,"-shared",HERE/"KingfisherMenu20.cpp",
                        "-Wl,--gc-sections","-s","-o",binary],check=True)
        exe=dest/"test.exe"
        subprocess.run([*flags,"-isystem",BASE,"-isystem",refs,HERE/"test_menu20.cpp","-o",exe],check=True)
        host=exe.with_name("vise-menu.asi")
        exe.rename(host)
        for n,pin in deps.items():
            if n.endswith(".dll"):
                shutil.copyfile(folders.get(n,BASE)/n,dest/n)
                require(sha(dest/n)==pin,n)
        result=subprocess.run([host],cwd=dest,env=dict(os.environ,LOCALAPPDATA=folder,APPDATA=folder),
                              stdout=subprocess.PIPE,stderr=subprocess.STDOUT,encoding="utf8",errors="replace",timeout=45)
        print(result.stdout)
        require(result.returncode==0 and all(f"PASS Menu20 layout {i}" in result.stdout for i in (9,10)),
                f"Menu tests failed {result.returncode}")
        require(all(sha(inputs[k])==v for k,v in sources.items()),"Inputs changed while testing")
        proof=dict(sources=sources,peers=deps,binary=sha(binary),host=sha(host),sdk=sha(sdk),abi=sha(abi),
                   registry=tree["sha"],result=result.stdout.strip())
        for suffix in (".dll",".asi"):
            copy=dest/("tested"+suffix)
            shutil.copyfile(binary,copy)
            require(sha(copy)==proof["binary"],"Plugin mismatch")
            os.replace(copy,OUT/("KingfisherMenu20"+suffix))
        (dest/"tested.json").write_text(json.dumps(proof,ensure_ascii=False,indent=2),encoding="utf8")
        os.replace(dest/"tested.json",OUT/"tested.json")
        print("KingfisherMenu20",proof["binary"])


if __name__=="__main__":
    build()
