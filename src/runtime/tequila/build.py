"""Build the Tequila component archive from the same inputs as the standard controller.

Run after the standard build. Only writes into a new workspace build directory.
Use the pinned .5 component ZIP as the asset donor. Never deploy from here.
"""
import argparse
import json
from pathlib import Path
import shutil
import subprocess
import sys
from zipfile import ZipFile, ZipInfo, ZIP_DEFLATED

ROOT = Path(__file__).resolve().parents[3]
sys.path.insert(0, str(ROOT / "src/phone"))
import tequila_update as phone


def require(ok, message):
    if not ok:
        raise ValueError(message)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--zig", default="zig")
    parser.add_argument("--sites", type=Path, default=ROOT / "build/kf-runtime")
    parser.add_argument("--output", type=Path, required=True)
    args = parser.parse_args()
    out = args.output.absolute()
    require(out.resolve() == out and out.is_relative_to(ROOT / "build"), "Use a fresh local build folder")
    cache, runtime = ROOT / "build/kf-runtime", ROOT / "src/runtime"
    sdk = ROOT / "build/deps/VISE-0.9.5"
    base = ROOT / "dist/GBW-Bird-ID-Tequila-v20-no-focus" / phone.ARCHIVE
    require(phone.sha(base.read_bytes()) == "5d595326e4a44e84b83617caf87be51024918f167ba07f3678a267b5cdb0aa88",
            "Expected the verified Tequila .5 archive without Focus changes")
    with ZipFile(base) as z:
        files = {name: z.read(name) for name in z.namelist()}
    info = json.loads(files["GBW.json"])
    require(info["files"][phone.ASI] == phone.CONTROLLER, "Unexpected controller")
    require((args.sites / "wild_sites.inc").is_file(), "Generate perches and wild sites first")
    out.mkdir(parents=True)
    info.update(version=(ROOT / "VERSION").read_text().strip() + "+tequila.7",
                pages="controller", voice="controller")
    (out / "version.inc").write_text('static constexpr char projectVersion[] = "' + info["version"] + '";\n',
                                     encoding="ascii")
    compiler = [args.zig, "c++", "-std=c++20"]
    includes = ["-I", sdk / "sdk/include", "-I", sdk / "plugins/vise-menu/src"]
    def compile_and_check(flags):
        subprocess.run([*compiler, *flags], check=True, cwd=ROOT)

    # Reuse the standard build's generated SDK helper. The native port also
    # keeps the compiler from folding the VISE guarded copy into a direct load.
    obj = out / "menu_spawn_seh.obj"
    compile_and_check([*includes, "-O2", "-fms-extensions", "-fno-builtin-memcpy",
                       "-ffunction-sections", "-fdata-sections", "-c", cache / "menu_spawn_seh.cpp", "-o", obj])
    native = ["-DGBW_TEQUILA_NATIVE=1", "-I", out, "-I", runtime, *includes,
              "-I", args.sites.absolute(), "-I", cache, "-I", sdk / "core/include", "-luser32", "-lole32"]
    flags = [*native, "-fno-exceptions", "-fno-rtti"]
    shared = ["-Wl,--gc-sections", "-s", "-o"]
    compile_and_check([*flags, "-O2", "-shared", runtime / "GrandBirdWatch.cpp", obj, *shared, out / "Kingfisher.dll"])
    compile_and_check([*flags, "-O2", "-shared", ROOT / "src/phone/GBWPhoneStandard.cpp",
                       *shared, out / "GBWPhone8.dll"])
    compile_and_check([*native, "-DKF_MENU_TEST", "-O1", ROOT / "src/phone/test_standard.cpp",
                       obj, "-o", out / "menu.exe"])
    shutil.copyfile(out / "menu.exe", out / "vise-menu.asi")
    subprocess.run([out / "vise-menu.asi"], cwd=out, check=True)
    compile_and_check([*flags, "-O1", runtime / "tequila/test_calls.cpp", "-o", out / "test_calls.exe"])
    subprocess.run([out / "test_calls.exe"], cwd=out, check=True)
    compile_and_check([*flags, "-O1", runtime / "test_plugin.cpp", "-o", out / "test_plugin.exe"])
    for case in ("--teq", "--blocked", "--teq"):
        subprocess.run([out / "test_plugin.exe", "Kingfisher.dll", case], cwd=out, check=True)
    updates = {phone.PHONE: phone.linked_source(), phone.ASI: (out / "Kingfisher.dll").read_bytes(),
               "plugins/GBWPhone8.asi": (out / "GBWPhone8.dll").read_bytes()}
    for key, content in updates.items():
        require(phone.sha(files[key]) == info["files"][key], key)
        info["files"][key] = phone.sha(content)
        files[key] = content
    files["GBW.json"] = json.dumps(info, sort_keys=True, indent=2).encode()
    archive = out / phone.ARCHIVE
    with ZipFile(archive, "x") as z:
        for name, content in sorted(files.items()):
            z.writestr(ZipInfo(name, (2026, 12, 31, 0, 0, 0)), content, ZIP_DEFLATED)
    with ZipFile(archive) as z:
        require(all(z.read(n) == b for n, b in files.items()), "Native archive verification failed")
    print(archive, phone.sha(archive.read_bytes()))


if __name__ == "__main__":
    main()
