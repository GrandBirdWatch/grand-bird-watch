"""Portable source checks for the GBW runtime, recordings, poster and legacy glyphs."""
from pathlib import Path
import ast
from hashlib import sha256
from struct import pack
import re
import subprocess
import sys
import tempfile
import unittest
from unittest.mock import patch

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools"))
from flock import BLACKBIRD_ALARMS, BLACKBIRD_SONGS, BLACKBIRD_WALKS, EXTRA, motion_files
import progress_card as grid

POSTER = "docs/art/grand-bird-watch-poster-v3.png"
GLYPHS = "assets/fonts/gbw_glyphs_18_f7539447.png"


class Source(unittest.TestCase):
    def test_script_install_names(self):
        import manage
        scripts = ROOT / "src/scripts"
        expected = {
            "scripts/KingfisherBirdID.luau": "BirdID.luau",
            "scripts/KingfisherGrid.luau": "BirdGuide.luau",
            "scripts/KingfisherPerches.luau": "Perches.luau",
            "scripts/KingfisherPlumage.luau": "Plumage.luau",
        }
        self.assertEqual({p.name for p in scripts.glob("*.luau")}, set(expected.values()))
        self.assertEqual({n for n in manage.ALL if n.endswith(".luau")}, set(expected))
        records = {dest: sha256((scripts / name).read_bytes()).hexdigest() for dest, name in expected.items()}
        manage.verify_scripts(records)
        for dest in expected:
            with self.subTest(dest=dest), self.assertRaisesRegex(ValueError, dest):
                manage.verify_scripts({**records, dest: "wrong script"})

    def test_language_tables(self):
        from src.phone.locale_hashes import generate, GROUPS
        source = (ROOT / "src/scripts/BirdID.luau").read_text("utf8")
        hashes = generate()
        self.assertIn(hashes["hash.luau"], source)
        self.assertEqual(hashes["Language18.h"], (ROOT / "src/phone/Language18.h").read_text("utf8"))
        self.assertIn('pcall(vise.native.call,"0x397CA033246E825A","->u32")', source)
        self.assertNotIn('sparrow == "麻雀"', source)
        labels = source.split("local L = { codes=", 1)[1].split("\n}}", 1)[0]
        self.assertEqual(re.findall(r'"([^"]+)"', labels.splitlines()[0]), [g.split()[0] for g in GROUPS])
        rows = re.findall(r'^    (\w+) = \{(".*")\},$', labels, re.M)
        self.assertEqual(len(rows), 72)
        prompts = source.split("L.trackingPrompts = {", 1)[1].split("\n}", 1)[0]
        hud = re.findall(r'^    (\w+) = \{(".*")\},$', prompts, re.M)
        self.assertEqual({k for k, _ in hud}, {"pin", "track", "switchPin", "switch", "unpin", "stop"})
        self.assertEqual(len({k for k, _ in rows + hud}), 78)
        for language in zip(*(ast.literal_eval("[" + raw + "]") for _, raw in hud)):
            self.assertEqual(len(set(language)), 6, language)
        for key, raw in rows + hud:
            values = ast.literal_eval("[" + raw + "]")
            self.assertEqual(len(values), 13, key)
            for item in values:
                self.assertTrue(0 < len(item.encode("utf8")) <= 255, key)
                self.assertEqual(values[0].count("%s"), item.count("%s"), key)
        self.assertEqual(sha256((ROOT / GLYPHS).read_bytes()).hexdigest(),
                         "f7a5933382edd2c0860078246129b08bd5cb2f5d522edcfe7585d45aac27763b")
        self.assertIn(Path(GLYPHS).stem, source)

    def test_readme_poster(self):
        with (ROOT / POSTER).open("rb") as f:
            self.assertEqual(f.read(8), b"\x89PNG\r\n\x1a\n")
        for name in ("README.md", "README.zh-CN.md"):
            self.assertIn(f"]({POSTER})", (ROOT / name).read_text(encoding="utf-8"))

    def test_release_docs_match_the_source_version(self):
        version = (ROOT / "VERSION").read_text().strip()
        notes = f"docs/releases/v{version}.md"
        for name in ("README.md", "README.zh-CN.md", notes):
            text = (ROOT / name).read_text(encoding="utf-8")
            for suffix in ("source.zip", "Windows-Launcher.zip"):
                self.assertIn(f"Grand-Bird-Watch-{version}-{suffix}", text)
            self.assertIn("SHA256SUMS.txt", text)
            if name != notes:
                self.assertIn(f"]({notes})", text)
                for link in re.findall(r"\]\(([^)]+)\)", text):
                    if not link.startswith(("#", "https://")):
                        self.assertTrue((ROOT / link.split("#")[0]).is_file(), link)

    def test_recordings(self):
        with tempfile.TemporaryDirectory() as temp:
            folder = Path(temp)
            subprocess.run([sys.executable, "-B", ROOT / "tools/runtime/call.py",
                            "--inc", folder / "call.inc",
                            "--preview", folder / "preview/kingfisher-call.wav"], check=True)
            self.assertFalse(list(folder.glob("XC*.md")))
            for asset in ("preview/blackbird-song.wav", "preview/blackbird-alarm.wav", "preview/nightjar-call.wav",
                          "preview/kingfisher-call.wav", "preview/kingfisher-sing.wav", "call.inc"):
                self.assertTrue((folder / asset).is_file(), asset)

            clips = dict(zip(("song", "song-kunming", "song-songjiang", "song-minhang",
                              "alarm", "alarm-b", "alarm-c"), BLACKBIRD_SONGS + BLACKBIRD_ALARMS, strict=True))
            seen = set()
            for kind, source in clips.items():
                preview = (folder / f"preview/blackbird-{kind}.wav").read_bytes()
                self.assertEqual(preview, (ROOT / f"assets/audio/blackbird/{source}.wav").read_bytes())
                credit = (ROOT / "assets/audio/blackbird" / (source.split("-")[0]+".md")).read_text("utf-8")
                self.assertIn(sha256(preview).hexdigest(), credit)
                self.assertIn("Turdus mandarinus", credit)
                self.assertNotIn(preview, seen)
                seen.add(preview)

    def test_blackbird_motion_generation(self):
        current = motion_files()
        previous = motion_files("_m08")
        self.assertEqual(len(previous), 11)
        self.assertEqual(len(set(current)), 9+len(BLACKBIRD_WALKS)+len(BLACKBIRD_SONGS))
        self.assertFalse(set(previous) & set(current))
        self.assertEqual(sum(n.endswith("_walk.zcd") for n in current), len(BLACKBIRD_WALKS))

    def test_sources(self):
        for folder in ("src", "tools", "installer"):
            for p in (ROOT / folder).rglob("*.py"):
                ast.parse(p.read_text(encoding="utf-8"), filename=str(p))
        version = (ROOT / "VERSION").read_text().strip()
        self.assertRegex(version, r"^\d+\.\d+\.\d+(-[0-9A-Za-z.-]+)?$")
        for name in ("README.md", "README.zh-CN.md"):
            self.assertIn(version, (ROOT / name).read_text(encoding="utf-8").splitlines()[0])
        builder = (ROOT / "src/runtime/build.ps1").read_text(encoding="utf-8")
        self.assertIn("$root/VERSION", builder)
        self.assertIn('$work/version.inc', builder)
        plugin = (ROOT / "src/runtime/GrandBirdWatch.cpp").read_text(encoding="utf-8")
        self.assertIn('#include "version.inc"', plugin)
        self.assertIn('"Grand Bird Watch",projectVersion', plugin)

    def test_plumage_keys_are_exact_and_match_menu_order(self):
        from textures import TARGET_ALBEDOS
        code = (ROOT / "src/scripts/Plumage.luau").read_text(encoding="utf8")
        self.assertEqual(re.findall(r'"([A-F0-9]{16})"', code),
                         [f"{key:016X}" for key in TARGET_ALBEDOS.values()])
        self.assertEqual(len(TARGET_ALBEDOS), 12)

    def test_grid_description(self):
        script = (ROOT / "src/scripts/BirdGuide.luau").read_text(encoding="utf8")
        phone = (ROOT / "src/scripts/BirdID.luau").read_text(encoding="utf8")
        pictures = re.findall(r'code = "(\w+)", description = 0x([A-F0-9]+),\s+name = "(\w+)"', script)
        keys = re.search(r'local descriptionKeys = \{(.*?)\}',phone)[1]
        self.assertEqual(re.findall(r"0x([0-9A-F]+)",keys), [row[1] for row in pictures])
        names, descriptions = [
            [re.findall(r'"([^"]+)"', lang) for lang in re.findall(r'\{ -- [^\n]+\n([\s\S]*?)\n        \},', block)]
            for block in phone.split("L.birds = {",1)[1].split("local descriptionKeys",1)[0].split("local descriptions =")]
        for entries, size in ((names, 15), (descriptions, 4)):
            self.assertEqual(len(entries), 13)
            for language in entries:
                self.assertEqual(len(set(language)), size)
                self.assertTrue(all(0 < len(text.encode("utf8")) <= 255 for text in language))
        rows = [(*picture, descriptions[-1][i], descriptions[0][i]) for i, picture in enumerate(pictures)]
        codes = ["kingfisher", "nightheron", "blackbird", "nightjar"]
        self.assertEqual([r[0] for r in rows], codes)
        self.assertEqual([c.code for c in grid.CARDS], codes)
        names = [("普通翠鸟", "Common Kingfisher"), *((b.chinese, b.english) for b in EXTRA)]
        photos = ["5d98ec369243f54e", "2d05a8a63dc48189", "217de04c046c6392", "28341599271ebd9e"]
        ids = {0x2EB683EA, *(b.discovery_id for b in EXTRA)}
        self.assertEqual(len(ids), len(codes))
        for card, row, pair, photo in zip(grid.CARDS, rows, names, photos, strict=True):
            code, description, name, zh, en = row
            with self.subTest(bird=code):
                # The text label and the discovery title have distinct JOAAT keys.
                h = 0
                for byte in card.description.lower().encode("ascii"):
                    h = ((h + byte) * 1025) & 0xffffffff
                    h ^= h >> 6
                h = (h * 9) & 0xffffffff
                h = ((h ^ (h >> 11)) * 32769) & 0xffffffff
                self.assertEqual(h, int(description, 16))
                self.assertNotIn(h, ids)
                ids.add(h)
                self.assertEqual(card.thumbnail.lower(), name)
                self.assertIn(f'{name} = "0x{photo}"', script)
                for text, title in zip((zh, en), pair):
                    self.assertIn(title, text)
                    self.assertGreater(len(text), len(title))
                    self.assertLessEqual(len(text.encode("utf8")), 255)

    def test_grid_preserves_stock_and_matches_each_discovery(self):
        stock = [f"test_{i}" for i in range(59)] + ["discoverable_name_cockatoo_yellowcrested"]
        discoveries = ["discoverable_name_kingfisher_common", *(b.discovery for b in EXTRA)]

        def row(label, photo, description):
            return (pack("<QQ", 2, 3) + grid.field(label) * 2 + grid.field(label.upper()) +
                    grid.field(photo) + grid.field(description) + b"\xff" * 8)

        head = grid.field("animals_birds") + row(stock[-1], "GRID_SML_L_ANML_COCKATOO_YELLOWCRESTED",
                                               "PROG_DISC_ANIMALS_COCKATOO_YELLOWCRESTED_DESC")
        tail = b"\xff" * 4 + grid.field("animals_sealife")
        source = head + tail
        more = b"".join(row(name, card.thumbnail, card.description)
                        for name, card in zip(discoveries, grid.CARDS, strict=True))
        with patch.object(grid, "DATASET_SHA", sha256(source).hexdigest()):
            self.assertEqual(grid.append_cards(source, stock, discoveries), head + more + tail)
            for bad in (discoveries[:-1], discoveries[:3] + [stock[-1]], [discoveries[0]] * 4):
                with self.assertRaises(ValueError):
                    grid.append_cards(source, stock, bad)

    def test_tracked_tree(self):
        if not (ROOT / ".git").exists():
            self.skipTest("Unpacked archive")
        paths = subprocess.check_output(["git", "ls-files", "-z"], cwd=ROOT).decode().split("\0")
        for name in filter(None, paths):
            path = ROOT / name
            self.assertNotIn(Path(name).parts[0], ("build", "dist", ".venv", "output", "kingfisher", "common"))
            if name in (POSTER, GLYPHS, "assets/audio/nightjar/XC815589.wav", "assets/audio/kingfisher/XC476785.wav", "assets/audio/kingfisher/XC758306.wav") or name in {
                    f"assets/audio/blackbird/{take}.wav" for take in BLACKBIRD_SONGS + BLACKBIRD_ALARMS}:
                continue
            if name != "src/progress/policy.hpp":
                self.assertIn(path.suffix, ("", ".cpp", ".h", ".py", ".ps1", ".luau", ".txt", ".md", ".yml", ".cmd", ".html"))
            self.assertNotIn(b"\x00", path.read_bytes())


if __name__ == "__main__":
    unittest.main()
