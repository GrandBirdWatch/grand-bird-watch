"""Nightjar contacts must belong to native birds, including in rabbit habitat."""
from pathlib import Path
import sys
import unittest
from unittest.mock import patch

import numpy as np

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
import perch_sites as sites


def at(dx, dy=0, dz=0):
    # PID 48764 logged birds #2 and #4 on this rabbit grazing site.
    return 621.70 + dx, 2716.81 + dy, 6.15 + dz


class NightjarHabitat(unittest.TestCase):
    def setUp(self):
        self.anchors = {
            at(0): (0x916188A3, 1.30),              # rabbit grazing
            at(80): (0x83941407, 1.40),             # deer grazing
            at(0, 24): (0x850C194E, 1.50),          # rabbit resting
            at(80, 24): (0xCFD76E24, 1.60),         # deer resting
            at(0, 32, 2): (0x03006886, 0.70),       # sparrow perch
            at(0, 36, 2): (0x2D38D770, 0.75),       # heron perch
            at(9, 12): (0xA670BA80, -0.60),         # crow feeding under cover
            at(9, -40): (0x7471F626, 0.95),         # turkey feeding in clearing
            at(48, 12): (0x7255BA00, 0.55),         # sparrow near crow
            at(91, 12): (0x7255BA00, -0.20),        # isolated sparrow
            at(7.99, 0, .70): (0xA670BA80, 0.25),   # horizontal clearance < 8 m
            at(80, 5): (0x7471F626, 0.35),          # close to deer
            at(0, 29): (0x7255BA00, 0.15),          # close to rabbit
            at(80, 31): (0xA670BA80, 0.65),         # close to resting deer
            at(12, 14, 1): (0xA670BA80, 0.40),      # too far above terrain
            at(14, 12): (0x7471F626, 0.10),         # submerged
        }

    def generate(self):
        wild = {0xDBCE0401: {at(0, 35): 0.},
                0x7255BA00: {p: yaw for p, (k, yaw) in self.anchors.items() if k == 0x7255BA00}}
        # One flat one-metre terrain tile with a small water patch.
        x, y, z = at(14, 12)
        quads = np.array([[x-1, y-1, x+1, y+1, z+.2]])
        tile = int(24576-y)//512*32 + int(x+13312)//512
        ground = np.full((512, 512), 32768 + round(z*40.96), dtype='<u2')
        with patch.object(sites, 'terrain', return_value=(quads, {tile: 'tile.dds'})), \
             patch.object(sites.np, 'fromfile', return_value=ground):
            return sites.habitats(None, self.anchors, wild)

    def test_bird_contacts_and_headings_are_preserved(self):
        roles = self.generate()
        self.assertEqual(roles['nightjarGround'], {at(9, 12): -.60, at(91, 12): -.20})
        self.assertEqual(roles['nightjarHawking'],
                         {at(9, 12): -.60, at(9, -40): .95, at(91, 12): -.20})
        self.assertEqual(roles['nightjarRoost'], {at(0, 32, 2): .70})

    def test_sparrow_sites_when_other_feeders_are_unavailable(self):
        del self.anchors[at(9, 12)], self.anchors[at(9, -40)]
        roles = self.generate()
        for role in ('nightjarGround', 'nightjarHawking'):
            self.assertEqual(roles[role], {at(48, 12): .55, at(91, 12): -.20})

    def test_mammal_sites_alone_cannot_fill_an_empty_index(self):
        for p in (at(9, 12), at(9, -40), at(48, 12), at(91, 12)):
            del self.anchors[p]
        with self.assertRaisesRegex(ValueError, 'Incomplete terrestrial habitat'):
            self.generate()


if __name__ == '__main__':
    unittest.main()
