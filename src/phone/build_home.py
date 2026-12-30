"""Build and exercise the Home companion without loading the game or the runner."""
import argparse
import hashlib
import json
from pathlib import Path
import shutil
import subprocess
import tempfile

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]
WORK = ROOT / "build/birdid/v15"
SOURCES = ("GBWHome15.cpp", "test_home.cpp", "build_home.py")


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def check(path, expected):
    if digest(path) != expected:
        raise ValueError(f"Unexpected VISE header {path}")


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("--zig", default="zig")
    ap.add_argument("--standard", action="store_true")
    args = ap.parse_args()
    work = WORK / ("standard" if args.standard else "guard")
    work.mkdir(parents=True, exist_ok=True)
    if args.standard:
        dep = ROOT / "build/deps/VISE-0.9.5"
        include = dep / "sdk/include"
        core = dep / "core/include"
        check(include / "vise.h", "e8956c8a520f7b3cde3e92d83b610c3c504784583f7cfb638f90f392158fae17")
        check(core / "vise/game_ui.hpp", "b767c9982500101f2c2b7a9a4971ba55c305b22e8f0def84c4da23cfd4b3cb30")
    else:
        dep = ROOT.parent / "build/tequila-native-port/bird-grid"
        include = dep / "official110/sdk/include"
        core = work / "inc"
        check(include / "vise.h", "2e55ba883d8ea95cc8ccb2de00bceea0db4dbb37f5f3de62c0422af3af6d4cb7")
        ui = dep / "110-core_include_vise_game_ui.hpp"
        check(ui, "8543ad8f65a6bd98a7fb177004ee0d5543b13129f1c3e04265fc3b5d4f79ed2a")
        (core / "vise").mkdir(exist_ok=True, parents=True)
        shutil.copyfile(ui, core / "vise/game_ui.hpp")
    check(include / "vise.hpp", "80ad9d091bbd4ca05745ddb5136c1cbbd068d588879a151b1debd99393ca95c9")
    check(include / "vise_game.hpp", "ac9d2aef24d33d146cf20fcac0fcfe07b3d7717f56a08a9937da634997e87c8c")
    check(include / "vise_natives.hpp", "6b36aedfbd39d251fee19aae73e39fdaf89346b24ac2f0950843d65980062246")
    cc = [args.zig, "c++", "-std=c++20", "-fms-extensions", "-Wall", "-Wextra", "-Werror",
          "-O2", "-fno-rtti", "-fno-exceptions", "-I", include, "-I", core]
    binary = work / "GBWHome15.dll"
    test = work / "test_home.exe"
    subprocess.run([*cc, "-shared", HERE / SOURCES[0], "-Wl,--gc-sections", "-s", "-o", binary], check=True)
    subprocess.run([*cc, HERE / SOURCES[1], "-o", test], check=True)
    with tempfile.TemporaryDirectory(dir=work) as tmp:
        for file in (test, binary):
            shutil.copyfile(file, Path(tmp) / file.name)
        output = subprocess.check_output([Path(tmp) / test.name], cwd=tmp, timeout=20).decode()
    if "PASS Home byte" not in output or "PASS GBWHome15 exact binary" not in output:
        raise ValueError(output)
    proof = {name: digest(HERE / name) for name in SOURCES}
    proof.update(binary=digest(binary), result=output)
    shutil.copyfile(binary, binary.with_suffix(".asi"))
    (work / "tested.json").write_text(json.dumps(proof))
    print(output, "GBWHome15", work.name, proof["binary"])


if __name__ == "__main__":
    main()
