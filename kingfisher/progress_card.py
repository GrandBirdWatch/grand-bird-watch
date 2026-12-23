"""Build the optional loose VISE progress row and a local model thumbnail."""
import argparse
from hashlib import sha256
from pathlib import Path
from struct import pack
import subprocess
from PIL import Image, ImageOps
import table_delta
from deploy import outside_game

from guide import birds
from registration import DISCOVERY, require

ARCHIVE = Path("data/ui/ui_content.rpf")
DATASET = Path("progress/datasets/progressdataset_core.zmt")
OUTPUT = "mods/stream/KingfisherGrid/progressdataset_core_kf_w94sfza.zmt"
DATASET_SHA = "a632ef4406e92e6e70483e71dfa6926899cc302df331b9b234f19e15a6ac2be7"
TOPIC = "animals_birds"
DESCRIPTION = "PROG_DISC_ANIMALS_KINGFISHER_DETAIL"
THUMB = "GRID_KF_BIRD_PHOTO"


def field(text):
    raw = text.encode("ascii") + b"\0"
    return b"\xfd\xff" + pack("<I", len(raw)) + raw


def append_card(data, stock, thumbnail=THUMB):
    # RBF0 has end markers, not item counts. Use the last bird as the schema
    # for a discoverable with the standard locked and unlocked info panels.
    require(sha256(data).hexdigest() == DATASET_SHA, "unknown UI dataset")
    require(len(stock) == 60 and DISCOVERY not in stock and DISCOVERY.encode() not in data,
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
    row = data[start:end]
    for old, new, count in [
        (last, DISCOVERY, 2),
        (last.upper(), DISCOVERY.upper(), 1),
        ("GRID_SML_L_ANML_COCKATOO_YELLOWCRESTED", thumbnail, 1),
        (desc, DESCRIPTION, 1),
    ]:
        require(row.count(field(old)) == count, f"invalid card field {old}")
        row = row.replace(field(old), field(new))
    return data[:end] + row + data[end:]


def build(game, tool, names, out):
    outside_game(out)
    require(not out.is_relative_to(game), "Build outside the game folder")
    def read(path):
        return subprocess.check_output([tool, "cat", game / path, "--names", names,
                                        "--exe", game / "game_scarlett_master.exe"])
    stock = birds(read("common.rpf/data/ai/discoverablecollections.meta"))
    original = read("data.rpf" / ARCHIVE / DATASET)
    data = append_card(original, stock)
    table_delta.remember(original)
    require(sha256(data).hexdigest() == "0baedbb23bd785353deffbb818fb5f33e8f65bdb3917a063cf46ba691027f009",
            "Unexpected progress grid")
    dest = out / OUTPUT
    dest.parent.mkdir(parents=True, exist_ok=True)
    dest.write_bytes(data)
    image = out / "scripts/KingfisherGrid/kingfisher.jpg"
    image.parent.mkdir(parents=True, exist_ok=True)
    with Image.open(out / "preview/perch-0.png") as preview:
        shot = ImageOps.pad(preview.convert("RGB"), (512,512), color=preview.convert("RGB").getpixel((0,0)))
        shot.save(image, quality=93)
    script = Path(__file__).with_name("KingfisherGrid.luau")
    (out / "scripts" / script.name).write_bytes(script.read_bytes())
    print("PASS progress card 61 and locally generated thumbnail")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for option in ("game", "tool", "names", "out"):
        parser.add_argument("--" + option, required=True, type=Path)
    build(**{k: v.resolve() for k, v in vars(parser.parse_args()).items()})
