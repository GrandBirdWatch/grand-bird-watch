"""Verify the localized .5 menu against both grouping DLLs and the VISE 1.1 registry."""
import argparse
import hashlib
import json
import os
import re
from pathlib import Path
import struct
import shutil
import subprocess
import tempfile

SOURCE = Path(__file__).resolve().parent
ROOT = next(p for p in SOURCE.parents if (p / "kingfisher/phone").is_dir() and (p/"build/birdid/v9").is_dir())
OLD = ROOT / "build/birdid/v9"
PAIR = ROOT / "build/birdid/v10/sections"
WORK = ROOT / "build/birdid/v18/menu" if SOURCE == ROOT / "kingfisher/phone" else SOURCE / "verified"
RUNTIME = SOURCE.parent / ("runtime" if SOURCE == ROOT / "kingfisher/phone" else "standard/runtime")
PINS = {"GBWSections9.dll": "bcc52a590c7b31cf7635b54fc3c724db1f4584199834da1063f490d70b103775",
        "GBWSections10.dll": "1f6a800b140f245914639108e371e59a6f054c9135d94bdfce7ca7e0f57e4a56",
        "Kingfisher.dll": "0f513f794e22a1b554ebde9ff5a468e093f58213294af4341c7a2aa7b6360707",
        "GBWPhone8.dll": "160a353913ac3f12162affe00b4c5b47a28aed7fd9db71bbebd9c4194f64c597",
        "plugin_menu_registry.hpp": "e8c6cd15590faee7292376e15cd74025a111dce497fa431cc975da0383c72b5a"}
TREE = ROOT.parent / "build/tequila-native-port"


