"""Walk a staged bird's registration chain and compare every stock catalog entry."""
from argparse import ArgumentParser
from pathlib import Path
from struct import unpack_from
import subprocess

from textures import verify_textures
from registration import (BASE, BIRD, DONOR, LODS, NEW_ID, NEW_MODEL, OLD_ID, RIG, RIG_MODEL, RIG_ID,
                          DISCOVERY_ID, PARTS, POOL_KEY, STOCK, TARGET_ALBEDOS, check_rsc,
                          require, seal, u32, u64)


def blocks(data):
    end = int.from_bytes(data[4:8], "big")
    count = unpack_from("<H", data, data.index(b"LRSC", end)+68)[0]
    pos = 16 * (count+1)
    result = [None]
    for i in range(count):
        size, = unpack_from("<I", data, 12+16*i)
        result.append(data[pos:pos+size])
        pos = (pos+size+15) & ~15
    require(pos == end and seal(bytearray(data)) == data, "PSIN length or checksum mismatch")
    return result


def registry(data, index, width):
    pages = blocks(data)
    groups, count, ref = unpack_from("<IIQ", pages[-1], index*16)
    table = pages[ref & 0xfffff][ref >> 20:]
    slots = {}
    for group in range(groups):
        pos = group * (16+16*width)
        for i, tag in enumerate(table[pos:pos+16]):
            if tag == 0x80:
                continue
            a = pos + 16 + i*width
            row = table[a:a+width]
            key, = unpack_from("<Q", row)
            require(key & 127 == tag and key not in slots, "bad control byte or duplicate key")
            home = (key >> 7) % groups
            while home != group:
                p = home * (16+16*width)
                require(0x80 not in table[p:p+16], "unreachable catalogue entry")
                home = (home+1) % groups
            slots[key] = row
    require(count == len(slots), "wrong catalogue count")
    return slots


def kit_pages(data):
    check_rsc(data)
    offsets = unpack_from("<Q", data, 0x48)[0] - 0x50000000 + 16
    count = unpack_from("<H", data, 0x5c)[0]
    pages = {}
    for i in range(count):
        kind, size, ptr = unpack_from("<IIQ", data, offsets+i*16)
        pos = ptr - 0x50000000 + 16
        require(16 <= pos <= len(data)-size, "kit reference outside resource")
        pages[kind] = data[pos:pos+size]
    return pages


def verify_outfits(pages, variants, mesh_keys):
    """Follow outfit → alias or component → material; colors are not inferred by counts."""
    outfits = pages[0xA9D57751]
    refs = pages[0x67E54CB2]
    components = pages[0xF795E8BA]
    surfaces = pages[0x37E52277]
    require(len(outfits) == 4*80 and len(components) == 9*88 and len(surfaces) == 9*184,
            "wrong kit record count")
    parts = {}
    for offset in range(0, len(components), 88):
        key = components[offset:offset+4]
        count, cap, ptr = unpack_from("<IIQ", components, offset+8)
        pos = ptr >> 20
        require(count == cap == 1 and (ptr & 0xfffff) == 5 and pos % 184 == 0
                and pos+184 <= len(surfaces), "invalid component-to-surface pointer")
        mesh, color = unpack_from("<QQ", surfaces, pos+8)
        parts[key] = (mesh_keys[mesh], color)
    require(len(parts) == 9, "duplicate component ID")

    links = {}
    for offset in range(0, len(outfits), 80):
        count, cap, ptr = unpack_from("<IIQ", outfits, offset+56)
        pos = ptr >> 20
        require(count == cap and count in (1, 3) and (ptr & 0xfffff) == 1 and pos % 8 == 0
                and pos+count*8 <= len(refs), "invalid outfit reference")
        links[outfits[offset:offset+4]] = [refs[i:i+4] for i in range(pos, pos+count*8, 8)]
    require(len(set(variants)) == 4 and set(variants) == set(links)
            and links[variants[3]] == [variants[0]], "stock default outfit alias changed")
    used = set()
    for key, sex in zip(variants, ("male", "female", "female", "male"), strict=True):
        targets = links[key]
        if len(targets) == 1:
            targets = links[targets[0]]
        used.update(targets)
        body = TARGET_ALBEDOS["body" if sex == "male" else "body_female"]
        require(len(targets) == 3 and dict(parts[k] for k in targets) == {
            "body": body, "teeth": body, "feather": TARGET_ALBEDOS["feather"]},
            f"wrong body, bill or feather color in {sex} outfit 0x{int.from_bytes(key, 'little'):08X}")
    require(used == set(parts), "unused component")


