"""Manage a local Kingfisher build in an external VISE runner. Python 3.11+."""
import argparse
import json
from hashlib import sha256
import os
import re
from pathlib import Path, PureWindowsPath
import shutil
import subprocess
import sys
import tempfile

import table_delta
from textures import STORE
from deploy import FILES, POOL, checked, digest, outside_game, require, verify_loader

ROOT = Path(__file__).resolve().parent
RECEIPT = "Kingfisher-local.json"
MANIFEST = "Kingfisher-package.json"
OFFLINE_MANIFEST = "Kingfisher-offline-package.json"
PLUGIN = "plugins/Kingfisher.asi"
PERCH = "scripts/KingfisherPerches.luau"
PHOTO = "scripts/KingfisherGrid/kingfisher.jpg"
GRID = ("mods/stream/KingfisherGrid/progressdataset_core_kf_w94sfza.zmt", "scripts/KingfisherGrid.luau")
STREAM = ("addon/wildlife@kingfisher_v2_water.zcd", "addon/wildlife@kingfisher_v2_return.zcd",
          "addon/wildlife@kingfisher_v2_tiger_feed.zcd", "addon/gbw_kingfisher_prey.zdr",
          "addon/gbw_kingfisher_prey.ztyp")
BASE = tuple("mods/" + name for name in FILES) + tuple("mods/stream/Kingfisher/" + name for name in STREAM)
CORE = BASE + (PHOTO, PLUGIN, PERCH)
ALL = CORE + GRID
HOT = (PLUGIN, PERCH, GRID[-1])
PREY = {name for name in BASE if "/gbw_kingfisher_prey." in name}
RETIRED = {"mods/" + POOL, "mods/stream/Kingfisher/ec_sea_monster_rc_blockout.zdr"}
LEGACY = [(set(paths) - PREY) | RETIRED for paths in (CORE, ALL)]
MIN_VISE = (0, 9, 5)
# Only this same-size card change is safe to publish over a mounted stream.
TITLE_ONLY_GRID = "e5e3ee448d0064725417286297bc1b9df6bec555bc5198e97ab41b488330d11a"
DESCRIPTION_GRID = "0baedbb23bd785353deffbb818fb5f33e8f65bdb3917a063cf46ba691027f009"


def encode(records):
    return (json.dumps(records, indent=2, sort_keys=True) + "\n").encode()


def hashes(root, paths):
    return {name: digest(checked(root, name)) for name in paths}


def packed_path(name):
    if name in table_delta.BASES:
        return "deltas/" + Path(name).name + ".json"
    return name


def verified(root, manifest):
    records = json.loads(checked(root, manifest).read_text(encoding="utf-8"))
    allowed = [set(CORE), set(ALL)]
    if manifest == RECEIPT:
        allowed.extend(LEGACY)
    require(isinstance(records, dict) and set(records) in allowed, "Invalid file list")
    for name, expected in records.items():
        file = checked(root, packed_path(name) if manifest == MANIFEST else name)
        require(file.is_file() and digest(file) == expected, f"Missing or modified file: {file}")
    return records


def package_manifest(folder):
    manifests = [name for name in (MANIFEST, OFFLINE_MANIFEST)
                 if os.path.lexists(checked(folder, name))]
    require(len(manifests) == 1, "Expected one Grand Bird Watch package manifest")
    return manifests[0]


