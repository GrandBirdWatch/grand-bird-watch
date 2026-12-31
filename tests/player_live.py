"""Simulate running games against one extracted player ZIP, without a game or VISE.

Use --package <extracted folder> --work <new directory>. The supplied package
stays read-only. All host files, process snapshots, logs and watcher events are
fixtures. The seven mounted tables use their patch bytes in place of stock data.
"""
import argparse
from dataclasses import replace
from hashlib import sha256
from importlib import import_module
import json
import os
from pathlib import Path
import runpy
import shutil
import stat
import subprocess
import sys
from unittest.mock import patch
from zipfile import ZipFile


HERE = Path(__file__).resolve().parent


def check(condition, message):
    if not condition:
        raise AssertionError(message)


def plain(path):
    p = Path(os.path.abspath(path))
    check(p.resolve(strict=True) == p and all(
        not parent.lstat().st_file_attributes & stat.FILE_ATTRIBUTE_REPARSE_POINT
        for parent in (p, *p.parents)), f"Refusing redirected path: {p}")
    return p


def snapshot(root):
    files = {}
    stack = [root]
    while stack:
        for file in stack.pop().iterdir():
            s = file.lstat()
            check(not s.st_file_attributes & stat.FILE_ATTRIBUTE_REPARSE_POINT, f"Link appeared: {file}")
            if file.is_dir():
                stack.append(file)
            else:
                check(s.st_nlink == 1, f"Linked file: {file}")
                files[file.relative_to(root).as_posix()] = (
                    s.st_ino, s.st_mtime_ns, sha256(file.read_bytes()).hexdigest())
    return files


class Clock:
    """Deliver a watcher callback only after the first unconfirmed poll."""
    def __init__(self, callback):
        self.now = 0.0
        self.callback = callback

    def monotonic(self):
        return self.now

    def sleep(self, delay):
        check(self.now < 60, "Unexpected unbounded polling")
        if self.now == 0:
            self.callback()
        self.now += delay


