"""Installer tests with synthetic files. No game, VISE, compiler or network needed."""
from contextlib import redirect_stdout
from io import StringIO
import json
import os
from pathlib import Path
import sys
import tempfile
import unittest
from unittest.mock import patch
from zipfile import ZipFile

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "kingfisher"))
import manage as k


def fixture(root):
    (root / "vise-bundle.json").write_text(json.dumps(dict(version="0.9.5", target_build="1.0.2.1")))
    for name in ("vodka.exe", "xinput1_4.dll", "vise_core.dll", "plugins/vise-vfs.asi",
                 "plugins/vise-menu.asi", "plugins/vise-luau.asi", "plugins/vise-textures.asi",
                 "profiles/1.0.2.1.json", "profiles/natives.1.0.2.1.json",
                 "scripts/lib/game_ui.luau", "scripts/lib/prompt_helpers.luau",
                 "scripts/lib/list_menu_helpers.luau", k.STORE, "scripts/other.luau"):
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

    def test_texture_log(self):
        from textures import TARGET_ALBEDOS
        self.call("install")
        log = self.runner / "vise.log"
        keys = list(TARGET_ALBEDOS.values())
        rows = ["swapped the chunk table of " + k.STORE, "served the keys of " + k.STORE]
        rows.extend(f"adding {key:016X} (texture)" for key in keys)
        rows.extend(f"read {key:016X}: bytes" for key in keys[1:])
        log.write_text("".join(f"[vise-textures] {row}\n" for row in rows))
        self.call("check-log")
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

    def test_offline_zip_installs_without_table_cache(self):
        from installer import build as archive

        embedded = self.runner.parent / "python-embed.zip"
        with ZipFile(embedded, "w") as runtime:
            runtime.writestr("python.exe", b"fixture runtime")
        (self.pkg / "VERSION").write_bytes((archive.ROOT / "VERSION").read_bytes())
        output = self.runner.parent / "Grand Bird Watch offline.zip"
        with patch.object(archive, "PYTHON_SHA256", k.digest(embedded)):
            archive.assemble(output, embedded, self.pkg)
        extracted = self.runner.parent / "extracted"
        with ZipFile(output) as installer:
            self.assertIn("Install Grand Bird Watch.cmd", installer.namelist())
            self.assertNotIn(f"package/{k.MANIFEST}", installer.namelist())
            installer.extractall(extracted)
        for base in self.cache.iterdir():
            base.unlink()
        package = extracted / "package"
        k.manage("install", self.runner, package, grid=True)
        self.call("check")
        for name in k.table_delta.BASES:
            self.assertEqual((self.runner / name).read_bytes(), b"fixture" + name.encode())
        self.assertEqual((self.runner / k.STORE).read_bytes(), b"keep")
        k.manage("update", self.runner, package)
        self.call("remove")
        (package / k.GRID[0]).write_bytes(b"damaged")
        with self.assertRaisesRegex(ValueError, "Missing or modified file"):
            k.manage("install", self.runner, package, grid=True)
        self.assertFalse((self.runner / k.RECEIPT).exists())

    def test_legacy_migration(self):
        old = k.LEGACY[1]
        for name in old:
            dest = self.runner / name
            dest.parent.mkdir(exist_ok=True, parents=True)
            dest.write_bytes(b"legacy" if name in k.RETIRED or name == k.PLUGIN else
                             (b"fixture" if name in k.table_delta.BASES else b"") + name.encode())
        records = k.hashes(self.runner, old)
        receipt = self.runner / k.RECEIPT
        receipt.write_bytes(k.encode(records))
        with patch.object(k.subprocess, "check_output", return_value=b'"vodka.exe"'):
            with self.assertRaisesRegex(ValueError, "Close the game"):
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