def verify(game, tool, loose):
    def original(key):
        return subprocess.check_output([tool, "cat", game / "packs.rpf" / BASE / key])

    def table(key):
        return (loose / "platform" / BASE / key).read_bytes()

    stock, defs, mesh, texture = STOCK
    before, after = blocks(original(stock)), blocks(table(stock))
    root, n, capacity = unpack_from("<QHH", after[1])
    require(root == 2 and n == capacity == 2715 and after[2][:-384] == before[2],
            "unexpected stock model changes")
    row = after[2][-384:]
    require(row[184:188] == u32(DISCOVERY_ID) and after[2].count(u32(DISCOVERY_ID)) == 1,
            "missing or shared kingfisher discovery label")
    require(unpack_from("<QIIQ", row) == (NEW_MODEL, NEW_ID, NEW_ID, RIG_MODEL) and
            row[372:376] == u32(POOL_KEY), "wrong model, skeleton or population key")
    pre, post = blocks(original(defs)), blocks(table(defs))
    slots = [i for i in range(0, len(post[1]), 24) if post[1][i:i+4] == u32(NEW_ID)]
    slot, = slots
    require(slot == (NEW_ID % 4096)*24 and pre[1][slot:slot+24] == bytes(24)
            and pre[1][:slot] == post[1][:slot] and pre[1][slot+24:] == post[1][slot+24:]
            and post[3] == pre[3] and post[4][:-128] == pre[4], "unexpected kit edits")
    require(unpack_from("<IIQ", post[2]) == (4096, 2717, 1), "invalid kit map count")
    n, cap, ref = unpack_from("<IIQ", post[1], slot+8)
    require(n == cap == 4 and ref == (len(pre[4]) << 20 | 4), "invalid kit pointer")
    donor, = [i for i in range(0, len(pre[1]), 24) if pre[1][i:i+4] == u32(OLD_ID)]
    ptr, = unpack_from("<Q", pre[1], donor+16)
    stock_outfits = pre[ptr & 0xfffff][ptr >> 20:(ptr >> 20)+128]
    new_outfits = post[4][-128:]
    variants = []
    for i in range(0, 128, 32):
        a, b = stock_outfits[i:i+32], new_outfits[i:i+32]
        require(a[:4] == b[:4] and a[8:] == b[8:], "outfit selector, flags or scale changed")
        variants.append(b[4:8])

    def added(key, idx, stride, number):
        orig = registry(original(key), idx, stride)
        result = registry(table(key), idx, stride)
        require(orig.items() <= result.items() and len(result) == len(orig)+number,
                "unexpected stock catalogue changes")
        return {k: result[k] for k in result.keys()-orig.keys()}

    drawables = added(mesh, 0, 64, 3)
    colors = added(texture, 1, 96, 3)
    require(set(colors) == set(TARGET_ALBEDOS.values()), "wrong albedo IDs")
    verify_textures(game, loose)
    root = loose / "stream"
    require(not list(root.rglob(DONOR+"*")), "donor resource in staging")
    kit, = root.rglob(BIRD + ".zkit")
    stream = kit.parent
    fragment = (stream/(RIG+".zft")).read_bytes()
    check_rsc(fragment)
    require(fragment.count(RIG.encode())==2 and kit.read_bytes().count(u32(RIG_ID))==2,
            "fragment links missing")
    pages = kit_pages(kit.read_bytes())
    components = pages[0xF795E8BA]
    part_ids = {components[i:i+4] for i in range(0, len(components), 88)}
    mesh_keys = {}
    for part in PARTS:
        stem = f"{BIRD}_{part}_00"
        ids = subprocess.check_output([tool, "hash", "name64",
            *(stem+lod for lod in LODS)]).splitlines()
        row = drawables[int(ids[0],16)]
        mesh_keys[int(ids[0],16)] = part
        require(row[32:56] == b"".join(u64(int(k,16)) for k in ids), "bad LOD links")
        albedo = u64(TARGET_ALBEDOS["feather" if part == "feather" else "body"])
        for lod in LODS:
            data = (stream / (stem+lod+".zdd")).read_bytes()
            check_rsc(data)
            keyaddr = unpack_from("<Q", data, 0x30)[0] - 0x50000000 + 16
            require(data[keyaddr:keyaddr+4] in part_ids and data.count(albedo) == 1
                    and (stem+".#dr").encode() in data, "mesh or material link broken")
    verify_outfits(pages, variants, mesh_keys)
    print("PASS stock records, selectors and scales intact; 9 drawables, 3 textures. "
          "kit0/default: male, kit1/kit2: female, body and teeth agree for every outfit.")


if __name__ == "__main__":
    cli = ArgumentParser(description=__doc__)
    for opt in ("game", "tool", "loose"):
        cli.add_argument("--" + opt, type=Path, required=True)
    verify(**vars(cli.parse_args()))
