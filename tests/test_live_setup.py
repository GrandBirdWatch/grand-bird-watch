"""Simulated VISE sessions. Only disposable directories are used."""
from dataclasses import replace
from pathlib import Path
import sys
import tempfile
import time
import unittest
from unittest.mock import patch

ROOT = Path(__file__).resolve().parents[1]
sys.path[:0] = [str(ROOT / d) for d in ("tools", "installer", "setup")]
import live
import manage as k
import setup as S


def phone(scanner=20):
    return (f"KingfisherBirdID: tile registered id=47 scanner={scanner} tracking_map=true\n"
            f"KingfisherBirdID: scanner={scanner} guide language=12 accepted=8/8\n"
            f"KingfisherBirdID: menu linked kingfisher_debug scanner={scanner}\n"
            f"KingfisherBirdID: scanner={scanner} GBW voice source=true\n")


def photos():
    return "".join(f"KingfisherGrid: picture ready 0x999 {x}\n" for x in
                   ("kingfisher", "nightheron", "blackbird", "nightjar"))


def shadow(root, name, generation, pid):
    path = root / "plugins/.vise-hot" / f"{Path(name).stem}.{generation}.{pid}.asi"
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_bytes((root / name).read_bytes())
    return path


def fake_game(root, records, version, native=False, pid=712):
    """Generate evidence for the **temporary mock runner** containing these installed files."""
    ticks = time.time_ns() // 100 + 621355968000000000 - 10_000_000
    image = root / "native/tequila.exe" if native else next(root / n for n in S.RUNNERS if (root / n).is_file())
    host = "Tequila PC" if native else ("LMB native" if image.name.startswith("larp") else "Vodka")
    modules = [image, root / "vise_core.dll"]
    lines = [f"vise_core bootstrap started; version=1.2.2; root={root}",
             "loaded config from 'vise.ini': enable_plugin_watch=true enable_luau_watch=true",
             f"luau directory watch active: '{root / 'scripts'}'",
             f"Kingfisher: {version} spawn TLS slot 0 ({host}) pid={pid}",
             "Kingfisher: VISE debug menu ready"]
    for stem in (*live.SERVICES, "vise-textures"):
        modules.append(root / "plugins" / (stem + ".asi"))
        lines.append(f"loaded plugin '{stem}.asi'")
    generations = {}
    for index, name in enumerate(sorted(p for p in records if p.endswith(".asi")), 1):
        modules.append(shadow(root, name, index, pid))
        generations[Path(name).stem] = index
        lines.append(f"loaded plugin '{Path(name).name}'")
    for name in sorted(set(k.table_delta.BASES) - {k.GRID[0]}):
        lines.append(f"[vise-vfs] redirect {name[5:].replace('/', ':/', 1)} -> {root / name}")
    streamed = set()
    for name in sorted(records):
        if name.startswith("mods/stream/Kingfisher/") and name not in k.RETAINED:
            path = Path(name)
            if path.name in streamed:
                continue
            streamed.add(path.name)
            slot = live.TYPES[path.suffix]
            lines.append(f"[vise-vfs] [stream:registered_addon] {root / name} (rawIdx=12 typeId={slot} strIdx=14 rsc=1)")
    if k.GRID[0] in records:
        lines.append(f"[vise-vfs] [stream:replaced_late] {root / k.GRID[0]} (typeId=11 rsc=0)")
    provider = "[gbw-textures]" if native else "[vise-textures]"
    if native:
        lines.append(f"{provider} GBWTextures 0.1.0+tequila.1 loaded pid={pid} generation=42")
    else:
        lines.append(f"{provider} vise-textures 0.1.0 loaded (VISE)")
    for key in k.TARGET_ALBEDOS.values():
        lines.append(f"{provider} adding {key:016x} (texture 123)")
    if native:
        lines.append(f"{provider} serving pid={pid} generation=42")
    lines.extend((f"{provider} {'served' if native else 'swapped'} the chunk table of {k.STORE}",
                  f"{provider} served the keys of {k.STORE}", "KingfisherPerches: ready",
                  "KingfisherPlumage: ready", "Kingfisher: plumage mask=FFF provider=serving generation=42",
                  "GBWPhone8: 4 rows attached to kingfisher_debug", "GBWPhone8: phone status received",
                  "GBWHome15: ready phone_screen_state+grid UiHomeScreenApp", phone(), photos()))
    if native:
        controller = generations["Kingfisher"]
        lines.extend((f"GBWGrid10: verified pid={pid} key=35659497 typeId=11 strIdx=316633 rawIdx=4316",
                      f"GBWCalls7: bound Kingfisher.{controller}.{pid}.asi",
                      f"KingfisherMenu20: ready page=20 bird={controller} phone={generations['GBWPhone8']} "
                      f"layout=10 owner={generations['GBWSections10']} lang=12 text=12 roots=4 rows=60",
                      "KingfisherGrid: begin tequila.2", "KingfisherGrid: labels=4 pictures=4"))
        if version.endswith("+tequila.7"):
            lines.extend(("Kingfisher: Bird ID voice source ready gbw:bird_calls_7",
                          "Kingfisher: native menu ready: 4 sections, 500 m finder, phone tab 9",
                          "Kingfisher: Tequila ecology enabled, 4 models and 12 textures"))
    (root / "vise.log").write_text("\n".join(lines) + "\n", encoding="utf8")
    return S.Process(pid, image, ticks, tuple(modules))


