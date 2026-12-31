"""Exercise the bundled table reader without any game files or executable."""
from contextlib import contextmanager
from contextvars import Context
from hashlib import sha256
import os
from pathlib import Path
import subprocess
import sys
from tempfile import TemporaryDirectory
import unittest
from unittest.mock import patch

ROOT = Path(__file__).resolve().parents[1]
sys.path[:0] = [str(ROOT), str(ROOT / "setup")]
import launcher
from installer import bases
import table_delta as tables


class InstallerBases(unittest.TestCase):
    def setUp(self):
        self.root = Path(self.enterContext(TemporaryDirectory())).resolve()
        self.game = self.root / "游戏 files"
        self.temp = self.root / "Temp"
        self.temp.mkdir()
        self.enterContext(patch.object(os, "environ", dict(os.environ, SystemRoot=os.getenv("SystemRoot", ""))))
        self.enterContext(patch.dict(os.environ, TEMP=str(self.temp), LOCALAPPDATA=str(self.root),
                                     VICERPF_NAMES="untrusted.txt"))
        self.package = self.root / "Extracted package"
        self.tool = self.package / "setup/vicerpf/vicerpf.exe"
        self.tool.parent.mkdir(parents=True)
        self.tool.write_bytes(b"pinned executable")
        self.enterContext(patch.object(bases, "VICERPF_SHA256", sha256(self.tool.read_bytes()).hexdigest()))
        for file in ("game_scarlett_master.exe", "packs.rpf", "common.rpf", "data.rpf",
                     "pack/story000/story000.rpf"):
            path = self.game / file
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_bytes(b"original")
        self.assertEqual(set(bases.MEMBERS), set(tables.BASES))
        self.assertEqual(len(bases.MEMBERS), 7)
        self.stock = {name: member.encode("ascii") for name, member in bases.MEMBERS.items()}
        self.enterContext(patch.object(tables, "BASES", {
            name: sha256(data).hexdigest() for name, data in self.stock.items()
        }))
        self.reader = self.enterContext(patch.object(subprocess, "run", side_effect=self.cat))

    @contextmanager
    def from_game(self, *, missing=False):
        with launcher.local_workspace(self.package, self.root / "runner") as work:
            with bases.from_game(None if missing else self.game, self.tool, work):
                yield

    def cat(self, args, *, cwd, env, stdin, stdout, stderr, creationflags, timeout):
        self.assertEqual(cwd.parent, self.package)
        self.assertEqual(cwd, Path.cwd())
        self.assertTrue(cwd.name.startswith("Work-"))
        self.assertTrue(all(env[key] == str(cwd) for key in
                            ("TEMP", "TMP", "TMPDIR", "HOME", "USERPROFILE", "APPDATA", "LOCALAPPDATA")))
        self.assertEqual(args[0], cwd / "vicerpf.exe")
        self.assertEqual(args[0].read_bytes(), b"pinned executable")
        self.assertEqual(args[1], "cat")
        self.assertEqual(args[3:], ["--exe", self.game / bases.EXE, "--names", cwd / "names.txt"])
        self.assertEqual(env["LOCALAPPDATA"], str(cwd))
        self.assertNotIn("VICERPF_NAMES", env)
        self.assertEqual(stdin, subprocess.DEVNULL)
        self.assertGreater(timeout, 0)
        member = args[2].relative_to(self.game)
        self.assertTrue(set(member.parts) <= set(args[-1].read_text("ascii").splitlines()))
        self.assertEqual(Path(stdout.name).parent, cwd)
        stdout.write(member.as_posix().encode("ascii"))
        return subprocess.CompletedProcess(args, 0, stderr=b"")

    def assert_clean(self):
        self.assertIsNone(tables.temporary_bases.get())
        self.assertEqual(list(self.temp.iterdir()), [])
        self.assertEqual(list(self.package.iterdir()), [self.package / "setup"])
        self.assertEqual(list(self.tool.parent.iterdir()), [self.tool])
        self.assertEqual(self.tool.read_bytes(), b"pinned executable")
        self.assertEqual([p.read_bytes() for p in self.game.rglob("*") if p.is_file()], [b"original"] * 5)

    def test_no_build_cache_required_and_no_persistent_writes(self):
        for attempt in range(2):
            with self.from_game():
                self.assertIsNone(Context().run(tables.temporary_bases.get))
                for name, data in self.stock.items():
                    delta = self.root / "fixture.json"
                    delta.write_bytes(tables.encode(data, data + b" additions"))
                    self.assertEqual(tables.load(delta, name), data + b" additions")
            self.assertEqual(self.reader.call_count, (attempt + 1) * 7)
            self.assertFalse(tables.cache().exists())
            self.assert_clean()

    def test_nested_installation_interrupted_preserves_existing_cache(self):
        key = next(iter(tables.BASES.values()))
        cache = tables.cache()
        cache.mkdir(parents=True)
        (cache / key).write_bytes(b"user file")
        with self.from_game():
            outer = tables.temporary_bases.get()
            with self.assertRaises(KeyboardInterrupt):
                with self.from_game():
                    self.assertNotEqual(outer, tables.temporary_bases.get())
                    raise KeyboardInterrupt
            self.assertEqual(outer, tables.temporary_bases.get())
            self.assertEqual(tables.read_base(key), next(iter(self.stock.values())))
        self.assert_clean()
        self.assertEqual(list(cache.iterdir()), [cache / key])
        self.assertEqual((cache / key).read_bytes(), b"user file")

    def test_reject_wrong_tool_before_execution(self):
        self.tool.write_bytes(b"tampered")
        with self.assertRaisesRegex(ValueError, "Unexpected vicerpf"), self.from_game():
            self.fail("unverified reader")
        self.reader.assert_not_called()
        self.assertFalse(any(self.temp.iterdir()))

    def test_reject_missing_archive_before_execution(self):
        with self.assertRaisesRegex(ValueError, "GTA VI"), self.from_game(missing=True):
            self.fail("missing game path")
        (self.game / "pack/story000/story000.rpf").unlink()
        with self.assertRaisesRegex(ValueError, "story000.rpf"), self.from_game():
            self.fail("missing original")
        self.reader.assert_not_called()
        self.assertFalse(any(self.temp.iterdir()))

    def test_bad_last_table_prevents_entire_install(self):
        last = next(reversed(tables.BASES))
        tables.BASES[last] = "a" * 64
        with self.assertRaisesRegex(ValueError, "progressdataset_core"), self.from_game():
            self.fail("partial table set")
        self.assertEqual(self.reader.call_count, 7)
        self.assert_clean()

    def test_reader_failure_and_timeout_remove_partial_output(self):
        failed = subprocess.CompletedProcess([], 2, stderr=b"failed to read original")
        for outcome, reason in [(failed, "failed to read original"),
                                (subprocess.TimeoutExpired("vicerpf", 120), "Timed out")]:
            with self.subTest(reason=reason):
                self.reader.side_effect = [outcome]
                with self.assertRaisesRegex(ValueError, reason), self.from_game():
                    self.fail("failed extraction")
                self.assert_clean()

    def test_temporary_directory_cannot_redirect_to_game_or_cache(self):
        cache = tables.cache()
        cache.mkdir(parents=True)
        link = self.root / "redirect"
        if os.name == "nt":
            import _winapi
            _winapi.CreateJunction(str(self.game), str(link))
        else:
            link.symlink_to(self.game, target_is_directory=True)
        for folder in (self.game, link, cache):
            with self.subTest(folder=folder), patch.dict(os.environ, TEMP=str(folder)):
                with self.assertRaises(ValueError), bases.from_game(self.game, self.tool, folder):
                    self.fail("unsafe temporary folder")
                with patch.object(tables, "cache", side_effect=AssertionError("build cache access")), self.from_game():
                    self.assertEqual(tables.temporary_bases.get().parent, self.package)
        self.assertEqual(self.reader.call_count, 21)
        self.assertFalse(any(cache.iterdir()))
        self.assert_clean()
