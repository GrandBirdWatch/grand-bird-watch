"""Exercise the pinned .5 visibility logic, both grouping DLLs and the new guard in a private host."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import shutil
import subprocess
import tempfile

SOURCE = Path(__file__).resolve().parent
ROOT = next(p for p in SOURCE.parents if (p / "kingfisher/phone").is_dir() and (p/"build/birdid/v9").is_dir())
OLD = ROOT / "build/birdid/v9"
PAIR = ROOT / "build/birdid/v10/sections"
WORK = ROOT / "build/birdid/v17" if SOURCE == ROOT / "kingfisher/phone" else SOURCE / "verified"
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
    (temp / "menu17_fixture.inc").write_text(fixture[:fixture.index("int main(){")], encoding="utf8")
    controller = TREE / "bird-latest"
    check(sha(controller / "cache/Kingfisher.dll") == PINS["Kingfisher.dll"], "Controller version changed")
    original = fragment(controller / "kingfisher/runtime/DebugMenu.h",
                        "a62b5951b66f76517e75177606bbe57c15f4ce048ebc47825a8b79e2bf579f3d")
    methods = (between(original, "    bool on(Handle ", "    bool addPreview()") +
               between(original, "    bool visibility()", "    void detach("))
    (temp / "menu17_refresh.inc").write_text(methods, encoding="utf8")


def build():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--zig", default=ROOT.parent / "npc-insults-to-compliments/build/zig-0.14.1/ziglang/zig.exe")
    parser.add_argument("--include", type=Path, default=TREE / "bird-grid/official110/sdk/include")
    args = parser.parse_args()
    check(WORK.resolve() == WORK and OLD.resolve() == OLD and PAIR.resolve() == PAIR, "Invalid workspace")
    WORK.mkdir(parents=True,exist_ok=True)
    fixtures = {n: (PAIR if n == "GBWSections10.dll" else OLD)/n for n in PINS}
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
    sources = {s: sha(SOURCE / s) for s in ("KingfisherMenu17.cpp", "test_menu17.cpp", "build_menu17.py")}
    with tempfile.TemporaryDirectory(dir=WORK) as temp:
        test = Path(temp)
        headers(test)
        binary = test / "KingfisherMenu17.dll"
        host = test / "vise-menu.asi"
        flags = [args.zig, "c++", "-std=c++20", "-I", args.include, "-I", test, "-O2", "-fno-rtti", "-Wall", "-Wextra", "-Werror"]
        subprocess.run([*flags, "-fno-exceptions", "-I", abi.parent, "-shared", SOURCE / "KingfisherMenu17.cpp",
                        "-Wl,--gc-sections", "-s", "-o", binary], check=True)
        exe = test / "test_menu17.exe"
        subprocess.run([*flags, "-isystem", OLD, "-isystem", refs, SOURCE / "test_menu17.cpp", "-o", exe], check=True)
        exe.rename(host)
        for name, path in fixtures.items():
            if name.endswith(".dll"):
                shutil.copyfile(path, test / name)
                check(sha(test / name) == PINS[name], "Private copy changed")
        env = dict(os.environ, LOCALAPPDATA=temp, APPDATA=temp)
        result = subprocess.run([host], cwd=test, env=env, stdout=subprocess.PIPE,
                                stderr=subprocess.STDOUT, encoding="utf8", errors="replace", timeout=30)
        print(result.stdout)
        check(result.returncode == 0 and "PASS KingfisherMenu17" in result.stdout, f"Host exited {result.returncode}")
        check(all(sha(SOURCE / name) == pin for name, pin in sources.items()), "Source changed during tests")
        proof = {**sources, **PINS, "binary": sha(binary), "fixture": sha(host), "sdk": sha(sdk),
                 "abi": sha(abi), "result": result.stdout.strip(), "registry_commit": tree["sha"]}
        for name in ("KingfisherMenu17.dll", "KingfisherMenu17.asi"):
            copy = test / ("verified-" + name)
            shutil.copyfile(binary, copy)
            check(sha(copy) == proof["binary"], "Artifact mismatch")
            os.replace(copy, WORK / name)
        record = test / "tested.json"
        record.write_text(json.dumps(proof, indent=2, sort_keys=True), encoding="utf8")
        os.replace(record, WORK / record.name)
        print("KingfisherMenu17", proof["binary"])


if __name__ == "__main__":
    build()
