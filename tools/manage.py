"""Manage a local Grand Bird Watch build in an external VISE runner. Python 3.11+."""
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
from flock import EXTRA, PREVIOUS_MOTION_REVISIONS, motion_files
from textures import STORE, TARGET_ALBEDOS
from deploy import (FILES, POOL, checked, digest, outside_game, require, verify_loader,
                    texture_session, verify_pool, verify_species_reads)

ROOT = Path(__file__).resolve().parent
# Ship the same credits in a local build and in the Windows installer.
NOTICES = (
    "LICENSE", "THIRD_PARTY.md", "src/progress/LICENSE-VISE.txt",
    "assets/fonts/GBW-Glyphs-OFL.txt", "assets/fonts/FontSources.md",
    "assets/audio/kingfisher/XC476785.md", "assets/audio/kingfisher/XC758306.md",
    "assets/audio/nightjar/XC815589.md", "assets/audio/blackbird/XC1180530.md",
    "assets/audio/blackbird/XC1136970.md", "assets/audio/blackbird/XC1172794.md",
    "assets/audio/blackbird/XC1174967.md", "assets/audio/blackbird/XC1104727.md",
)
README_MEDIA = (
    *(f"docs/brand/{label}{lang}.svg" for label in ("install", "controls", "uninstall") for lang in ("", "-zh")),
    "docs/art/grand-bird-watch-poster-v3.jpg",
    *(f"docs/screenshots/{photo}.jpg" for photo in (
        "bird-id-keyboard", "bird-id-gamepad", "night-heron", "blackbird", "nightjar")),
)
GUIDES = (
    "README.md", "README.zh-CN.md", *README_MEDIA,
    "docs/Gameplay.md", "docs/BirdID.zh-CN.md", "docs/FieldTest.zh-CN.md",
    "docs/MotionReferences.zh-CN.md", "docs/Development.md", "docs/Adding-a-bird.zh-CN.md",
)
RECEIPT = "Kingfisher-local.json"
MANIFEST = "Kingfisher-package.json"
OFFLINE_MANIFEST = "Kingfisher-offline-package.json"
PLUGIN = "plugins/Kingfisher.asi"
PERCH = "scripts/KingfisherPerches.luau"
PLUMAGE = "scripts/KingfisherPlumage.luau"
PHONE = "scripts/KingfisherBirdID.luau"
GLYPHS = "scripts/KingfisherGrid/gbw_glyphs_18_f7539447.png"
PHONE_MENU = "plugins/GBWPhone8.asi"
PHONE_HOME = "plugins/GBWHome15.asi"
PHOTO = "scripts/KingfisherGrid/kingfisher.jpg"
GRID = ("mods/stream/KingfisherGrid/progressdataset_core_kf_w94sfza.zmt", "scripts/KingfisherGrid.luau")
SCRIPT_SOURCES = {PHONE: "BirdID.luau", GRID[-1]: "BirdGuide.luau",
                  PERCH: "Perches.luau", PLUMAGE: "Plumage.luau"}
STREAM = motion_files() + ("addon/gbw_kingfisher_prey.zdr", "addon/gbw_kingfisher_prey.ztyp",
                           "addon/gbw_blackbird_worm.zdr", "addon/gbw_blackbird_worm.ztyp")
MOTIONS = frozenset("mods/stream/Kingfisher/" + n for n in motion_files())
PRIOR_MOTIONS = tuple(frozenset("mods/stream/Kingfisher/" + n for n in motion_files(rev))
                      for rev in PREVIOUS_MOTION_REVISIONS)
RETAINED = frozenset().union(*PRIOR_MOTIONS)
BASE = tuple("mods/" + name for name in FILES) + tuple("mods/stream/Kingfisher/" + name for name in STREAM)
CORE = BASE + (PHOTO, PLUGIN, PERCH, PLUMAGE, PHONE_MENU, PHONE_HOME, GLYPHS, PHONE) + tuple(f"scripts/KingfisherGrid/{b.code}.jpg" for b in EXTRA)
ALL = CORE + GRID
HOT = (PLUGIN, PERCH, PLUMAGE, PHONE_MENU, PHONE_HOME, PHONE, GRID[-1])
# The kit refers to the drawable stem, so keep the same stem in a separate
# directory. VISE StreamIndex keeps the first lexical path for a stem/ext.
# The previous raw handle must keep its old, immutable file even after a scan.
LOD_PREFIX = "mods/stream/Kingfisher/06-lod/addon/"
LOD_FILES = {n: LOD_PREFIX + Path(n).name for n in BASE
             if n.endswith(".zdd") and not n.endswith("+hi.zdd")}
