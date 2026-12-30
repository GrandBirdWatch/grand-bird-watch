"""Read-only checks of GBWGrid10, its discovery tables and four progress cards."""
import argparse
from io import BytesIO
import json
from pathlib import Path
import re
from struct import unpack_from
import sys

from PIL import Image

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
import build
sys.path.insert(0, str(build.ROOT / "kingfisher"))
import guide
import progress_card
import textures


def check_build():
    receipt = json.loads(build.safe(build.WORK / "tested.json").read_bytes())
    assert set(receipt) == {*build.SOURCES, "asset", "baseline", "binary"}
    assert receipt["asset"] == build.ASSET and receipt["baseline"] == build.BASELINE
    for name in build.SOURCES:
        build.pinned(HERE / name, receipt[name])
    for name, pin in build.HELPERS.items():
        build.pinned(HERE / name, pin)
    binary = build.pinned(build.WORK / "GBWGrid10.asi", receipt["binary"])
    build.check_binary(binary)
    print("PASS GBWGrid10 build receipt and source pins", receipt["binary"])
    return receipt["binary"]


def check_tables(root, fixture):
    dgtex, _ = textures.sdk()
    mods = root / "mods"
    labels = guide.birds(build.safe(mods / guide.COLLECTION).read_bytes())
    assert len(labels) == len(set(labels)) == 64 and labels[60:] == guide.DISCOVERIES
    ids = [dgtex.joaat(name) for name in labels]
    assert ids[60:] == guide.DISCOVERY_IDS
    # Follow the live story array reference, not the unused 60-entry array.
    pages = guide.blocks(build.safe(mods / guide.STATS).read_bytes())
    ref, count, capacity = unpack_from("<QHH", pages[22], 8048)
    assert count == capacity == 64 and ref & 0xfffff == 46
    assert tuple(ids) == unpack_from("<64I", pages[46], ref >> 20)
    assert dgtex.joaat("progress/datasets/progressdataset_core") == dgtex.joaat(Path(build.FILENAME).stem) == 0x35659497
    assert dgtex.mm3_64("progress/datasets/progressdataset_core") == 0xbb07e51b07f62c2d
    folder = mods / "stream/KingfisherGrid" if fixture else root / "plugins/GBWAssets/grid"
    grid = build.pinned(folder / build.FILENAME, build.ASSET)
    at, inserted = 1439681, 1571
    original = grid[:at] + grid[at + inserted:]
    assert build.digest(original) == progress_card.DATASET_SHA
    assert progress_card.append_cards(original, labels[:60], labels[60:]) == grid
    field = progress_card.field
    section = grid.split(field("animals_birds"), 1)[1].split(field("animals_sealife"), 1)[0]
    positions = [section.index(field(label)) for label in labels]
    assert positions == sorted(positions)
    print("PASS 64 ordered discovery, active story and progress grid entries, one 1571-byte insertion")

    source = build.safe(root / "scripts/KingfisherGrid.luau").read_text(encoding="utf-8-sig")
    records = re.findall(r'code = "(\w+)", description = 0x([0-9A-F]+),\s+name = "(\w+)",\s+'
                         r'zh = "([^"]+)",\s+en = "([^"]+)"', source)
    assert len(records) == len(progress_card.CARDS) == 4
    for card, (code, desc, key, zh, en) in zip(progress_card.CARDS, records, strict=True):
        assert card.code == code and key == card.thumbnail.lower()
        assert int(desc, 16) == dgtex.joaat(card.description.lower())
        assert all(0 < len(text.encode("utf8")) <= 255 for text in (zh, en))
        assert source.count(f'{key} = "0x{dgtex.mm3_64(key):016x}"') == 1
        raw = build.safe(root / "scripts/KingfisherGrid" / (code + ".jpg")).read_bytes()
        with Image.open(BytesIO(raw)) as photo:
            photo.load()
            assert photo.format == "JPEG" and photo.size == ((800, 533) if code == "kingfisher" else (512, 512))
    print("PASS four JPEGs, picture keys, description keys and eight localized labels")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--root", type=Path, help="Read the external Tequila installation instead of the offline fixture")
    parser.add_argument("--installed", action="store_true", help="Require the tested GBWGrid10.asi on disk")
    args = parser.parse_args()
    if not __debug__:
        parser.error("Run with assertions enabled")
    if args.installed and args.root is None:
        parser.error("--installed requires --root")
    binary = check_build()
    check_tables(args.root or build.DATA, args.root is None)
    if args.root:
        build.pinned(args.root / "plugins/GBWGrid.asi", build.BASELINE)
        if args.installed:
            build.pinned(args.root / "plugins/GBWGrid10.asi", binary)
            print("PASS installed GBWGrid10 matches the tested candidate")
    print("Disk checks only. Session registration, streaming and the displayed total require separate evidence.")


if __name__ == "__main__":
    main()
