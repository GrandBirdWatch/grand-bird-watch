"""Build and exercise the actual GBW extension in a private offline host."""
import argparse
import json
from pathlib import Path
import shutil
import subprocess
import tempfile
import tequila_update as gbw


def build():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--zig", default="zig")
    parser.add_argument("--include", type=Path,
                        default=gbw.ROOT.parent / "build/tequila-native-port/bird-grid/official110/sdk/include")
    args = parser.parse_args()
    source = Path(__file__).resolve().parent
    work = gbw.LAB / "v8"
    work.mkdir(parents=True, exist_ok=True)
    headers = gbw.ROOT / "build/deps/VISE-0.9.5/plugins/vise-menu/src"
    raw = (headers / "plugin_menu_registry.hpp").read_bytes()
    gbw.need(gbw.sha(raw) == "2ef40649368096ae047a9f223f465d6b625142c0cd13949469117593bc8961f3"
             and gbw.sha((args.include / "vise.h").read_bytes()) ==
             "2e55ba883d8ea95cc8ccb2de00bceea0db4dbb37f5f3de62c0422af3af6d4cb7", "检查 VISE SDK 和菜单 ABI")
    end = b"} vise_menu_ext_v1;"
    (work / "menu_abi.inc").write_bytes(raw[raw.index(b"#define VISE_MENU_EXT_ABI_MAJOR"):raw.index(end)+len(end)])
    binary, fixture = work / "GBWPhone8.dll", work / "test_menu.exe"
    cc = [args.zig, "c++", "-std=c++20", "-I", args.include, "-O2", "-fno-rtti", "-Wall", "-Wextra", "-Werror"]
    subprocess.run([*cc, "-I", work, "-fno-exceptions", "-shared", source / "GBWPhone8.cpp",
                    "-Wl,--gc-sections", "-s", "-o", binary], check=True)
    subprocess.run([*cc, "-isystem", headers, source / "test_menu.cpp", "-o", fixture], check=True)
    with tempfile.TemporaryDirectory(dir=work) as tmp:
        host = Path(tmp) / "vise-menu.asi"
        shutil.copyfile(fixture, host)
        shutil.copyfile(binary, Path(tmp) / binary.name)
        subprocess.run([host], cwd=tmp, check=True)
    proof = {f: gbw.sha((source / f).read_bytes()) for f in ("GBWPhone8.cpp", "test_menu.cpp", "build_menu.py")}
    proof["binary"] = gbw.sha(binary.read_bytes())
    (work / "tested.json").write_text(json.dumps(proof))
    print("GBWPhone8", proof["binary"])


if __name__ == "__main__":
    build()