def package(folder):
    folder = outside_game(folder.resolve(strict=True))
    require(not any(os.path.lexists(folder / f) for f in (RECEIPT, MANIFEST, OFFLINE_MANIFEST, "vodka.exe")),
            "Package only a fresh build directory outside the runner")
    hashes(folder, ALL)
    for name in ("LICENSE", "THIRD_PARTY.md", "VERSION", "README.md", "README.zh-CN.md"):
        shutil.copyfile(ROOT.parent / name, checked(folder, name))
    docs = ("docs/art/grand-bird-watch-poster-v3.png", "docs/Gameplay.md", "docs/Development.md", "docs/Adding-a-bird.zh-CN.md",
            "kingfisher/runtime/XC476785.md", "kingfisher/runtime/XC758306.md")
    release_notes = sorted(p.relative_to(ROOT.parent).as_posix()
                           for p in (ROOT.parent / "docs/releases").glob("*.md"))
    for name in (*docs, *release_notes):
        dest = checked(folder, name)
        dest.parent.mkdir(parents=True, exist_ok=True)
        shutil.copyfile(ROOT.parent / name, dest)
    for name in ("manage.py", "deploy.py", "textures.py", "table_delta.py"):
        shutil.copyfile(ROOT / name, checked(folder, name))
    # Validate every delta before removing build intermediates.
    patches = {}
    for name, key in table_delta.BASES.items():
        result = checked(folder, name).read_bytes()
        patches[name] = table_delta.encode(table_delta.read_base(key), result)
    for name, data in patches.items():
        dest = checked(folder, packed_path(name))
        dest.parent.mkdir(parents=True, exist_ok=True)
        dest.write_bytes(data)
        checked(folder, name).unlink()
    records = {n: digest(checked(folder, packed_path(n))) for n in ALL}
    checked(folder, MANIFEST).write_bytes(encode(records))
    print(f"Shared tables: {len(patches)} patches, {sum(map(len, patches.values()))} bytes")
    print("Local package ready:", folder)


def offline():
    tasks = subprocess.check_output(["tasklist.exe", "/fo", "csv", "/nh"]).lower()
    require(not any(b'"' + exe + b'"' in tasks for exe in (b"vodka.exe", b"game_scarlett_master.exe")),
            "Close the game and runner for installation, migration or removal. Use update for hot plugin changes.")


def read_settings(config, section_name):
    if not config.is_file():
        return {}
    settings = {}
    section = section_name
    for line in config.read_text(encoding="utf-8-sig").splitlines():
        if section_name == "vfs":
            # VFS allows quoted paths containing comment characters.
            line = re.match(r"""(?:[^'"#;]|"[^"]*"|'[^']*')*""", line).group()
        else:
            line = re.split(r"[#;]", line, maxsplit=1)[0]
        line = line.strip()
        if line.startswith("[") and line.endswith("]"):
            section = line[1:-1].strip().lower()
        elif section == section_name:
            key, equals, value = line.partition("=")
            if equals and value.strip():
                key = key.strip().lower()
                if section_name == "vise" and key == "overlay_enabled":
                    key = "enable_overlay"
                settings[key] = value.strip()
    return settings


def supported_vise(version):
    if not isinstance(version, str):
        return False
    match = re.fullmatch(r"v?([0-9]{1,6})\.([0-9]{1,6})\.([0-9]{1,6})(?:\+[0-9A-Za-z.-]+)?", version)
    return match is not None and tuple(map(int, match.groups())) >= MIN_VISE


