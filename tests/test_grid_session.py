"""Cross-check the native Progress readback separate from photo registration."""
from pathlib import Path
import unittest

from kingfisher.phone.grid_status import grid_status


class GridSession(unittest.TestCase):
    def test_progress_receipts(self):
        root = Path.cwd()
        asset = root / "plugins/GBWAssets/grid/progressdataset_core_kf_w94sfza.zmt"
        boot = "[INFO] vise_core bootstrap started; run\n[WARN] GBWGrid: timeout pid=39380\n"
        start = "[INFO] GBWGrid10: armed 1.1.0+tequila.10 pid=39380\n"
        source = "[INFO] GBWGrid10: source pid=39380 pool=7 local=280 previous=0x00E200FD\n"
        event = "[INFO] GBWGrid10: {} pid=39380 key=35659497 typeId=11 strIdx=316633 rawIdx=100 rsc=0 file=" + str(asset) + "\n"
        pending = boot + start + source + event.format("submitted")
        verified = pending + event.format("verified")
        loaded = verified + event.format("loaded")
        for lines, expected in ((boot, None), (pending, "submitted"), (verified, "verified"), (loaded, "loaded"),
                                (loaded + boot, None), (loaded + "GBWGrid10: retired pid=39380", None),
                                (verified + event.format("readback_failed"), "readback_failed"),
                                (verified + '[vise-vfs] [stream:replaced_late] progressdataset_core.zmt', "conflicting-provider"),
                                (boot + start + event.format("skipped_loaded"), "skipped_loaded"),
                                (verified.replace("source pid=39380", "source pid=99"), "invalid-source"),
                                (verified.replace(source, ""), "invalid-receipt"),
                                (verified.replace("rawIdx=100", "rawIdx=65535"), "invalid-receipt"),
                                (verified.replace(str(asset), str(root / "wrong.zmt")), "invalid-receipt"),
                                (verified + event.format("loaded").replace("316633", "316634"), "invalid-receipt"),
                                (pending + event.format("loaded"), "invalid-receipt")):
            self.assertEqual(grid_status(lines, root, 39380), expected)
        existing = verified.replace("submitted", "already_ours").replace("00E200FD", "00000064")
        self.assertEqual(grid_status(existing + "GBWGrid9: retired pid=39380 status=0", root, 39380), "verified")
        self.assertEqual(grid_status(existing.replace("00000064", "00000065"), root, 39380), "invalid-receipt")
        self.assertIsNone(grid_status(loaded, root, 42))
