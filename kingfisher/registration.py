"""Build independent GTA VI 1.0.2.1 bird definitions, a .zkit and nine drawables.

All PSIN layout checks apply to xboxsx-930 only. Read stock resources from a
local installation, stage the resulting files outside it. See vicerpf 0.7.0
docs/FORMAT.md (PSIN, ped definitions, models and texture catalogues).
"""
import argparse
from hashlib import sha256
from pathlib import Path
from struct import pack, pack_into, unpack_from
import subprocess

from PIL import Image, ImageStat
import table_delta
from textures import layers
from flock import EXTRA

DONOR = "crb_sparrow_house_m_00"
BIRD = "crb_kingfisher_m_00"
OLD_ID, OLD_MODEL = 0x5F87B84E, 0x984A14C449F3CDB2
NEW_ID, NEW_MODEL = 0xE8649257, 0x735D8FC33BE110F2
RIG = "crb_kingfisher_rig_00"
RIG_ID, RIG_MODEL = 0x3619A573, 0x643CCB820ACC37F0
POOL_KEY = 0xAB3FFDFF
DISCOVERY = "discoverable_name_kingfisher_common"
DISCOVERY_ID = 0x2EB683EA
PARTS = ("body", "feather", "teeth")
LODS = ("", "+lo", "+hi")
SOURCE_PARTS = {
    "body": (0xE8E509C7, 0x55A6E34D, 0x446040C0),
    "feather": (0xB677F101, 0x40E885E4, 0x522AA868),
    "teeth": (0x7739D978, 0x296CBDDF, 0x52AF1063),
}
SOURCE_ALBEDOS = {
    "body": (0x2A3699BA7863ECAF, 0x9770DC1D6EDA2542, 0x8E82ED4DDFBD4394),
    "feather": (0xC188C7FDD5F15778, 0xD7B50E96F12715A5, 0x8990F65C628A7A71),
}
# The stock default delegates to kit0. Preserve all four outfit selectors,
# their tags and scale. Each direct kit carries a matching body and teeth.
KIT_ALBEDOS = {
    "body": ("body", "body_female", "body_female"),
    "feather": ("feather",) * 3,
}
OUTFIT_IDS = (0x51FB642F, 0x4019C06C, 0xE93A92AF, 0xD04A64E2)
BASE = Path("packs/base")
KIT = BASE / "data/character_kits_streamed.rpf" / (DONOR + ".zkit")
MESHES = BASE / "models/metapeds_c.rpf"
STOCK = {
    "data/metapeds.zmt": "3f4ea7be260b7f8a00768a445f5ece554a961e11cd5c5c5916e4918cdb6c2a43",
    "data/kitped_definitions.zmt": "8423d936c6512085753ce670f3c35c28234527308011227ffd5bfd6aa03d47aa",
    "models/metapeds_c.zmt": "018a3246b78b77ff1d0443d37dc041f569f7ca0c98b32b52523de827bf5870bd",
    "models/metaped_textures_c.zmt": "54a5b22093b1fc9a8bac5838be6c465e7020b05cdcb985bccb40b49094547e8f",
}


def require(condition, message):
    if not condition:
        raise ValueError(message)


def u32(n):
    return pack("<I", n)


def u64(n):
    return pack("<Q", n)


def replace_exact(data, old, new, count):
    require(len(old) == len(new) and data.count(old) == count,
            f"unexpected reference count for {old.hex()}")
    return data.replace(old, new)


def check_rsc(data):
    require(data[:4] == b"RSC8", "expected a loose RSC8 resource")
    sys_size, gfx_size = unpack_from("<II", data, 8)
    require(16 + (sys_size & ~15) + (gfx_size & ~15) == len(data), "invalid RSC8 sizes")


def seal(data):
    """Write the standard PSIN CHKS footer using the format's signed-byte checksum."""
    require(data[-20:-16] == b"CHKS" and data[:4] == b"PSIN", "invalid PSIN envelope")
    data[-12:-4] = bytes(8)
    h = 0x3FAC7125
    for byte in memoryview(data).cast("b"):
        h = ((h + byte) * 1025) & 0xFFFFFFFF
        h ^= h >> 6
    h = (h * 9) & 0xFFFFFFFF
    h ^= h >> 11
    pack_into(">II", data, len(data)-12, len(data), (h * 32769) & 0xFFFFFFFF)
    return data


