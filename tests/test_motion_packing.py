"""Inspect ZCD channel numbers separately from the pose reader. No game needed."""
from pathlib import Path
import struct
import sys
import unittest

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / 'kingfisher/runtime'))
try:
    import assets
    import numpy as np
except ModuleNotFoundError as exc:
    if exc.name not in ('numpy', 'scipy', 'PIL', 'zcd_write', 'zcd_inspect'):
        raise
    assets = None


@unittest.skipIf(assets is None, 'Requires VISE stream-anim and modelling dependencies')
class MotionPacking(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        frames = 13
        tracks = [dict(bone='SKEL_ROOT', kind='boneTranslation', keyframes=[[0., 0., 0.]]),
                  dict(bone='SKEL_L_Toe_I0', kind='boneRotation', keyframes=[[0., 0., 0., 1.]])]
        cls.expected = {}
        packed = np.column_stack((np.linspace(.02, .10, frames), [.20]*frames,
                                  np.linspace(.16, -.06, frames)))
        for axis in range(4):
            q = np.insert(packed, axis, np.sqrt(1. - (packed*packed).sum(axis=1)), axis=1)
            name = f'rotation_{axis}'
            cls.expected[assets.zcd.joaat(name)] = axis
            tracks.append(dict(bone=name, kind='boneRotation', keyframes=q.tolist()))
        cls.data = assets.encode_pose('wildlife@test', 'packing', frames, tracks)
        anim = assets.zcd_inspect.inspect_bytes(cls.data)['clips'][0]['anims'][0]
        cls.keys = [(tr['bone'], tr['kind']) for tr in anim['tracks']]
        cls.block, = anim['blocks']

    def test_xyz_are_consecutive_for_every_selector(self):
        items = self.block['items']
        self.assertEqual(len(items[7]), 4)
        self.assertEqual(len(items[0]), 1)
        for slot in items[7]:
            index, axis = divmod(slot, 4)
            self.assertEqual(axis, self.expected[self.keys[index][0]])
            self.assertEqual([i % 4 for i in items[2] if i // 4 == index], [1])
            self.assertEqual([i % 4 for i in items[4] if i // 4 == index], [0, 2])

    def test_decoder_never_evaluates_a_padding_address(self):
        # Reproduce the three-rotation tail of the 307-frame calling clip
        # plus every possible remainder in the SIMD groups.
        for n in range(1, 5):
            frames = 307 if n == 3 else 13
            q = assets.R.from_rotvec(np.outer(np.linspace(0., .25, frames), [.2, .4, .7])).as_quat()
            tracks = [dict(bone='SKEL_ROOT', kind='boneTranslation', keyframes=[[.1, .2, .3]])]
            tracks.extend(dict(bone=f'joint_{i}', kind='boneRotation',
                               keyframes=q.tolist() if i < n else [[0., 0., 0., 1.]])
                          for i in range(6))
            data = assets.encode_pose('wildlife@test', 'tail', frames, tracks)
            block = assets.zcd_inspect.inspect_bytes(data)['clips'][0]['anims'][0]['blocks'][0]
            for kind in (2, 7):
                self.assertEqual(len(block['items'][kind]) % 4, 0)
                self.assertTrue(all(0 <= i < 4*len(tracks) for i in block['items'][kind]))
            self.assertEqual(len(block['items'][7]), 4)
            self.assertEqual(len({i//4 for i in block['items'][7]}), 4)

    def test_loader_rejects_the_previous_nightjar_tail(self):
        for kind in (2, 7):
            slots = [83, 123, 282] if kind == 7 else [0, 1, 2]
            block = dict(items={2: [], 7: []}, counts=[0]*11)
            block['items'][kind] = slots
            block['counts'][kind] = 3
            with self.assertRaisesRegex(ValueError, 'Incomplete four-lane'):
                assets.check_groups(block, 89)
            slots.append(356)
            block['counts'][kind] = 4
            with self.assertRaisesRegex(ValueError, 'Out-of-range'):
                assets.check_groups(block, 89)

    def test_direct_crossing_keeps_all_four_lanes_and_signed_interpolation(self):
        # A half-turn on each side of W=0 must never pass through the zero
        # quaternion or read a shared slot back to derive a component.
        for n in (3, 5, 8, 17, 58):
            frames = 17
            q = assets.R.from_euler('y', np.linspace(157., 203., frames), degrees=True).as_quat()
            tracks = [dict(bone='SKEL_ROOT', kind='boneTranslation', keyframes=[[0., .02, 0.]]*frames)]
            moving = set()
            for i in range(88):
                name = f'bone_{i}'
                if i < n:
                    moving.add(assets.zcd.joaat(name))
                tracks.append(dict(bone=name, kind='boneRotation',
                                   keyframes=q.tolist() if i < n else [[0., 0., 0., 1.]]))
            data = assets.encode_pose('wildlife@test', 'direct', frames, tracks, direct=True)
            anim = assets.zcd_inspect.inspect_bytes(data)['clips'][0]['anims'][0]
            b, = anim['blocks']
            self.assertTrue(all(b['counts'][k] % 4 == 0 for k in (0, 2)))
            self.assertEqual(b['counts'][7], 0)
            self.assertEqual(b['counts'][4], 4*n+3)
            keys = [(t['bone'], t['kind']) for t in anim['tracks']]
            read = assets.unpack_pose(data, keys, frames)
            for i, (h, _) in enumerate(keys):
                if h in moving:
                    self.assertEqual([x % 4 for x in b['items'][4] if x // 4 == i], [0, 1, 2, 3])
                    np.testing.assert_allclose(read[:, i], q, atol=.0001)
            tracks[1]['keyframes'][10] = (-q[10]).tolist()
            with self.assertRaisesRegex(ValueError, 'signs'):
                assets.encode_pose('wildlife@test', 'flip', frames, tracks, direct=True)

    def test_invalid_fourth_or_duplicate_scalar_is_rejected(self):
        b = self.block
        table = 16 + b['offset'] + 32 + b['frame_off'] + b['frames'] * b['frame_len'] + 22
        table += sum(8 * ((count + 3) // 4) for count in b['counts'][:4])
        slot = b['items'][4][0]
        self.assertEqual(struct.unpack_from('<H', self.data, table)[0], slot)
        for invalid in (3, 1):
            with self.subTest(lane=invalid):
                corrupted = bytearray(self.data)
                struct.pack_into('<H', corrupted, table, slot + invalid)
                with self.assertRaisesRegex(ValueError, 'Invalid packed XYZ lane'):
                    assets.unpack_pose(corrupted, self.keys, b['frames'])
