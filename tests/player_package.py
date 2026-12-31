"""Exercise both player BAT files on a real Windows ZIP, in fresh disposable runners.

Supply --zip, --game, --work and --tequila explicitly. The game and the example
Tequila installation are read-only inputs. Keep the work tree for inspection.
Requires local alpha.12, Tequila v19 and original v20 builds and the stock table cache.
Only the legacy fixtures use that cache. The child sees an empty user profile.
"""
import argparse
from concurrent.futures import ThreadPoolExecutor
from hashlib import sha256
import json
import os
from pathlib import Path, PureWindowsPath
import re
import shutil
import stat
import subprocess
import sys
from zipfile import ZipFile

HERE = Path(__file__).resolve().parent
ROOT = HERE.parent
sys.path[:0] = [str(HERE), str(ROOT / "tools")]
from test_install import fixture
import manage as k


RUNNERS = ("vodka", "vodka-znver5", "vodka-continued", "vodka-continued-znver5",
           "larp", "larp-znver5", "tequila")
TEQUILA_FILES = (
    "tequila.exe", "vise_core.dll", "xinput1_4.dll", "vise-bundle.json",
    "plugins/vise-vfs.asi", "plugins/vise-luau.asi", "plugins/vise-menu.asi",
    "plugins/vise-textures.asi", "scripts/lib/game_ui.luau",
)
STOCK = ("game_scarlett_master.exe", "audio.rpf", "packs.rpf", "data.rpf",
         "common.rpf", "pack/story000/story000.rpf", k.STORE)
OLD_MANIFEST = "147f1d09c6a0bff29902ed57f1be0b970bc8eb7b1b57b4378cecaecbf514e580"
OLD_ARCHIVE = "b16d83d85e16956d3a69b1f0e4ca30ba866313101f04822c8ad43cb5e8730060"
V20_ARCHIVE = "5cc4e65256bdb3dae541794673a090920c490b4c326362798edb11ba90e90444"
NO_FOCUS = "5d595326e4a44e84b83617caf87be51024918f167ba07f3678a267b5cdb0aa88"
V20_PHONE = "scripts/KingfisherBirdID_App000000000020.luau"
NATIVE_RECEIPT = ".gbw-native-081.json"
JOURNAL = "scripts/.data/KingfisherBirdID_App00000000019.json"
SUCCESSOR = "scripts/.data/KingfisherBirdID_App000000000020.json"


def check(ok, reason):
    if not ok:
        raise AssertionError(reason)


def plain(path):
    """Require a real existing path, including each parent, before using it."""
    path = Path(os.path.abspath(path))
    check(path.resolve(strict=True) == path and all(
        not p.lstat().st_file_attributes & stat.FILE_ATTRIBUTE_REPARSE_POINT
        for p in (path, *path.parents)), f"Redirected path: {path}")
    return path


def relative(name):
    path = PureWindowsPath(name)
    check(path.parts and not path.anchor and path.as_posix() == name and not path.is_reserved()
          and all(p not in (".", "..") and p == p.rstrip(". ") and ":" not in p for p in path.parts),
          f"Unsafe archive path: {name}")
    return name


def stamp(path):
    s = path.stat()
    return [s.st_dev, s.st_ino, s.st_size, s.st_mtime_ns]


def snapshot(root):
    """Compare bytes and file identities. Never enter a junction, including data/ttdb."""
    files = {}
    stack = [plain(root)]
    while stack:
        for p in stack.pop().iterdir():
            name = p.relative_to(root).as_posix()
            s = p.lstat()
            if s.st_file_attributes & stat.FILE_ATTRIBUTE_REPARSE_POINT:
                files[name] = ("link", os.readlink(p))
            elif stat.S_ISDIR(s.st_mode):
                stack.append(p)
            else:
                check(stat.S_ISREG(s.st_mode) and s.st_nlink == 1, f"Unexpected file: {p}")
                files[name] = (stamp(p), k.digest(p))
    return files