class LiveSetup(unittest.TestCase):
    def setUp(self):
        self.root = Path(self.enterContext(tempfile.TemporaryDirectory())).resolve()
        self.log = self.root / "vise.log"
        self.enterContext(patch.object(live, "TIMEOUT", 0))
        self.query = self.enterContext(patch.object(S, "session"))
        self.version = "0.8.0-alpha.13"

    def prepare(self, native=False, old_version=None):
        files = set(k.ALL)
        if native:
            files.difference_update((k.PHONE, k.GRID[0]))
            files.update((live.NATIVE_PHONE, "plugins/GBWTextures.asi", "plugins/GBWCalls7.asi",
                          "plugins/GBWSections10.asi", "plugins/KingfisherMenu20.asi",
                          "plugins/GBWGrid10.asi", "scripts/GBWNativeRegistry.luau"))
        records = {}
        for name in files | {"vodka.exe", "vise_core.dll"}:
            path = self.root / name
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_bytes(name.encode())
            if name in files:
                records[name] = k.digest(path)
        process = fake_game(self.root, records, old_version or self.version, native)
        current = S.Session(process.pid, process.exe, process.ticks, process.modules, self.root / "vise_core.dll")
        self.query.return_value = current
        self.monitor = live.Live(self.root, current, native, self.version)
        return records

    def append(self, text):
        with self.log.open("a", encoding="utf8") as stream:
            stream.write(text + "\n")

    def edit(self, prior, replacement):
        log = self.log.read_text(encoding="utf8")
        self.assertIn(prior, log)
        self.log.write_text(log.replace(prior, replacement), encoding="utf8")

    def test_already_registered_needs_no_app_launch_or_write_watchers(self):
        records = self.prepare()
        self.edit("enable_plugin_watch=true enable_luau_watch=true", "enable_plugin_watch=false enable_luau_watch=false")
        self.monitor.before(records, records)
        self.monitor.verify(records)
        self.assertNotIn("launch scanner", self.log.read_text(encoding="utf8"))

    def test_first_install_uninstall_unmounted_changes_are_read_only(self):
        old = self.prepare()
        before = {p: p.read_bytes() for p in self.root.rglob("*") if p.is_file()}
        for a, b in ((None, old), (old, None), (old, {**old, k.GRID[0]: "changed"})):
            with self.assertRaisesRegex(ValueError, "live|Live"):
                self.monitor.before(a, b)
        self.assertEqual(before, {p: p.read_bytes() for p in self.root.rglob("*") if p.is_file()})

    def test_wrong_session_provider_or_resource_cannot_borrow_old_evidence(self):
        old = self.prepare()
        saved = self.log.read_bytes()
        for marker, replacement in (
                (f"root={self.root}", "root=other"), ("pid=712", "pid=1712"),
                ("Kingfisher: VISE debug menu ready", ""), ("[stream:registered_addon]", "[stream:skipped_loaded]"),
                ("[vise-vfs] redirect", "[vise-vfs] ignored"), ("served the keys", "missing"),
                ("scanner=20", "scanner=19"), ("GBWHome15: ready", "GBWHome15: binding fault")):
            with self.subTest(marker=marker):
                self.log.write_bytes(saved)
                self.edit(marker, replacement)
                with self.assertRaises(ValueError):
                    self.monitor.before(old, old)
        self.log.write_bytes(saved)
        self.append("[vise-textures] unloaded cleanly")
        with self.assertRaisesRegex(ValueError, "provider"):
            self.monitor.before(old, old)

    def test_watcher_required_for_the_changed_type_only(self):
        old = self.prepare()
        self.edit("enable_plugin_watch=true", "enable_plugin_watch=false")
        with self.assertRaisesRegex(ValueError, "plugin_watch"):
            self.monitor.before(old, {**old, k.PLUGIN: "different"})
        (self.root / "vise.ini").write_text("[vise]\nenable_luau_watch=false\n")
        with self.assertRaisesRegex(ValueError, "luau_watch"):
            self.monitor.before(old, {**old, k.PERCH: "different"})
        (self.root / "vise.ini").write_text("[vise]\nenable_luau_watch=true\n")
        self.edit("luau directory watch active", "luau directory watch unavailable")
        with self.assertRaisesRegex(ValueError, "Luau watcher"):
            self.monitor.before(old, {**old, k.PERCH: "different"})

    def test_script_switch_waits_for_this_registration_and_times_out(self):
        old = self.prepare()
        new = {**old, k.PHONE: k.sha256(b"new").hexdigest()}
        self.monitor.before(old, new)
        (self.root / k.PHONE).write_bytes(b"new")
        self.append("KingfisherBirdID: unloaded scanner=20\n" + phone(19))
        with self.assertRaisesRegex(ValueError, "Bird ID"):
            self.monitor.verify(new)
        with patch.object(live, "TIMEOUT", 2), patch.object(live.time, "sleep", side_effect=lambda _: self.append(phone())) as wait:
            self.monitor.verify(new)
        wait.assert_called_once()

    def test_phone_update_requires_an_idle_app_and_release_of_the_old_tile(self):
        old = self.prepare()
        new = {**old, k.PHONE: k.sha256(b"new").hexdigest()}
        self.append("KingfisherBirdID: launch scanner=20 claim=true")
        with self.assertRaisesRegex(ValueError, "in use"):
            self.monitor.before(old, new)
        self.append("KingfisherBirdID: tracking started bird=2\nKingfisherBirdID: scanner=20 idle")
        with self.assertRaisesRegex(ValueError, "in use"):
            self.monitor.before(old, new)
        self.append("KingfisherBirdID: tracking stopped bird=2")
        self.monitor.before(old, new)
        self.append(phone())
        with self.assertRaisesRegex(ValueError, "release"):
            self.monitor.verify(new)

    def test_asi_requires_newer_loaded_shadow_and_new_startup(self):
        old = self.prepare(old_version="previous")
        new = {**old, k.PLUGIN: k.sha256(b"new").hexdigest()}
        self.monitor.before(old, new)
        (self.root / k.PLUGIN).write_bytes(b"new")
        image = shadow(self.root, k.PLUGIN, 21, 712)
        self.append(f"Kingfisher: {self.version} spawn TLS slot 0 (Vodka) pid=712\n"
                    "Kingfisher: VISE debug menu ready\nKingfisher: plumage mask=FFF provider=serving")
        with self.assertRaisesRegex(ValueError, "shadow"):
            self.monitor.verify(new)
        current = self.query.return_value
        self.query.return_value = replace(current, modules=(*current.modules, image))
        with self.assertRaisesRegex(ValueError, "confirm kingfisher"):
            self.monitor.verify(new)
        self.append("reloaded plugin 'Kingfisher.asi'")
        self.monitor.verify(new)
        image.write_bytes(b"unrelated")
        with self.assertRaisesRegex(ValueError, "does not match"):
            self.monitor.verify(new)

    def test_log_reset_provider_replacement_or_pid_reuse(self):
        old = self.prepare()
        self.monitor.before(old, old)
        current = self.query.return_value
        self.query.return_value = replace(current, ticks=current.ticks + 1)
        with self.assertRaisesRegex(ValueError, "session changed"):
            self.monitor.verify(old)
        self.query.return_value = current
        previous = self.log.read_bytes()
        self.append("reloaded plugin 'vise-luau.asi'")
        with self.assertRaisesRegex(ValueError, "provider"):
            self.monitor.verify(old)
        self.log.write_bytes(previous[1:])
        with self.assertRaisesRegex(ValueError, "log changed"):
            self.monitor.verify(old)

    def test_native_keeps_old_journal_and_verifies_live_menu_generation(self):
        old = self.prepare(native=True)
        self.monitor.before(old, old)
        self.monitor.verify(old)
        self.append("KingfisherMenu20: released")
        with self.assertRaisesRegex(ValueError, "menu groups"):
            self.monitor.verify(old)
        v19 = {**old, live.OLD_PHONE: "previous"}
        del v19[live.NATIVE_PHONE], v19["plugins/KingfisherMenu20.asi"]
        with self.assertRaisesRegex(ValueError, "journal handover"):
            self.monitor.before(v19, old)


if __name__ == "__main__":
    unittest.main()