LOD_LAYER = frozenset(LOD_FILES.values())
assert len(LOD_LAYER) == 24
FACE_FILES = {n: "mods/stream/Kingfisher/05-face08/addon/" + Path(n).name
              for n in LOD_FILES if any(b.stem + "_teeth_00" in n for b in EXTRA)}
FACE_LAYER = frozenset(FACE_FILES.values())
assert len(FACE_LAYER) == 6
MODEL_LAYERS = LOD_LAYER | FACE_LAYER
# The robin rig changes the ped definition and drawable catalogue. New
# albedo averages change the colour catalogue. Migrate this exact tuple of
# audited alpha.1 -> alpha.2 tables only as part of a full offline bird update.
PROFILE_MIGRATION = {
    "mods/platform/packs/base/data/metapeds.zmt": (
        "0d90450f55ae6a05c9e64483fe773406465e0f75ea1a340462524a92e0cd8407",
        "6ccabe9bb2536b0f592af29c280ca761cbbe0c7d0c5c660b36b047e879bcb257"),
    "mods/platform/packs/base/models/metapeds_c.zmt": (
        "f3818a54a88b36f7c87ad8714b4a61f05872e3222691d315b0755afe86a1ab86",
        "a38f2540bdebff440cdcb6b0b35916ed8b15c788d1ab2cad57eee4fb5713626c"),
    "mods/platform/packs/base/models/metaped_textures_c.zmt": (
        "cc311eb04b8b9306c72188697dfe79646d2463d0db30c46fe9629cb257d3f66f",
        "321cc99d9e0c2aae8b9c45428748f7551ea3dac9237209594c98ab22f9f26154"),
}
BIRD_ASSETS = {name for name in CORE if any(b.code in Path(name).name for b in EXTRA)
               and Path(name).suffix in {".zdd", ".zft", ".zkit", ".dgtex", ".zcd", ".jpg"}}
# Published clip paths are immutable. A new generation lives beside the old.
BIRD_ASSETS.difference_update(MOTIONS)
# alpha.2 -> alpha.3 changes only the nine new bird RGB averages and
# the catalogue checksum. Install that exact transition with all nine maps.
COLOR_TABLE = "mods/platform/packs/base/models/metaped_textures_c.zmt"
COLOR_REVISION = (PROFILE_MIGRATION[COLOR_TABLE][1],
                  "048f8b375c409a8a8ec2437f9deb1b052ec534c9b9c437d6870fc652edc58a63")
BIRD_TEXTURES = {name for name in BIRD_ASSETS if name.endswith(".dgtex")}
PREY = {name for name in BASE if "/gbw_kingfisher_prey." in name}
RETIRED = {"mods/" + POOL, "mods/stream/Kingfisher/ec_sea_monster_rc_blockout.zdr"}
# The previous 0.7 package had the same shared paths, with one species.
SINGLE = [{name for name in paths if name not in (PLUMAGE, PHONE_MENU, PHONE_HOME, GLYPHS, PHONE) and not any(b.code in name for b in EXTRA)} for paths in (CORE, ALL)]
# Earlier installs used the original prey slot and population table. They
# never shipped the new species, so derive their receipts from SINGLE.
LEGACY = [(paths - PREY) | RETIRED for paths in SINGLE]
MIN_VISE = (0, 9, 5)
HOSTS = {f"{stem}{variant}.exe": label
         for stem, label in (("vodka", "VODKA"), ("vodka-continued", "VODKA Continued"), ("larp", "LMB"))
         for variant in ("", "-znver5")}
RELOAD_HINT = ("If a switch is pending, use Grand Bird Watch > Mod maintenance > "
               "Reload Grand Bird Watch only (只重载观鸟模组, formerly Reload GBW Only). Avoid global reload.")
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


def bird_layout(names):
    """Accept only whole, known animation generations, including a mounted old set."""
    names = set(names)
    if any(names & batch and not batch <= names for batch in (LOD_LAYER, FACE_LAYER)):
        return False
    # Older four-bird receipts predate plumage, Bird ID and its menu extension.
    rest = (names - MOTIONS - RETAINED - MODEL_LAYERS) | {PLUMAGE, PHONE_MENU, PHONE_HOME, GLYPHS, PHONE}
    batches = [batch for batch in (MOTIONS, *PRIOR_MOTIONS) if names & batch]
    return bool(batches) and all(batch <= names for batch in batches) and (
        rest == set(CORE) - MOTIONS or rest == set(ALL) - MOTIONS)


