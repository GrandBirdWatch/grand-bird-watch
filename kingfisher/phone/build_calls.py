"""Build the Tequila-only GBW voice provider. Run entirely in the workspace."""
import argparse
import json
from pathlib import Path
import shutil
import struct
import subprocess
import tempfile

import tequila_update as gbw


def verify(binary, fixture, work):
    source = gbw.original()["package"](False)[1][gbw.ASI]
    gbw.need(gbw.sha(source) == gbw.CONTROLLER, "需要原版 GBW Tequila .5 控制器")
    with tempfile.TemporaryDirectory(dir=work) as temp:
        root = Path(temp)
        (root / "pinned-controller.bin").write_bytes(source)
        shutil.copyfile(binary, root / "GBWCalls7.asi")
        run = subprocess.run([fixture], cwd=root, check=True, capture_output=True, text=True)
        rows = [json.loads(s) for s in run.stdout.splitlines() if s.startswith('"')]
        event = bytearray(120)
        struct.pack_into("<16sI8xI", event, 0, b"0000000000000002", 49950, 3)
        struct.pack_into("<16sIB3xI8xI", event, 40, b"0000000000000003", 4, 1, 49900, 1)
        struct.pack_into("<fff4xB3xI", event, 96, 144, -500, 10, 1, 49700)
        gbw.need(rows == [event.hex()] * 2 and "PASS offline voice provider" in run.stdout,
                 "鸣声来源换代、事件布局或释放失败")
        (work / "event.hex").write_text(rows[0])
        print(run.stdout.strip().splitlines()[-1])


def build():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--zig", default="zig")
    parser.add_argument("--include", type=Path,
                        default=gbw.ROOT.parent / "build/tequila-native-port/bird-grid/official110/sdk/include")
    args = parser.parse_args()
    gbw.need(gbw.sha((args.include / "vise.h").read_bytes()) ==
             "2e55ba883d8ea95cc8ccb2de00bceea0db4dbb37f5f3de62c0422af3af6d4cb7", "需要 VISE 1.1.0 SDK")
    source = Path(__file__).resolve().parent
    work = gbw.LAB / "voice7"
    gbw.original()["safe"](work).mkdir(exist_ok=True)
    binary, fixture = work / "GBWCalls7.dll", work / "test_calls.exe"
    cc = [args.zig, "c++", "-std=c++20", "-I", args.include, "-O2", "-fno-exceptions", "-fno-rtti",
          "-Wall", "-Wextra", "-Werror"]
    subprocess.run([*cc, "-shared", source / "GBWCalls7.cpp", "-Wl,--gc-sections", "-s", "-o", binary], check=True)
    subprocess.run([*cc, source / "test_calls.cpp", "-o", fixture], check=True)
    verify(binary, fixture, work)
    proof = {f: gbw.sha((source / f).read_bytes()) for f in ("GBWCalls7.cpp", "test_calls.cpp")}
    proof.update(binary=gbw.sha(binary.read_bytes()), controller=gbw.CONTROLLER)
    (work / "tested.json").write_text(json.dumps(proof))
    print("GBWCalls7", proof["binary"])


if __name__ == "__main__":
    build()