def extend_last_block(data, block, addition):
    end, = unpack_from(">I", data, 4)
    require(data[end:end+4] == b"LSCH" and len(addition) % 16 == 0, "unexpected PSIN end")
    size_offset = 12 + (block-1)*16
    size, = unpack_from("<I", data, size_offset)
    require(size + len(addition) < 0x100000, "PSIN block too large")
    pack_into("<I", data, size_offset, size + len(addition))
    pack_into(">I", data, 4, end + len(addition))
    data[end:end] = addition


# ID, model, population, discovery and native scale for compatible rigs.
STREAM_BASES = {
    DONOR: (OLD_ID, OLD_MODEL, 0xA65F5AC3, 0x8B81E831, 1.),
    "crb_robin_american_m_00": (0x98DAA3B7, 0x4AA229ACA02A13CB, 0x1981F959, 0xF2913183, 1.38),
}


def add_ped(data, index, model, identity, fragment, discovery, population, scale, source):
    # Append to the existing 384-byte per-model array. 0x93124EBD (+16)
    # identifies the independent skeleton. Preserve the locomotion type.
    root, n, capacity = unpack_from("<QHH", data, 0x30)
    require((root, n, capacity) == (2, 2714+index, 2714+index), "wrong metapeds layout")
    rows = [data[i:i+384] for i in range(0x40, 0x40 + n*384, 384)]
    base_id, base_model, key, label, base_scale = STREAM_BASES[source]
    row, = [r for r in rows if r[:8] == u64(base_model)]
    require(row[8:24] == pack("<IIQ", base_id, base_id, base_model) and
            row[372:376] == u32(key), "unexpected donor identity")
    require(row[184:188] == u32(label), "unexpected native discovery label")
    require(all(r[:8] != u64(model) and r[8:12] != u32(identity)
                and r[184:188] != u32(discovery)
                and r[372:376] != u32(population) for r in rows), "duplicate ped")
    pack_into("<QIIQ", row, 0, model, identity, identity, fragment)
    pack_into("<I", row, 184, discovery)
    pack_into("<I", row, 372, population)
    require(row[316:324] == pack("<ff", base_scale, .05), "unexpected scale and variation")
    pack_into("<f", row, 316, scale)
    extend_last_block(data, 2, row)
    pack_into("<HH", data, 0x38, n+1, n+1)


def kit_slot(data, key):
    # kitped_definitions uses flat 24-byte entries, unlike the grouped catalogues.
    count, used, ref = unpack_from("<IIQ", data, 0x18050)
    require(count == 4096 and ref == 1 and used < count, "invalid kit map")
    for step in range(count):
        addr = 0x50 + (key + step) % count * 24
        if data[addr:addr+4] in (bytes(4), u32(key)):
            return addr
    raise ValueError("full kit map")


def add_kit_definition(data, outfits, identity, index):
    old, addr = kit_slot(data, OLD_ID), kit_slot(data, identity)
    require(data[addr:addr+24] == bytes(24) and data[old:old+4] == u32(OLD_ID),
            "kit key collision or missing donor")
    n, cap, ptr = unpack_from("<IIQ", data, old+8)
    require((n, cap, ptr & 0xfffff) == (4, 4, 3), "unexpected kit pointer")
    start = 0x18060 + (ptr >> 20)
    rows = data[start:start+n*32]
    for i, key in enumerate(OUTFIT_IDS):
        require(rows[i*32+4:i*32+8] == u32(key), "wrong outfit order")
        pack_into("<I", rows, i*32+4, outfits[key])
    tail_size, = unpack_from("<I", data, 60)
    extend_last_block(data, 4, rows)
    pack_into("<IIIIQ", data, addr, identity, 0, n, cap, (tail_size << 20) | 4)
    pack_into("<I", data, 0x18054, 2717 + index)


def catalog_slot(data, start, stride, key):
    # The two first maps each have 128 groups. A group has 16 control bytes
    # followed by 16 entries. Full groups probe linearly with wraparound.
    tag = key & 127
    for step in range(128):
        group = ((key >> 7) + step) % 128
        p = start + group * (16 + stride*16)
        for i in range(16):
            q = p + 16 + i*stride
            if data[p+i] == 0x80 or (data[p+i] == tag and data[q:q+8] == u64(key)):
                return p+i, q
    raise ValueError("full asset map")