def verified(root, manifest):
    records = json.loads(checked(root, manifest).read_text(encoding="utf-8"))
    allowed = [set(CORE), set(ALL)]
    if manifest == RECEIPT:
        allowed.extend(LEGACY + SINGLE)
    require(isinstance(records, dict) and (set(records) in allowed or
            (manifest == RECEIPT and bird_layout(records))), "Invalid file list")
    for name, expected in records.items():
        file = checked(root, packed_path(name) if manifest == MANIFEST else name)
        require(file.is_file() and digest(file) == expected, f"Missing or modified file: {file}")
    return records


def package_manifest(folder):
    manifests = [name for name in (MANIFEST, OFFLINE_MANIFEST)
                 if os.path.lexists(checked(folder, name))]
    require(len(manifests) == 1, "Expected one Grand Bird Watch package manifest")
    return manifests[0]


def verify_scripts(records):
    """Keep each script paired with the filename the runner uses for its saved data."""
    for installed, source in SCRIPT_SOURCES.items():
        require(records.get(installed) == digest(ROOT.parent / "src/scripts" / source),
                f"Expected {source} at {installed}")


def package(folder):
    folder = outside_game(folder.resolve(strict=True))
    require(not any(os.path.lexists(folder / f) for f in (RECEIPT, MANIFEST, OFFLINE_MANIFEST, *HOSTS)),
            "Package only a fresh build directory outside the runner")
    verify_scripts(hashes(folder, ALL))
    release_notes = sorted(p.relative_to(ROOT.parent).as_posix()
                           for p in (ROOT.parent / "docs/releases").glob("*.md"))
    for name in ("VERSION", *NOTICES, *GUIDES, *release_notes):
        dest = checked(folder, name)
        dest.parent.mkdir(parents=True, exist_ok=True)
        shutil.copyfile(ROOT.parent / name, dest)
    for name in ("manage.py", "deploy.py", "textures.py", "table_delta.py", "flock.py"):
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
    require(not any(f'"{exe}"'.encode() in tasks for exe in (*HOSTS, "game_scarlett_master.exe")),
            "A runner is active. Preserve the current installation and use hot for supported changes.")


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


def runner_exe(root):
    # Never infer a runtime from vise_core.dll alone. LMB 0.9 can leave an
    # older VISE installation in bin/ while running only the root larp.exe.
    if root.name.lower() == "bin" and any((root.parent / n).is_file() for n in HOSTS if n.startswith("larp")):
        raise ValueError("Native LMB uses the folder containing larp.exe, not its bin folder")
    matches = [exe for exe in HOSTS if checked(root, exe).is_file()]
    require(len({name.split("-")[0].split(".")[0] for name in matches}) == 1
            and not (root / "tequila.exe").exists(), "Select one runner folder containing vodka.exe or native LMB larp.exe")
    return matches[0]


def runner_ready(root, live=False, *, native_tequila=False):
    # Tequila has its own controller, registry, texture and grid providers.
    # The generic manage() command must never put a standard package there.
    exe = "tequila.exe" if native_tequila else runner_exe(root)
    problems = []
    required = [
        (exe, HOSTS.get(exe, "Tequila Native") + " runner"),
        ("xinput1_4.dll", "VISE entry proxy"),
        ("vise_core.dll", "VISE core"),
        ("plugins/vise-vfs.asi", "VFS for models and shared tables"),
        ("plugins/vise-textures.asi", "additive textures"),
        ("plugins/vise-menu.asi", "F4 menu"),
        ("plugins/vise-luau.asi", "map, phone and Progress scripts"),
        ("scripts/lib/ui_kit.luau", "Bird ID phone UI"),
        ("scripts/lib/ui_kit_draw.luau", "phone display"),
        ("scripts/lib/ui_kit_input.luau", "phone controls"),
        ("scripts/lib/ui_kit_font.luau", "phone type"),
        ("scripts/lib/ui_kit_atlas.png", "phone glyphs"),
        ("scripts/lib/game_ui.luau", "map UI library"),
        ("scripts/lib/prompt_helpers.luau", "game_ui dependency"),
        ("scripts/lib/list_menu_helpers.luau", "game_ui dependency"),
    ]
    if native_tequila and live:
        required.extend((("native/tequila.exe", "Native child"), ("native/tequila_native.dll", "Native runtime")))
    if exe.startswith("larp"):
        required.append(("larp_runtime.dll", "native LMB runtime"))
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
                         f"Use the folder containing {exe} and a supported VISE Windows Runner Bundle.")
    if settings.get("enable_overlay", "").lower() in ("false", "0"):
        print("NOTE: VISE overlay is disabled in vise.ini. Set enable_overlay = true to use F4.")
    verify_loader(checked(root, "mods"))
    if live:
        pid = runner_pid(root)
        lines = session_lines(root)
        require(re.search(rf"\bpid={pid}\b", latest_banner(lines)),
                "GBW startup PID does not match this running session")
        current = texture_session(lines)
        verify_pool(current)
        verify_species_reads(current)


