"""Patch format and boundaries, using synthetic data."""
import json
from pathlib import Path
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "kingfisher"))
import table_delta as d


class Tables(unittest.TestCase):
    def test_insert_and_index_changes(self):
        base = bytes(range(251)) * 500
        for pos in (0, 1, 255, 256, 7890, len(base)):
            data = bytearray(base)
            data[17:20] = b"abc"
            data[-10:-7] = b"xyz"
            data[pos:pos] = b"kingfisher"
            raw = d.encode(base, data)
            self.assertLess(len(raw), 600)
            self.assertEqual(d.apply(raw, base), data)
            with self.assertRaisesRegex(ValueError, "original"):
                d.apply(raw, base[:-1])

    def test_bad_edits(self):
        base = b"baseline"
        delta = json.loads(d.encode(base, base + b"x"))
        for edits in ([[-1, 0, "ab"]], [[8, 1, "ab"]], [[0, 2, "00"]],
                      [[4, 1, "00"], [2, 0, "aa"]], [[5, 0, "ef"]]):
            with self.assertRaises(ValueError):
                d.apply(json.dumps(dict(delta, edits=edits)).encode(), base)
