"""Small insert/edit lists against the player's local, validated 1.0.2.1 tables.

Only the build records inputs in the persistent cache. An installer may supply
its own verified, temporary originals for the duration of a single install.
The VISE 0.9.x compatibility layer still needs a regular file per logical path.
"""
from contextvars import ContextVar
from hashlib import sha256
import json
import os
from pathlib import Path

from deploy import checked, digest, outside_game, require

MAX_PATCH = 16384
BASES = {
    "mods/platform/packs/base/data/kitped_definitions.zmt":
        "8423d936c6512085753ce670f3c35c28234527308011227ffd5bfd6aa03d47aa",
    "mods/platform/packs/base/data/metapeds.zmt":
        "3f4ea7be260b7f8a00768a445f5ece554a961e11cd5c5c5916e4918cdb6c2a43",
    "mods/platform/packs/base/models/metaped_textures_c.zmt":
        "54a5b22093b1fc9a8bac5838be6c465e7020b05cdcb985bccb40b49094547e8f",
    "mods/platform/packs/base/models/metapeds_c.zmt":
        "018a3246b78b77ff1d0443d37dc041f569f7ca0c98b32b52523de827bf5870bd",
    "mods/common/data/ai/discoverablecollections.meta":
        "e93f817707885e50a17d2b2974b421a64e97f373a292d9e3ad13e36e70eae05b",
    "mods/story000/data/metadata/progression/stats_story000.zmt":
        "c20694623ca8e35e7ab05e6f613111f345b85bc7322b73e151c9849fcf2cddba",
    "mods/stream/KingfisherGrid/progressdataset_core_kf_w94sfza.zmt":
        "a632ef4406e92e6e70483e71dfa6926899cc302df331b9b234f19e15a6ac2be7",
}


KIT_BASE = BASES["mods/platform/packs/base/data/kitped_definitions.zmt"]
temporary_bases = ContextVar("temporary_bases", default=None)


def cache():
    parent = Path(os.environ.get("LOCALAPPDATA", Path.home() / ".cache"))
    return outside_game(parent / "GrandBirdWatch" / "tables" / "1.0.2.1")


def remember(data):
    key = sha256(data).hexdigest()
    dest = checked(cache(), key)
    dest.parent.mkdir(exist_ok=True, parents=True)
    if not dest.exists():
        with dest.open("xb") as f:
            f.write(data)
    require(digest(dest) == key, f"Damaged local table cache: {dest}")
    return key


def encode(base, result):
    # Each current PSIN/RBF/XML input grows at one position at most. The
    # other edits are fixed-width differences (counts, indexes and footer).
    growth = len(result) - len(base)
    require(0 <= growth < MAX_PATCH, "Unexpected table growth")
    # The kit map's empty slots can match eight bytes 512 bytes apart.
    # Its rows are appended immediately before LSCH, unlike the stats table.
    base_hash = sha256(base).hexdigest()
    kit = base_hash == KIT_BASE
    boundary = int.from_bytes(base[4:8], "big") if kit else None
    if kit:
        require(base[boundary:boundary+4] == result[boundary+growth:boundary+growth+4] == b"LSCH",
                "Unexpected kit footer")

    pos = shift = 0
    edits = []
    while pos < len(base):
        if base[pos:pos+256] == result[pos+shift:pos+shift+256]:
            pos += 256
            continue
        if base[pos] == result[pos+shift]:
            pos += 1
            continue
        if growth and not shift and (pos == boundary if kit else
                                     base[pos:pos+8] == result[pos+growth:pos+growth+8]):
            edits.append([pos, 0, result[pos:pos+growth].hex()])
            shift = growth
            continue
        start = pos
        while pos < len(base) and base[pos] != result[pos+shift]:
            pos += 1
            require(pos-start < MAX_PATCH, "Unexpected table layout")
        edits.append([start, pos-start, result[start+shift:pos+shift].hex()])
        require(len(edits) <= 256, "Unexpected number of edits")
    if growth and not shift:
        edits.append([len(base), 0, result[len(base):].hex()])
    raw = json.dumps({"version": 1, "base": base_hash,
                      "result": sha256(result).hexdigest(), "edits": edits},
                     separators=(",", ":")).encode()
    require(len(raw) <= MAX_PATCH, "Table patch exceeds size limit")
    require(apply(raw, base) == result, "Table patch verification failed")
    return raw


def apply(raw, base):
    require(len(raw) <= MAX_PATCH, "Oversized table patch")
    spec = json.loads(raw)
    require(isinstance(spec, dict) and spec.get("version") == 1 and
            spec.get("base") == sha256(base).hexdigest(), "Wrong original table")
    edits = spec.get("edits")
    require(isinstance(edits, list) and len(edits) <= 256, "Invalid edit list")
    out = bytearray()
    end = 0
    for item in edits:
        require(isinstance(item, list) and len(item) == 3, "Invalid table edit")
        pos, count, hexdata = item
        require(type(pos) is int and type(count) is int and isinstance(hexdata, str)
                and end <= pos <= len(base) and 0 <= count <= len(base)-pos, "Invalid edit span")
        data = bytes.fromhex(hexdata)
        require(data and count in (0, len(data)), "Only insertion or fixed-width edits allowed")
        out.extend(base[end:pos])
        out.extend(data)
        end = pos + count
    out.extend(base[end:])
    require(sha256(out).hexdigest() == spec.get("result"), "Table merge mismatch")
    return bytes(out)


def read_base(key):
    require(isinstance(key, str) and len(key) == 64 and all(c in "0123456789abcdef" for c in key),
            "Invalid table cache key")
    file = checked(temporary_bases.get() or cache(), key)
    require(file.is_file() and digest(file) == key,
            "Missing or modified local table cache. Run Setup.ps1 -BuildOnly on this PC first.")
    return file.read_bytes()


def result_hash(path, name):
    require(path.stat().st_size <= MAX_PATCH, "Oversized table patch")
    spec = json.loads(path.read_bytes())
    require(isinstance(spec, dict) and spec.get("version") == 1 and
            spec.get("base") == BASES[name], "Wrong table patch")
    return spec.get("result")


def load(path, name):
    require(path.stat().st_size <= MAX_PATCH, "Oversized table patch")
    raw = path.read_bytes()
    return apply(raw, read_base(BASES[name]))