def preflight(root, paths, owned=()):
    # Only a previously verified receipt grants ownership. Recheck all
    # target stems, including the existing progress grid and kingfisher.
    receipts = () if owned else (RECEIPT,)
    for name in (*sorted(set(paths) - set(owned)), *receipts, "Kingfisher-v1.files.json", "Kingfisher-Hunt.files.json"):
        require(not os.path.lexists(checked(root, name)), f"Already occupied: {name}")
    stems = {Path(p).stem.casefold() for p in paths if p.startswith("mods/stream/")}
    existing = {root / name for name in owned}
    for path in checked(root, "mods/stream").rglob("*"):
        if path not in existing and path.is_file():
            require(path.stem.casefold() not in stems, f"Conflicting VFS stream: {path}")
    if GRID[0] in paths:
        require(not checked(root, "mods/platform/data/ui/ui_content.rpf").exists(), "Conflicting UI archive")


def replace_staged(src, dest, name):
    try:
        os.replace(src, dest)
    except PermissionError:
        if os.name != "nt" or name not in (PLUGIN, PHONE_MENU, PHONE_HOME):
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
    # Stage assets before making code that requests them eligible for reload.
    changed.sort(key=lambda name: -1 if name == GLYPHS else int(name == PLUGIN))
    retired = set(old or ()) - records.keys()
    if old:
        if set(old) in SINGLE + LEGACY:
            expected = ALL if GRID[0] in old else CORE
            require(set(records) == set(expected) and retired == (RETIRED if set(old) in LEGACY else set()),
                    "Unsupported migration")
            offline()
            preflight(root, records, owned=old)
        else:
            card_update = (old.get(GRID[0]) == TITLE_ONLY_GRID and records.get(GRID[0]) == DESCRIPTION_GRID)
            profiles = (any(n.endswith("/crb_blackbird_rig_00.zft") for n in changed)
                        and all((old.get(n), records.get(n)) == pair for n, pair in PROFILE_MIGRATION.items()))
            colors = ((old.get(COLOR_TABLE), records.get(COLOR_TABLE)) == COLOR_REVISION
                      and BIRD_TEXTURES.issubset(changed))
            additions = records.keys() - old.keys()
            require(not retired and additions <= MOTIONS | MODEL_LAYERS | {PLUMAGE, PHONE_MENU, PHONE_HOME, GLYPHS, PHONE} and
                    all(not (additions & batch) or batch <= additions
                        for batch in (MOTIONS, LOD_LAYER, FACE_LAYER))
                    and all(n in HOT or n in BIRD_ASSETS or n in additions
                    or (profiles and n in PROFILE_MIGRATION)
                    or (colors and n == COLOR_TABLE)
                    or (n == GRID[0] and card_update) for n in changed),
                    "Resource change detected. Use a clean install.")
            if additions:
                if additions & MOTIONS:
                    require(PLUGIN in changed, "New animation generation requires its matching plugin")
                preflight(root, records, owned=old)
            if BIRD_ASSETS.intersection(changed):
                offline()
                preflight(root, records, owned=old)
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


def lmb_game_root(root, selected=None):
    # VISE 1.1.0 probes VISE_GAME_DIR before LARP_GAME_DIR. LMB supplies
    # the latter on launch, but a management shell may lack either variable.
    # The launcher path is offline evidence only. check-log still requires
    # the active process and the texture provider's actual reads.
    locations = [os.getenv("VISE_GAME_DIR"), os.getenv("LARP_GAME_DIR")]
    for name in ("larp-game-dir.txt", "game-dir.txt"):
        hint = checked(root, name)
        if hint.is_file():
            with hint.open(encoding="utf-8-sig") as f:
                locations.append(f.readline().strip().strip('"'))
    # Before first launch no hint or child environment may exist. The setup
    # UI validates the selected game separately. Never override a known pool.
    locations.append(selected)
    for value in locations:
        if not value or not Path(value).is_absolute():
            continue
        for parent in ("", "game", "GTA6", "content"):
            path = Path(value) / parent
            if (path / "data/ttdb").is_dir():
                require((path / STORE).is_file(), f"Missing stock ped pool: {path / STORE}")
                return path.resolve(strict=True)
    raise ValueError("Missing native LMB stock pool. Check larp-game-dir.txt or LARP_GAME_DIR.")