def legacy_payloads():
    """Reconstruct the actual old installations, including all seven tables."""
    folder = ROOT / "dist/Grand-Bird-Watch-0.8.0-alpha.12"
    manifest = folder / k.MANIFEST
    check(k.digest(manifest) == OLD_MANIFEST, "Unexpected standard alpha.12 manifest")
    standard = {}
    for name, pin in json.loads(manifest.read_bytes()).items():
        p = folder / k.packed_path(relative(name))
        check(k.digest(p) == pin, f"Old build changed: {p}")
        standard[name] = k.table_delta.load(p, name) if name in k.table_delta.BASES else p.read_bytes()
    check(len(standard) == 94 and k.table_delta.BASES.keys() <= standard.keys(), "Incomplete alpha.12")
    archive = ROOT / "dist/GBW-Bird-ID-Tequila-v19/GrandBirdWatch-Tequila.zip"
    check(k.digest(archive) == OLD_ARCHIVE, "Unexpected Tequila v19 archive")
    native = {}
    with ZipFile(archive) as old:
        info = json.loads(old.read("GBW.json"))
        check(len(info["files"]) == 105 and len(info["delta"]) == 7, "Incomplete Tequila v19")
        for name, pin in info["files"].items():
            if name in info["delta"]:
                ref, key = info["delta"][name]
                blob = k.table_delta.apply(old.read(ref), k.table_delta.read_base(key))
            else:
                blob = old.read(name)
            check(sha256(blob).hexdigest() == pin, f"Tequila v19 mismatch: {name}")
            native[relative(name)] = blob
    return {"standard": standard, "native": native}


def original_v20(records, archive, previous):
    """Both original v20 bundles used the .5 controller and GBWPhone8."""
    release = "v20-no-focus" if previous == NO_FOCUS else "v20"
    source = plain(ROOT / f"dist/GBW-Bird-ID-Tequila-{release}/GrandBirdWatch-Tequila.zip")
    check(k.digest(source) == previous and previous != archive, "Expected distinct v20 releases")
    with ZipFile(source) as old:
        before = json.loads(old.read("GBW.json"))["files"]
        changes = {n: old.read(n) for n in (V20_PHONE, k.PLUGIN, k.PHONE_MENU)}
    check(before.keys() == records.keys() and {n for n in before if before[n] != records[n]} == changes.keys(),
          "Unexpected change outside the GBW app and its two providers")
    check(all(sha256(data).hexdigest() == before[n] for n, data in changes.items()), "Damaged original v20")
    return before, changes


def extract(archive, folder):
    folder.mkdir()
    with ZipFile(archive) as z:
        names = [relative(n) for n in z.namelist()]
        check(len({n.casefold() for n in names}) == len(names), "Duplicate names")
        raw = z.read("setup/catalog.json")
        catalog = json.loads(raw)
        check(set(names) == set(catalog["hashes"]) | {"setup/catalog.json", "setup/install.py"},
              "Unexpected player ZIP contents")
        for name, pin in catalog["hashes"].items():
            check(sha256(z.read(name)).hexdigest() == pin, f"Damaged player ZIP: {name}")
        for name in ("Install.bat", "Uninstall.bat"):
            source = (ROOT / "installer" / name).read_bytes()
            check(z.read(name).splitlines() == source.splitlines(), f"Entry point changed: {name}")
        for script in ("launcher.py", "easy.py", "setup.py"):
            check(z.read("setup/" + script) == (ROOT / "setup" / script).read_bytes(), f"Stale setup module: {script}")
        backend = (ROOT / "installer/install.py").read_bytes()
        check(z.read("setup/install.py") == backend.replace(b"@catalog@", sha256(raw).hexdigest().encode()),
              "Mismatched player package backend")
        check(set(catalog["standard"]) == set(k.ALL) and len(catalog["native"]) == 106,
              "Missing standard or native assets")
        for flavor, name in (("standard", k.PHONE), ("native", V20_PHONE)):
            ref, pin = catalog[flavor][name]
            script = z.read(ref)
            check(sha256(script).hexdigest() == pin and b"gbw_calls_v1" in script,
                  f"Invalid packaged Bird ID script: {flavor}")
            check(all(key not in script.upper() for key in (b"D770CEF9B796C4AF", b"82569A0F4E9DDC34")),
                  f"Packaged Bird ID still controls Focus: {flavor}")
        z.extractall(folder)
    return catalog


