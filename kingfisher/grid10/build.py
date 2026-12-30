"""Build and exercise GBWGrid10 in an isolated VISE test host on Windows."""
import argparse
from hashlib import sha256
import json
import os
from pathlib import Path
import stat
import subprocess
import tempfile

import pefile


SOURCE = Path(__file__).resolve().parent
ROOT = SOURCE.parents[4] if SOURCE.name == "src" else SOURCE.parents[1]
WORK = ROOT / "build/birdid/v9/grid-perf"
REFERENCES = ROOT.parent / "build/tequila-native-port/bird-grid"
DATA = ROOT.parent / "build/tequila-072/universal/all-mods-manual/bird-work/candidate"
FILENAME = "progressdataset_core_kf_w94sfza.zmt"
BASELINE = "f26116232aca4df795fe588e850227d6fa2f211d1d1f538aaa7605e4483f305c"
PREVIOUS = "0515d6d365f7ea1758d2d3d4e774249e1303c1820be02d042bb532637532b5f7"
ASSET = "ca0627f344931d4ca75e913359c5077454068ae1fcf2b9cdc4d36dd44940ce58"
PROBES = ("PolicyProbe", "BridgeProbe", "HostProbe")
SOURCES = ("build.py", "grid.cpp", "policy.hpp", *(name + ".cpp" for name in PROBES))
# The companion keeps the 1.1.0 host ABI. Only the stream index and selected
# late-binding helpers use 1.2.0. Stage these six exact headers in isolation.
HEADERS = (
    ("sdk/include", "vise.h", "2e55ba883d8ea95cc8ccb2de00bceea0db4dbb37f5f3de62c0422af3af6d4cb7"),
    ("sdk/include", "vise.hpp", "80ad9d091bbd4ca05745ddb5136c1cbbd068d588879a151b1debd99393ca95c9"),
    ("core/include", "vise/atomic_shared_ptr.hpp", "fe9eb1614490d9cd1cac218f6856ecb506f91aa0dab30b602ba9d3d3023a9df4"),
    ("plugins/vise-vfs/src", "readable_regions.hpp", "f1aecf3a862e8a8777696cbd2322e37325ccad94607543e9e4c14c49beb60eb3"),
    ("plugins/vise-vfs/src", "anim_stream_catalog.hpp", "ac4337284dd02c379d9e287abf8e03a9de7a9b6b19964d12eb2e6347e32235f7"),
    ("plugins/vise-vfs/src", "stream_index.hpp", "e11c0e81e615f397cde6b752214c0298e0db7abdaeb5aa9677f76596caf413cc"),
)
HELPERS = {
    "guard.cpp": "875ba98008aa63823d172815b9e1e9ad74438ae0fd617d2fe1c1ec437ce3119b",
    "stream_api.h": "4d4d344ed5221094f7435d0701b9f729ecd06460a8d28f2a19f6d1dafcd710e8",
    "profile.h": "b30a9431b016c4625d9d60d8a017fe8ab2f1649c7cc906ba18b5f100e5b5f5e9",
    "LICENSE-VISE.txt": "7d03172fe49e3f60466badac47b3ddf015c3b3c5bca7afbdf55921f21c030c3d",
}


def digest(data):
    return sha256(data).hexdigest()


def safe(path):
    path = Path(os.path.abspath(path))
    if path.resolve() != path:
        raise ValueError(f"Redirected path: {path}")
    for part in (*reversed(path.parents), path):
        try:
            info = part.lstat()
        except FileNotFoundError:
            continue
        if (info.st_file_attributes & stat.FILE_ATTRIBUTE_REPARSE_POINT
                or (stat.S_ISREG(info.st_mode) and info.st_nlink != 1)):
            raise ValueError(f"Linked path: {part}")
    return path


def pinned(path, expected):
    data = safe(path).read_bytes()
    if digest(data) != expected:
        raise ValueError(f"SHA-256 mismatch: {path}")
    return data


def check_binary(binary):
    with pefile.PE(data=binary) as pe:
        assert pe.FILE_HEADER.Machine == 0x8664 and pe.FILE_HEADER.Characteristics & 0x2000
        assert {e.name for e in pe.DIRECTORY_ENTRY_EXPORT.symbols} == {b"vise_plugin_init", b"vise_plugin_shutdown"}
        imports = pe.DIRECTORY_ENTRY_IMPORT
        assert all(d.dll.lower() in {b"kernel32.dll", b"bcrypt.dll"}
                   or d.dll.lower().startswith(b"api-ms-win-crt-") for d in imports)
        blocked = {b"OpenProcess", b"WriteFile", b"WriteProcessMemory", b"VirtualAllocEx",
                   b"CreateRemoteThread", b"SetWindowsHookExW"}
        assert not {f.name for d in imports for f in d.imports} & blocked


