"""Append all Grand Bird Watch species to the two story discovery lists."""
import argparse
from hashlib import sha256
from pathlib import Path
from struct import pack, pack_into, unpack_from
import subprocess
import xml.etree.ElementTree as ET

import table_delta
from deploy import COLLECTION, STATS
from flock import EXTRA
from registration import DISCOVERY, DISCOVERY_ID, require, seal, u32
from verify_registration import blocks

STOCK_COUNT = 60
DISCOVERIES = [DISCOVERY, *(bird.discovery for bird in EXTRA)]
DISCOVERY_IDS = [DISCOVERY_ID, *(bird.discovery_id for bird in EXTRA)]
TOTAL = STOCK_COUNT + len(DISCOVERIES)


def birds(xml):
    root = ET.fromstring(xml)
    group, = root.findall("./Collections/Item[@key='PROG_ANIMALS_BIRDS']/Items")
    return [item.text for item in group.findall("Item")]


def append_collection(original):
    require(sha256(original).hexdigest() ==
            "e93f817707885e50a17d2b2974b421a64e97f373a292d9e3ad13e36e70eae05b",
            "unexpected discovery collection")
    names = birds(original)
    require(len(names) == STOCK_COUNT and all(label.encode() not in original for label in DISCOVERIES),
            "unexpected bird list")
    last = f"        <Item>{names[-1]}</Item>\r\n".encode()
    require(original.count(last) == 1, "ambiguous last bird")
    added = b"".join(f"        <Item>{label}</Item>\r\n".encode() for label in DISCOVERIES)
    return original.replace(last, last + added)


def append_stats(original, ids):
    # Stock 1.0.2.1 has a 60-element array in block 46 shared by reference
    # from the story category map. Move only this array to the block's tail.
    require(sha256(original).hexdigest() ==
            "c20694623ca8e35e7ab05e6f613111f345b85bc7322b73e151c9849fcf2cddba",
            "unexpected story stats")
    pages = blocks(original)
    old = b"".join(map(u32, ids))
    shared = pages[46]
    require(len(ids) == STOCK_COUNT and shared.count(old) == 1 and
            all(u32(key) not in shared for key in DISCOVERY_IDS),
            "story and discovery list differ or bird already present")
    descriptor = pack("<QHHI", (shared.index(old) << 20) | 46, STOCK_COUNT, STOCK_COUNT, 0)
    require(pages[22].count(descriptor) == original.count(descriptor) == 1,
            "expected a single story bird array")
    pos = original.index(descriptor)
    data = bytearray(original)
    pack_into("<QHH", data, pos, (len(shared) << 20) | 46, TOTAL, TOTAL)
    extra = old + b"".join(map(u32, DISCOVERY_IDS))
    size = len(shared) + len(extra)
    old_span = (len(shared)+15) & ~15
    span = (size+15) & ~15
    start = original.index(shared)
    data[start+len(shared):start+old_span] = extra + bytes(span-size)
    pack_into("<I", data, 12+16*45, size)
    pack_into(">I", data, 4, unpack_from(">I", original, 4)[0] + span-old_span)
    return seal(data)


def verify_stats(original, result, ids):
    before, after = blocks(original), blocks(result)
    require(len(before) == len(after) and all(before[i] == after[i] for i in range(len(before))
                                             if i not in (22, 46)), "unrelated stats changed")
    # Follow the live entry, not a byte search for the obsolete array.
    ref, n, capacity = unpack_from("<QHH", after[22], 8048)
    page = after[ref & 0xfffff]
    offset = ref >> 20
    require(n == capacity == len(ids) == TOTAL and ids[STOCK_COUNT:] == DISCOVERY_IDS and
            page[:offset] == before[46] and
            page[offset:] == b"".join(map(u32, ids)), "invalid story bird list")
    require(before[22][:8048] == after[22][:8048] and before[22][8060:] == after[22][8060:],
            "unexpected changes to story categories")


def build(game, tool, names, out):
    require(not out.is_relative_to(game), "guide output must be outside the game")
    def run(*args):
        return subprocess.check_output([tool, *args, "--names", names,
                                        "--exe", game / "game_scarlett_master.exe"])

    def write(rel, data):
        dest = out / rel
        require(dest.resolve().is_relative_to(out), "unsafe guide output")
        dest.parent.mkdir(parents=True, exist_ok=True)
        dest.write_bytes(data)

    original = run("cat", game / "common.rpf/data/ai/discoverablecollections.meta")
    stats = run("cat", game / "pack/story000/story000.rpf/data/metadata/progression/stats_story000.zmt")
    collection = append_collection(original)
    labels = birds(collection)
    require(labels == birds(original) + DISCOVERIES, "stock bird order changed")
    ids = [int(value, 16) for value in subprocess.check_output(
        [tool, "hash", "joaat", *labels]).splitlines()]
    require(len(set(ids)) == TOTAL and ids[STOCK_COUNT:] == DISCOVERY_IDS and
            ids[labels.index("discoverable_name_sparrow_house")] == 0x8B81E831,
            "duplicate or invalid discovery labels")
    updated = append_stats(stats, ids[:STOCK_COUNT])
    verify_stats(stats, updated, ids)
    table_delta.remember(original)
    table_delta.remember(stats)
    write(COLLECTION, collection)
    write(STATS, updated)

    print(f"PASS native bird collections and story stats: {STOCK_COUNT} original entries + {len(DISCOVERIES)} new")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for option in ("game", "tool", "names", "out"):
        parser.add_argument("--" + option, required=True, type=Path)
    build(**{k: v.resolve() for k, v in vars(parser.parse_args()).items()})