def make_runner(base, root, variant, game, tequila):
    # Use the unit-test fixture without its fake stock pool. The installer must
    # create and remove its own junction on VODKA and never create one on LMB.
    shutil.copytree(base, root, ignore=shutil.ignore_patterns("data", "vodka.exe", "vise-bundle.json"))
    if variant == "tequila":
        for name in TEQUILA_FILES:
            shutil.copyfile(plain(tequila / name), root / name)
    else:
        (root / (variant + ".exe")).write_bytes(b"fixture")
        lmb = variant.startswith("larp")
        bundle = dict(version="1.1.0" if lmb else "0.9.5", target_build="1.0.2.1", platform="windows-x64")
        (root / "vise-bundle.json").write_bytes(k.encode(bundle))
        if lmb:
            (root / "larp_runtime.dll").write_bytes(b"fixture")
            if variant == "larp":
                (root / "larp-game-dir.txt").write_text(f'"{game}"\n', encoding="utf-8-sig")
            # The other LMB variant covers an unconfigured first launch.
    (root / "plugins/Other.asi").write_bytes(b"other mod")
    (root / "scripts/.data").mkdir()
    (root / "scripts/.data/Other.json").write_bytes(b'{"settings":42}')
    check(not os.path.lexists(root / "data/ttdb"), "Fixture must not supply the stock pool")


def receipt(root, records, archive=None):
    if archive is None:
        return records
    return {"root": str(root), "archive": archive, "ids": {n: stamp(root / n) for n in records}}


def verify(root, baseline, records, record, archive, game, vodka):
    actual = snapshot(root)
    permitted = set(baseline) | set(records) | {record}
    if vodka:
        permitted.update(("data/ttdb", k.LINK_RECORD))
        check(actual["data/ttdb"][0] == "link" and (root / k.STORE).samefile(game / k.STORE),
              "Wrong stock pool junction")
        check(Path(json.loads((root / k.LINK_RECORD).read_bytes())["target"]) == game / "data/ttdb",
              "Wrong pool receipt")
    check(set(actual) == permitted, f"Unexpected file difference: {set(actual) ^ permitted}")
    check(all(actual[n] == value for n, value in baseline.items()), "Unrelated file or backup changed")
    check(all(actual[n][1] == digest for n, digest in records.items()), "Installed bytes differ from package")
    check(json.loads((root / record).read_bytes()) == receipt(root, records, archive), "Wrong receipt")
    return actual


