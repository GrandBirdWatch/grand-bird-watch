"""Read back GBW colours from a built or published mods directory, without running the game.

Run with --game <read-only root> --mods <runner/mods>. The original pool is
used only for its directory. All pixels come from the mod's own .dgtex files.
This checks files, including retained LODs. Live delivery still needs read logs.
"""
from argparse import ArgumentParser
from pathlib import Path
from struct import unpack_from

from PIL import Image, ImageChops, ImageStat

from flock import EXTRA
from registration import BASE, BIRD, LODS, PARTS, check_rsc, require, u32, u64
from textures import ALBEDOS, TEXTURES, layers, sdk, verify_textures
from verify_registration import blocks, kit_pages, registry, verify_outfits


def decode_mips(data):
    """Inverse of the 512-square, 4 KiB Gfx10 BC7 layout, independent of the writer."""
    require(len(data) == 352256, "Incorrect texture size")
    # The first 8 KiB read contains the 64px mip and a shared tile for 32..4px.
    # Each origin is an offset in bytes and two coordinates in 4x4 blocks.
    origins = ((90112, 0, 0), (24576, 0, 0), (8192, 0, 0), (4096, 0, 0),
               (0, 8, 0), (0, 4, 8), (0, 0, 12), (0, 0, 8))
    for level, (base, x0, y0) in enumerate(origins):
        n = 128 >> level
        linear = bytearray(n*n*16)
        for y in range(y0, y0+n):
            for x in range(x0, x0+n):
                tile = (y//16)*(n//16) + x//16
                # Within a 16x16 tile the block index bits, low to high, are yyxxyxyx.
                index = ((y & 3) | (x & 3) << 2 | (y & 4) << 2 | (x & 4) << 3
                         | (y & 8) << 3 | (x & 8) << 4)
                src = base + tile*4096 + index*16
                dst = ((y-y0)*n + x-x0)*16
                require(data[src] != 0, f"Invalid BC7 block at mip {level}, byte {src}")
                linear[dst:dst+16] = data[src:src+16]
        yield Image.frombytes("RGBA", (n*4, n*4), bytes(linear), "bcn", 7)


def verify_pixels(role, data, source, ttpf):
    # Preserve the 0.6.42 full-size mean channel error limit. A 4px mip has
    # just one BC7 block, so use a wider tolerance for the lowest levels.
    limits = (4, 8, 10, 16, 20, 20, 24, 24)
    expected = ttpf._mip_chain(source, 8)
    for i, (original, decoded) in enumerate(zip(expected, decode_mips(data), strict=True)):
        error = max(ImageStat.Stat(ImageChops.difference(decoded, original)).mean)
        mean = ImageStat.Stat(decoded).mean
        require(error < limits[i] and min(mean[:3]) < 245 and mean[3] > 0,
                f"{role} mip {i} failed colour check, mean RGBA {mean}, max channel MAE {error:.2f}")
        if i == 0 or i == 3:
            print(f"{role} {decoded.width}px mean RGBA {tuple(map(round, mean))}, max channel MAE {error:.2f}")


def check_drawable(path, stem, key, nested, dgtex):
    # sdk() exposes VISE's resource readers. A ZDD has a dictionary in
    # front of its drawable, unlike a standalone ZDR.
    import drawable_write
    import zdr
    data = path.read_bytes()
    check_rsc(data)
    resource = zdr.Resource(data[16:], unpack_from("<I", data, 8)[0] & ~15)
    drawable = zdr.Drawable(resource, resource.sp(resource.sp(48)))
    require(drawable.name == stem + ".#dr" and drawable.shader_count == 1 and
            zdr.u32(resource.sys, resource.sp(32)) == dgtex.joaat(stem),
            f"{path}: unexpected dictionary or shader count")
    shader = resource.sp(resource.sp(drawable.group + 16))
    record = drawable_write.texture_records(resource, shader).get(0xC8E8C282)  # DiffuseTex
    require(record is not None and zdr.u64(resource.sys, record + 8) == key,
            f"{path}: DiffuseTex does not point to {key:016X}")
    require(tuple(map(bool, drawable.lods)) == (True, nested, False, False),
            f"{path}: missing or unexpected LOD list")
    for models in drawable.lods:
        for model in models or ():
            require(model.shaders == [0], f"{path}: wrong material index")
    return 1 + int(nested)


def check_colors(game, mods, images):
    verify_textures(game, mods)
    dgtex, ttpf = sdk()
    base = mods / "platform" / BASE
    catalog = registry((base / "models/metaped_textures_c.zmt").read_bytes(), 1, 96)
    meshes = registry((base / "models/metapeds_c.zmt").read_bytes(), 0, 64)
    kits = blocks((base / "data/kitped_definitions.zmt").read_bytes())
    require(len({item[2] for item in ALBEDOS.values()}) == len(ALBEDOS), "Duplicate GBW albedo key")
    for role, (stem, _, key) in ALBEDOS.items():
        item = dgtex.read_dgtex(mods / TEXTURES[role])
        require(item["pieces"] == [8192, 16384, 65536, 262144], f"{role}: wrong mip ranges")
        folder = "model" if stem.startswith(BIRD + "_") else "flock"
        with Image.open(images / folder / (stem + ".png")) as source:
            require(source.size == (512, 512) and source.mode == "RGBA", f"{role}: wrong source format")
            rgb = bytes(map(round, ImageStat.Stat(source.convert("RGB")).mean))
            row = catalog[key]
            require(row[32:40] == u64(key) and row[88:92] == rgb + b"\xff",
                    f"{role}: material key or fallback colour mismatch")
            verify_pixels(role, item["data"], source, ttpf)

    stream = mods / "stream" / "Kingfisher"
    files = levels = 0
    for spec in (None, *EXTRA):
        bird = spec.stem if spec else BIRD
        colors = {role: entry[2] for role, entry in layers(spec).items()}
        kit, = stream.rglob(bird + ".zkit")
        identity = u32(dgtex.joaat(bird))
        slot, = (i for i in range(0, len(kits[1]), 24) if kits[1][i:i+4] == identity)
        count, cap, ptr = unpack_from("<IIQ", kits[1], slot+8)
        require(count == cap == 4, f"{bird}: wrong number of outfits")
        rows = kits[ptr & 0xfffff][ptr >> 20:(ptr >> 20) + 128]
        variants = [rows[i+4:i+8] for i in range(0, 128, 32)]
        mesh_keys = {}
        for part in PARTS:
            stem = f"{bird}_{part}_00"
            ids = [dgtex.mm3_64(stem + lod) for lod in LODS]
            mesh_keys[ids[0]] = part
            require(meshes[ids[0]][32:56] == b"".join(map(u64, ids)), f"{stem}: wrong LOD references")
            for lod in LODS:
                name = stem + lod + ".zdd"
                matches = list(stream.rglob(name))
                require(matches, f"Missing {name}")
                # Any retained generation may still be resident after a rescan.
                for path in matches:
                    key = colors["feather" if part == "feather" else "body"]
                    levels += check_drawable(path, stem, key, lod == "", dgtex)
                    files += 1
        verify_outfits(kit_pages(kit.read_bytes()), variants, mesh_keys, colors)
    print(f"PASS offline: {len(ALBEDOS)*8} BC7 mips, {(1+len(EXTRA))*4} outfits, "
          f"{files} ZDD files and {levels} LOD lists including retained versions")


if __name__ == "__main__":
    parser = ArgumentParser(description=__doc__)
    parser.add_argument("--game", type=Path, required=True)
    parser.add_argument("--mods", type=Path, required=True)
    parser.add_argument("--images", type=Path, default=Path(__file__).resolve().parents[1] / "build/kingfisher")
    check_colors(**vars(parser.parse_args()))
