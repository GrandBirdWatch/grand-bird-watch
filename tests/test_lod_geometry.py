"""Synthetic regression cases for the four native bird LOD slots."""
from pathlib import Path
from struct import pack_into
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'kingfisher/model'))
try:
    import numpy as np
    import nested_lod as lod
except ModuleNotFoundError as exc:
    if exc.name != 'numpy':
        raise
    np = None


def fixture(nested, bones, shader, key=123):
    """One toy dictionary with a small physical block and noncontiguous lists."""
    data = bytearray(2064 + 96)
    pack_into('<4sIII', data, 0, b'RSC8', 0x1fb1, 2048 + 11, 96 + 1)

    def link(at, dest):
        pack_into('<Q', data, at, 0x50000000 + dest - 16)

    def single(at, slot, dest):
        link(at, slot)
        link(slot, dest)
        pack_into('<HH', data, at+8, 1, 1)

    link(24, 96)
    data[104:106] = bytes([1, 1])
    link(48, 112)
    pack_into('<I', data, 112, key)
    single(64, 128, 160)
    link(176, 400)
    single(416, 448, 480)
    pack_into('<Q', data, 480, shader)
    link(240, 512)
    if nested:
        link(248, 544)
    single(544 if nested else 512, 576, 592)
    single(600, 656, 672)
    pack_into('<H', data, 612, bones)
    link(616, 768)
    link(632, 800)
    data[800:800+4*bones] = bytes(range(4*bones))
    link(680, 960)
    link(736, 1056)
    link(1056, 1088)
    link(1024, 1184)
    for vb, offset, length in [(960, 32, 64), (1088, 0, 32)]:
        pack_into('<IH', data, vb+8, length//4, 4)
        pack_into('<Q', data, vb+24, 0x60000000 + offset)
    data[2064:] = bytes(range(96)) if nested else b'X' * 96
    return bytes(data)


@unittest.skipIf(np is None, 'Install NumPy to test native model packing')
class NativeLOD(unittest.TestCase):
    def test_quantization_axes_and_flat_inlay(self):
        rng = np.random.default_rng(81)
        points = rng.uniform(-.15, .15, (1000, 3))
        for axis in range(3):
            for xyz in (points, points * [1., 1., 0.]):
                word, offset, scale = lod._encode_position(xyz, axis)
                read = lod._decode_position(word, axis, offset, scale)
                self.assertLess(np.max(abs(read-xyz)), 2.5e-6)

    def test_normal_keeps_flags_and_sign(self):
        rng = np.random.default_rng(82)
        n = rng.normal(size=(4096, 3))
        n /= np.linalg.norm(n, axis=1, keepdims=True)
        words = rng.integers(0, 1 << 32, len(n), dtype='u4')
        result = lod._encode_normal(words, n)
        mask = np.where(words >> 31, 0xfff00000, 0xffff0000).astype('u4')
        self.assertTrue(np.array_equal(result & mask, words & mask))
        self.assertGreater(np.min((lod._decode_normal(result)*n).sum(1)), .999)

    def test_compact_list_order_and_buffers(self):
        high, middle, low = fixture(False, 8, 9), fixture(True, 5, 9), fixture(False, 2, 3)
        result = lod.compact_low(high, middle, low)
        out = lod._Part(result, False)
        self.assertEqual(out.bones, 5)
        self.assertEqual(out.key, 123)
        self.assertEqual(out.buffer(out.vb), bytes(range(32, 96)))
        self.assertEqual(out.buffer(out.mb), bytes(range(32)))
        self.assertEqual(result[800:832], bytes(range(20)) + bytes(12))
        self.assertEqual(len(result), out.boundary + 96)

    def test_refuse_mixed_identity_or_wrong_list(self):
        high, low = fixture(False, 8, 9), fixture(False, 2, 3)
        for bad in [fixture(True, 5, 9, key=71), fixture(True, 5, 3),
                    fixture(False, 5, 9), fixture(True, 10, 9), fixture(True, 5, 9)[:-4]]:
            with self.assertRaises(ValueError):
                lod.compact_low(high, bad, low)


if __name__ == '__main__':
    unittest.main()
