"""Shared registry for additional species. Order is the story guide order after #61."""
from typing import NamedTuple


# Never reuse the name of a clip that VISE may have mounted. Bump this
# suffix when publishing changed keyframes, and retain the old generation.
MOTION_REVISION = "_m10"
PREVIOUS_MOTION_REVISIONS = ("", "_m05", "_m07", "_m08")
KINGFISHER_MOTION = "wildlife@kingfisher_v2" + MOTION_REVISION
BLACKBIRD_SONGS = ("XC1180530", "XC1172794", "XC1174967", "XC1104727")
BLACKBIRD_ALARMS = ("XC1136970", "XC1136970-b", "XC1136970-c")
BLACKBIRD_WALKS = ("", "dash", "watch", "double", "search")


def walk_suffix(name):
    return f"_{name}_walk" if name else "_walk"


def motion_files(revision=MOTION_REVISION):
    blackbird = ("", "_walk", "_pull")
    if revision == MOTION_REVISION:
        blackbird += tuple(walk_suffix(n) for n in BLACKBIRD_WALKS[1:])
        blackbird += tuple("_" + n.lower() for n in BLACKBIRD_SONGS[1:])
    return tuple("addon/" + root + revision + suffix + ".zcd"
                 for root, actions in (
                     ("wildlife@kingfisher_v2", ("_water", "_return", "_tiger_feed")),
                     ("wildlife@gbw_nightheron", ("", "_idle")),
                     ("wildlife@gbw_blackbird", blackbird),
                     ("wildlife@gbw_nightjar", ("", "_sleep", "_call")))
                 for suffix in actions)


class Species(NamedTuple):
    code: str
    english: str
    chinese: str
    action: str
    scale: float
    model_id: int
    model: int
    population: int
    discovery_id: int
    dictionary: int
    rig_id: int
    rig_model: int
    layers: tuple

    @property
    def duration_ms(self):
        return 4900 if self.code == "blackbird" else 2000

    @property
    def drawable_source(self):
        # The native robin uses a different body, UV atlas, tongue and jaw index.
        return "crb_robin_american_m_00" if self.code == "blackbird" else "crb_sparrow_house_m_00"

    @property
    def profile_source(self):
        return {"nightheron": "crb_heron_tricolored_m_00", "nightjar": "crb_falcon_peregrineamerican_m_00"}.get(
            self.code, self.drawable_source)

    @property
    def stem(self):
        return f"crb_{self.code}_m_00"

    @property
    def rig(self):
        return f"crb_{self.code}_rig_00"

    @property
    def discovery(self):
        return "discoverable_name_gbw_" + self.code

    @property
    def motion(self):
        return "wildlife@gbw_" + self.code + MOTION_REVISION


EXTRA = (
    Species("nightheron", "Black-crowned Night Heron", "夜鹭", "Fishing Strike", 3.4,
            0x3F34E90F, 0x3505E3E4C14CE080, 0x7B5EA714, 0xD05A4137, 0xFCCDAD58,
            0x83BAF660, 0xA3D37F021005F50B,
            ((54939, 0xFFEFE3A4FFC0C216), (9006, 0xFFF73654B427BD72), (7225, 0xFFF8B9BE9E17EC52))),
    Species("blackbird", "Chinese Blackbird", "乌鸫", "Song (field recording)", 1.5,
            0x53813907, 0x76FCE38A4C4DFF9C, 0x34ACAA2C, 0x5A265625, 0x3C4CF6EF,
            0xD0C377BA, 0xCD6EBA81240B7D62,
            ((2866, 0xFFEECD31BE94F776), (36089, 0xFFFAB12D616FF106), (8794, 0xFFF00FEC9A93484E))),
    Species("nightjar", "Grey Nightjar", "普通夜鹰", "Wing Lift", 1.45,
            0x7E39D8AD, 0x1523406BFA6EAF5F, 0xE31242B0, 0xCD698790, 0x8F90CE57,
            0x4772D313, 0x0570B929CA8F7240,
            ((22072, 0xFFF7AFC4A740A776), (734, 0xFFFA928902C682AE), (66559, 0xFFF458CC5EBE86AA))),
)


def runtime_header():
    return "".join(
        f'{{"{b.english}","{b.chinese}","{b.action}",{b.scale}f,0x{b.model:016x}ull,'
        f'0x{b.population:08x}u,0x{b.discovery_id:08x}u,{{0x{b.dictionary:08x}u,0x17D82A47u,{b.duration_ms}}}}},\n'
        for b in EXTRA)


if __name__ == "__main__":
    from pathlib import Path
    import sys
    Path(sys.argv[1]).write_text(runtime_header(), encoding="utf-8")