def pool_location(root, game=None):
    if runner_exe(root).startswith("larp"):
        folder = lmb_game_root(root, game)
        if game:
            require((folder / STORE).samefile(game / STORE), f"VISE finds another game at {folder}")
        # Native LMB needs no data/ttdb junction in the external runner.
        return None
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


def active_lods(records):
    paths = dict(LOD_FILES) if LOD_LAYER <= records.keys() else {n: n for n in LOD_FILES}
    if FACE_LAYER <= records.keys():
        paths.update(FACE_FILES)
    return paths


def plan_lods(package_dir, records, old, merged):
    if not LOD_FILES.keys() <= old.keys():
        return
    paths = active_lods(old)
    changed = {n for n, alias in paths.items() if records[n] != old[alias]}
    records.update((n, old[n]) for n in old.keys() & MODEL_LAYERS)
    if changed:
        generation = next((layer for layer in (LOD_FILES, FACE_FILES)
                           if changed == layer.keys() and not old.keys() & set(layer.values())), None)
        require(generation and not old.keys() & FACE_LAYER,
                "No safe live binding for a partial or in-place LOD change")
        for name, alias in generation.items():
            records[alias] = records[name]
            merged[alias] = checked(package_dir, name).read_bytes()
    for name in LOD_FILES:
        records[name] = old[name]


def runner_pid(root):
    """Accept only a live process for the selected runner and log session."""
    exe = runner_exe(root)
    script = ("[Console]::OutputEncoding=[Text.Encoding]::UTF8; "
              f"$runners = @(Get-Process -Name {Path(exe).stem} -ErrorAction SilentlyContinue); "
              "if (!$runners.Count) { exit 0 }; $runners | "
              "ForEach-Object { if ($_.Path) { "
              "Write-Output ($_.Id.ToString()+'|'+$_.StartTime.ToUniversalTime().Ticks+'|'+$_.Path) } }")
    result = subprocess.check_output(["powershell.exe", "-NoProfile", "-NonInteractive", "-Command", script],
                                     creationflags=subprocess.CREATE_NO_WINDOW).decode("utf-8-sig")
    require(result.strip(), f"No running {HOSTS[exe]} process. Only the staged files can be verified.")
    pids = []
    modified = checked(root, "vise.log").stat().st_mtime_ns
    for line in result.splitlines():
        pid, ticks, path = line.split("|", 2)
        if Path(path) == root / exe and (int(ticks) - 621355968000000000) * 100 <= modified:
            pids.append(int(pid))
    require(len(pids) == 1, f"No unique running {HOSTS[exe]} process for this runner and log")
    return pids[0]


def session_lines(root):
    log = checked(root, "vise.log").read_text(encoding="utf8", errors="replace").lower()
    return log.rsplit("vise_core bootstrap started", 1)[-1].replace("\\", "/").splitlines()


def latest_banner(lines):
    return next((line for line in reversed(lines)
                 if "kingfisher: " in line and " spawn tls slot " in line), "")


def live_phone(lines):
    """Count only the latest launch on the current phone service."""
    tile = None
    bound = result = scan = clipped = clipped_result = False
    for line in lines:
        if (("kingfisherbirdid: unloaded" in line and not re.search(r"unloaded scanner=(?:[3-9]|1[0-6]|18|19)\b", line))
                or "reloaded plugin 'vise-luau.asi'" in line
                or "kingfisherbirdid: tile lost" in line):
            tile = None
            bound = result = scan = clipped = clipped_result = False
        if "kingfisherbirdid: tile registered id=" in line:
            reg = re.search(r"tile registered id=([1-9]\d*) scanner=(\d+)\b", line)
            if reg and reg[2] in ("3", "4", "5", "6", "7", "8", "9", "10", "11", "12", "13", "14", "16", "18", "19") and reg[1] == tile:
                continue  # Resident versions can register the same id after v20.
            tile = reg[1] if reg and reg[2] == "20" else None
            bound = result = scan = clipped = clipped_result = False
        if "kingfisherbirdid: launch scanner=" in line:
            if not re.search(r"launch scanner=20\b", line):
                tile = None
            bound = result = scan = clipped = clipped_result = False
        if "kingfisherbirdid: display pending" in line:
            bound = result = False
        if "kingfisherbirdid: clipped display drawn" in line and tile:
            clipped = True
        if "kingfisherbirdid: clipped result bird=" in line and clipped and scan:
            clipped_result = True
        if "kingfisherbirdid: display bound" in line and tile:
            bound = True
        if "kingfisherbirdid: scan ready via " in line and tile:
            scan = True
        if re.search(r"kingfisherbirdid: result bird=[1-9]\d* via ", line) and bound and scan:
            result = True
    require(tile, "Waiting for Bird ID phone registration")
    print(f"Bird ID 20 registered. Latest launch, handset binding {bound}, scan {scan}, result {result}, "
          f"phone rectangle drawn {clipped}, result in rectangle {clipped_result}.")
    return bound, scan, result