def runner_ready(root, live=False):
    problems = []
    required = [
        ("vodka.exe", "VODKA runner"),
        ("xinput1_4.dll", "VISE entry proxy"),
        ("vise_core.dll", "VISE core"),
        ("plugins/vise-vfs.asi", "VFS for models and shared tables"),
        ("plugins/vise-textures.asi", "additive textures"),
        ("plugins/vise-menu.asi", "F4 menu"),
        ("plugins/vise-luau.asi", "map and Progress scripts"),
        ("scripts/lib/game_ui.luau", "map UI library"),
        ("scripts/lib/prompt_helpers.luau", "game_ui dependency"),
        ("scripts/lib/list_menu_helpers.luau", "game_ui dependency"),
    ]
    settings = read_settings(checked(root, "vise.ini"), "vise")
    for key, expected in (("plugins_dir", "plugins"), ("scripts_dir", "scripts")):
        configured = PureWindowsPath(settings.get(key, expected))
        if configured != PureWindowsPath(expected):
            problems.append(f"Set {key} = {expected} in vise.ini so VISE sees the installed files.")
    profiles = PureWindowsPath(settings.get("profiles_dir", "profiles"))
    if profiles.anchor or not profiles.parts or ".." in profiles.parts:
        problems.append("Set profiles_dir in vise.ini to a directory inside the runner.")
    else:
        required.extend((
            ((profiles / "1.0.2.1.json").as_posix(), "VISE game profile"),
            ((profiles / "natives.1.0.2.1.json").as_posix(), "VISE native map"),
        ))

    vfs_path = checked(root, "vise-vfs.ini")
    if not vfs_path.is_file():
        vfs_path = checked(root, "plugins/vise-vfs.ini")
    vfs = read_settings(vfs_path, "vfs")
    for key in ("enabled", "enable_stream_overrides"):
        if vfs.get(key, "").lower() in ("false", "0", "off", "no"):
            problems.append(f"Set {key} = true in {vfs_path.relative_to(root)} for VFS to load the mod.")
    for key, expected in (("mods_dir", "mods"), ("stream_dir", "mods/stream")):
        configured = vfs.get(key, expected).strip("\"'").strip()
        if configured and (root / configured).resolve() != (root / expected).resolve():
            problems.append(f"Set {key} = {expected} in {vfs_path.relative_to(root)} so VFS sees the installed files.")

    bundle_path = checked(root, "vise-bundle.json")
    if bundle_path.is_file():
        try:
            bundle = json.loads(bundle_path.read_text(encoding="utf-8-sig"))
        except ValueError:
            bundle = None
        if not isinstance(bundle, dict):
            problems.append("Invalid vise-bundle.json.")
        elif (not supported_vise(bundle.get("version")) or bundle.get("target_build") != "1.0.2.1"
              or bundle.get("platform", "windows-x64") != "windows-x64"):
            versions = ".".join(map(str, MIN_VISE)) + " or later"
            problems.append(f"Wrong VISE bundle. Expected Windows x64 VISE {versions} for GTA VI 1.0.2.1.")
    else:
        problems.append("Missing vise-bundle.json.")

    for relative, purpose in required:
        file = checked(root, relative)
        if file.is_file():
            if not file.stat().st_size:
                problems.append(f"Empty {relative} ({purpose}).")
        elif file.with_name(file.name + ".off").is_file() or (
                file.parent / ".disabled" / file.name).is_file():
            problems.append(f"Disabled {relative} ({purpose}). Enable it in the runner.")
        else:
            problems.append(f"Missing {relative} ({purpose}).")
    if problems:
        details = "\n - ".join(problems)
        raise ValueError(f"Runner dependency check failed in {root}:\n - {details}\n"
                         "Use the folder containing vodka.exe and install or repair a supported VISE Windows Runner Bundle.")
    if settings.get("enable_overlay", "").lower() in ("false", "0"):
        print("NOTE: VISE overlay is disabled in vise.ini. Set enable_overlay = true to use F4.")
    verify_loader(checked(root, "mods"), live)


def preflight(root, paths):
    for name in (*paths, RECEIPT, "Kingfisher-v1.files.json", "Kingfisher-Hunt.files.json"):
        require(not os.path.lexists(checked(root, name)), f"Already occupied: {name}")
    stems = {Path(p).stem.casefold() for p in paths if p.startswith("mods/stream/")}
    for path in checked(root, "mods/stream").rglob("*"):
        if path.is_file():
            require(path.stem.casefold() not in stems, f"Conflicting VFS stream: {path}")
    if GRID[0] in paths:
        require(not checked(root, "mods/platform/data/ui/ui_content.rpf").exists(), "Conflicting UI archive")


def replace_staged(src, dest, name):
    try:
        os.replace(src, dest)
    except PermissionError:
        if os.name != "nt" or name != PLUGIN:
            raise
        # With the watcher disabled VISE maps the original ASI in place.
        # NTFS can rename a mapped image but cannot overwrite its contents.
        import ctypes
        kernel = ctypes.WinDLL("kernel32", use_last_error=True)
        if not kernel.ReplaceFileW(str(dest), str(src), None, 0, None, None):
            raise ctypes.WinError(ctypes.get_last_error())


