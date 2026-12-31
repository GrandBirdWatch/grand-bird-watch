"""Make a verified release set from the two prepared GBW component builds."""
import argparse
import json
import os
from pathlib import Path
import re
import subprocess
import sys
import tempfile
from zipfile import ZipFile, ZipInfo, ZIP_DEFLATED

from deploy import digest, outside_game, require

ROOT = Path(__file__).resolve().parents[1]
INPUTS = {
    "package": "build/standard",
    "tequila": "build/deps/GrandBirdWatch-Tequila.zip",
    "python_embed": "build/deps/python-3.12.10-embed-amd64.zip",
    "vicerpf": "build/deps/vicerpf/vicerpf.exe",
}
TOP = {"AGENTS.md", "LICENSE", "README.md", "README.zh-CN.md", "Release.ps1", "Setup.ps1",
       "THIRD_PARTY.md", "VERSION", "requirements.txt", "requirements-preview.txt", ".gitattributes", ".gitignore"}
TREES = {".github", "assets", "docs", "installer", "setup", "src", "tests", "tools"}
EXTENSIONS = {".cpp", ".h", ".hpp", ".py", ".ps1", ".luau", ".txt", ".md", ".yml", ".bat",
              ".html", ".svg", ".jpg", ".png", ".wav"}


def git(*args):
    return subprocess.check_output(["git", *args], cwd=ROOT)


def snapshot(draft):
    require(Path(git("rev-parse", "--show-toplevel").decode().strip()).resolve() == ROOT,
            "Run from a Grand Bird Watch Git checkout.")
    if not draft:
        require(not git("status", "--porcelain"), "Commit the intended changes or use -Draft.")
    files = {}
    args = ["ls-files", "-z", "--cached"]
    if draft:
        args += ["--others", "--exclude-standard"]
    for name in sorted(filter(None, git(*args).decode("utf8").split("\0"))):
        path = ROOT / name
        if draft and not os.path.lexists(path):
            continue
        rel = Path(name)
        require(name in TOP or (rel.parts[0] in TREES and rel.suffix in EXTENSIONS),
                f"Review unexpected source file: {name}")
        require(path.resolve(strict=True) == path and path.is_file() and path.stat().st_nlink == 1,
                f"Refusing linked source: {name}")
        files[name] = path.read_bytes()
    require(TOP <= files.keys(), "Source checkout is incomplete")
    version = files["VERSION"].decode().strip()
    require(re.fullmatch(r"\d+\.\d+\.\d+(?:-[a-z0-9.-]+)?", version), "Invalid VERSION")
    if os.getenv("GITHUB_REF_TYPE") == "tag":
        require(os.getenv("GITHUB_REF_NAME") == "v" + version, "Tag differs from VERSION")
    return files, version


def build_inputs(options):
    config = ROOT / "build/release-inputs.json"
    local = json.loads(config.read_text("utf-8-sig")) if config.is_file() else {}
    require(isinstance(local, dict) and local.keys() <= INPUTS.keys(), "Invalid build/release-inputs.json")
    args = []
    for name, default in INPUTS.items():
        value = getattr(options, name)
        path = value if value is not None else ROOT / local.get(name, default)
        require(path.exists(), f"Missing {name} input: {path}. See docs/Development.md.")
        args.extend(["--" + name.replace("_", "-"), str(path.resolve(strict=True))])
    return args


def write_source(path, prefix, files):
    with ZipFile(path, "x") as archive:
        for name, data in files.items():
            archive.writestr(ZipInfo(f"{prefix}/{name}"), data, compress_type=ZIP_DEFLATED)
    with ZipFile(path) as archive:
        require(len(archive.namelist()) == len(files) and
                all(archive.read(f"{prefix}/{n}") == data for n, data in files.items()),
                "Source archive readback failed")


def promote(stage, target):
    require(target.resolve() == target, f"Refusing linked output: {target}")
    if target.exists():
        for item in stage.iterdir():
            old = target / item.name
            require(old.is_file() and old.resolve() == old and digest(old) == digest(item),
                    f"Different artifacts already exist at {target}. Existing files preserved.")
        return
    stage.rename(target)


def release(options):
    files, version = snapshot(options.draft)
    args = build_inputs(options)
    base = f"Grand-Bird-Watch-{version}"
    notes = files[f"docs/releases/v{version}.md"]
    require(f"{base}-Windows-x64.zip".encode() in notes and b"SHA256SUMS.txt" in notes,
            "Check the Windows ZIP name and checksum link in the release notes.")
    out = ROOT / "dist" / ("drafts" if options.draft else "releases")
    require(outside_game(out) == out, "Refusing linked distribution folder")
    out.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=out, prefix="verify-") as tmp:
        stage = Path(tmp) / "artifacts"
        stage.mkdir()
        source = stage / f"{base}-source.zip"
        player = stage / f"{base}-Windows-x64.zip"
        write_source(source, base + "-source", files)
        subprocess.run([sys.executable, "-B", "-X", "utf8", ROOT / "installer/build.py",
                        *args, "--output", player], cwd=ROOT, check=True)
        with ZipFile(player) as archive:
            require(archive.testzip() is None and archive.read("VERSION").strip() == version.encode(),
                    "Player ZIP version or checksum mismatch")
            for name in ("Install.bat", "Uninstall.bat"):
                require(archive.read(name).splitlines() == files["installer/" + name].splitlines(),
                        f"Wrong player entry: {name}")
            require(archive.read("setup/launcher.py") == files["setup/launcher.py"], "Wrong launcher script")
        require(snapshot(options.draft)[0] == files, "Sources changed during packaging. Run again.")
        (stage / "Release-Notes.md").write_bytes(notes)
        sums = "".join(f"{digest(p)}  {p.name}\n" for p in (player, source))
        (stage / "SHA256SUMS.txt").write_bytes(sums.encode("ascii"))
        target = out / ("v" + version + ("-" + digest(source)[:10] if options.draft else ""))
        promote(stage, target)
    print(target)
    print(sums)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--draft", action="store_true")
    for name in INPUTS:
        parser.add_argument("--" + name.replace("_", "-"), type=Path)
    release(parser.parse_args())