def exercise(package, work, exe, player, live, helpers, catalog):
    k, session = player.k, player.S
    root, game = work / Path(exe).stem, work / "game"
    native = exe == session.TEQUILA
    version = player.NATIVE_VERSION if native else catalog["version"]
    layout = catalog["native" if native else "standard"]
    desired = {n: field[1] for n, field in layout.items()}
    record = root / (player.NATIVE_RECEIPT if native else k.RECEIPT)
    log = root / "vise.log"
    shutil.copytree(work / "base", root, ignore=shutil.ignore_patterns("data", "vodka.exe"))
    (root / exe).write_bytes(b"fake runner")
    (root / "vise-bundle.json").write_bytes(k.encode(dict(version="1.2.2", target_build="1.0.2.1")))
    if exe in session.LMB_EXES:
        (root / "larp_runtime.dll").write_bytes(b"native LMB")
        (root / "larp-game-dir.txt").write_text(str(game), encoding="utf-8-sig")
    host_hashes = {}
    if native:
        for name in player.NATIVE_HOST:
            file = player.tx.safe(root, name)
            file.parent.mkdir(exist_ok=True, parents=True)
            file.write_bytes(("mock host " + name).encode())
            host_hashes[name] = k.digest(file)
    image = root / ("native/tequila.exe" if native else exe)
    journal = root / "scripts/.data/player.json"
    journal.parent.mkdir()
    journal.write_bytes(b'{"settings":42}')
    proc = session.Process(712, image, 123, (image, root / "vise_core.dll"))
    events = []
    backups = package / "Backups"
    previous_backups = set(backups.glob("Kingfisher-backup-*"))

    def run(removing=False, progress=lambda *_: None):
        check(plain(root).parent == work and plain(game).parent == work, "Fixture escaped work tree")
        current = session.session(root)
        check(current is not None and current.exe == image, "Test selected an offline or different runner")
        try:
            return player.run(package, root, None if removing else game, removing, current, progress)
        finally:
            check(not any(root.glob("Kingfisher-backup-*")), "Backup escaped the player package")
            check(not any(package.glob("Work-*")), "Local workspace was not cleared")

    def preserved(reason, *, removing=False, progress=lambda *_: None):
        before = snapshot(root)
        try:
            run(removing, progress)
        except ValueError as exc:
            check(reason.lower() in str(exc).lower(), f"Unexpected refusal for {reason}: {exc}")
        else:
            raise AssertionError(f"Expected refusal: {reason}")
        check(before == snapshot(root) and not (root / ".gbw-transaction").exists(),
              f"Unexpected changes on refusal: {reason}")
        events.append("preserved: " + reason)

    def repeat():
        before = snapshot(root)
        check("Already installed" in run(), "Already active installation was not recognized")
        check(snapshot(root) == before, "Idempotent operation changed runner files")
        events.append("active, no writes")

    def append(text):
        with log.open("a", encoding="utf-8") as out:
            out.write(text + "\n")

    with (patch.object(session, "_processes", return_value=(proc,)) as query,
          patch.dict(player.NATIVE_HOST, host_hashes)):
        preserved("Live first installation unavailable")
        for name, (location, digest) in layout.items():
            src = player.tx.safe(package, location)
            dest = player.tx.put(root, name, src.read_bytes())
            check(k.digest(dest) == digest, f"Fixture byte mismatch: {name}")
        receipt = dict(desired)
        if native:
            receipt = {"root": str(root), "archive": catalog["archive"],
                       "ids": {n: player.stamp(root / n) for n in desired}}
        record.write_bytes(k.encode(receipt))
        process = helpers["fake_game"](root, desired, version, native)
        query.return_value = (process,)
        repeat()
        preserved("Live uninstall unavailable", removing=True)
        prior = log.read_bytes()
        append("[gbw-textures] standby" if native else "[vise-textures] unloaded cleanly")
        preserved("provider")
        log.write_bytes(prior)
        if native:
            log.write_bytes(prior.replace(b"native menu ready:", b"native menu pending:"))
            preserved("menu groups")
            log.write_bytes(prior.replace(b"Bird ID voice source ready", b"Bird ID voice source pending"))
            preserved("publish bird calls")
            log.write_bytes(prior)
            append("Kingfisher: Tequila ecology paused")
            preserved("ecology")
            log.write_bytes(prior)
            repeat()
            # The .5 code reads the original generation through two legacy
            # plugins. Both new ASIs must take ownership, with a new script.
            source = plain(HERE.parent / "dist/GBW-Bird-ID-Tequila-v20-no-focus/GrandBirdWatch-Tequila.zip")
            check(k.digest(source) == player.NO_FOCUS, "Old native archive changed")
            old = dict(desired)
            with ZipFile(source) as z:
                for name in (*player.LEGACY_PLUGINS, player.PHONE):
                    (root / name).write_bytes(z.read(name))
                    old[name] = k.digest(root / name)
            receipt = {"root": str(root), "archive": player.NO_FOCUS,
                       "ids": {n: player.stamp(root / n) for n in old}}
            record.write_bytes(k.encode(receipt))
            process = helpers["fake_game"](root, old, "0.8.0-alpha.10+tequila.5", True)
            query.return_value = (process,)
            first = snapshot(root)

            def switch_native():
                check(json.loads(record.read_bytes()) == receipt, "Native receipt committed before handover")
                mapped = tuple(helpers["shadow"](root, n, 30, process.pid) for n in player.LEGACY_PLUGINS)
                query.return_value = (replace(process, modules=(*process.modules, *mapped)),)
                append("reloaded plugin 'GBWPhone8.asi'\nreloaded plugin 'Kingfisher.asi'\n"
                       f"Kingfisher: {version} spawn TLS slot 0 (Tequila PC) pid={process.pid}\n"
                       "Kingfisher: VISE debug menu ready\n"
                       "Kingfisher: native menu ready: 4 sections, 500 m finder, phone tab 9\n"
                       "Kingfisher: Bird ID voice source ready gbw:bird_calls_7\n"
                       "Kingfisher: plumage mask=FFF provider=serving generation=42\n"
                       "Kingfisher: Tequila ecology enabled, 4 models and 12 textures\n"
                       "GBWPhone8: 4 rows attached to kingfisher_debug\nGBWPhone8: phone status received\n"
                       "KingfisherBirdID: unloaded scanner=20\n" + helpers["phone"]())

            clock = Clock(switch_native)
            with patch.object(live, "time", clock):
                check("Updated" in run() and clock.now > 0, "Native upgrade skipped handover")
            check(json.loads(record.read_bytes())["archive"] == catalog["archive"], "Missing native receipt")
            player.tx.verify(root, desired)
            backup, = set(backups.glob("Kingfisher-backup-*")) - previous_backups
            player.tx.verify(backup, old)
            last = snapshot(root)
            check({n for n in first if last.get(n) != first[n]} ==
                  {*player.LEGACY_PLUGINS, player.PHONE, record.name, "vise.log"}, "Unexpected native edit")
            events.append("verified .5 handover to the new controller, app and phone rows")
            repeat()
            return events

        # The controller and app each have a distinct, owned previous build.
        # Their code is never executed. The simulated game maps the old shadow.
        def seed(*names):
            old = dict(desired)
            for name in names:
                file = root / name
                file.write_bytes(file.read_bytes() + b"\n-- mock previous build\n")
                old[name] = k.digest(file)
            record.write_bytes(k.encode(old))
            return old

        old = seed(k.PLUGIN, k.PHONE)
        process = helpers["fake_game"](root, old, "previous")
        query.return_value = (process,)
        prior = log.read_bytes()
        log.write_bytes(prior.replace(b"enable_plugin_watch=true", b"enable_plugin_watch=false"))
        preserved("enable_plugin_watch")
        log.write_bytes(prior.replace(b"enable_luau_watch=true", b"enable_luau_watch=false"))
        preserved("enable_luau_watch")
        log.write_bytes(prior)

        def change_session(stage, _message):
            if stage == 2:
                query.return_value = (replace(process, ticks=process.ticks + 1),)

        preserved("session changed", progress=change_session)
        query.return_value = (process,)
        prior_files = snapshot(root)

        def confirm():
            check(json.loads(record.read_bytes()) == old, "Committed before watcher confirmation")
            new_shadow = helpers["shadow"](root, k.PLUGIN, 21, process.pid)
            query.return_value = (replace(process, modules=(*process.modules, new_shadow)),)
            host = "LMB native" if exe in session.LMB_EXES else "Vodka"
            append("reloaded plugin 'Kingfisher.asi'\n"
                   f"Kingfisher: {version} spawn TLS slot 0 ({host}) pid={process.pid}\n"
                   "Kingfisher: VISE debug menu ready\n"
                   "Kingfisher: plumage mask=FFF provider=serving generation=42\n"
                   "KingfisherBirdID: unloaded scanner=20\n" + helpers["phone"]())

        clock = Clock(confirm)
        with patch.object(live, "time", clock):
            check("Updated" in run() and clock.now > 0, "Switch did not wait for both new registrations")
        check(json.loads(record.read_bytes()) == desired, "New receipt did not commit")
        player.tx.verify(root, desired)
        after = snapshot(root)
        for name, value in prior_files.items():
            if name not in {record.name, "vise.log", k.PLUGIN, k.PHONE}:
                check(after[name] == value, f"Unrelated file changed: {name}")
        backup, = set(backups.glob("Kingfisher-backup-*")) - previous_backups
        player.tx.verify(backup, old)
        check(json.loads((backup / record.name).read_bytes()) == old, "Incorrect upgrade backup")
        events.append("controller and phone switched after independent watcher receipts")
        repeat()

        # Withhold the next phone registration. Verify a real staged switch and
        # its on-disk rollback independently of the unresolved live ownership.
        before_timeout = seed(k.PHONE)
        saved = snapshot(root)

        def pending():
            check(k.digest(root / k.PHONE) == desired[k.PHONE] and
                  json.loads(record.read_bytes()) == before_timeout,
                  "Expected the new script and the previous receipt while waiting")

        clock = Clock(pending)
        with patch.object(live, "time", clock):
            try:
                run()
            except ValueError as exc:
                check("did not confirm" in str(exc) and "Disk rollback verified" in str(exc),
                      f"Wrong timeout cause: {exc}")
            else:
                raise AssertionError("A stale registration incorrectly completed the upgrade")
        check(clock.now >= live.TIMEOUT, "Missing watcher timeout")
        player.tx.verify(root, before_timeout)
        recovered = snapshot(root)
        check(all(recovered[n] == v for n, v in saved.items() if n != k.PHONE),
              "Recovery disturbed a previous file or backup")
        check((root / ".gbw-transaction").is_dir(), "Missing recovery evidence after uncertain live ownership")
        events.append("timeout, disk rollback verified, live ownership unresolved")
        return events


