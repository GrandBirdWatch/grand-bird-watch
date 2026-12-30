"""Build the optional Birds grid and thumbnails from local model previews."""
import argparse
from dataclasses import dataclass
from hashlib import sha256
from pathlib import Path
from struct import pack
import subprocess
import table_delta
from deploy import checked, outside_game, require
from flock import EXTRA

ARCHIVE = Path("data/ui/ui_content.rpf")
DATASET = Path("progress/datasets/progressdataset_core.zmt")
OUTPUT = "mods/stream/KingfisherGrid/progressdataset_core_kf_w94sfza.zmt"
DATASET_SHA = "a632ef4406e92e6e70483e71dfa6926899cc302df331b9b234f19e15a6ac2be7"
TOPIC = "animals_birds"


@dataclass(frozen=True)
class Card:
    code: str
    description: str
    thumbnail: str
    preview: str


CARDS = [
    Card("kingfisher", "PROG_DISC_ANIMALS_KINGFISHER_DETAIL", "GRID_KF_BIRD_PHOTO", "perch-0.png"),
    *(Card(b.code, f"PROG_DISC_ANIMALS_GBW_{b.code.upper()}_DETAIL",
           f"GRID_GBW_{b.code.upper()}_PHOTO", b.code + ".png") for b in EXTRA),
]


def field(text):
    raw = text.encode("ascii") + b"\0"
    return b"\xfd\xff" + pack("<I", len(raw)) + raw


def append_cards(data, stock, discoveries):
    # RBF0 has end markers, not item counts. Use the last bird as the schema
    # for a discoverable with the standard locked and unlocked info panels.
    require(sha256(data).hexdigest() == DATASET_SHA, "unknown UI dataset")
    require(len(stock) == 60 and len(discoveries) == len(CARDS) == len(set(discoveries)) and
            all(label not in stock and label.encode() not in data for label in discoveries),
            "unexpected Birds collection")
    last = stock[-1]
    require(last == "discoverable_name_cockatoo_yellowcrested", "unexpected final bird")
    first = data.index(field(TOPIC))
    next_tab = data.index(field("animals_sealife"), first)
    start = data.index(field(last), first, next_tab) - 16
    # Eight bytes per existing element descriptor: Item, then ID.
    require(data[start:start+16] == pack("<QQ", 2, 3), "unexpected card header")
    desc = "PROG_DISC_ANIMALS_COCKATOO_YELLOWCRESTED_DESC"
    end = data.index(field(desc), start, next_tab) + len(field(desc)) + 8
    require(data[end-8:end+4] == b"\xff"*12, "unexpected tab terminators")
    rows = []
    for label, card in zip(discoveries, CARDS, strict=True):
        row = data[start:end]
        for old, new, count in [
            (last, label, 2),
            (last.upper(), label.upper(), 1),
            ("GRID_SML_L_ANML_COCKATOO_YELLOWCRESTED", card.thumbnail, 1),
            (desc, card.description, 1),
        ]:
            require(row.count(field(old)) == count, f"invalid card field {old}")
            row = row.replace(field(old), field(new))
        rows.append(row)
    return data[:end] + b"".join(rows) + data[end:]


def build(game, tool, names, out):
    from PIL import Image, ImageOps
    from guide import DISCOVERIES, birds

    outside_game(out)
    require(not out.is_relative_to(game), "Build outside the game folder")
    def read(path):
        return subprocess.check_output([tool, "cat", game / path, "--names", names,
                                        "--exe", game / "game_scarlett_master.exe"])
    stock = birds(read("common.rpf/data/ai/discoverablecollections.meta"))
    original = read("data.rpf" / ARCHIVE / DATASET)
    data = append_cards(original, stock, DISCOVERIES)
    table_delta.remember(original)
    require(sha256(data).hexdigest() == "ca0627f344931d4ca75e913359c5077454068ae1fcf2b9cdc4d36dd44940ce58",
            "Unexpected progress grid")
    dest = checked(out, OUTPUT)
    dest.parent.mkdir(parents=True, exist_ok=True)
    dest.write_bytes(data)
    for card in CARDS:
        image = checked(out, f"scripts/KingfisherGrid/{card.code}.jpg")
        image.parent.mkdir(parents=True, exist_ok=True)
        with Image.open(checked(out, "preview/" + card.preview)) as preview:
            rgb = preview.convert("RGB")
            shot = ImageOps.pad(rgb, (512, 512), color=rgb.getpixel((0, 0)))
            shot.save(image, quality=93)
    script = Path(__file__).resolve().parents[1] / "src/scripts/BirdGuide.luau"
    checked(out, "scripts/KingfisherGrid.luau").write_bytes(script.read_bytes())
    print(f"PASS {len(CARDS)} progress cards and locally generated thumbnails")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for option in ("game", "tool", "names", "out"):
        parser.add_argument("--" + option, required=True, type=Path)
    build(**{k: v.resolve() for k, v in vars(parser.parse_args()).items()})