def live_meshes(lines, records):
    expected = set(active_lods(records).values())
    by_leaf = {Path(n).name: n for n in expected}
    bound = set()
    for line in lines:
        if "[stream:" not in line or ".zdd " not in line:
            continue
        path = line.partition(".zdd ")[0] + ".zdd"
        n = by_leaf.get(path.rsplit("/", 1)[-1])
        if not n:
            continue
        if ("[stream:registered_addon]" in line and " typeid=4 " in line or
                "[stream:replaced_late]" in line and "typeid=4 rsc=1" in line):
            if path.endswith("/" + n.lower()):
                bound.add(n)
            else:
                bound.discard(n)
        elif "[stream:failed" in line:
            bound.discard(n)
        # A later skipped_loaded cannot establish an initial binding.
    print(f"VISE session: {len(bound)}/{len(expected)} medium and low drawable files bound")
    require(bound == expected, "Waiting for VISE VFS to bind inactive model slots: " +
            ", ".join(Path(n).name for n in sorted(expected - bound)))


def bound_motions(lines):
    by_leaf = {Path(n).name: n for n in MOTIONS}
    bound = set()
    for line in lines:
        if "[stream:" not in line or ".zcd " not in line:
            continue
        path = line.partition(".zcd ")[0] + ".zcd"
        n = by_leaf.get(path.rsplit("/", 1)[-1])
        if not n:
            continue
        registered = "[stream:registered_addon]" in line and (
            " typeid=67 " in line or line.endswith(" (registered)"))
        replaced = "[stream:replaced_late]" in line and "typeid=67 rsc=1" in line
        if registered or replaced:
            if path.endswith("/" + n.lower()):
                bound.add(n)
            else:
                bound.discard(n)
        elif any(word in line for word in ("[stream:failed", "[stream:registered_addon]", "[stream:replaced_late]")):
            bound.discard(n)
    return bound


def live_plumage(lines):
    """Separate TTDB reads, engine status and the user's visual confirmation."""
    # A hot ASI has to receive its own reply from Luau. No reuse across a
    # stopped pool, an unloaded script or a previous plugin generation.
    report = ""
    for line in lines:
        provider_reset = "[vise-textures]" in line and (
            "unloaded" in line or "standby" in line or "hook not active" in line or
            "doing nothing:" in line or " loaded (" in line)
        if ("kingfisher:" in line and (" spawn tls slot " in line or "plumage provider " in line)
                or "kingfisherplumage: ready" in line or provider_reset):
            report = ""
        if "kingfisher: plumage mask=" in line:
            report = line
    match = re.search(r"plumage mask=([0-9a-f]{3}) provider=(\w+)", report)
    require(match, "Waiting for the GBW plumage script to report to this plugin generation")
    mask = int(match[1], 16)
    missing = [name for i, name in enumerate(TARGET_ALBEDOS) if not mask & (1 << i)]
    print(f"GBW: last texture-set report {mask.bit_count()}/{len(TARGET_ALBEDOS)}, provider {match[2]}")
    require(match[2] == "serving", "The plumage count is cached. No live texture service confirmed.")
    require(not missing, "Waiting for the game to load: " + ", ".join(missing))
    verify_species_reads(texture_session(lines))