def run_case(work, package, game, tequila, variant, catalog, previous, env, fresh):
    native, vodka = variant == "tequila", variant.startswith("vodka")
    flavor = "native" if native else "standard"
    records = {relative(n): item[1] for n, item in catalog[flavor].items()}
    old = previous[flavor]
    archive = catalog["archive"] if native else None
    record = NATIVE_RECEIPT if native else k.RECEIPT
    root = work / variant
    make_runner(work / "fixture", root, variant, game, tequila)
    baseline = snapshot(root)
    output = work / (variant + ".log")

    def enter(action, label, *, refused=False, source=package, confirm=True):
        check(plain(root).parent == work and plain(source).parent == work and root != source,
              "Only isolated launcher and ZIP folders may be used")
        check(not (root / "vise.log").exists(), "Unexpected session evidence")
        before = snapshot(root) if refused else None
        program = plain(source / (action + ".bat"))
        args = [program, "--plain", "--runner", root, "--game", game]
        # Always choose an isolated path explicitly, even if live installations appear in the list.
        answer = "Y" if confirm else "N"
        selection = f"M\n{root}\n{answer}\n".encode("utf-8")
        child = subprocess.run(args, cwd=source, env=env, input=selection, timeout=900,
                               stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                               creationflags=subprocess.CREATE_NO_WINDOW)
        with output.open("ab") as log:
            log.write(f"\n--- {label} [{child.returncode}] ---\n".encode() + child.stdout)
        done = bool(re.search(rb"(?m)^DONE\.", child.stdout))
        if refused:
            check(child.returncode != 0 and not done and b"STOPPED" in child.stdout
                  and b"STOPPED by an error" not in child.stdout and before == snapshot(root),
                  f"Unsafe failure handling: {label}, see {output}")
        else:
            check(child.returncode == 0 and done and b"STOPPED" not in child.stdout,
                  f"Player operation failed: {label}, see {output}")
        check(not os.path.lexists(root / ".gbw-transaction"), f"Unfinished transaction: {label}")
        if b"Confirm [y/N]" in child.stdout and confirm:
            check((source / "Install.log").is_file(), f"Missing diagnostics after {label}")
        check(not any(source.glob("Work-*")), f"Unclean local workspace after {label}")
        check(not any(Path(env["TEMP"]).iterdir()), f"System profile changed after {label}")
        print(f"PASS {variant} {label}", flush=True)

    def installed():
        return verify(root, baseline, records, record, archive, game, vodka)

    def upgrade(label, before, saved):
        directory = package / "Backups"
        existing = set(directory.glob("Kingfisher-backup-*"))
        enter("Install", label)
        backups = set(directory.glob("Kingfisher-backup-*")) - existing
        check(len(backups) == 1, "Expected a single verified upgrade backup")
        backup, = backups
        copied = snapshot(backup)
        check({n: v[1] for n, v in copied.items()} == before | {record: sha256(saved).hexdigest()},
              "Upgrade backup incomplete or modified")
        check(not any(root.glob("Kingfisher-backup-*")), "Upgrade stored a backup outside the ZIP folder")

    enter("Install", "decline installation", refused=True, confirm=False)
    enter("Install", "fresh")
    first = installed()
    enter("Uninstall", "decline removal", refused=True, confirm=False)
    enter("Install", "repeat")
    check(installed() == first, "Repeated installation replaced files")
    for label in ("uninstall", "repeat uninstall"):
        enter("Uninstall", label)
        check(snapshot(root) == baseline, "Uninstall changed another file or left a GBW component")
    enter("Install", "reinstall")
    installed()

    # Recreate the previous layout in the same isolated runner. Retain the
    # junction just created by the real player entry point, if applicable.
    for name in (*records, record):
        plain(root / name).unlink()
    for name, data in old.items():
        path = k.checked(root, name)
        path.parent.mkdir(parents=True, exist_ok=True)
        with path.open("xb") as f:
            f.write(data)
    before = {n: sha256(data).hexdigest() for n, data in old.items()}
    saved = k.encode(receipt(root, before, OLD_ARCHIVE if native else None))
    (root / record).write_bytes(saved)
    calls = {"gbw_calls_v1": ["28,10,12,14\n63,-12.3,15,16\n"]}
    journal = JOURNAL if native else "scripts/.data/KingfisherBirdID.json"
    (root / journal).write_bytes(k.encode(calls))
    baseline[journal] = snapshot(root)[journal]
    verify(root, baseline, before, record, OLD_ARCHIVE if native else None, game, vodka)
    upgrade("upgrade from v19" if native else "upgrade from alpha.12", before, saved)
    if native:
        check(json.loads((root / SUCCESSOR).read_bytes()) == calls, "Lost v19 Bird ID locations")
        baseline[SUCCESSOR] = snapshot(root)[SUCCESSOR]
    upgraded = installed()
    enter("Install", "repeat after upgrade")
    check(installed() == upgraded, "Reinstall disturbed the backup or upgraded files")

    if native:
        # The v19 journal still exists. Give v20 different calls and noncanonical
        # formatting so even a lossless-looking reserialization will be detected.
        for previous in (V20_ARCHIVE, NO_FOCUS):
            before, changes = original_v20(records, archive, previous)
            for name, content in changes.items():
                plain(root / name).write_bytes(content)
            saved = k.encode(receipt(root, before, previous))
            plain(root / record).write_bytes(saved)
            calls20 = {"gbw_calls_v1": ["64,-4.500,22,0\n", "62,13,23.0,14\n64,-4.500,22,0\n"]}
            plain(root / SUCCESSOR).write_bytes(json.dumps(calls20, indent=2).encode() + b"\n")
            baseline[SUCCESSOR] = snapshot(root)[SUCCESSOR]
            old_disk = verify(root, baseline, before, record, previous, game, vodka)
            upgrade(f"upgrade {previous[:8]} without replacing its journal", before, saved)
            upgraded = installed()
            check({n for n in old_disk if old_disk[n] != upgraded[n]} == {*changes, record},
                  "The v20 update replaced another component, user journal or backup")
            enter("Install", "repeat after v20 upgrade")
            check(installed() == upgraded, "Repeated v20 upgrade changed files")

    # Keep the original NTFS ID when restoring the modified test file.
    plugin = plain(root / k.PLUGIN)
    spare = work / (variant + ".original")
    plugin.rename(spare)
    plugin.write_bytes(b"player edit")
    enter("Install", "protect edited file on install", refused=True)
    enter("Uninstall", "protect edited file on uninstall", refused=True)
    spare.replace(plugin)
    check(installed() == upgraded, "Restored fixture changed")
    check(not (fresh / "Backups").exists(), "Fresh ZIP inherited a previous setup backup")
    enter("Uninstall", "remove upgrade from a fresh extraction", source=fresh)
    check(snapshot(root) == baseline, "Uninstall must retain backups, settings and history")
    plugin.write_bytes(b"unknown existing plugin")
    enter("Install", "reject unowned collision", refused=True)
    enter("Uninstall", "preserve unowned collision", refused=True)
    plugin.unlink()
    if native:
        (root / "native").mkdir()
        (root / "native/tequila.exe").write_bytes(b"incompatible native child")
        enter("Install", "preserve incompatible bundle", refused=True)
    elif variant == "vodka":
        damaged = work / "damaged"
        shutil.copytree(package, damaged)
        (damaged / relative(catalog["standard"][k.PLUGIN][0])).write_bytes(b"corrupted")
        enter("Install", "reject damaged ZIP contents", refused=True, source=damaged)
        import _winapi
        trap = work / "other mod"
        trap.mkdir()
        (trap / "keep").write_bytes(b"unrelated")
        safe = snapshot(trap)
        platform = root / "mods/platform"
        if platform.exists():
            plain(platform).rename(work / "retired fixture directories")
        plain(root / "mods")
        _winapi.CreateJunction(str(trap), str(platform))
        enter("Install", "reject redirected target", refused=True)
        check(snapshot(trap) == safe, "Redirected folder changed")
        check(platform.resolve(strict=True) == trap, "Fixture junction changed")
        platform.rmdir()  # Remove only the test junction, never the target.
        (root / "audio.rpf").write_bytes(b"fixture game directory")
        enter("Install", "reject game directory", refused=True)
        enter("Uninstall", "reject game directory on uninstall", refused=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__, allow_abbrev=False)
    parser.add_argument("--jobs", type=int, default=1, choices=range(1, len(RUNNERS) + 1))
    for name in ("zip", "work", "game", "tequila"):
        parser.add_argument("--" + name, type=Path, required=True)
    args = parser.parse_args()
    check(os.name == "nt", "The player package requires Windows")
    game, tequila, archive = map(plain, (args.game, args.tequila, args.zip))
    work = Path(os.path.abspath(args.work))
    check(not os.path.lexists(work) and plain(work.parent) == work.parent, "Use a new work directory")
    check(not any(work.is_relative_to(p) for p in (game, tequila))
          and not any((p / "vise_core.dll").exists() for p in work.parents), "Choose an isolated directory")
    check(not any(re.search(r'[&|<>%!^"\r\n]', str(p)) for p in (work, game)), "Unsafe BAT argument")
    check(k.outside_game(work) == work and archive.is_file(), "Check ZIP and work paths")
    inputs = [plain(game / n) for n in STOCK] + [plain(tequila / n) for n in TEQUILA_FILES] + [archive]
    source_ids = {p: stamp(p) for p in inputs}
    previous = legacy_payloads()
    work.mkdir()
    package = work / "player files"
    catalog = extract(archive, package)
    print("ZIP SHA-256", k.digest(archive), flush=True)
    template = work / "fixture"
    template.mkdir()
    fixture(template)
    (work / "game_scarlett_master.exe").touch()  # A stray EXE in the enclosing downloads folder.

    def exercise(index):
        # Each worker uses its own extraction, profile and diagnostics. All
        # variants exercise the same ZIP through its original batch files.
        folder = package if not index else work / f"files {index}"
        if index:
            check(extract(archive, folder) == catalog, "The package changed between variants")
        fresh = work / f"fresh-{index}"
        check(extract(archive, fresh) == catalog, "The package changed before the fresh extraction")
        profile = work / f"profile-{index}"
        profile.mkdir()
        env = os.environ.copy()
        for key in ("VISE_GAME_DIR", "LARP_GAME_DIR", "VISE_ROOT_DIR", "VICERPF_NAMES"):
            env.pop(key, None)
        for key in ("USERPROFILE", "HOME", "LOCALAPPDATA", "APPDATA", "TEMP", "TMP", "TMPDIR"):
            env[key] = str(profile)
        for variant in RUNNERS[index::args.jobs]:
            run_case(work, folder, game, tequila, variant, catalog, previous, env, fresh)
        check(not (profile / "GrandBirdWatch/tables").exists(), "Unexpected persistent table cache")

    try:
        with ThreadPoolExecutor(max_workers=args.jobs) as workers:
            list(workers.map(exercise, range(args.jobs)))
    finally:
        check(all(stamp(p) == s for p, s in source_ids.items()), "Read-only input changed during the test")
    print("PASS 7 isolated offline player installations. No running session was tested.")


if __name__ == "__main__":
    main()