def add_asset(data, old_key, new_key, lods=None, rgb=None):
    mesh = lods is not None
    start, stride, count_at = (0x50, 64, 0x39fe4) if mesh else (0x60, 96, 0x661b4)
    _, old = catalog_slot(data, start, stride, old_key)
    ctrl, new = catalog_slot(data, start, stride, new_key)
    require(data[old:old+8] == data[old+32:old+40] == u64(old_key)
            and data[ctrl] == 0x80, "asset absent or new key already occupied")
    row = data[old:old+stride]
    row[:8] = row[32:40] = u64(new_key)
    if mesh:
        require(row[40:56] == lods[0], "unexpected LOD pair")
        row[40:56] = lods[1]
    else:
        row[88:92] = bytes((*rgb, 255))
    data[ctrl] = new_key & 127
    data[new:new+stride] = row
    count, = unpack_from("<I", data, count_at)
    pack_into("<I", data, count_at, count+1)
    require(catalog_slot(data, start, stride, new_key)[1] == new, "new asset lookup failed")


def build(args):
    game, tool, out = args.game.resolve(), args.tool.resolve(), args.out.resolve()
    require(not out.is_relative_to(game), "output must be outside the game")
    out.parent.mkdir(exist_ok=True, parents=True)

    def run(*cmd):
        return subprocess.check_output([tool, *cmd])

    require(b"0.7.0" in run("--version"), "expected vicerpf 0.7.0")
    tables = {}
    for key, digest in STOCK.items():
        src = run("cat", game / "packs.rpf" / BASE / key)
        require(sha256(src).hexdigest() == digest, "unsupported source version: " + key)
        table_delta.remember(src)
        tables[key] = bytearray(src)

    def ids(kind, labels):
        values = run("hash", kind, *labels).splitlines()
        require(len(values) == len(labels), "unexpected vicerpf id output")
        return dict(zip(labels, (int(x, 16) for x in values)))

    outputs = {}
    for index, spec in enumerate((None, *EXTRA)):
        if spec:
            directory = args.model.parent / "flock"
            bird, identity, model = spec.stem, spec.model_id, spec.model
            rig, rig_id, fragment = spec.rig, spec.rig_id, spec.rig_model
            discovery, population, scale = spec.discovery_id, spec.population, spec.scale
            expected = [spec.discovery, "gbw_" + spec.code + "_population", spec.motion, "display"]
            require(list(ids("joaat", expected).values()) == [discovery, population, spec.dictionary, 0x17D82A47],
                    "unexpected guide, population or animation hash")
        else:
            directory = args.model
            bird, identity, model = BIRD, NEW_ID, NEW_MODEL
            rig, rig_id, fragment = RIG, RIG_ID, RIG_MODEL
            discovery, population, scale = DISCOVERY_ID, POOL_KEY, 1.
        source_model = spec.drawable_source if spec else DONOR
        source_colors = ({"body": 0x03234F1184B6C338, "feather": 0x3B61E7F07332CE93}
                         if source_model == "crb_robin_american_m_00"
                         else {k: v[0] for k, v in SOURCE_ALBEDOS.items()})
        source_keys = ids("joaat", [f"{source_model}_{p}_00" for p in PARTS])
        textures = layers(spec)
        keys = {role: layer[2] for role, layer in textures.items()}
        names = [f"{n}_{p}_00{l}" for n in [DONOR, bird] for p in PARTS for l in LODS]
        if source_model != DONOR:
            names.extend(f"{source_model}_{p}_00{l}" for p in PARTS for l in LODS)
        name64 = ids("name64", names)
        new = ids("joaat", [f"{bird}_{p}_0{i}" for p in PARTS for i in range(3)] +
                  [f"{bird}_{label}" for label in ["kit0", "kit1", "kit2", "default"]])
        outfits = dict(zip(OUTFIT_IDS, list(new.values())[-4:]))
        require(ids("name64", [bird])[bird] == model and ids("joaat", [bird])[bird] == identity,
                "unexpected bird identity")
        add_ped(tables["data/metapeds.zmt"], index, model, identity, fragment, discovery, population, scale, source_model)
        add_kit_definition(tables["data/kitped_definitions.zmt"], outfits, identity, index)
        kit = run("cat", "--loose", game / "packs.rpf" / KIT)
        check_rsc(kit)
        require(sha256(kit[16:]).hexdigest() ==
                "62b1299747ac418a1a2dd3430f66a282e46ffe7f48eb551c2bd853c58b8219ca",
                "wrong kit version")
        require(ids("name64",[rig])[rig]==fragment and ids("joaat",[rig])[rig]==rig_id,
                "unexpected fragment hash")
        skeleton = (directory / (rig + ".zft")).read_bytes()
        check_rsc(skeleton)
        require(source_model.encode() not in skeleton and skeleton.count(rig.encode()) == 2, "wrong fragment")
        outputs[Path("stream") / (rig + ".zft")] = skeleton
        # The two kit fragment tags must match the model's skeleton.
        kit = replace_exact(kit,u32(OLD_ID),u32(rig_id),2)
        for i, (old, target) in enumerate(outfits.items()):
            kit = replace_exact(kit, u32(old), u32(target), 2 if i == 0 else 1)
        for name, target in keys.items():
            slot = name.split("_")[0]
            variation = 1 if name == "body_female" else 0
            source, texture_name, _ = textures[name]
            require(int(run("hash", "name64", texture_name), 16) == target, "texture name mismatch")
            with Image.open(directory / (source + ".png")) as image:
                rgb = [round(x) for x in ImageStat.Stat(image.convert("RGB")).mean]
            add_asset(tables["models/metaped_textures_c.zmt"], SOURCE_ALBEDOS[slot][variation],
                      target, rgb=rgb)
        for slot, originals in SOURCE_ALBEDOS.items():
            for texture, name in zip(originals, KIT_ALBEDOS[slot], strict=True):
                kit = replace_exact(kit, u64(texture), u64(keys[name]),
                                    2 if slot == "body" else 1)

        stage = directory / "packed"
        for part in PARTS:
            old, target = f"{DONOR}_{part}_00", f"{bird}_{part}_00"
            slot = "feather" if part == "feather" else "body"
            native = f"{source_model}_{part}_00"
            lods = [u64(name64[x+"+lo"]) + u64(name64[x+"+hi"]) for x in (native, target)]
            add_asset(tables["models/metapeds_c.zmt"], name64[native], name64[target], lods=lods)
            kit = replace_exact(kit, u64(name64[old]), u64(name64[target]), 3)
            for i, key in enumerate(SOURCE_PARTS[part]):
                kit = replace_exact(kit, u32(key), u32(new[f"{bird}_{part}_0{i}"]), 2)
            for lod in LODS:
                suffix = lod + ".zdd"
                data = (stage / "stream" / (target + suffix)).read_bytes()
                check_rsc(data)
                label = (native + ".#dr").encode()
                data = replace_exact(data, label, (target + ".#dr").encode().ljust(len(label), b"\0"), 1)
                data = replace_exact(data, u32(source_keys[native]), u32(new[target]), 1)
                data = replace_exact(data, u64(source_colors[slot]), u64(keys[slot]), 1)
                require(source_model.encode() not in data, "residual donor model name")
                outputs[Path("stream") / (target + suffix)] = data

        outputs[Path("stream") / (bird + ".zkit")] = kit
    for key, data in tables.items():
        outputs[Path("platform") / BASE / key] = seal(data)
    require(len(outputs) == 15 + 11*len(EXTRA), "incomplete output")
    if out.exists():
        require(all(f.relative_to(out) in outputs for f in out.rglob("*") if f.is_file()),
                "unexpected files in registration staging folder")
    for rel, data in outputs.items():
        p = out / rel
        require(p.resolve().is_relative_to(out) and not p.is_symlink(), "unsafe output path")
        p.parent.mkdir(parents=True, exist_ok=True)
        p.write_bytes(data)
    print(f"Built {len(EXTRA)+1} species with separate outfits, drawables and albedos.")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for opt in ("game", "tool", "model", "out"):
        parser.add_argument("--" + opt, required=True, type=Path)
    build(parser.parse_args())