def live_status(root, records, version=None):
    """Collect independent evidence even when the other channels are pending."""
    pid = runner_pid(root)
    lines = session_lines(root)
    problems = []
    if version:
        missing = [Path(name).name for name in sorted(MOTIONS - bound_motions(lines))]
        print(f"VISE session: {len(MOTIONS)-len(missing)}/{len(MOTIONS)} motion dictionaries registered")
        if missing or not MOTIONS <= records.keys():
            problems.append("Waiting for VISE VFS rescan: " + ", ".join(missing))
    try:
        live_meshes(lines, records)
    except ValueError as error:
        problems.append(str(error))
    try:
        verify_pool(texture_session(lines))
        print("PASS current texture provider served the extended pool and registered all 12 maps")
    except ValueError as error:
        problems.append(str(error))
    if version and PLUMAGE in records:
        try:
            live_plumage(lines)
        except ValueError as error:
            problems.append(str(error))
    if version and PHONE in records:
        try:
            live_phone(lines)
            if PHONE_HOME in records:
                home_log = "\n".join(lines).rsplit("loaded plugin 'gbwhome15.asi'", 1)[-1]
                require("gbwhome15: ready phone_screen_state+grid uihomescreenapp" in home_log
                        and "gbwhome15: binding fault" not in home_log, "Waiting for the Bird ID Home bridge")
                copies = list((root / "plugins/.vise-hot").glob(f"GBWHome15.*.{pid}.asi"))
                if copies:
                    require(digest(max(copies, key=lambda f: f.stat().st_mtime_ns)) == records[PHONE_HOME],
                            "Loaded GBW Home shadow differs from staged plugin")
            if PHONE_MENU in records:
                menu_log = "\n".join(lines).rsplit("loaded plugin 'gbwphone8.asi'", 1)[-1]
                require("gbwphone8: 4 rows attached to kingfisher_debug" in menu_log
                        and "gbwphone8: phone status received" in menu_log
                        and "kingfisherbirdid: menu linked kingfisher_debug scanner=20" in menu_log,
                        "Waiting for the GBW main menu and Bird ID to exchange settings")
                copies = list((root / "plugins/.vise-hot").glob(f"GBWPhone8.*.{pid}.asi"))
                if copies:
                    require(digest(max(copies, key=lambda f: f.stat().st_mtime_ns)) == records[PHONE_MENU],
                            "Loaded GBW menu shadow differs from staged plugin")
        except ValueError as error:
            problems.append(str(error))
    latest = latest_banner(lines)
    print(f"VISE session: pid={pid}, {latest or 'missing GBW startup record'}")
    if version:
        if f"kingfisher: {version.lower()} spawn tls slot " not in latest:
            problems.append(f"Waiting for {version}. {RELOAD_HINT}")
        elif not re.search(rf"\bpid={pid}\b", latest):
            problems.append("GBW startup PID does not match this running session")
        else:
            last_boot = len(lines) - 1 - lines[::-1].index(latest)
            if not any("kingfisher: vise debug menu ready" in line for line in lines[last_boot+1:]):
                problems.append("Waiting for the current GBW debug menu")
            # The hot shadow is the file actually loaded by VISE. A matching
            # release number alone cannot distinguish two local builds.
            shadows = list((root / "plugins/.vise-hot").glob(f"Kingfisher.*.{pid}.asi"))
            if shadows:
                shadow = max(shadows, key=lambda file: file.stat().st_mtime_ns)
                require(digest(shadow) == records[PLUGIN], "Loaded GBW shadow differs from staged plugin")
                print("PASS GBW shadow matches staged plugin")
    else:
        # Earlier versions wrote a PID only on transitions.
        pids = [m[1] for line in lines if "kingfisher: " in line and (m := re.search(r"\bpid=(\d+)\b", line))]
        if not pids or int(pids[-1]) != pid:
            problems.append("Waiting for confirmation of current GBW process")
    require(not problems, "\n".join(problems))