def sha(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def check(ok, msg):
    if not ok:
        raise RuntimeError(msg)


def fragment(path, pin):
    check(sha(path) == pin, "Source mismatch " + str(path))
    return path.read_text("utf8")


def between(source, first, last):
    i = source.index(first)
    return source[i:source.index(last, i)]


def headers(temp):
    # Keep old releases byte-identical and reuse their exact visibility policy.
    # Do not compile any original plugin entry points into the companion.
    original = ROOT / "kingfisher/phone"
    s = fragment(original / "GBWSections10.cpp", "54590857def10eaa19907bfec049fcd7d4f4635a040bef53e195ecb43a0a983c")
    types = (between(s, "struct BirdPanel {", "std::atomic<unsigned> pending") +
             between(s, "struct Controller {", "    void detach(") + "};\n" +
             between(s, "struct Access {", "} birds,phone,legacy;") + "};\n")
    # Image::get needs a static address in its own DLL for GetModuleHandleExW.
    (temp / "menu17_pins.inc").write_text(types.replace("(&controller)", "(&id)"), encoding="utf8")
    fixture = fragment(original / "test_sections10.cpp", "3e9ed3cdc8c9c99a78507b51c825b8d9c95cb5cc921afb66598f036f4f1554ea")
    fixture=fixture[:fixture.index("int main(){")]
    # Use the original five handlers and original slider choices for the
    # native-language pass. All calls still route through the VISE registry.
    rows = """if(length) {
            const auto* words=i==1?gbwmenu::species:i==19?gbwmenu::clips:i==40?gbwmenu::views:
                              i==41?gbwmenu::modes:i==50?gbwmenu::zooms:nullptr;
            const unsigned address=i==1?0xda60:i==19?0xdfb0:i==40?0xdac0:i==41?0xdae0:i==50?0xdba0:0;
            for(unsigned w=0;w<length;++w) options[w]=words?words[w][12]:"version";
            const auto fn=words?reinterpret_cast<vise_menu_int_fn>(reinterpret_cast<uintptr_t>(bird.handle)+address):change;
            assert(api->register_list(key,text,"",options,length,0,fn,nullptr,&h)==VISE_OK);
        }"""
    fixture=fixture.replace('if(length) assert(api->register_list(key,text,"",options,length,0,change,nullptr,&h)==VISE_OK);',rows)
    (temp / "menu17_fixture.inc").write_text(fixture, encoding="utf8")
    controller = TREE / "bird-latest"
    check(sha(controller / "cache/Kingfisher.dll") == PINS["Kingfisher.dll"], "Controller version changed")
    original = fragment(controller / "kingfisher/runtime/DebugMenu.h",
                        "a62b5951b66f76517e75177606bbe57c15f4ce048ebc47825a8b79e2bf579f3d")
    methods = (between(original, "    bool on(Handle ", "    bool addPreview()") +
               between(original, "    bool visibility()", "    void detach("))
    (temp / "menu17_refresh.inc").write_text(methods, encoding="utf8")
    phone = ROOT / "kingfisher/phone"
    guard = fragment(phone / "KingfisherMenu17.cpp", "29330ab7541aa5d7205edd43ed0dd8d4bc5b70c243fc03c8f048c3d32dc7a566")
    pins = between(guard,"using Menu=", "double idle{}").replace("gbw:menu_after_fibers_17","gbw:menu_locale_18")
    (temp / "locale18_pins.inc").write_text(pins,encoding="utf8")
    regression = fragment(phone / "test_menu17.cpp", "d4592471171da2f548cf6728a62585a79e83fd07b11db2ac466d45fef05d02e8")
    (temp / "locale18_guard.inc").write_text(between(regression,"#include <atomic>", "static void layoutTest("),encoding="utf8")
    image = (OLD / "Kingfisher.dll").read_bytes()
    linker = fragment(OLD / "make.map", "cffd29f1b9bb1997553d041363ac7d0e6e9b3300922f50fe1580fa764260aa0f")
    # First 16 bytes of each of our own controller's five list callbacks.
    def address(symbol):
        match = re.search(re.escape(symbol) + r"\s+000000018([0-9a-fA-F]{7})\s+Kingfisher.obj",linker)
        check(match, "Missing .5 list entry point " + symbol)
        return int(match[1],16)
    coff = struct.unpack_from("<I",image,0x3c)[0]
    text = coff + 24 + struct.unpack_from("<H",image,coff+20)[0]
    check(image[text:text+5] == b".text","Expected code section")
    size,va,_,raw = struct.unpack_from("<4I",image,text+8)
    lists = []
    for row,callback,storage,words in (
            (1,"selectSpeciesEPvi","selectedSpeciesE","species"),
            (19,"previewMenuL6chooseEPvi","previewMenuL5groupE.0","clips"),
            (40,"previewMenuL6orientEPvi","previewMenuL5angleE.0","views"),
            (41,"previewMenuL7setModeEPvi","previewMenuL4holdE","modes"),
            (50,"zoomChangedEPvi","shoreL7mapViewE.0","zooms")):
        entry = address(callback)
        check(va <= entry <= va+size-16, "Missing .5 code")
        start = raw+entry-va
        sig = ",".join(map(str,image[start:start+16]))
        lists.append(f"    {{{row},0x{entry:X},0x{address(storage):X},gbwmenu::{words},std::size(gbwmenu::{words}),{{{sig}}}}},")
    (temp / "locale18_lists.inc").write_text("\n".join(lists),encoding="ascii")
    # Preserve the original .5 descriptions in simplified Chinese and on detach.
    hints = [""]*61
    actions = re.findall(r'\{[0-3],(?:".*?"|previewMenu::\w+\[\d+\]),"([^"]+)"',original)
    check(len(actions)==17, "Action descriptions changed")
    hints[2:19] = actions
    old_phone = (phone/"GBWPhone8.cpp").read_text(encoding="utf8")
    for row, label in ((1,"选择鸟种"), (19,"选择动作"), (20,"动作编号"), (37,"播放所选动作一次"), (38,"清除所有测试鸟"),
                       (40,"观察角度"),(41,"预览方式"),(42,"查找最新一只（500 米）"),(43,"查找最近一只（500 米）"),
                       (49,"地图显示栖息地"),(50,"地图范围"),(51,"下一批地图标记"),(52,"只看高处栖枝"),
                       (55,"写入观测日志"),(56,"只重载观鸟模组"),(57,"听声搜索半径（米）"),(58,"附近候选"),(59,"额外显示")):
        hints[row] = (old_phone if row>=57 else original).split('"'+label+'","',1)[1].split('"',1)[0]
    hints[21:37] = [hints[20]]*16
    (temp / "locale18_original.inc").write_text(json.dumps(hints,ensure_ascii=False)[1:-1],encoding="utf8")


def build():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--zig", default=ROOT.parent / "npc-insults-to-compliments/build/zig-0.14.1/ziglang/zig.exe")
    parser.add_argument("--include", type=Path, default=TREE / "bird-grid/official110/sdk/include")
    args = parser.parse_args()
    check(WORK.resolve() == WORK and OLD.resolve() == OLD and PAIR.resolve() == PAIR, "Invalid workspace")
    WORK.mkdir(parents=True,exist_ok=True)
    fixtures = {n: (PAIR if n == "GBWSections10.dll" else OLD)/n for n in PINS}
    fixtures["KingfisherMenu17.dll"]=ROOT/"build/birdid/v17/KingfisherMenu17.dll"
    PINS["KingfisherMenu17.dll"]="d28f5d25c77fbe53604f4f1661e825d656d3688f4d1efe817c213aa9daa0ef1f"
    for name, path in fixtures.items():
        check(sha(path) == PINS[name], "Fixture mismatch " + name)
    sdk = args.include / "vise.h"
    check(sha(sdk) == "2e55ba883d8ea95cc8ccb2de00bceea0db4dbb37f5f3de62c0422af3af6d4cb7", "Expected VISE 1.1.0")
    abi = OLD.parent / "v8/menu_abi.inc"
    check(sha(abi) == "6ac69ad70173cc6d17e0c3782ac0145e79b88d6e9dc7a55c8e6eb892ab624823", "Menu ABI changed")
    refs = OLD / "menu-ref"
    tree = json.loads((TREE / "bird/tree110.json").read_bytes())
    index = {e["path"]: e["sha"] for e in tree["tree"]}
    check(index["core/src/offline_core.cpp"] == "6722d5f6c9d8d9d9def9bb7463d735cbd37aa003", "Dispatch order not verified")
    for header in refs.glob("*.hpp"):
        b = header.read_bytes()
        git_id = hashlib.sha1(b"blob " + str(len(b)).encode() + b"\0" + b).hexdigest()
        check(git_id == index["plugins/vise-menu/src/" + header.name], "Bad registry dependency " + header.name)
    inputs = {s: SOURCE/s for s in ("GBWLocale18.cpp", "test_locale18.cpp", "build_locale18.py","Language18.h","MenuText18.h")}
    inputs["../runtime/StandardText.h"]=RUNTIME/"StandardText.h"
    for name in ("Language18.h","MenuText18.h"):
        check(sha(SOURCE/name)==sha(RUNTIME.parent/"phone"/name),"Shared menu text mismatch")
    sources = {name:sha(path) for name,path in inputs.items()}
    with tempfile.TemporaryDirectory(dir=WORK) as temp:
        test = Path(temp)
        headers(test)
        binary = test / "GBWLocale18.dll"
        host = test / "vise-menu.asi"
        flags = [args.zig, "c++", "-std=c++20", "-I", args.include, "-I", test, "-I", RUNTIME, "-O2", "-fno-rtti", "-Wall", "-Wextra", "-Werror"]
        subprocess.run([*flags, "-fno-exceptions", "-I", abi.parent, "-shared", SOURCE / "GBWLocale18.cpp",
                        "-Wl,--gc-sections", "-s", "-o", binary], check=True)
        exe = test / "test_locale18.exe"
        subprocess.run([*flags, "-isystem", OLD, "-isystem", refs, SOURCE / "test_locale18.cpp", "-o", exe], check=True)
        exe.rename(host)
        for name, path in fixtures.items():
            if name.endswith(".dll"):
                shutil.copyfile(path, test / name)
                check(sha(test / name) == PINS[name], "Private copy changed")
        env = dict(os.environ, LOCALAPPDATA=temp, APPDATA=temp)
        result = subprocess.run([host], cwd=test, env=env, stdout=subprocess.PIPE,
                                stderr=subprocess.STDOUT, encoding="utf8", errors="replace", timeout=30)
        print(result.stdout)
        check(result.returncode == 0 and "PASS GBWLocale18" in result.stdout, f"Host exited {result.returncode}")
        check(all(sha(inputs[name]) == pin for name, pin in sources.items()), "Source changed during tests")
        proof = {**sources, **PINS, "binary": sha(binary), "fixture": sha(host), "sdk": sha(sdk),
                 "abi": sha(abi), "result": result.stdout.strip(), "registry_commit": tree["sha"]}
        for name in ("GBWLocale18.dll", "GBWLocale18.asi"):
            copy = test / ("verified-" + name)
            shutil.copyfile(binary, copy)
            check(sha(copy) == proof["binary"], "Artifact mismatch")
            os.replace(copy, WORK / name)
        record = test / "tested.json"
        record.write_text(json.dumps(proof, indent=2, sort_keys=True), encoding="utf8")
        os.replace(record, WORK / record.name)
        print("GBWLocale18", proof["binary"])


if __name__ == "__main__":
    build()
