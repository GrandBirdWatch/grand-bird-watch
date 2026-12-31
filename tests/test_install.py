"""Installer tests with synthetic files. No game, VISE, compiler or network needed."""
from contextlib import redirect_stdout
from io import StringIO
import json
import os
from pathlib import Path
import posixpath
import re
import sys
import tempfile
import unittest
from unittest.mock import patch
from zipfile import ZipFile

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
import manage as k


def fixture(root):
    (root / "vise-bundle.json").write_text(json.dumps(dict(version="0.9.5", target_build="1.0.2.1")))
    for name in ("vodka.exe", "xinput1_4.dll", "vise_core.dll", "plugins/vise-vfs.asi",
                 "plugins/vise-menu.asi", "plugins/vise-luau.asi", "plugins/vise-textures.asi",
                 "profiles/1.0.2.1.json", "profiles/natives.1.0.2.1.json",
                 "scripts/lib/game_ui.luau", "scripts/lib/prompt_helpers.luau",
                 "scripts/lib/list_menu_helpers.luau", "scripts/lib/ui_kit.luau",
                 "scripts/lib/ui_kit_draw.luau", "scripts/lib/ui_kit_input.luau",
                 "scripts/lib/ui_kit_font.luau", "scripts/lib/ui_kit_atlas.png", k.STORE, "scripts/other.luau"):
        path = root / name
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_bytes(b"keep")