def main():
    parser = argparse.ArgumentParser(description=__doc__, allow_abbrev=False)
    parser.add_argument("--package", type=Path, required=True)
    parser.add_argument("--work", type=Path, required=True)
    args = parser.parse_args()
    check(os.name == "nt", "The player package uses Windows file attributes")
    package = plain(args.package)
    work = Path(os.path.abspath(args.work))
    check(not os.path.lexists(work) and plain(work.parent) == work.parent
          and not work.is_relative_to(package), "Choose a fresh directory outside the package")
    for root in (package, work.parent):
        check(not any((p / n).exists() for p in (root, *root.parents)
                      for n in ("vise_core.dll", "audio.rpf", "packs.rpf", "common.rpf")),
              "Do not use a game or real VISE directory")
    setup = plain(package / "setup")
    sys.dont_write_bytecode = True
    sys.path.insert(0, str(setup))
    player, live = import_module("install"), import_module("live")
    # Only import test helpers after the packaged product modules are pinned.
    # The unit tests normally prepend their own development paths.
    with patch.object(sys, "path", list(sys.path)):
        fixtures = runpy.run_path(str(HERE / "test_install.py"))
        helpers = runpy.run_path(str(HERE / "test_live_setup.py"))
    for name in ("install", "live", "setup", "manage", "deploy", "flock", "textures",
                 "transaction", "table_delta", "bases"):
        check(plain(sys.modules[name].__file__) == setup / (name + ".py"), f"Mixed source module: {name}")
    check(helpers["live"] is live and fixtures["k"] is helpers["k"] is player.k,
          "Fixture modules differ from the supplied player package")
    read_catalog = player.read_catalog

    def mounted(folder):
        # Keep the package's byte-for-byte validation. Model the seven already
        # mounted tables with the verified delta bytes, never the game's files.
        catalog = read_catalog(folder)
        for key in ("standard", "native"):
            deltas = [entry for entry in catalog[key].values() if entry[0].startswith("resources/deltas/")]
            check(len(deltas) == 7, f"Unexpected shared table count: {key}")
            for entry in deltas:
                entry[1] = catalog["hashes"][entry[0]]
        return catalog

    catalog = mounted(package)
    check(len(player.S.RUNNERS) == 7, "Expected seven launcher variants")
    work.mkdir()
    base = work / "base"
    base.mkdir()
    fixtures["fixture"](base)
    game = work / "game"
    (game / player.k.STORE).parent.mkdir(parents=True)
    for name in (player.S.EXE, "audio.rpf", player.k.STORE):
        (game / name).write_bytes(b"simulated original")
    stock = snapshot(game)
    report = {"catalog": player.CATALOG, "simulated": True, "variants": {}}
    env = {name: str(work) for name in ("APPDATA", "LOCALAPPDATA", "TEMP", "TMP")}
    env.update(VISE_GAME_DIR="", LARP_GAME_DIR="")
    with (patch.dict(os.environ, env), patch.object(player, "read_catalog", mounted),
          patch.object(subprocess, "Popen", side_effect=AssertionError("No external tools in this test"))):
        for exe in player.S.RUNNERS:
            events = exercise(package, work, exe, player, live, helpers, catalog)
            check(snapshot(game) == stock, "Simulated stock file changed")
            report["variants"][exe] = events
            (work / "results.json").write_text(json.dumps(report, indent=2), encoding="utf-8")
            print("PASS", exe, *events, sep=" | ", flush=True)
    print("PASS simulated sessions only. No game, launcher or external loader was used.")


if __name__ == "__main__":
    main()
