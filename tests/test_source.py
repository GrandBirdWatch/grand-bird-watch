"""Portable source checks. The only tracked binaries are the recordings and README poster."""
from pathlib import Path
import ast
import re
import subprocess
import sys
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]
POSTER = "docs/art/grand-bird-watch-poster-v3.png"


class Source(unittest.TestCase):
    def test_readme_poster(self):
        with (ROOT / POSTER).open("rb") as f:
            self.assertEqual(f.read(8), b"\x89PNG\r\n\x1a\n")
        for name in ("README.md", "README.zh-CN.md"):
            self.assertIn(f"]({POSTER})", (ROOT / name).read_text(encoding="utf-8"))

    def test_recordings(self):
        with tempfile.TemporaryDirectory() as temp:
            folder = Path(temp)
            subprocess.run([sys.executable, "-B", ROOT / "kingfisher/runtime/call.py",
                            "--inc", folder / "call.inc",
                            "--preview", folder / "preview/kingfisher-call.wav"], check=True)
            for asset in ("XC476785.md", "XC758306.md", "preview/kingfisher-call.wav",
                          "preview/kingfisher-sing.wav", "call.inc"):
                self.assertTrue((folder / asset).is_file(), asset)

    def test_sources(self):
        for p in (ROOT / "kingfisher").rglob("*.py"):
            ast.parse(p.read_text(encoding="utf-8"), filename=str(p))
        version = (ROOT / "VERSION").read_text().strip()
        self.assertRegex(version, r"^\d+\.\d+\.\d+(-[0-9A-Za-z.-]+)?$")
        for name in ("README.md", "README.zh-CN.md"):
            self.assertIn(version, (ROOT / name).read_text(encoding="utf-8").splitlines()[0])
        builder = (ROOT / "kingfisher/runtime/build.ps1").read_text(encoding="utf-8")
        self.assertIn("$root/VERSION", builder)
        self.assertIn('$work/version.inc', builder)
        plugin = (ROOT / "kingfisher/runtime/Kingfisher.cpp").read_text(encoding="utf-8")
        self.assertIn('#include "version.inc"', plugin)
        self.assertIn('"Grand Bird Watch",projectVersion', plugin)

    def test_grid_description(self):
        folder = ROOT / "kingfisher"
        script = (folder / "KingfisherGrid.luau").read_text(encoding="utf8")
        card = (folder / "progress_card.py").read_text(encoding="utf8")
        label = re.search(r'^DESCRIPTION = "([A-Z_]+)"', card, re.M)[1]
        self.assertIn("(desc, DESCRIPTION, 1)", card)
        self.assertIn("(last.upper(), DISCOVERY.upper(), 1)", card)
        # Same JOAAT key used by the game's DescriptionLabel field.
        h = 0
        for byte in label.lower().encode("ascii"):
            h = ((h + byte) * 1025) & 0xffffffff
            h ^= h >> 6
        h = (h * 9) & 0xffffffff
        h = ((h ^ (h >> 11)) * 32769) & 0xffffffff
        self.assertNotEqual(h, 0x2EB683EA)
        self.assertIn(f"local DESCRIPTION = 0x{h:08X}", script)
        for lang, name in (("ZH", "普通翠鸟"), ("EN", "Common Kingfisher")):
            text = re.search(rf'^local {lang} = "(.+)"', script, re.M)[1]
            self.assertIn(name, text)
            self.assertGreater(len(text), len(name))
            self.assertLessEqual(len(text.encode("utf8")), 255)

    def test_tracked_tree(self):
        if not (ROOT / ".git").exists():
            self.skipTest("Unpacked archive")
        paths = subprocess.check_output(["git", "ls-files", "-z"], cwd=ROOT).decode().split("\0")
        for name in filter(None, paths):
            path = ROOT / name
            self.assertNotIn(Path(name).parts[0], ("build", "dist", ".venv", "output"))
            if name in (POSTER, "kingfisher/runtime/XC476785.wav", "kingfisher/runtime/XC758306.wav"):
                continue
            self.assertIn(path.suffix, ("", ".cpp", ".h", ".py", ".ps1", ".luau", ".txt", ".md", ".yml", ".cmd"))
            self.assertNotIn(b"\x00", path.read_bytes())


if __name__ == "__main__":
    unittest.main()