class Installer(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.addCleanup(self.tmp.cleanup)
        self.runner = Path(self.tmp.name).resolve() / "Runner with spaces"
        self.runner.mkdir()
        fixture(self.runner)
        self.pkg = self.runner.parent / "local"
        for name in k.ALL:
            path = self.pkg / name
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_bytes(name.encode())
        self.cache = self.runner.parent / "cache"
        self.enterContext(patch.object(k.table_delta, "cache", return_value=self.cache))
        fake_bases = {n: k.table_delta.remember(b"fixture") for n in k.table_delta.BASES}
        self.enterContext(patch.dict(k.table_delta.BASES, fake_bases))
        self.seal()
        self.enterContext(redirect_stdout(StringIO()))
        self.enterContext(patch.object(k.subprocess, "check_output", return_value=b""))

    def seal(self):
        for n in k.table_delta.BASES:
            dest = self.pkg / k.packed_path(n)
            dest.parent.mkdir(exist_ok=True)
            dest.write_bytes(k.table_delta.encode(b"fixture", b"fixture" + (self.pkg / n).read_bytes()))
        files = {n: k.digest(self.pkg / k.packed_path(n)) for n in k.ALL}
        (self.pkg / k.MANIFEST).write_bytes(k.encode(files))

    def call(self, mode, grid=False):
        k.manage(mode, self.runner, self.pkg, grid)

    def native_lmb(self):
        root = self.runner
        (root / "vodka.exe").rename(root / "larp.exe")
        (root / "larp_runtime.dll").write_bytes(b"runtime")
        (root / "vise-bundle.json").write_bytes(k.encode({"version": "1.1.0", "target_build": "1.0.2.1"}))
        game = root.parent / "stock folder"
        game.mkdir()
        (root / "data").rename(game / "data")
        (root / "larp-game-dir.txt").write_text(f'"{game}"\n', encoding="utf-8-sig")
        self.enterContext(patch.object(k.os, "getenv", return_value=None))
        return game

    def test_native_lmb_uses_root_and_hot_updates_only_owned_plugin(self):
        game = self.native_lmb()
        stale = self.runner / "bin"
        stale.mkdir()
        fixture(stale)
        with self.assertRaisesRegex(ValueError, "Native LMB"):
            k.manage("check-deps", stale)
        self.call("check-deps")
        k.manage("install", self.runner, self.pkg, grid=True, game=game)
        before = k.verified(self.runner, k.RECEIPT)
        (self.pkg / k.PLUGIN).write_bytes(b"dual image")
        self.seal()
        with patch.object(k.subprocess, "check_output", return_value=b'"larp.exe"'):
            self.call("hot")
            self.call("hot")
            self.call("check")
            with self.assertRaisesRegex(ValueError, "runner is active"):
                self.call("remove")
        after = k.verified(self.runner, k.RECEIPT)
        self.assertEqual({n for n in after if before[n] != after[n]}, {k.PLUGIN})
        self.assertFalse((self.runner / "data/ttdb").exists())
        self.assertFalse((self.runner / k.LINK_RECORD).exists())
        self.assertEqual((game / k.STORE).read_bytes(), b"keep")
        self.assertFalse((stale / k.PLUGIN).exists())

    def test_lmb_alternate_hint_and_first_install_before_launcher_configuration(self):
        game = self.native_lmb()
        hint = self.runner / "game-dir.txt"
        (self.runner / "larp-game-dir.txt").rename(hint)
        self.assertEqual(k.lmb_game_root(self.runner), game)
        hint.unlink()
        self.assertIsNone(k.pool_location(self.runner, game))
        with self.assertRaisesRegex(ValueError, "Missing native LMB"):
            k.pool_location(self.runner)

    def test_lmb_ambiguity_and_conflicting_pool_fail_before_publish(self):
        game = self.native_lmb()
        other = self.runner.parent / "foreign"
        (other / k.STORE).parent.mkdir(parents=True)
        (other / k.STORE).write_bytes(b"another")
        env = {"VISE_GAME_DIR": str(other), "LARP_GAME_DIR": str(game)}
        with patch.object(k.os, "getenv", side_effect=env.get):
            with self.assertRaisesRegex(ValueError, "another game"):
                k.manage("doctor", self.runner, self.pkg, game=game)
        (self.runner / "larp_runtime.dll").unlink()
        with self.assertRaisesRegex(ValueError, "Missing larp_runtime.dll"):
            self.call("check-deps")
        (self.runner / "vodka.exe").write_bytes(b"ambiguous")
        with self.assertRaisesRegex(ValueError, "Select one runner"):
            self.call("check-deps")
        self.assertFalse((self.runner / k.RECEIPT).exists())

    def test_lmb_pid_rejects_other_folders_and_previous_log(self):
        self.native_lmb()
        log = self.runner / "vise.log"
        log.write_text("Kingfisher: old spawn TLS slot 1 (LMB native) pid=9")
        ticks = log.stat().st_mtime_ns // 100 + 621355968000000000
        paths = [self.runner / "vodka.exe", self.runner / "bin/larp.exe", self.runner / "larp-launcher.exe"]
        wrong = "".join(f"9|{ticks}|{path}\n" for path in paths)
        right = f"24|{ticks}|{self.runner / 'larp.exe'}\n"
        future = f"25|{ticks + 1}|{self.runner / 'larp.exe'}\n"
        with patch.object(k.subprocess, "CREATE_NO_WINDOW", 0, create=True), \
                patch.object(k.subprocess, "check_output", return_value=(wrong + future).encode()) as proc:
            with self.assertRaisesRegex(ValueError, "No unique running LMB"):
                k.runner_pid(self.runner)
            proc.return_value = (wrong + right).encode()
            self.assertEqual(k.runner_pid(self.runner), 24)
            self.assertIn("Get-Process -Name larp ", proc.call_args.args[0][-1])

    def test_default_and_grid(self):
        for grid in (False, True):
            self.call("doctor", grid)
            self.call("install", grid)
            self.call("check")
            self.assertEqual((self.runner / k.GRID[0]).exists(), grid)
            self.assertTrue((self.runner / k.PERCH).is_file())
            with self.assertRaises(ValueError):
                self.call("install")
            self.call("remove")
            self.assertEqual((self.runner / "scripts/other.luau").read_bytes(), b"keep")
            self.assertFalse(any((self.runner / n).exists() for n in k.ALL))

    @unittest.skipUnless(sys.platform == "win32", "Windows junction")
    def test_external_pool_link(self):
        game = self.runner.parent / "stock"
        (game / k.STORE).parent.mkdir(parents=True)
        (game / k.STORE).write_bytes(b"stock")
        (self.runner / k.STORE).unlink()
        (self.runner / k.STORE).parent.rmdir()
        (self.runner / "data/ttdb").rmdir()
        k.manage("install", self.runner, self.pkg, game=game)
        self.assertTrue((self.runner / k.STORE).samefile(game / k.STORE))
        self.call("remove")
        self.assertFalse((self.runner / "data/ttdb").exists())
        self.assertEqual((game / k.STORE).read_bytes(), b"stock")

    def test_dependency_check_reports_disabled_and_missing_files_before_install(self):
        self.call("check-deps")
        manifest = self.runner / "vise-bundle.json"
        manifest.write_text("[]", encoding="utf8")
        (self.runner / "xinput1_4.dll").rename(self.runner / "xinput1_4.dll.off")
        (self.runner / "scripts/lib/game_ui.luau").unlink()
        disabled = self.runner / "plugins/.disabled"
        disabled.mkdir()
        (self.runner / "plugins/vise-textures.asi").rename(disabled / "vise-textures.asi")
        with self.assertRaises(ValueError) as caught:
            self.call("install")
        for detail in ("Invalid vise-bundle.json", "Disabled xinput1_4.dll",
                       "Disabled plugins/vise-textures.asi", "Missing scripts/lib/game_ui.luau"):
            self.assertIn(detail, str(caught.exception))
        self.assertFalse((self.runner / k.RECEIPT).exists())
        self.assertFalse((self.runner / k.PLUGIN).exists())

    def test_dependency_check_accepts_supported_vise_update(self):
        manifest = self.runner / "vise-bundle.json"
        bundle = {"version": "0.9.7", "target_build": "1.0.2.1", "platform": "windows-x64"}
        manifest.write_text(json.dumps(bundle), encoding="utf8")
        self.call("check-deps")
        for version in ("0.9.5", "0.9.6", "0.9.10", "0.10.0", "1.0.0", "v0.9.5+win"):
            self.assertTrue(k.supported_vise(version))
        for version in ("0.9.4", "0.9.5-rc.1", "0.9", "bad", None, 7):
            self.assertFalse(k.supported_vise(version))
        bundle["target_build"] = "2.0.0.0"
        manifest.write_text(json.dumps(bundle), encoding="utf8")
        with self.assertRaisesRegex(ValueError, "Wrong VISE bundle"):
            self.call("check-deps")

    def test_dependency_check_uses_profile_config_and_works_after_install(self):
        profile_dir = self.runner / "custom" / "profiles"
        profile_dir.parent.mkdir()
        (self.runner / "profiles").rename(profile_dir)
        cfg = self.runner / "vise.ini"
        cfg.write_text("[vise]\nprofiles_dir = custom/profiles\nplugins_dir = PLUGINS ; default\n"
                       "[luau]\nscripts_dir = ignored\n", encoding="utf8")
        self.call("install")
        self.call("check-deps")
        vfs_cfg = self.runner / "plugins/vise-vfs.ini"
        vfs_cfg.write_text('[vfs]\nenable_stream_overrides = off\nstream_dir = "test#mods"\n',
                           encoding="utf8")
        with self.assertRaisesRegex(ValueError, "enable_stream_overrides = true") as vfs_error:
            self.call("check-deps")
        self.assertIn("stream_dir = mods/stream", str(vfs_error.exception))
        (self.runner / "vise-vfs.ini").write_text("[vfs]\nenable_stream_overrides = true\n",
                                                  encoding="utf8")
        self.call("check-deps")
        with cfg.open("a", encoding="utf8") as f:
            f.write("[vise]\nscripts_dir = custom/scripts\n")
        with self.assertRaisesRegex(ValueError, "Set scripts_dir = scripts"):
            self.call("check-deps")

    def test_texture_conflicts(self):
        for name in ("mods/rpf/" + k.STORE, "mods/g/" + k.STORE, "plugins/texswap.asi"):
            path = self.runner / name
            path.parent.mkdir(parents=True, exist_ok=True)
            path.touch()
            with self.assertRaises(ValueError):
                self.call("doctor")
            path.unlink()
        (self.runner / "plugins/vise-textures.asi").unlink()
        with self.assertRaises(ValueError):
            self.call("install")

    @patch.object(k, "runner_pid", return_value=123)
    def test_texture_log(self, pid):
        from textures import TARGET_ALBEDOS
        self.call("install")
        log = self.runner / "vise.log"
        keys = list(TARGET_ALBEDOS.values())
        rows = ["swapped the chunk table of " + k.STORE, "served the keys of " + k.STORE]
        rows.extend(f"adding {key:016X} (texture)" for key in keys)
        rows.extend(f"read {key:016X}: bytes 0-8192" for key in keys[1:])
        log.write_text("Kingfisher: current spawn TLS slot 10 (Vodka) pid=123\n" +
                       "".join(f"[vise-textures] {row}\n" for row in rows))
        self.call("check-log")
        pid.return_value = 321
        with self.assertRaisesRegex(ValueError, "PID"):
            self.call("check-log")
        pid.side_effect = ValueError("No running VODKA process")
        with self.assertRaisesRegex(ValueError, "No running VODKA process"):
            self.call("check-log")
        pid.side_effect = None
        pid.return_value = 123
        with log.open("a") as f:
            f.write("vise_core bootstrap started\n")
        with self.assertRaises(ValueError):
            self.call("check-log")

    def test_grid_hot_update_is_scoped_to_one_pair(self):
        self.call("install", grid=True)
        grid = self.pkg / k.GRID[0]
        before = k.digest(self.runner / k.GRID[0])
        grid.write_bytes(b"same size replacement".ljust(grid.stat().st_size))
        after = k.sha256(b"fixture" + grid.read_bytes()).hexdigest()
        self.seal()
        with self.assertRaises(ValueError):
            self.call("update")
        with patch.object(k, "TITLE_ONLY_GRID", before), patch.object(k, "DESCRIPTION_GRID", after):
            self.call("update")
            self.call("check")
            self.assertEqual(k.digest(self.runner / k.GRID[0]), after)
            self.assertEqual((self.runner / k.PHOTO).read_bytes(), k.PHOTO.encode())

    def test_no_package_table_or_prey_replacement(self):
        self.assertEqual(len(k.table_delta.BASES), 7)
        self.assertFalse(set(k.ALL) & k.RETIRED)
        self.assertEqual({Path(p).suffix for p in k.PREY}, {".ztyp", ".zdr"})
        for name in k.table_delta.BASES:
            (self.pkg / name).unlink()
        self.call("install", grid=True)
        for n in k.table_delta.BASES:
            self.assertEqual((self.runner / n).read_bytes(), b"fixture" + n.encode())
        for p in self.cache.iterdir():
            p.unlink()
        self.call("update")
        self.call("remove")
        with self.assertRaisesRegex(ValueError, "table cache"):
            self.call("install")
        self.assertFalse((self.runner / k.RECEIPT).exists())

    def test_player_archive_shared_entries_and_notices(self):
        from installer import build as archive
        folder = self.runner.parent
        embedded = folder / "python-embed.zip"
        with ZipFile(embedded, "w") as runtime:
            runtime.writestr("python.exe", b"fixture runtime")
        reader = folder / "vicerpf.exe"
        reader.write_bytes(b"fixture")
        output = folder / "Windows-x64.zip"
        fake = ({"resources/deltas/grid.json": b"delta"}, {"standard": {}, "native": {}})
        with patch.object(archive, "PYTHON_SHA256", k.digest(embedded)), \
             patch.object(archive, "READER", {reader.name: k.digest(reader)}), \
             patch.object(archive, "payload", return_value=fake):
            archive.assemble(output, embedded, self.pkg, folder / "native.zip", reader)
        with ZipFile(output) as launcher:
            names = set(launcher.namelist())
            self.assertEqual({n for n in names if n.endswith((".cmd", ".bat"))}, {"Install.bat", "Uninstall.bat"})
            self.assertIn("setup/python/python.exe", names)
            self.assertIn("setup/easy.py", names)
            self.assertEqual(launcher.read("setup/launcher.py"), (archive.ROOT / "setup/launcher.py").read_bytes())
            self.assertNotIn(b"@catalog@", launcher.read("setup/install.py"))
            self.assertFalse(any(n.endswith((".zmt", ".rpf", ".ttpf")) for n in names))
            credits = {p.with_name(p.stem.split("-")[0] + ".md").relative_to(archive.ROOT).as_posix()
                       for p in (archive.ROOT / "assets/audio").glob("*/XC*.wav")}
            for name in credits | set(k.NOTICES) | {"README.md", "README.zh-CN.md", "VERSION"}:
                self.assertEqual(launcher.read(name), (archive.ROOT / name).read_bytes())
            for name in names:
                if name.endswith(".md"):
                    for link in re.findall(r'(?:(?:src|href)="|\]\()([^")]+)', launcher.read(name).decode("utf-8")):
                        if not link.startswith(("#", "https://", "http://")):
                            target = posixpath.join(posixpath.dirname(name), link.split("#")[0])
                            self.assertIn(posixpath.normpath(target), names, name)

    def test_player_payload_uses_local_tables_and_rejects_damaged_input(self):
        from installer import build as archive
        version = (archive.ROOT / "VERSION").read_text().strip()
        (self.pkg / "VERSION").write_text(version)
        with patch.object(k, "verify_scripts"):
            broken = self.runner.parent / "wrong.zip"
            broken.write_bytes(b"unknown")
            with self.assertRaisesRegex(ValueError, "Tequila"):
                archive.payload(self.pkg, broken, version)
            (self.pkg / k.packed_path(k.GRID[0])).write_bytes(b"damaged")
            with self.assertRaisesRegex(ValueError, "Missing or modified file"):
                archive.payload(self.pkg, broken, version)

    def test_legacy_migration(self):
        old = k.LEGACY[1]
        self.assertEqual(len(old), 30)
        for name in old:
            dest = self.runner / name
            dest.parent.mkdir(exist_ok=True, parents=True)
            dest.write_bytes(b"legacy" if name in k.RETIRED or name == k.PLUGIN else
                             (b"fixture" if name in k.table_delta.BASES else b"") + name.encode())
        records = k.hashes(self.runner, old)
        receipt = self.runner / k.RECEIPT
        receipt.write_bytes(k.encode(records))
        with patch.object(k.subprocess, "check_output", return_value=b'"vodka.exe"'):
            with self.assertRaisesRegex(ValueError, "runner is active"):
                self.call("update")
        with patch.object(k.os, "link", side_effect=OSError("bad disk")):
            with self.assertRaises(OSError):
                self.call("update")
        self.assertEqual(k.verified(self.runner, k.RECEIPT), records)
        self.assertFalse(any((self.runner / p).exists() for p in k.PREY))
        self.call("update")
        self.assertFalse(any((self.runner / p).exists() for p in k.RETIRED))
        self.assertTrue(all((self.runner / p).exists() for p in k.PREY))
        self.call("check")
        self.call("remove")

    def single_bird(self, grid):
        # The 0.7.0-beta.2 installer had six shared tables, eleven model
        # files, five stream extras and three textures, plus the launch files.
        self.assertEqual([len(paths) for paths in k.SINGLE], [28, 30])
        names = k.SINGLE[int(grid)]
        for name in names:
            path = self.runner / name
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_bytes(b"single:" + name.encode())
        records = k.hashes(self.runner, names)
        (self.runner / k.RECEIPT).write_bytes(k.encode(records))
        return records

    def test_single_bird_upgrade_keeps_grid_choice_and_requires_restart(self):
        for grid in (False, True):
            with self.subTest(grid=grid):
                old = self.single_bird(grid)
                with redirect_stdout(StringIO()) as status:
                    self.call("check")
                self.assertIn(f"PASS check: {len(old)} ", status.getvalue())
                for process in (b'"vodka.exe"', b'"larp.exe"', b'"game_scarlett_master.exe"'):
                    with patch.object(k.subprocess, "check_output", return_value=process), \
                            self.assertRaisesRegex(ValueError, "runner is active"):
                        self.call("update")
                self.assertEqual(k.verified(self.runner, k.RECEIPT), old)
                with redirect_stdout(StringIO()) as output:
                    # The launcher may pass --grid on every request. Only
                    # the receipt determines the grid choice for an update.
                    self.call("update", not grid)
                self.assertIn("Offline species upgrade", output.getvalue())
                self.assertNotIn("Reload Eligible Plugins", output.getvalue())
                self.assertNotIn("Rescan", output.getvalue())
                target = set(k.ALL if grid else k.CORE)
                self.assertEqual(set(k.verified(self.runner, k.RECEIPT)), target)
                self.assertEqual((self.runner / k.GRID[0]).exists(), grid)
                self.assertEqual(k.digest(self.runner / k.PHOTO), old[k.PHOTO])
                for name in target & k.table_delta.BASES.keys():
                    self.assertEqual((self.runner / name).read_bytes(), b"fixture" + name.encode())
                self.call("remove")
                self.assertEqual((self.runner / "scripts/other.luau").read_bytes(), b"keep")

    def test_single_bird_upgrade_rejects_foreign_files_and_streams(self):
        old = self.single_bird(True)
        for name, message in (
            ("scripts/KingfisherGrid/blackbird.jpg", "Already occupied"),
            ("mods/textures/Kingfisher/nightjar_body.dgtex", "Already occupied"),
            ("mods/stream/Other/CRB_NIGHTHERON_M_00.zkit", "Conflicting VFS stream"),
            ("mods/stream/Other/" + Path(k.GRID[0]).name, "Conflicting VFS stream"),
            ("mods/platform/data/ui/ui_content.rpf", "Conflicting UI archive"),
        ):
            with self.subTest(name=name):
                path = self.runner / name
                path.parent.mkdir(parents=True, exist_ok=True)
                path.write_bytes(b"other mod")
                with self.assertRaisesRegex(ValueError, message):
                    self.call("update")
                self.assertEqual(path.read_bytes(), b"other mod")
                self.assertEqual(k.verified(self.runner, k.RECEIPT), old)
                path.unlink()

        # Even a shared table known to the installer must still match its receipt.
        edited = self.runner / "mods/common/data/ai/discoverablecollections.meta"
        edited.write_bytes(b"other mod")
        with self.assertRaisesRegex(ValueError, "Missing or modified file"):
            self.call("update")
        self.assertEqual(edited.read_bytes(), b"other mod")

    def test_single_bird_upgrade_rolls_back_additions_and_changes(self):
        old = self.single_bird(True)
        replace = os.replace

        def interrupt(src, dest):
            if dest == self.runner / k.RECEIPT:
                raise OSError("failed to publish receipt")
            return replace(src, dest)

        with patch.object(k.os, "replace", interrupt), self.assertRaisesRegex(OSError, "receipt"):
            self.call("update")
        self.assertEqual(k.verified(self.runner, k.RECEIPT), old)
        self.assertFalse(any((self.runner / name).exists() for name in set(k.ALL) - old.keys()))
        self.assertEqual((self.runner / "scripts/other.luau").read_bytes(), b"keep")

    def test_collision_and_tampering(self):
        file = self.runner / k.PLUGIN
        file.write_bytes(b"another mod")
        with self.assertRaises(ValueError):
            self.call("install")
        self.assertFalse((self.runner / k.BASE[0]).exists())
        file.unlink()
        self.call("install")
        file.write_bytes(b"manual edit")
        for action in ("check", "remove", "update"):
            with self.assertRaises(ValueError):
                self.call(action)
        self.assertEqual(file.read_bytes(), b"manual edit")
        self.assertTrue((self.runner / k.PERCH).is_file())

    def test_hot_clip_generation_keeps_mounted_files(self):
        self.call("install", True)
        previous = k.verified(self.runner, k.RECEIPT)
        for name in k.MOTIONS:
            (self.runner / name).unlink()
            del previous[name]
        for name in k.PRIOR_MOTIONS[0]:
            (self.runner / name).write_bytes(("mounted " + name).encode())
            previous[name] = k.digest(self.runner / name)
        (self.runner / k.RECEIPT).write_bytes(k.encode(previous))
        (self.pkg / k.PLUGIN).write_bytes(b"new-clip-references")
        self.seal()
        with patch.object(k, "offline", side_effect=AssertionError("must not require exit")):
            self.call("check")
            self.call("hot")
            self.call("hot")
            self.call("check")
        records = k.verified(self.runner, k.RECEIPT)
        self.assertEqual(set(records), previous.keys() | k.MOTIONS)
        self.assertEqual([n for n in previous if previous[n] != records[n]], [k.PLUGIN])
        backup, = self.runner.glob("Kingfisher-backup-*")
        self.assertEqual((backup / k.PLUGIN).read_bytes(), k.PLUGIN.encode())
        self.assertTrue(all((self.runner / n).read_bytes() == n.encode() for n in k.MOTIONS))
        self.assertFalse(k.bird_layout(set(records) - {next(iter(k.MOTIONS))}))

    def test_hot_lods_are_a_complete_independent_generation(self):
        self.call("install", True)
        original = k.verified(self.runner, k.RECEIPT)
        (self.pkg / k.PLUGIN).write_bytes(b"new menu")
        for n in k.LOD_FILES:
            (self.pkg / n).write_bytes(b"new " + n.encode())
        self.seal()
        first, alias = next(iter(k.LOD_FILES.items()))
        foreign = self.runner / "mods/stream/Other" / Path(first).name
        foreign.parent.mkdir(parents=True)
        foreign.write_bytes(b"other mod")
        with self.assertRaisesRegex(ValueError, "Conflicting VFS"):
            self.call("hot-models")
        self.assertFalse((self.runner / alias).exists())
        self.assertEqual(foreign.read_bytes(), b"other mod")
        foreign.unlink()
        journal = self.runner / "vise.log"
        journal.write_text("enable_plugin_watch=false\nKingfisher: old spawn TLS slot 22 (Vodka)\n")
        with self.assertRaisesRegex(ValueError, "No targeted GBW reload"):
            self.call("hot")
        self.assertEqual(k.verified(self.runner, k.RECEIPT), original)
        with patch.object(k, "offline", side_effect=AssertionError("must remain hot")):
            self.call("hot-models")
            self.call("hot-models")
            self.call("check")
            records = k.verified(self.runner, k.RECEIPT)
            self.assertEqual(records.keys() - original.keys(), k.LOD_LAYER)
            self.assertEqual(len(k.LOD_LAYER), 24)
            self.assertEqual({n: records[n] for n in original}, original)
            self.assertFalse(k.bird_layout(records.keys() - {alias}))
            for n, mounted in k.LOD_FILES.items():
                self.assertEqual((self.runner / mounted).read_bytes(), (self.pkg / n).read_bytes())
            journal.write_text("Kingfisher: old spawn TLS slot 22 (Vodka) pid=123\n")
            self.call("hot")
            self.assertEqual((self.runner / k.PLUGIN).read_bytes(), b"new menu")
            before = k.verified(self.runner, k.RECEIPT)
            (self.pkg / first).write_bytes(b"illegal change")
            self.seal()
            with self.assertRaisesRegex(ValueError, "No safe live binding"):
                self.call("hot")
            self.assertEqual(k.verified(self.runner, k.RECEIPT), before)

    @patch.object(k, "runner_pid", return_value=321)
    def test_bootstrap_is_plugin_only_and_bound_to_one_inactive_texture_session(self, pid):
        self.call("install")
        before = k.verified(self.runner, k.RECEIPT)
        (self.pkg / k.PLUGIN).write_bytes(b"first targeted version")
        self.seal()
        journal = self.runner / "vise.log"
        registrations = "".join(f"[stream:registered_addon] C:/runner/{n} (registered)\n" for n in k.MOTIONS)
        journal.write_text(registrations)
        def stage(number):
            k.manage("hot", self.runner, self.pkg, manual_bootstrap_pid=number)
        with self.assertRaisesRegex(ValueError, "PID changed"):
            stage(123)
        with self.assertRaisesRegex(ValueError, "live texture provider"):
            stage(321)
        journal.write_text(registrations+"[vise-textures] standby (nothing hooked)\n")
        stage(321)
        after = k.verified(self.runner, k.RECEIPT)
        self.assertEqual([n for n in after if after[n] != before[n]], [k.PLUGIN])
        with self.assertRaisesRegex(ValueError, "GBW plugin only"):
            stage(321)

    def test_third_mesh_generation_keeps_both_old_layers(self):
        self.call("install", True)
        for name in k.LOD_FILES:
            (self.pkg / name).write_bytes(b"full" + name.encode())
        self.seal()
        self.call("hot-models")
        previous = k.verified(self.runner, k.RECEIPT)
        for name in k.FACE_FILES:
            (self.pkg / name).write_bytes(b"eye" + name.encode())
        self.seal()
        with patch.object(k, "offline", side_effect=AssertionError("hot only")):
            self.call("hot")
            self.call("hot")
        now = k.verified(self.runner, k.RECEIPT)
        self.assertEqual(now.keys()-previous.keys(), k.FACE_LAYER)
        self.assertTrue(all(now[n] == previous[n] for n in previous))
        self.assertFalse(k.bird_layout(now.keys()-{next(iter(k.FACE_LAYER))}))
        lines = [f"[stream:replaced_late] c:/runner/{n} (typeid=4 rsc=1)".lower()
                 for n in k.LOD_LAYER]
        with self.assertRaisesRegex(ValueError, "Waiting for VISE VFS"):
            k.live_meshes(lines, now)
        for old, alias in k.FACE_FILES.items():
            self.assertEqual((self.pkg / old).read_bytes(), (self.runner / alias).read_bytes())
            lines.append(f"[stream:replaced_late] c:/runner/{alias} (typeid=4 rsc=1)".lower())
        k.live_meshes(lines, now)

    def test_late_motion_binding_checks_owner_and_type(self):
        lines = [f"[stream:replaced_late] c:/runner/{n} (typeid=67 rsc=1)".lower() for n in k.MOTIONS]
        self.assertEqual(k.bound_motions(lines), k.MOTIONS)
        for bad in (lines[0].replace("typeid=67", "typeid=4"), lines[0].replace("kingfisher/", "other/"),
                    lines[0].replace("replaced_late", "failed")):
            self.assertEqual(len(k.bound_motions(lines + [bad])), len(lines)-1)

    def test_hot_meshes_require_all_new_bindings(self):
        expected = sorted(k.LOD_LAYER)
        lines = [f"[stream:registered_addon] c:/runner/{n} (rawidx=1 typeid=4 stridx=9)"
                 for n in k.LOD_FILES]
        lines.extend(f"[stream:replaced_late] c:/runner/{n} (typeid=4 rsc=1)" for n in expected[:-1])
        lines.append(f"[stream:skipped_loaded] c:/runner/{expected[-1]} (resident)")
        records = dict.fromkeys(expected)
        with self.assertRaisesRegex(ValueError, "Waiting for VISE VFS"):
            k.live_meshes([s.lower() for s in lines], records)
        lines.append(f"[stream:replaced_late] c:/runner/{expected[-1]} (typeid=4 rsc=1)")
        k.live_meshes([s.lower() for s in lines], records)
        lines.append(f"[stream:replaced_late] c:/runner/foreign/{Path(expected[-1]).name} (typeid=4 rsc=1)")
        with self.assertRaisesRegex(ValueError, "Waiting for VISE VFS"):
            k.live_meshes([s.lower() for s in lines], records)

    def test_no_runner_never_reports_previous_session_as_current(self):
        output = StringIO()
        with patch.object(k.subprocess, "CREATE_NO_WINDOW", 0, create=True), \
                patch.object(k.subprocess, "check_output", return_value=b""), redirect_stdout(output):
            with self.assertRaisesRegex(ValueError, "No running VODKA process"):
                k.live_status(self.runner, {}, "current")
        self.assertEqual(output.getvalue(), "")

    @patch.object(k, "runner_pid", return_value=123)
    def test_hot_status_requires_same_session_registration_and_newest_plugin(self, pid):
        from textures import TARGET_ALBEDOS
        self.call("install")
        old = k.verified(self.runner, k.RECEIPT)
        journal = self.runner / "vise.log"
        registrations = "".join(f"[INFO] [vise-vfs] [stream:registered_addon] C:/Runner/{n} (registered)\n"
                                for n in k.MOTIONS)
        previous = "Kingfisher: old spawn TLS slot 10 (Vodka)\n"
        current = "Kingfisher: current spawn TLS slot 10 (Vodka) pid=123\nKingfisher: VISE debug menu ready\n"
        current += "Kingfisher: plumage mask=FFF provider=serving\n"
        current += "KingfisherBirdID: tile registered id=4 scanner=20\n"
        current += "GBWHome15: ready phone_screen_state+grid UiHomeScreenApp\n"
        current += "GBWPhone8: 4 rows attached to kingfisher_debug\nGBWPhone8: phone status received\n"
        current += "KingfisherBirdID: menu linked kingfisher_debug scanner=20\n"
        registrations += "".join(f"[stream:registered_addon] C:/Runner/{n} (rawIdx=1 typeId=4 strIdx=9)\n"
                                 for n in k.LOD_FILES)
        rows = ["swapped the chunk table of " + k.STORE, "served the keys of " + k.STORE]
        rows.extend(f"adding {key:016X} (texture)" for key in TARGET_ALBEDOS.values())
        rows.extend(f"read {key:016X}: bytes 0-8192 of its data" for key in TARGET_ALBEDOS.values())
        registrations += "".join(f"[vise-textures] {row}\n" for row in rows)
        journal.write_text(registrations + "vise_core bootstrap started\n" + current)
        with self.assertRaisesRegex(ValueError, "rescan"):
            k.live_status(self.runner, old, "current")
        journal.write_text(registrations + current + previous)
        with self.assertRaisesRegex(ValueError, "Reload GBW Only"):
            k.live_status(self.runner, old, "current")
        journal.write_text(registrations + previous + current)
        k.live_status(self.runner, old, "current")
        shadow = self.runner / "plugins/.vise-hot/Kingfisher.17.123.asi"
        shadow.parent.mkdir()
        shadow.write_bytes(b"same version, old binary")
        with self.assertRaisesRegex(ValueError, "shadow"):
            k.live_status(self.runner, old, "current")
        shadow.write_bytes((self.runner / k.PLUGIN).read_bytes())
        k.live_status(self.runner, old, "current")
        pid.return_value = 321
        with self.assertRaisesRegex(ValueError, "PID"):
            k.live_status(self.runner, old, "current")
        pid.return_value = 123
        with journal.open("a") as f:
            f.write("[vise-textures] unloaded cleanly\n[vise-textures] standby (0 .dgtex)\n")
        with self.assertRaisesRegex(ValueError, "Texture provider inactive"):
            k.live_status(self.runner, old, "current")

    def test_plumage_reports_only_live_receipts(self):
        logs = [f"[vise-textures] read {key:016x}: bytes 0-8192 of its data"
                for key in k.TARGET_ALBEDOS.values()]
        good = "kingfisher: plumage mask=fff provider=serving"
        k.live_plumage(logs + [good])
        with self.assertRaisesRegex(ValueError, "nightjar_feather"):
            k.live_plumage(logs + [good, good.replace("fff", "7ff")])
        with self.assertRaisesRegex(ValueError, "cached"):
            k.live_plumage(logs + [good.replace("serving", "offline")])
        with self.assertRaisesRegex(ValueError, "No current"):
            k.live_plumage([good])
        for boundary in ("kingfisher: v2 spawn tls slot 1", "kingfisherplumage: ready",
                         "kingfisher: plumage provider offline", "[vise-textures] unloaded cleanly",
                         "[vise-textures] standby: no .dgtex", "[vise-textures] vise-textures 0.1.0 loaded (vise)"):
            with self.assertRaisesRegex(ValueError, "Waiting"):
                k.live_plumage(logs + [good, boundary] + logs)

    def test_plumage_needs_current_body_and_wing_reads_for_each_species(self):
        lines = {name: f"[vise-textures] read {key:016x}: bytes 0-8192 of its data"
                 for name, key in k.TARGET_ALBEDOS.items()}
        good = "kingfisher: plumage mask=fff provider=serving"
        # The real failure had four blackbird reads and nothing for the other birds.
        incomplete = [lines["blackbird_body"], lines["blackbird_feather"],
                      lines["blackbird_body_female"], lines["blackbird_feather"]]
        with self.assertRaisesRegex(ValueError, "nightjar"):
            k.live_plumage(incomplete + [good])
        # A reloaded provider may not use the first provider's reads.
        reset = ["[vise-textures] unloaded cleanly", "[vise-textures] vise-textures 0.1.0 loaded (vise)"]
        for prefix in ("", "blackbird_", "nightheron_", "nightjar_"):
            for missing in ("body", "feather"):
                with self.subTest(species=prefix, part=missing):
                    rest = [line for name, line in lines.items() if not name.startswith(prefix + missing)]
                    invalid = lines[prefix + missing].replace("0-8192", "0-0")
                    with self.assertRaisesRegex(ValueError, prefix + missing):
                        k.live_plumage(list(lines.values()) + reset + rest + [invalid, good])
        k.live_plumage([line for name, line in lines.items() if not name.endswith("_female")] + [good])

    def test_phone_registration_binding_and_scan_are_independent_of_asi(self):
        tile = "kingfisherbirdid: tile registered id=52 scanner=20"
        prior = tile.replace("scanner=20", "scanner=19")
        previous18 = tile.replace("scanner=20", "scanner=18")
        previous16 = tile.replace("scanner=20", "scanner=16")
        calls5 = tile.replace("scanner=20", "scanner=5")
        display4 = tile.replace("scanner=20", "scanner=4")
        legacy = tile.replace("scanner=20", "scanner=3")
        display = "kingfisherbirdid: display bound"
        scan = "kingfisherbirdid: scan ready via vise"
        result = "kingfisherbirdid: result bird=62 via vise"
        self.assertEqual(k.live_phone([tile, "kingfisher: new spawn tls slot 7"]), (False, False, False))
        self.assertEqual(k.live_phone([tile, scan, result]), (False, True, False))
        self.assertEqual(k.live_phone([tile, display, scan, result]), (True, True, True))
        self.assertEqual(k.live_phone([tile, prior, calls5, display4, legacy, display, scan, result]), (True, True, True))
        self.assertEqual(k.live_phone([prior, display, scan, result, tile]), (False, False, False))
        self.assertEqual(k.live_phone([tile, display, scan, result, "kingfisherbirdid: launch scanner=20",
                                       "kingfisherbirdid: display closed reason=timeout"]), (False, False, False))
        self.assertEqual(k.live_phone([tile, "kingfisherbirdid: clipped display drawn", scan,
                                       "kingfisherbirdid: clipped result bird=62 via vise"]), (False, True, False))
        self.assertEqual(k.live_phone([tile, prior, "kingfisherbirdid: unloaded scanner=19"]), (False, False, False))
        self.assertEqual(k.live_phone([tile, previous18, "kingfisherbirdid: unloaded scanner=18"]), (False, False, False))
        self.assertEqual(k.live_phone([tile, previous16, "kingfisherbirdid: unloaded scanner=16"]), (False, False, False))
        for stale in ([], [prior], [calls5], [tile, "kingfisherbirdid: unloaded scanner=20"], [tile, "kingfisherbirdid: launch scanner=6", display, scan],
                      [tile, "kingfisherbirdid: launch scanner=19", display, scan],
                      [tile, prior.replace("52", "53")], [tile.split(" scanner")[0]], [tile, "kingfisherbirdid: tile lost"],
                      [tile, "kingfisherbirdid: unloaded"], [tile, "reloaded plugin 'vise-luau.asi'"]):
            with self.assertRaisesRegex(ValueError, "Bird ID"):
                k.live_phone(stale)

    def test_phone_v11_from_v7_keeps_controller_and_respects_watch(self):
        self.call("install", grid=True)
        before = k.verified(self.runner, k.RECEIPT)
        del before[k.PHONE_MENU]
        (self.runner / k.RECEIPT).write_bytes(k.encode(before))
        (self.runner / k.PHONE_MENU).unlink()
        (self.pkg / k.PHONE).write_bytes(b"scanner=20")
        self.seal()
        config = self.runner / "vise.ini"
        config.write_text("[vise]\nenable_plugin_watch=false\n")
        with self.assertRaisesRegex(ValueError, "Plugin watcher disabled"):
            self.call("hot")
        self.assertEqual(k.verified(self.runner, k.RECEIPT), before)
        config.write_text("[vise]\nenable_plugin_watch=true\n")
        with patch.object(k, "offline", side_effect=AssertionError):
            self.call("hot")
        after = k.verified(self.runner, k.RECEIPT)
        self.assertEqual({n for n in after if after[n] != before.get(n)}, {k.PHONE_MENU, k.PHONE})
        self.assertEqual(before[k.PLUGIN],after[k.PLUGIN])

    def test_home_only_preserves_the_running_phone_and_rejects_unowned_files(self):
        self.call("install", grid=True)
        before = k.verified(self.runner, k.RECEIPT)
        del before[k.PHONE_HOME]
        (self.runner / k.RECEIPT).write_bytes(k.encode(before))
        with self.assertRaisesRegex(ValueError, "occupied"):
            self.call("hot")
        (self.runner / k.PHONE_HOME).unlink()
        config = self.runner / "vise.ini"
        config.write_text("[vise]\nenable_plugin_watch=false\n")
        with self.assertRaisesRegex(ValueError, "Plugin watcher disabled"):
            self.call("hot")
        config.write_text("[vise]\nenable_plugin_watch=true\n")
        with patch.object(k, "offline", side_effect=AssertionError):
            self.call("hot")
            self.call("hot")
        after = k.verified(self.runner, k.RECEIPT)
        self.assertEqual({n for n in after if after[n] != before.get(n)}, {k.PHONE_HOME})

    def test_add_only_supplemental_glyphs_before_app(self):
        self.call("install", grid=True)
        before = k.verified(self.runner, k.RECEIPT)
        del before[k.GLYPHS]
        (self.runner / k.RECEIPT).write_bytes(k.encode(before))
        with self.assertRaisesRegex(ValueError, "occupied"):
            self.call("hot")
        (self.runner / k.GLYPHS).unlink()
        with patch.object(k, "offline", side_effect=AssertionError):
            self.call("hot")
            self.call("hot")
        after = k.verified(self.runner, k.RECEIPT)
        self.assertEqual({n for n in after if after[n] != before.get(n)}, {k.GLYPHS})

    @patch.object(k, "live_status")
    def test_check_hot_requires_the_packaged_glyph_atlas(self, live):
        # A valid live session and a matching phone script cannot attest to
        # the separately installed atlas, even with the Progress grid off.
        (self.pkg / "VERSION").write_text("current", encoding="utf8")
        self.call("install", grid=False)
        receipt = self.runner / k.RECEIPT
        atlas = self.runner / k.GLYPHS
        old = k.verified(self.runner, k.RECEIPT)
        self.call("check-hot")
        live.assert_called_once_with(self.runner, old, "current")

        atlas.write_bytes(b"earlier atlas")
        with self.assertRaisesRegex(ValueError, "Missing or modified"):
            self.call("check-hot")
        old[k.GLYPHS] = k.digest(atlas)
        receipt.write_bytes(k.encode(old))
        self.call("check-models")
        with self.subTest("valid receipt for an earlier atlas"):
            with self.assertRaisesRegex(ValueError, "glyph atlas"):
                self.call("check-hot")
        with self.assertRaisesRegex(ValueError, "No safe live binding"):
            self.call("hot")
        self.assertEqual(k.verified(self.runner, k.RECEIPT), old)

        del old[k.GLYPHS]
        receipt.write_bytes(k.encode(old))
        atlas.unlink()
        self.call("check")
        with self.subTest("older receipt without an atlas"):
            with self.assertRaisesRegex(ValueError, "glyph atlas"):
                self.call("check-hot")
        with patch.object(k, "offline", side_effect=AssertionError):
            self.call("hot")
            self.call("check-hot")
        self.assertEqual(atlas.read_bytes(), (self.pkg / k.GLYPHS).read_bytes())

    def test_phone_upgrade_requires_owned_paths_but_no_plugin_change(self):
        for grid in (False, True):
            self.call("install", grid)
            before = k.verified(self.runner, k.RECEIPT)
            del before[k.PHONE]
            (self.runner / k.RECEIPT).write_bytes(k.encode(before))
            with self.assertRaisesRegex(ValueError, "occupied"):
                self.call("hot")
            (self.runner / k.PHONE).unlink()
            with patch.object(k, "offline", side_effect=AssertionError):
                self.call("hot")
                self.call("hot")
            after = k.verified(self.runner, k.RECEIPT)
            self.assertEqual({n for n in after if after[n] != before.get(n)}, {k.PHONE})
            self.assertEqual((self.runner / k.GRID[0]).exists(), grid)
            self.call("remove")

    def test_add_only_plumage_and_asi_to_previous_hot_install(self):
        self.call("install", grid=True)
        before = k.verified(self.runner, k.RECEIPT)
        del before[k.PLUMAGE]
        (self.runner / k.RECEIPT).write_bytes(k.encode(before))
        (self.pkg / k.PLUGIN).write_bytes(b"new generation")
        self.seal()
        with self.assertRaisesRegex(ValueError, "occupied"):
            self.call("hot")
        self.assertEqual(k.verified(self.runner, k.RECEIPT), before)
        (self.runner / k.PLUMAGE).unlink()
        with patch.object(k, "offline", side_effect=AssertionError):
            self.call("hot")
        after = k.verified(self.runner, k.RECEIPT)
        self.assertEqual({n for n in after if after[n] != before.get(n)}, {k.PLUMAGE, k.PLUGIN})

    def test_disabled_script_watch_preserves_pending_script_and_plugin(self):
        self.call("install")
        original = k.verified(self.runner, k.RECEIPT)
        settings = self.runner / "vise.ini"
        settings.write_text("[vise]\nenable_luau_watch = false\n")
        (self.pkg / k.PLUGIN).write_bytes(b"new generation")
        (self.pkg / k.PLUMAGE).write_bytes(b"new script")
        self.seal()
        with self.assertRaisesRegex(ValueError, "Luau watcher"):
            self.call("hot")
        self.assertEqual(k.verified(self.runner, k.RECEIPT), original)
        self.assertEqual(settings.read_text(), "[vise]\nenable_luau_watch = false\n")
        # An unchanged script must not block unrelated targeted ASI updates.
        (self.pkg / k.PLUMAGE).write_bytes(k.PLUMAGE.encode())
        self.seal()
        self.call("hot")
        self.assertEqual((self.runner / k.PLUGIN).read_bytes(), b"new generation")

    def test_hot_rejects_in_place_resources_before_publishing_any_files(self):
        self.call("install", True)
        before = k.verified(self.runner, k.RECEIPT)
        (self.pkg / k.PLUGIN).write_bytes(b"requires-other-resources")
        for ext in (".zcd", ".zdd", ".zft", ".dgtex", ".zmt"):
            n = next(n for n in k.ALL if n.endswith(ext))
            (self.pkg / n).write_bytes(b"unversioned mutation")
            self.seal()
            with self.assertRaisesRegex(ValueError, "No safe live binding"):
                self.call("hot")
            (self.pkg / n).write_bytes(n.encode())
            self.assertEqual(k.verified(self.runner, k.RECEIPT), before)

    def test_offline_bird_revision(self):
        self.call("install", grid=True)
        before = (self.runner / k.RECEIPT).read_bytes()
        revised = [n for n in k.BIRD_ASSETS if "nightjar" in n]
        self.assertFalse(k.BIRD_ASSETS & k.MOTIONS)
        self.assertTrue({".zdd", ".zft", ".dgtex", ".jpg"}.issubset(
            {Path(name).suffix for name in revised}))
        self.assertFalse(set(k.PREY) & k.BIRD_ASSETS or set(k.table_delta.BASES) & k.BIRD_ASSETS)
        for name in revised:
            (self.pkg / name).write_bytes(b"new-" + name.encode())
        self.seal()
        with patch.object(k.subprocess, "check_output", return_value=b'"vodka.exe"'):
            with self.assertRaisesRegex(ValueError, "runner is active"):
                self.call("update")
        self.assertEqual((self.runner / k.RECEIPT).read_bytes(), before)
        self.call("update")
        self.call("check")
        backup, = self.runner.glob("Kingfisher-backup-*")
        for name in revised:
            self.assertEqual((self.runner / name).read_bytes(), b"new-" + name.encode())
            self.assertEqual((backup / name).read_bytes(), name.encode())
        self.assertEqual((backup / k.RECEIPT).read_bytes(), before)

    def test_profile_upgrade_requires_all_three_catalogues_and_new_rig(self):
        self.call("install", grid=True)
        tables = list(k.PROFILE_MIGRATION)
        before = k.verified(self.runner, k.RECEIPT)
        pairs = {}
        for name in tables:
            (self.pkg / name).write_bytes(b"revised")
            pairs[name] = before[name], k.sha256(b"fixturerevised").hexdigest()
        self.seal()
        with patch.dict(k.PROFILE_MIGRATION, pairs):
            with self.assertRaisesRegex(ValueError, "Resource change"):
                self.call("update")
            rig, = [n for n in k.BIRD_ASSETS if n.endswith("/crb_blackbird_rig_00.zft")]
            (self.pkg / rig).write_bytes(b"robin rig")
            (self.pkg / tables[0]).write_bytes(b"unknown")
            self.seal()
            with self.assertRaisesRegex(ValueError, "Resource change"):
                self.call("update")
            (self.pkg / tables[0]).write_bytes(b"revised")
            self.seal()
            with patch.object(k.subprocess, "check_output", return_value=b'"vodka.exe"'):
                with self.assertRaisesRegex(ValueError, "runner is active"):
                    self.call("update")
            self.assertEqual(k.verified(self.runner, k.RECEIPT), before)
            self.call("update")
        self.call("check")
        for name in tables:
            self.assertEqual((self.runner / name).read_bytes(), b"fixturerevised")

    def test_recolored_birds_require_known_catalogue_and_all_textures_offline(self):
        self.call("install", grid=True)
        before = k.verified(self.runner, k.RECEIPT)
        table = k.COLOR_TABLE
        pair = before[table], k.sha256(b"fixturenew palette").hexdigest()
        self.assertEqual(len(k.BIRD_TEXTURES), 9)
        with patch.object(k, "COLOR_REVISION", pair):
            (self.pkg / table).write_bytes(b"new palette")
            maps = sorted(k.BIRD_TEXTURES)
            for name in maps[:-1]:
                (self.pkg / name).write_bytes(b"new " + name.encode())
            self.seal()
            with self.assertRaisesRegex(ValueError, "Resource change"):
                self.call("update")
            (self.pkg / maps[-1]).write_bytes(b"last texture")
            (self.pkg / table).write_bytes(b"unknown palette")
            self.seal()
            with self.assertRaisesRegex(ValueError, "Resource change"):
                self.call("update")
            (self.pkg / table).write_bytes(b"new palette")
            self.seal()
            with patch.object(k.subprocess, "check_output", return_value=b'"vodka.exe"'):
                with self.assertRaisesRegex(ValueError, "runner is active"):
                    self.call("update")
            self.assertEqual(k.verified(self.runner, k.RECEIPT), before)
            self.call("update")
        self.call("check")
        backup, = self.runner.glob("Kingfisher-backup-*")
        self.assertEqual(k.digest(backup / table), pair[0])
        self.assertEqual(k.digest(self.runner / table), pair[1])
        self.assertEqual(k.digest(self.runner / k.PHOTO), before[k.PHOTO])

    def test_live_update(self):
        self.call("install")
        with patch.object(k.subprocess, "check_output", return_value=b'"vodka.exe"'):
            with self.assertRaises(ValueError):
                self.call("remove")
            for name in (k.PLUGIN, k.PERCH):
                (self.pkg / name).write_bytes(b"updated")
            (self.pkg / k.PHOTO).write_bytes(b"freshly rendered thumbnail")
            self.seal()
            self.call("update")
            self.assertEqual((self.runner / k.PHOTO).read_bytes(), k.PHOTO.encode())
            self.call("check")
        self.assertEqual((self.runner / k.PLUGIN).read_bytes(), b"updated")
        self.assertTrue(list(self.runner.glob("Kingfisher-backup-*/plugins/Kingfisher.asi")))
        (self.pkg / k.BASE[0]).write_bytes(b"new store")
        self.seal()
        with self.assertRaises(ValueError):
            self.call("update")

    @unittest.skipUnless(os.name == "nt", "NTFS mapped image fallback")
    def test_locked_plugin_update(self):
        self.call("install")
        (self.pkg / k.PLUGIN).write_bytes(b"new ASI")
        self.seal()
        replace = os.replace

        def locked(src, dest):
            if dest == self.runner / k.PLUGIN:
                raise PermissionError("mapped ASI")
            return replace(src, dest)

        with patch.object(k.os, "replace", locked):
            self.call("update")
        self.call("check")
        self.assertEqual((self.runner / k.PLUGIN).read_bytes(), b"new ASI")

    def test_failed_update_restores_previous_install(self):
        self.call("install")
        for name in (k.PLUGIN, k.PERCH):
            (self.pkg / name).write_bytes(b"changed")
        self.seal()
        replace = os.replace
        def interrupt(src, dest):
            if dest == self.runner / k.PERCH:
                raise OSError("simulated sharing violation")
            return replace(src, dest)
        with patch.object(k.os, "replace", interrupt), self.assertRaises(OSError):
            self.call("update")
        self.call("check")
        self.assertEqual((self.runner / k.PLUGIN).read_bytes(), k.PLUGIN.encode())

    def test_partial_install_rolls_back(self):
        link = os.link
        def interrupt(src, dest):
            if dest == self.runner / k.PLUGIN:
                raise OSError("simulated full disk")
            return link(src, dest)
        with patch.object(k.os, "link", interrupt), self.assertRaises(OSError):
            self.call("install")
        self.assertFalse(any((self.runner / p).exists() for p in k.ALL))
        self.assertFalse((self.runner / k.RECEIPT).exists())

    def test_no_game_writes(self):
        (self.runner.parent / "game_scarlett_master.exe").touch()
        self.assertEqual(k.outside_game(self.runner), self.runner)
        (self.runner.parent / "packs.rpf").touch()
        with self.assertRaisesRegex(ValueError, "read-only"):
            self.call("install")
        self.assertFalse((self.runner / k.PLUGIN).exists())

    def test_reject_foreign_manifest_paths(self):
        manifest = self.pkg / k.MANIFEST
        manifest.write_bytes(k.encode({"../outside": "none"}))
        with self.assertRaises(ValueError):
            self.call("install")
        self.assertFalse((self.runner / k.RECEIPT).exists())


if __name__ == "__main__":
    unittest.main()