def publish(root, package_dir, records, old=None, merged=None):
    # Stage complete files on the same volume. Watchers must never see a partial ASI.
    changed = [n for n in records if not old or old.get(n) != records[n]]
    retired = set(old or ()) - records.keys()
    if retired:
        require(retired == RETIRED and records.keys() - old.keys() == PREY, "Unsupported migration")
        offline()
        for path in checked(root, "mods/stream").rglob("*"):
            require(not path.is_file() or path.stem.casefold() != "gbw_kingfisher_prey",
                    f"Conflicting prey asset: {path}")
    if old:
        card_update = (old.get(GRID[0]) == TITLE_ONLY_GRID and records.get(GRID[0]) == DESCRIPTION_GRID)
        require(all(n in HOT or (retired and n in PREY) or (n == GRID[0] and card_update) for n in changed),
                "Resource change detected. Use a clean install.")
        if not changed:
            print("Already up to date")
            return
    with tempfile.TemporaryDirectory(dir=root, prefix=".kf-stage-") as tmp:
        stage = Path(tmp)
        for name in changed:
            file = stage / name
            file.parent.mkdir(parents=True, exist_ok=True)
            if merged and name in merged:
                file.write_bytes(merged[name])
            else:
                shutil.copyfile(checked(package_dir, name), file)
            require(digest(file) == records[name], f"Staging failed: {name}")
        (stage / RECEIPT).write_bytes(encode(records))
        backup = Path(tempfile.mkdtemp(dir=root, prefix="Kingfisher-backup-")) if old else None
        if backup:
            print("Rollback copy:", backup)
        done = []
        removed = []
        try:
            for name in sorted(retired):
                dest = checked(root, name)
                previous = backup / name
                previous.parent.mkdir(parents=True, exist_ok=True)
                require(digest(dest) == old[name], f"Modified legacy file: {name}")
                dest.rename(previous)
                removed.append(name)
            for name in [*changed, RECEIPT]:
                dest = checked(root, name)
                dest.parent.mkdir(parents=True, exist_ok=True)
                if old and (name in old or name == RECEIPT):
                    previous = backup / name
                    previous.parent.mkdir(parents=True, exist_ok=True)
                    shutil.copyfile(dest, previous)
                    if name != RECEIPT:
                        require(digest(previous) == old[name], f"File changed during update: {name}")
                    replace_staged(stage / name, dest, name)
                else:
                    os.link(stage / name, dest)  # Exclusive publication on NTFS.
                done.append(name)
            verified(root, RECEIPT)
        except BaseException:
            for name in reversed(done):
                dest = checked(root, name)
                if old and (name in old or name == RECEIPT):
                    replace_staged(backup / name, dest, name)
                elif dest.exists() and os.path.samefile(dest, stage / name):
                    dest.unlink()
            for name in reversed(removed):
                (backup / name).rename(checked(root, name))
            raise


LINK_RECORD = "Kingfisher-ttdb-link.json"


def pool_location(root, game=None):
    # VISE 0.9.5 checks the executable directory first, then a sibling "game".
    for folder in (root, root.parent / "game"):
        if (folder / "data/ttdb").is_dir():
            pool = folder / STORE
            require(pool.is_file(), f"Missing stock ped pool: {pool}")
            if game:
                require(pool.samefile(game / STORE), f"VISE finds another game at {folder}")
            return None
    require(game and (game / STORE).is_file(), "Supply --game so VISE can find the stock texture pool")
    require(not os.path.lexists(checked(root, "data/ttdb")), "Occupied VISE data path")
    require(not os.path.lexists(checked(root, LINK_RECORD)), "Existing pool link receipt")
    return (game / "data/ttdb").resolve(strict=True)


def link_pool(root, target):
    # CPython's NTFS junction API. Only create a directory entry in the runner.
    import _winapi
    path = checked(root, "data/ttdb")
    path.parent.mkdir(exist_ok=True)
    record = checked(root, LINK_RECORD)
    with record.open("xb") as f:
        f.write(encode({"target": str(target)}))
    try:
        _winapi.CreateJunction(str(target), str(path))
    except BaseException:
        record.unlink()
        raise
    print("VISE stock pool junction:", path, "->", target)


def unlink_pool(root):
    record = checked(root, LINK_RECORD)
    if not record.exists():
        return
    path = checked(root, "data") / "ttdb"
    target = Path(json.loads(record.read_text())["target"])
    if os.path.lexists(path):
        import stat
        require(getattr(path.lstat(), "st_reparse_tag", None) == stat.IO_REPARSE_TAG_MOUNT_POINT
                and path.resolve() == target, "Stock pool junction has changed")
        path.rmdir()  # Remove only the junction, never traverse or delete the stock directory.
    record.unlink()


