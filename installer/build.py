"""Assemble an offline Windows installer from an existing Grand Bird Watch build."""
import argparse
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
    for name in ("manage.py", "deploy.py", "textures.py"):
        files[f"app/{name}"] = k.ROOT / name
    for name in ("kingfisher/runtime/XC476785.md", "kingfisher/runtime/XC758306.md"):
        files[name] = ROOT / name

    if package is not None:
        package = k.outside_game(package.resolve(strict=True))
        manifest = k.verified(package, k.MANIFEST)
        k.require(set(manifest) == set(k.ALL), "Expected a complete local build with the optional grid files.")
        k.require((package / "VERSION").read_text().strip() == (ROOT / "VERSION").read_text().strip(),
                  "The local build version differs from the installer source version.")
        for name in (k.MANIFEST, "VERSION", *manifest):
            files[f"package/{name}"] = k.checked(package, name)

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
    ap.add_argument("--local-package", type=Path, help="Bundle an existing local build for private use")
    args = ap.parse_args()
    try:
        assemble(args.output, args.python_embed, args.local_package)
    except (OSError, ValueError, zipfile.BadZipFile) as error:
        sys.exit(f"Grand Bird Watch: {error}")


if __name__ == "__main__":
    main()
