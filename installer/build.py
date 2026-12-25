"""Assemble an offline Windows installer from an existing Grand Bird Watch build."""
import argparse
from hashlib import sha256
from pathlib import Path
import sys
import zipfile

HERE = Path(__file__).resolve().parent
ROOT = HERE.parent
sys.path.insert(0, str(ROOT / "kingfisher"))
import manage as k

PYTHON_SHA256 = "4acbed6dd1c744b0376e3b1cf57ce906f9dc9e95e68824584c8099a63025a3c3"


def assemble(output, runtime, package=None):
    output = k.outside_game(output)
    k.require(k.digest(runtime) == PYTHON_SHA256, "Expected the official CPython 3.12.10 x64 embeddable ZIP.")
    files = {
        "Install Grand Bird Watch.cmd": HERE / "Install Grand Bird Watch.cmd",
        "app/install.py": HERE / "install.py",
        "INSTALL.txt": HERE / "INSTALL.txt",
        "LICENSE": ROOT / "LICENSE",
        "THIRD_PARTY.md": ROOT / "THIRD_PARTY.md",
    }
    for name in ("manage.py", "deploy.py", "textures.py", "table_delta.py", "flock.py"):
        files[f"app/{name}"] = k.ROOT / name
    for name in ("kingfisher/runtime/XC476785.md", "kingfisher/runtime/XC758306.md", "kingfisher/runtime/XC815589.md",
            "kingfisher/runtime/XC1180530.md", "kingfisher/runtime/XC1136970.md"):
        files[name] = ROOT / name

    for name in ("docs/FieldTest.zh-CN.md", "docs/MotionReferences.zh-CN.md"):
        files[name] = ROOT / name

    payload = {}
    if package is not None:
        package = k.outside_game(package.resolve(strict=True))
        manifest_name = k.package_manifest(package)
        manifest = k.verified(package, manifest_name)
        k.require(set(manifest) == set(k.ALL), "Expected a complete local build with the optional grid files.")
        k.require((package / "VERSION").read_text().strip() == (ROOT / "VERSION").read_text().strip(),
                  "The local build version differs from the installer source version.")
        files["package/VERSION"] = k.checked(package, "VERSION")
        for name in manifest:
            if manifest_name == k.MANIFEST and name in k.table_delta.BASES:
                data = k.table_delta.load(k.checked(package, k.packed_path(name)), name)
                manifest[name] = sha256(data).hexdigest()
                payload[f"package/{name}"] = data
            else:
                files[f"package/{name}"] = k.checked(package, name)
        payload[f"package/{k.OFFLINE_MANIFEST}"] = k.encode(manifest)

    output.parent.mkdir(parents=True, exist_ok=True)
    # Exclusive output preserves existing ZIPs. Remove our partial ZIP if packing fails.
    with output.open("xb") as archive_file:
        try:
            with zipfile.ZipFile(runtime) as python, zipfile.ZipFile(
                    archive_file, "w", compression=zipfile.ZIP_DEFLATED) as output_zip:
                for item in python.infolist():
                    output_zip.writestr(f"runtime/{item.filename}", python.read(item))
                for name, path in files.items():
                    output_zip.write(path, name)
                for name, data in payload.items():
                    output_zip.writestr(name, data)
        except BaseException:
            archive_file.close()
            output.unlink()
            raise
    print(f"{output} ({output.stat().st_size / 1048576:.2f} MiB)")


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("--python-embed", type=Path, required=True,
                    help="Official CPython 3.12.10 Windows embeddable (amd64) ZIP")
    ap.add_argument("--output", type=Path, required=True)
    mode = ap.add_mutually_exclusive_group(required=True)
    mode.add_argument("--local-package", type=Path, help="Create a complete offline installer for private use")
    mode.add_argument("--launcher-only", action="store_true", help="Create a launcher for use with a separate package")
    args = ap.parse_args()
    try:
        assemble(args.output, args.python_embed, args.local_package)
    except (OSError, ValueError, zipfile.BadZipFile) as error:
        sys.exit(f"Grand Bird Watch: {error}")


if __name__ == "__main__":
    main()