def manage(mode, runner, package_dir=ROOT, grid=False, game=None):
    root = outside_game(runner.resolve(strict=True))
    if mode == "check-deps":
        runner_ready(root)
        print("PASS VODKA and VISE files, configuration, script libraries and texture conflicts")
        return
    if mode == "remove":
        offline()
        records = verified(root, RECEIPT)
        paths = tuple(records)
        with tempfile.TemporaryDirectory(dir=root, prefix=".kf-remove-") as tmp:
            done = []
            try:
                for name in [*reversed(paths), RECEIPT]:
                    dest = Path(tmp) / name
                    dest.parent.mkdir(parents=True, exist_ok=True)
                    checked(root, name).rename(dest)
                    done.append(name)
                unlink_pool(root)
            except BaseException:
                for name in reversed(done):
                    (Path(tmp) / name).rename(checked(root, name))
                raise
    else:
        runner_ready(root, mode == "check-log")
        target = pool_location(root, game)
        if mode in ("install", "doctor"):
            paths = ALL if grid else CORE
            preflight(root, paths)
            if mode == "doctor":
                print("PASS runner prerequisites and collision checks")
                return
            offline()
            old = None
        else:
            old = verified(root, RECEIPT)
            paths = ALL if GRID[0] in old else CORE
        if mode in ("install", "update"):
            package_dir = outside_game(package_dir.resolve(strict=True))
            manifest = package_manifest(package_dir)
            full = verified(package_dir, manifest)
            require(set(full) == set(ALL), "Incomplete local build")
            records = {n: full[n] for n in paths}
            merged = {}
            if manifest == MANIFEST:
                for name in table_delta.BASES.keys() & records.keys():
                    patch = checked(package_dir, packed_path(name))
                    if old and old.get(name) == table_delta.result_hash(patch, name):
                        records[name] = old[name]
                        continue
                    merged[name] = table_delta.load(patch, name)
                    records[name] = sha256(merged[name]).hexdigest()
            if old:
                # A local install may use a private Progress photo. Keep it across code reloads.
                records[PHOTO] = old[PHOTO]
            if target:
                require(mode == "install", "Missing installed stock pool link")
                link_pool(root, target)
            try:
                pool_location(root, game)
                publish(root, package_dir, records, old, merged)
            except BaseException:
                if target:
                    unlink_pool(root)
                raise
            if mode == "update":
                if records[PLUGIN] != old[PLUGIN]:
                    print("VISE > Reload Eligible Plugins.")
                if old.get(GRID[0]) != records.get(GRID[0]):
                    print("Close Progress, use VISE VFS > Rescan mods/ & mods/stream/, then reopen Birds.")
                print("Luau scripts use the script watcher.")
    print(f"PASS {mode}: {len(paths)} Kingfisher files. Progress grid: {GRID[0] in paths}")


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("mode", choices=("paths", "package", "check-deps", "doctor", "install", "check", "check-log", "update", "remove"))
    ap.add_argument("--runner", type=Path)
    ap.add_argument("--game", type=Path)
    ap.add_argument("--package", type=Path, default=ROOT)
    ap.add_argument("--grid", action="store_true", help="Include the optional Progress grid on first install")
    args = ap.parse_args()
    if args.grid and args.mode not in ("doctor", "install"):
        ap.error("--grid is only for doctor or install")
    try:
        if args.mode == "paths":
            if not args.game:
                ap.error("paths requires --game")
            game = args.game.resolve(strict=True)
            require((game / "game_scarlett_master.exe").is_file(), "Missing game executable")
            for path in (ROOT, ROOT.parent / "build", args.package):
                require(not outside_game(path).is_relative_to(game), "Choose a location outside the game")
            return
        if args.mode == "package":
            return package(args.package)
        if not args.runner:
            ap.error("--runner is required")
        manage(args.mode, args.runner, args.package, args.grid, args.game)
    except (OSError, ValueError, subprocess.CalledProcessError) as error:
        sys.exit(f"Kingfisher: {error}")


if __name__ == "__main__":
    main()
