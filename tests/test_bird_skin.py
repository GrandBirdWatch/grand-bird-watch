"""Offline regression tests for native weight transfer. No game files needed."""
from pathlib import Path
import struct
import sys
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / 'kingfisher/species'))
try:
    import numpy as np
    import drawable_skin as skin
except ModuleNotFoundError as exc:
    if exc.name not in ('numpy', 'scipy'):
        raise
    np = None


class Mesh:
    def __init__(self, names, joints, weights):
        self.g = dict(nodes=[dict(name=x) for x in names],
                      skins=[dict(joints=list(range(len(names))))])
        self.data = dict(POSITION=np.array([[0., 0., 1.], [0., 1., 2.]], 'f4'),
                         JOINTS_0=np.array(joints, 'u1'), WEIGHTS_0=np.array(weights, 'u1'))

    def parts(self):
        yield 'body', {k: k for k in self.data}, None

    def view(self, key):
        return self.data[key]


@unittest.skipIf(np is None, 'Install the optional modelling dependencies')
class Skin(unittest.TestCase):
    def setUp(self):
        self.work = tempfile.TemporaryDirectory()
        self.addCleanup(self.work.cleanup)
        self.path = Path(self.work.name) / 'test.zdd'
        self.old = Mesh(['unused', 'a', 'b'], [[1, 2, 0, 0], [2, 0, 0, 0]],
                        [[210, 45, 0, 0], [255, 0, 0, 0]])
        self.fit = Mesh(['unused', 'a', 'b'], [[2, 1, 0, 0], [2, 0, 0, 0]],
                        [[150, 105, 0, 0], [255, 0, 0, 0]])
        self.local = Mesh(['b', 'a'], [[1, 0, 0, 0], [0, 0, 0, 0]],
                          [[210, 45, 0, 0], [255, 0, 0, 0]])
        data = bytearray(416)
        for lane, offset, fmt in [(16, 0, 28), (20, 8, 30)]:
            struct.pack_into('<I', data, 4*lane, offset)
            data[208+lane] = 4
            data[260+lane] = fmt
        data[400:] = bytes([210, 45, 0, 0, 255, 0, 0, 0, 9, 13, 12, 2, 13, 17, 0, 0])
        self.path.write_bytes(data)

    def test_three_independent_palettes(self):
        skin.write_skin(self.path, (400, 0), self.local, self.local, self.old, self.fit)
        self.assertEqual(list(self.path.read_bytes()[400:]),
                         [150, 105, 0, 0, 255, 0, 0, 0, 13, 9, 12, 2, 13, 17, 0, 0])

    def test_lod_and_padding(self):
        reduced = Mesh(['a', 'b'], [[0, 1, 0, 0], [1, 0, 0, 0]],
                       [[210, 45, 0, 0], [255, 0, 0, 0]])
        reduced.data['POSITION'][0, 2] += .0002
        skin.write_skin(self.path, (400, 0), reduced, self.local, self.old, self.fit)
        self.assertEqual(list(self.path.read_bytes()[400:402]), [150, 105])
        self.assertEqual(list(self.path.read_bytes()[408:]), [13, 9, 12, 2, 13, 17, 0, 0])

    def test_bad_palette_leaves_file_intact(self):
        data = bytearray(self.path.read_bytes())
        data[412] = 7
        self.path.write_bytes(data)
        with self.assertRaisesRegex(ValueError, 'Ambiguous'):
            skin.write_skin(self.path, (400, 0), self.local, self.local, self.old, self.fit)
        self.assertEqual(self.path.read_bytes(), data)

    def test_refuse_bad_weight_sum(self):
        self.fit.data['WEIGHTS_0'][0, 1] = 104
        data = self.path.read_bytes()
        with self.assertRaisesRegex(ValueError, 'normalization'):
            skin.write_skin(self.path, (400, 0), self.local, self.local, self.old, self.fit)
        self.assertEqual(self.path.read_bytes(), data)
