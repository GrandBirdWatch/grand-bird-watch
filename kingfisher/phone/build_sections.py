"""Build and run GBWSections9 in a private Windows host using pinned GBW images."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import shutil
import subprocess
import tempfile

SOURCE = Path(__file__).resolve().parent
ROOT = SOURCE.parents[1]
WORK = ROOT / "build/birdid/v9"
PINS = {"Kingfisher.dll": "0f513f794e22a1b554ebde9ff5a468e093f58213294af4341c7a2aa7b6360707",
        "GBWPhone8.dll": "160a353913ac3f12162affe00b4c5b47a28aed7fd9db71bbebd9c4194f64c597",
        "plugin_menu_registry.hpp": "e8c6cd15590faee7292376e15cd74025a111dce497fa431cc975da0383c72b5a"}


def sha(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def check(ok, msg):
    if not ok:
        raise RuntimeError(msg)


def build():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--zig", default=ROOT.parent / "npc-insults-to-compliments/build/zig-0.14.1/ziglang/zig.exe")
    parser.add_argument("--include", type=Path, default=ROOT.parent / "build/tequila-native-port/bird-grid/official110/sdk/include")
    args = parser.parse_args()
    check(WORK.resolve() == WORK and WORK.is_dir(), "Invalid test workspace")
    for name, pin in PINS.items():
        check(sha(WORK / name) == pin, "Fixture mismatch " + name)
    check(sha(args.include / "vise.h") == "2e55ba883d8ea95cc8ccb2de00bceea0db4dbb37f5f3de62c0422af3af6d4cb7",
          "Expected VISE 1.1.0 SDK")
    abi = WORK.parent / "v8/menu_abi.inc"
    check(sha(abi) == "6ac69ad70173cc6d17e0c3782ac0145e79b88d6e9dc7a55c8e6eb892ab624823", "Menu ABI changed")
    refs = WORK / "menu-ref"
    tree = json.loads((ROOT.parent / "build/tequila-native-port/bird/tree110.json").read_bytes())
    index = {e["path"]: e["sha"] for e in tree["tree"]}
    for header in refs.glob("*.hpp"):
        b = header.read_bytes()
        git_id = hashlib.sha1(b"blob " + str(len(b)).encode() + b"\0" + b).hexdigest()
        check(git_id == index["plugins/vise-menu/src/" + header.name], "Bad registry dependency " + header.name)
    sources = {s: sha(SOURCE / s) for s in ("GBWSections9.cpp", "test_sections.cpp", "build_sections.py")}
    with tempfile.TemporaryDirectory(dir=WORK) as temp:
        test = Path(temp)
        binary = test / "GBWSections9.dll"
        host = test / "vise-menu.asi"
        flags = [args.zig, "c++", "-std=c++20", "-I", args.include, "-O2", "-fno-rtti", "-Wall", "-Wextra", "-Werror"]
        subprocess.run([*flags, "-fno-exceptions", "-I", abi.parent, "-shared", SOURCE / "GBWSections9.cpp",
                        "-Wl,--gc-sections", "-s", "-o", binary], check=True)
        exe = test / "test_sections.exe"
        subprocess.run([*flags, "-isystem", WORK, "-isystem", refs, SOURCE / "test_sections.cpp", "-o", exe], check=True)
        exe.rename(host)
        for name in ("Kingfisher.dll", "GBWPhone8.dll"):
            shutil.copyfile(WORK / name, test / name)
            check(sha(test / name) == PINS[name], "Private copy changed")
        env = dict(os.environ, LOCALAPPDATA=temp, APPDATA=temp)
        result = subprocess.run([host], cwd=test, env=env, stdout=subprocess.PIPE,
                                stderr=subprocess.STDOUT, encoding="utf8", errors="replace", timeout=30)
        print(result.stdout)
        check(result.returncode == 0 and "PASS GBWSections9" in result.stdout, f"Host exited {result.returncode}")
        check(all(sha(SOURCE / name) == pin for name, pin in sources.items()), "Source changed during tests")
        proof = {**sources, **PINS, "binary": sha(binary), "fixture": sha(host), "sdk": sha(args.include / "vise.h"),
                 "abi": sha(abi), "result": result.stdout.strip(), "registry_commit": tree["sha"]}
        for name in ("GBWSections9.dll", "GBWSections9.asi"):
            copy = test / ("verified-" + name)
            shutil.copyfile(binary, copy)
            check(sha(copy) == proof["binary"], "Artifact mismatch")
            os.replace(copy, WORK / name)
        record = test / "sections-tested.json"
        record.write_text(json.dumps(proof, indent=2, sort_keys=True), encoding="utf8")
        os.replace(record, WORK / record.name)
        print("GBWSections9", proof["binary"], "test_sections.cpp", proof["test_sections.cpp"])


if __name__ == "__main__":
    build()
