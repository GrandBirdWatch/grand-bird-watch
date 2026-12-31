"""Build one self-contained Windows player ZIP. Stock tables stay on the player's PC."""
import argparse
from hashlib import sha256
import json
from pathlib import Path
import sys
import zipfile

HERE = Path(__file__).resolve().parent
ROOT = HERE.parent
sys.path.insert(0, str(ROOT / "tools"))
import manage as k
if __package__:
    from . import bases
else:
    import bases

PYTHON_SHA256 = "4acbed6dd1c744b0376e3b1cf57ce906f9dc9e95e68824584c8099a63025a3c3"
TEQUILA_SHA256 = "5deb87d8cebac9b8746f9a06e86fc7c4098fe815adcdbdf9c2b023de5d66ac21"
READER = {"vicerpf.exe": bases.VICERPF_SHA256,
          "LICENSE": "fe15bbb2017be99571f485bf0c811f8aab5ea858ab18d776c45d077245838cfb",
          "THIRD_PARTY_NOTICES.md": "6fea9bbc5e2a677d0a24cbb1f437f47eb0c61ddacd0971924a795858c840f7de"}


def payload(package, tequila, version):
    """One copy per asset, including tables used under different native paths."""
    k.require((package / "VERSION").read_text().strip() == version, "Build version mismatch")
    hashes = k.verified(package, k.MANIFEST)
    k.require(set(hashes) == set(k.ALL), "Expected a complete four-bird package")
    k.verify_scripts(hashes)
    files, index, shared = {}, {}, {}
    for name, digest in hashes.items():
        path = k.packed_path(name)
        original = k.checked(package, path)
        ref = "resources/" + path
        files[ref] = original.read_bytes()
        k.require(sha256(files[ref]).hexdigest() == digest, f"Build changed: {name}")
        if name in k.table_delta.BASES:
            digest = k.table_delta.result_hash(original, name)
        index[name] = [ref, digest]
        shared[digest] = ref

    k.require(k.digest(tequila) == TEQUILA_SHA256, "Expected tested Tequila Bird ID 20 component archive")
    native = {}
    with zipfile.ZipFile(tequila) as z:
        info = json.loads(z.read("GBW.json"))
        for name, digest in info["files"].items():
            if name in info["delta"]:
                patch, key = info["delta"][name]
                ref = shared[digest]
                k.require(ref.startswith("resources/deltas/") and json.loads(files[ref])["base"] == key
                          and json.loads(z.read(patch)) == json.loads(files[ref]), f"Different table: {name}")
            else:
                data = z.read(name)
                k.require(sha256(data).hexdigest() == digest, f"Tequila component changed: {name}")
                ref = shared.get(digest, "resources/native/" + name)
                files.setdefault(ref, data)
            native[name] = [ref, digest]
    k.require(len(native) == 106 and len(info["delta"]) == 7, "Incomplete native package")
    return files, {"standard": index, "native": native, "archive": TEQUILA_SHA256, "version": version}


def assemble(output, runtime, package, tequila, vicerpf):
    output = k.outside_game(output)
    k.require(k.digest(runtime) == PYTHON_SHA256, "Expected official CPython 3.12.10 x64 embedded ZIP")
    version = (ROOT / "VERSION").read_text().strip()
    files, catalog = payload(k.outside_game(package.resolve(strict=True)), tequila, version)
    for name in ("Install.bat", "Uninstall.bat"):
        files[name] = (HERE / name).read_bytes().replace(b"\r\n", b"\n").replace(b"\n", b"\r\n")
    for name in ("easy.py", "launcher.py", "look.py", "setup.py"):
        files[f"setup/{name}"] = (ROOT / "setup" / name).read_bytes()
    shared = ROOT.parent / "installer/launcher.py"
    if shared.is_file():
        k.require(shared.read_bytes().splitlines() == files["setup/launcher.py"].splitlines(),
                  "Shared launcher changed. Run python installer/sync.py in gta6mod before packaging.")
    for name in ("bases.py", "live.py", "transaction.py"):
        files[f"setup/{name}"] = (HERE / name).read_bytes()
    for name in ("manage.py", "deploy.py", "textures.py", "table_delta.py", "flock.py"):
        files[f"setup/{name}"] = (k.ROOT / name).read_bytes()
    for name in ("VERSION", "README.md", "README.zh-CN.md", *k.NOTICES, *k.README_MEDIA):
        files[name] = (ROOT / name).read_bytes()
        if name.endswith(".jpg"):
            k.require(len(files[name]) < 300_000 and files[name].startswith(b"\xff\xd8"),
                      f"Expected a JPEG under 300 kB: {name}")
    for name, expected in READER.items():
        data = vicerpf.with_name(name).read_bytes()
        k.require(sha256(data).hexdigest() == expected, "Expected vicerpf 0.7.0 " + name)
        files["setup/vicerpf/" + name] = data
    with zipfile.ZipFile(runtime) as python:
        for name in python.namelist():
            files[f"setup/python/{name}"] = python.read(name)
    catalog["hashes"] = {n: sha256(data).hexdigest() for n, data in files.items()}
    raw = files["setup/catalog.json"] = k.encode(catalog)
    install = (HERE / "install.py").read_bytes()
    k.require(install.count(b"@catalog@") == 1, "Installer checksum placeholder missing")
    files["setup/install.py"] = install.replace(b"@catalog@", sha256(raw).hexdigest().encode())
    k.require(len(set(name.lower() for name in files)) == len(files), "Duplicate name")
    output.parent.mkdir(parents=True, exist_ok=True)
    # Exclusive output and deterministic order, timestamp and file attributes.
    with output.open("xb") as f:
        try:
            with zipfile.ZipFile(f, "w") as z:
                for name, data in sorted(files.items()):
                    z.writestr(zipfile.ZipInfo(name), data, compress_type=zipfile.ZIP_DEFLATED)
        except BaseException:
            f.close()
            output.unlink()
            raise
    with zipfile.ZipFile(output) as z:
        k.require(set(z.namelist()) == set(files) and all(z.read(n) == d for n, d in files.items()),
                  "ZIP readback failed")
    print(f"Verified {output.name} ({output.stat().st_size / 1048576:.2f} MiB), {len(files)} entries")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("python-embed", "package", "tequila", "vicerpf", "output"):
        parser.add_argument("--" + name, type=Path, required=True)
    opts = parser.parse_args()
    assemble(opts.output, opts.python_embed, opts.package, opts.tequila, opts.vicerpf)