def manage(mode, runner, package_dir=ROOT, grid=False, game=None, manual_bootstrap_pid=None):
    if manual_bootstrap_pid is not None:
        require(mode == "hot", "Manual bootstrap is only for hot plugin staging")
    models_only = mode == "hot-models"
    hot = mode in ("hot", "hot-models")
    if hot:
        mode = "update"
    root = outside_game(runner.resolve(strict=True))
    if mode == "check-deps":
        runner_ready(root)
        print(f"PASS {HOSTS[runner_exe(root)]} and VISE files, configuration, script libraries and texture conflicts")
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
            paths = tuple(old)
            if mode in ("check-hot", "check-models"):
                full = verified(package_dir, package_manifest(package_dir))
                version = (package_dir / "VERSION").read_text(encoding="utf8").strip()
                live_status(root, old, version if mode == "check-hot" else None)
                require(all(old[alias] == full[n] for n, alias in active_lods(old).items()),
                        "The registered model generation differs from this package")
                if mode == "check-hot":
                    # The phone needs the matching atlas even without Progress.
                    # Its immutable path can be added, never overwritten via HOT.
                    require(old.get(GLYPHS) == full[GLYPHS],
                            f"Bird ID glyph atlas is missing from the receipt or differs from this package: {GLYPHS}")
                    require(all(old.get(n) == full[n] for n in (*HOT, *MOTIONS)
                                if n in paths or n in MOTIONS or n in (PLUMAGE, PHONE_MENU, PHONE_HOME, PHONE)),
                            "Plugin, scripts or motion files differ from this package")
            if mode == "update":
                paths = ALL if GRID[0] in old else CORE
                if set(old) in SINGLE + LEGACY:
                    require(not hot, "Hot update needs the four-species base in the external loader")
                    # Report a running game before trying to load table deltas.
                    # Check again in publish after the package has been read.
                    offline()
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
                if hot or MODEL_LAYERS & old.keys():
                    plan_lods(package_dir, records, old, merged)
                records.update((n, value) for n, value in old.items() if n in RETAINED)
                if hot or records.keys() - old.keys() == MOTIONS:
                    blocked = [n for n, v in records.items() if old.get(n) != v and
                               n not in HOT and not (n in (MOTIONS | MODEL_LAYERS | {GLYPHS}) and n not in old)]
                    require(not blocked, f"No safe live binding for these changes: {blocked}")
                if models_only:
                    require(MOTIONS <= old.keys() and all(old[n] == full[n] for n in MOTIONS),
                            "Model-only staging requires matching mounted motions")
                    records = {**old, **{n: records[n] for n in MODEL_LAYERS if n in records}}
                if hot:
                    preflight(root, records, owned=old)
                    if any(n.endswith(".luau") and old.get(n) != value for n, value in records.items()):
                        watch = read_settings(checked(root, "vise.ini"), "vise").get("enable_luau_watch", "")
                        require(watch.lower() not in ("false", "off", "no", "0"),
                                "Luau watcher disabled. Preserving the installed scripts and plugin.")
                    if any(old.get(n) != records.get(n) for n in (PHONE_MENU, PHONE_HOME)):
                        watch = read_settings(checked(root, "vise.ini"), "vise").get("enable_plugin_watch", "")
                        require(watch.lower() not in ("false", "off", "no", "0"),
                                "Plugin watcher disabled. Preserving the installed Bird ID components.")
                    if manual_bootstrap_pid is not None:
                        require({n for n in records if old.get(n) != records[n]} == {PLUGIN}
                                and records.keys() == old.keys(), "Bootstrap permits the GBW plugin only")
                        require(runner_pid(root) == manual_bootstrap_pid, "Manual bootstrap PID changed")
                        lines = session_lines(root)
                        require(any("standby" in line and "nothing hooked" in line
                                    for line in texture_session(lines)),
                                "Refusing a broad reload with a live texture provider")
                        # Both LOD generations work with this ASI. Resident
                        # slots may still be using the previous model.
                        require(bound_motions(lines) == MOTIONS,
                                "Missing GBW animation registrations for manual bootstrap")
                    elif records[PLUGIN] != old[PLUGIN] and (root / "vise.log").is_file():
                        lines = session_lines(root)
                        banner = latest_banner(lines)
                        if banner and "pid=" not in banner and not any("enable_plugin_watch=true" in line for line in lines):
                            raise ValueError("No targeted GBW reload in the active plugin. Keep it and use hot-models.")
                paths = tuple(records)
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
            if mode == "update" and hot and (records.keys() - old.keys()) & (MOTIONS | MODEL_LAYERS):
                print("Staged independent stream assets. Use VISE VFS > Rescan mods/ & mods/stream/.")
                if records[PLUGIN] != old[PLUGIN]:
                    print(RELOAD_HINT)
                print("Verify model bindings with check-models." if models_only else
                      "Verify bindings, texture provider and plugin version with check-hot.")
            elif mode == "update" and (set(old) in SINGLE + LEGACY or any(
                    name in BIRD_ASSETS and old.get(name) != value for name, value in records.items())):
                print("Offline species upgrade in legacy layout. No live activation verified.")
            elif manual_bootstrap_pid is not None:
                print("GBW staged only. Pending user-controlled reload. Texture provider remains disconnected.")
            elif mode == "update":
                if records[PLUGIN] != old[PLUGIN]:
                    print(RELOAD_HINT)
                if old.get(GRID[0]) != records.get(GRID[0]):
                    print("Close Progress, use VISE VFS > Rescan mods/ & mods/stream/, then reopen Birds.")
                print("Luau scripts use the script watcher.")
    action = "hot staging" if hot else mode
    print(f"PASS {action}: {len(paths)} Grand Bird Watch files. Progress grid: {GRID[0] in paths}")


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("mode", choices=("paths", "package", "check-deps", "doctor", "install", "check", "check-log", "check-hot", "check-models", "hot", "hot-models", "update", "remove"))
    ap.add_argument("--runner", type=Path)
    ap.add_argument("--game", type=Path)
    ap.add_argument("--package", type=Path, default=ROOT)
    ap.add_argument("--manual-bootstrap-pid", type=int,
                    help="Explicitly approved, single-session staging for an old plugin with textures already offline")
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
        manage(args.mode, args.runner, args.package, args.grid, args.game, args.manual_bootstrap_pid)
    except (OSError, ValueError, subprocess.CalledProcessError) as error:
        sys.exit(f"Grand Bird Watch: {error}")


if __name__ == "__main__":
    main()
