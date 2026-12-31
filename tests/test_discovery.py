"""Exercise the player setup's read-only discovery with disposable runner trees."""
from contextlib import redirect_stdout
from io import StringIO
import json
import os
from pathlib import Path
import sys
import tempfile
import unittest
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "setup"))
import setup as s
import launcher
import easy


def runner(root, *images):
    (root / "plugins").mkdir(parents=True)
    for name in ("vise-bundle.json", "vise_core.dll", *images):
        (root / name).touch()
    if s.TEQUILA in images:
        (root / "native").mkdir()
        (root / "native" / s.TEQUILA).touch()
    if set(images).intersection(s.LMB_EXES):
        (root / "larp_runtime.dll").touch()
    return root


def game(root):
    (root / "data/ttdb").mkdir(parents=True)
    for name in (s.EXE, "audio.rpf"):
        (root / name).touch()
    return root


def process(root, name, pid=123, ticks=456):
    return s.Process(pid, root / name, ticks, (root / "vise_core.dll",))


def junction(link, target):
    if os.name == "nt":
        import _winapi
        _winapi.CreateJunction(str(target), str(link))
    else:
        link.symlink_to(target, target_is_directory=True)


class Discovery(unittest.TestCase):
    def setUp(self):
        self.root = Path(self.enterContext(tempfile.TemporaryDirectory())).resolve()
        self.app = self.root / "AppData"
        # On Windows, clearing os.environ loses empty values in child processes.
        self.enterContext(patch.object(os, "environ", dict(os.environ)))
        self.enterContext(patch.dict(os.environ, {
            "APPDATA": str(self.app), "LOCALAPPDATA": str(self.root / "Local"),
            "VISE_GAME_DIR": "", "LARP_GAME_DIR": "",
        }))
        self.disks = s.search_game
        self.search = self.enterContext(patch.object(s, "search_game", return_value={}))
        self.locations = self.enterContext(patch.object(launcher, "_locations", return_value=[(self.root, 3)]))
        self.enterContext(patch.dict(sys.modules, {"winreg": None}))
        self.enterContext(patch.object(launcher, "_processes", side_effect=lambda: tuple(
            (p.pid, p.exe, p.ticks) for p in self.processes.return_value if p.exe.name in s.GAME_IMAGES)))
        self.registry = self.enterContext(patch.object(s, "vodka_dirs", return_value=[]))
        self.processes = self.enterContext(patch.object(s, "_processes", return_value=()))

    def config(self, exe, directory, *, tequila=False):
        app = "app.tequila.launcher" if tequila else "app.skuza.vodka"
        path = self.app / app / "launcher-config.json"
        path.parent.mkdir(exist_ok=True, parents=True)
        paths = {"larpExe": str(exe), "gameDir": str(directory)}
        path.write_text(json.dumps({"paths": paths}), encoding="utf-8-sig")

    def detected(self, search=True):
        return [Path(path) for _, path in launcher.discover(search)]

    def test_preselected_path_and_one_candidate_still_require_confirmation(self):
        folder = runner(self.root / "only", "vodka.exe")
        for action in ("install", "uninstall"):
            for responses in (["0"], ["1", ""], ["1", "n"], ["1", EOFError()]):
                args = ["easy.py", action, "--plain", "--runner", str(folder)]
                output = StringIO()
                with (self.subTest(action=action, answers=responses),
                      patch.object(sys, "argv", args), patch("builtins.input", side_effect=responses),
                      patch.object(easy, "open_log") as log, patch.object(s, "session") as session,
                      redirect_stdout(output), self.assertRaises(launcher.Cancelled)):
                    easy.run(action)
                log.assert_not_called()
                session.assert_not_called()
                self.assertIn(str(folder), output.getvalue())

    def test_all_images_and_offline_variants(self):
        for images in (s.VODKA_EXES, s.LMB_EXES, (s.TEQUILA,)):
            folder = runner(self.root / images[0].split(".")[0], *images)
            self.locations.return_value = [(folder, 2)]
            self.processes.return_value = ()
            self.assertEqual(self.detected(), [folder])
            self.assertIsNone(s.session(folder))
            for exe in images:
                with self.subTest(exe=exe):
                    path = "native/tequila.exe" if exe == s.TEQUILA else exe
                    self.processes.return_value = (process(folder, path),)
                    self.assertEqual(self.detected(), [folder])
                    live = s.session(folder)
                    self.assertEqual((live.pid, live.ticks, live.exe), (123, 456, folder / path))
                    self.assertEqual(live.vise, folder / "vise_core.dll")

    def test_live_native_child_and_offline_runner_both_available(self):
        root = runner(self.root / "PC", s.TEQUILA)
        old = runner(self.root / "other", "vodka.exe")
        self.config(old / "vodka.exe", self.root / "old")
        ui = process(root, "tequila-launcher.exe", 1)
        wrapper = process(root, "tequila.exe", 2)
        child = process(root, "native/tequila.exe", 3)
        self.processes.return_value = (ui,)
        self.assertIsNone(s.session(root))
        self.processes.return_value = (ui, wrapper)
        with self.assertRaises(s.Fail):
            s.session(root)
        self.processes.return_value = (child, wrapper, ui)
        self.assertEqual(s.session(root).pid, child.pid)
        self.assertCountEqual(self.detected(search=False), [root, old])
        self.assertIsNone(s.session(old))
        self.search.assert_not_called()

    def test_two_active_runners_and_changing_sessions(self):
        a = runner(self.root / "A", "vodka.exe")
        b = runner(self.root / "B", "larp-znver5.exe")
        first = process(a, "vodka.exe")
        self.processes.return_value = (first, process(b, "larp-znver5.exe", 99))
        self.assertCountEqual(self.detected(search=False), [a, b])
        self.assertEqual(s.session(b).pid, 99)
        initial = s.session(a)
        self.processes.return_value = (s.Process(first.pid, first.exe, first.ticks,
                                                (*first.modules, a / "plugins/other.asi")),)
        self.assertEqual(s.session(a), initial)
        self.processes.return_value = (process(a, "vodka.exe", ticks=457),)
        self.assertNotEqual(s.session(a), initial)
        self.processes.return_value = ()
        self.assertIsNone(s.session(a))

    def test_unknown_or_ambiguous_never_means_offline(self):
        a = runner(self.root / "A", "vodka.exe", "vodka-znver5.exe")
        for rows in ((process(a, "vodka.exe"), process(a, "vodka-znver5.exe", 99)),
                     (s.Process(1, a / "vodka.exe", 123, ()),),
                     (s.Process(1, a / "vodka.exe", 123, (self.root / "vise_core.dll",)),),
                     (process(a, "vodka.exe", ticks=0),),
                     (process(a, s.EXE),), (process(a, "native/vodka-native.exe"),)):
            with self.subTest(rows=rows):
                self.processes.return_value = rows
                with self.assertRaises(s.Fail):
                    s.session(a)
                with self.assertRaises(s.Fail):
                    list(s._live(s._processes()))
        self.search.assert_not_called()

    def test_per_runner_game_and_configuration_only_discovery(self):
        a = runner(self.root / "A", "vodka-continued.exe")
        b = runner(self.root / "B", "tequila.exe")
        c = runner(self.root / "C", "vodka.exe")
        g1, g2 = game(self.root / "游戏 1"), game(self.root / "Game 2")
        self.config(a / "vodka-continued.exe", g1)
        self.config(b / "native/tequila.exe", g2, tequila=True)
        self.registry.return_value = [a]
        self.assertCountEqual(self.detected(search=False), [a, b])
        self.search.assert_not_called()
        self.assertEqual(s.find_game(a)[1], str(g1))
        self.assertEqual(s.find_game(b)[1], str(g2))
        self.assertIsNone(s.find_game(c))
        local = {"paths": {"gameDir": str(g2)}}
        (c / "launcher-config.json").write_text(json.dumps(local))
        self.assertEqual(s.find_game(c)[1], str(g2))
        self.assertTrue(all(not (d / "vise.log").exists() for d in (a, b, c)))

    def test_redirected_configuration_is_not_an_installation_hint(self):
        root = runner(self.root / "test", "vodka.exe")
        stock = game(self.root / "stock")
        redirected = self.root / "other config"
        redirected.mkdir()
        self.app.mkdir()
        junction(self.app / "app.skuza.vodka", redirected)
        paths = {"larpExe": str(root / "vodka.exe"), "gameDir": str(stock)}
        (redirected / "launcher-config.json").write_text(json.dumps({"paths": paths}))
        self.assertEqual(self.detected(search=False), [])
        self.assertIsNone(s.find_game(root))

    def test_native_lmb_and_stale_bin(self):
        a = runner(self.root / "LMB", "larp-znver5.exe")
        stale = runner(a / "bin", "vodka.exe")
        self.assertFalse(s.valid_root(stale))
        self.assertEqual(self.detected(), [a])
        nested = game(self.root / "enclosing/content")
        (a / "larp-game-dir.txt").write_text(f'"{nested.parent}"\n', encoding="utf-8-sig")
        self.assertEqual(s.find_game(a)[1], str(nested))
        with patch.dict(os.environ, {"LARP_GAME_DIR": str(nested), "VISE_GAME_DIR": str(nested)}):
            self.assertEqual(s.find_game(a)[1], str(nested))
        with patch.dict(os.environ, {"VISE_GAME_DIR": str(game(self.root / "other"))}):
            self.assertIsNone(s.find_game(a))
        (a / "larp_runtime.dll").unlink()
        self.assertFalse(s.valid_root(a))

    def test_external_root_and_game_protection(self):
        (self.root / s.EXE).touch()  # loose EXE in Downloads
        root = runner(self.root / "external", "vodka.exe")
        self.assertTrue(s.valid_root(root))
        (root / "larp.exe").touch()
        self.assertFalse(s.valid_root(root))
        stock = game(self.root / "stock")
        nested = runner(stock / "child/external", "vodka.exe")
        self.assertFalse(s.valid_root(nested))
        with self.assertRaises(s.Fail):
            s.session(nested)
        teq = runner(self.root / "Tequila", "tequila.exe")
        self.assertFalse(s.valid_root(teq / "native"))

    def test_offline_tequila_before_native_preparation(self):
        teq = runner(self.root / "Tequila", "tequila.exe")
        (teq / "native/tequila.exe").unlink()
        self.assertIsNone(s.session(teq))
        (teq / "native").rmdir()
        self.assertIsNone(s.session(teq))
        self.processes.return_value = (process(teq, "native/tequila.exe"),)
        with self.assertRaises(s.Fail):
            s.session(teq)
        self.app.mkdir()
        junction(teq / "native", self.app)
        self.assertFalse(s.valid_root(teq))

    def test_junctions_never_become_write_targets(self):
        stock = game(self.root / "original")
        external = runner(self.root / "launchers/A", "vodka.exe")
        junction(self.root / "alias", external.parent)
        self.assertFalse(s.valid_root(self.root / "alias/A"))
        junction(self.root / "game-link", stock)
        self.assertFalse(s.is_game(self.root / "game-link"))
        (external / "data").mkdir()
        if os.name == "nt":
            junction(external / "data/ttdb", stock / "data/ttdb")
            self.assertEqual(s.find_game(external)[1], str(stock))
            self.assertTrue(s.valid_root(external))
        junction(external / "mods", stock)
        self.assertFalse(s.valid_root(external))
        self.assertEqual({p.name for p in stock.iterdir()}, {s.EXE, "audio.rpf", "data"})

    def test_search_skips_backups_and_links(self):
        ordinary = runner(self.root / "Downloads/launcher", "vodka.exe")
        runner(self.root / "Downloads/vodka-backup-prior", "vodka.exe")
        junction(self.root / "Downloads/alias", ordinary)
        self.enterContext(patch.dict(os.environ, {"HOME": str(self.root), "USERPROFILE": str(self.root)}, clear=True))
        self.enterContext(patch.object(s, "_seen", None))
        if os.name == "nt":
            self.enterContext(patch.object(s.ctypes.windll.kernel32, "GetDriveTypeW", return_value=0))
        self.assertEqual(self.detected(), [ordinary])
        original = game(self.root / "Downloads/original")
        game(self.root / "Downloads/backup-game")
        self.assertEqual(self.disks()[s.EXE], [str(original / s.EXE)])


@unittest.skipUnless(os.name == "nt", "Windows process snapshots")
class ProcessSnapshot(unittest.TestCase):
    def test_read_only_probe_of_this_python(self):
        me = os.getpid()
        name = dict(s._snapshot())[me]
        p = s._process(me, name)
        self.assertEqual(p.pid, me)
        self.assertEqual(p.exe.name.lower(), name)
        self.assertIn(p.exe, p.modules)
        self.assertGreater(p.ticks, 621355968000000000)

    def test_enumeration_failure_is_not_an_empty_list(self):
        with patch.object(s, "_snapshot", side_effect=PermissionError("no access")):
            with self.assertRaisesRegex(s.Fail, "no access"):
                list(s._processes())


if __name__ == "__main__":
    unittest.main()