def build(args):
    if not __debug__ or os.name != "nt" or SOURCE not in (ROOT / "kingfisher/grid10", WORK / "src"):
        raise RuntimeError("Run this Windows build in the Grand Bird Watch repository with assertions enabled.")
    safe(WORK).mkdir(parents=True, exist_ok=True)
    proof = {name: digest(safe(SOURCE / name).read_bytes()) for name in SOURCES}
    for name, expected in HELPERS.items():
        pinned(SOURCE / name, expected)
    baseline = pinned(args.baseline, BASELINE)
    previous = pinned(args.previous, PREVIOUS)
    with pefile.PE(data=previous) as old:
        shutdown, = (e for e in old.DIRECTORY_ENTRY_EXPORT.symbols if e.name == b"vise_plugin_shutdown")
        assert len(previous) == 583168 and not shutdown.forwarder and shutdown.address == 0x34d0
        # Last byte is unreferenced file padding. The negative test keeps an
        # executable copy of the same size with a different file digest.
        tail = old.sections[-1]
        assert tail.PointerToRawData + tail.Misc_VirtualSize < len(previous) - 1
    asset = pinned(args.asset, ASSET)
    proof.update(asset=ASSET, baseline=BASELINE)
    env = dict(os.environ, TEMP=str(WORK), TMP=str(WORK),
               ZIG_GLOBAL_CACHE_DIR=str(safe(WORK / "zig-global")),
               ZIG_LOCAL_CACHE_DIR=str(safe(WORK / "zig-local")))

    with tempfile.TemporaryDirectory(dir=WORK, prefix="mock-") as folder:
        dest = safe(Path(folder))
        include = dest / "include"
        for subdir, name, expected in HEADERS:
            version = args.vise120 if name == "stream_index.hpp" else args.vise110
            data = pinned(version / subdir / name, expected)
            path = include / name
            path.parent.mkdir(exist_ok=True, parents=True)
            path.write_bytes(data)
        cc = [safe(args.zig), "c++", "-std=c++20", "-fms-extensions", "-O2", "-Wall", "-Wextra",
              "-Werror", "-I", include]

        def run(*cmd):
            subprocess.run(cmd, env=env, cwd=dest, check=True, timeout=240)

        dll = dest / "GBWGrid10.dll"
        run(*cc, "-shared", SOURCE / "grid.cpp", SOURCE / "guard.cpp", "-lbcrypt", "-s", "-o", dll)
        binary = dll.read_bytes()
        check_binary(binary)
        plugins = dest / "plugins"
        (plugins / "GBWAssets/grid").mkdir(parents=True)
        (plugins / ".vise-hot").mkdir()
        (plugins / "GBWGrid10.asi").write_bytes(binary)
        (plugins / "GBWGrid.asi").write_bytes(baseline)
        (dest / "previous.asi").write_bytes(previous)
        (dest / "different.asi").write_bytes(previous[:-1] + bytes([previous[-1] ^ 1]))
        (dest / "pristine.zmt").write_bytes(asset)
        (dest / "corrupt.zmt").write_bytes(asset[:-1] + bytes([asset[-1] ^ 0x2a]))
        for name in PROBES:
            exe = dest / (name + ".exe")
            extra = [SOURCE / "guard.cpp", "-lbcrypt"] if name in ("BridgeProbe", "HostProbe") else []
            run(*cc, SOURCE / (name + ".cpp"), *extra, "-o", exe)
            run(exe)
        pinned(plugins / "GBWAssets/grid" / FILENAME, ASSET)
        pinned(plugins / "GBWGrid.asi", BASELINE)
        pinned(dest / "previous.asi", PREVIOUS)
        assert (plugins / "GBWGrid10.asi").read_bytes() == dll.read_bytes() == binary
        for name in (*SOURCES, *HELPERS):
            pinned(SOURCE / name, proof[name] if name in proof else HELPERS[name])
        proof["binary"] = digest(binary)
        # Keep the previous tested candidate until every probe has passed.
        receipt = dest / "tested.json"
        receipt.write_text(json.dumps(proof, indent=2), encoding="utf-8")
        for candidate in (dll, plugins / "GBWGrid10.asi", receipt):
            candidate.replace(safe(WORK / candidate.name))
    pinned(WORK / "GBWGrid10.asi", proof["binary"])
    print("PASS GBWGrid10 checked binary", proof["binary"])


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--zig", type=Path,
                        default=ROOT.parent / "npc-insults-to-compliments/build/zig-0.14.1/ziglang/zig.exe")
    parser.add_argument("--vise110", type=Path, default=REFERENCES / "official110")
    parser.add_argument("--vise120", type=Path, default=REFERENCES / "official120")
    parser.add_argument("--baseline", type=Path, default=REFERENCES / "grid-src/GBWGrid.asi")
    parser.add_argument("--previous", type=Path, default=WORK.parent / "grid/GBWGrid9.asi")
    parser.add_argument("--asset", type=Path, default=DATA / "mods/stream/KingfisherGrid" / FILENAME)
    build(parser.parse_args())
