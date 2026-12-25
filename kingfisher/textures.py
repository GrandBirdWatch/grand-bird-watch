"""Pinned VISE 0.9.5 texture names for the 1.0.2.1 ped pool."""
from pathlib import Path
import sys
from flock import EXTRA

STORE = "data/ttdb/peds/ttdb_peds_2_3.ttpf"
TEMPLATE = 0x01D1771379AAC256  # BC7 sRGB, 512 square, 8 mips, mode 4.
# Keep the source PNG names stable. The suffixes are the first names allocated
# by VISE after the final stock key in shard 2. Never remap a stock texture.
ALBEDOS = {
    role: (stem, f"{stem}_{suffix}", key)
    for role, stem, suffix, key in (
        ("body", "crb_kingfisher_m_00_body_c0_000_ab", 19091, 0xFFF6669FB5C3A36E),
        ("body_female", "crb_kingfisher_m_00_body_c0_001_ab", 46785, 0xFFF1E38A030E8EC2),
        ("feather", "crb_kingfisher_m_00_feather_c0_000_ab", 26285, 0xFFF95CC73673841A),
    )
}
def layers(bird):
    if bird is None:
        return {k: ALBEDOS[k] for k in ("body", "body_female", "feather")}
    rows = {}
    for role, (index, key) in zip(("body", "body_female", "feather"), bird.layers, strict=True):
        stem = ALBEDOS[role][0].replace("kingfisher", bird.code)
        rows[role] = stem, f"{stem}_{index}", key
    return rows


for bird in EXTRA:
    for role, value in layers(bird).items():
        ALBEDOS[bird.code + "_" + role] = value
TARGET_ALBEDOS = {role: row[2] for role, row in ALBEDOS.items()}
TEXTURES = {role: f"textures/Kingfisher/{role}.dgtex" for role in ALBEDOS}


def sdk():
    scripts = Path(__file__).resolve().parents[1] / "build/deps/VISE-0.9.5/scripts/stream-texture"
    sys.path.insert(0, str(scripts))
    import dgtex
    import ttpf
    return dgtex, ttpf


def verify_textures(game, mods):
    dgtex, ttpf = sdk()
    pool = ttpf.read_pool_directory(game / STORE)
    record = pool["records"][pool["index_of"][TEMPLATE]]
    desc = ttpf.descriptor_fields(record)
    if tuple(desc[k] for k in ("width", "height", "mips", "format", "mode")) != (512, 512, 8, 99, 4):
        raise ValueError("Unexpected ped pool texture template")
    layout = ttpf.Layout(512, 512, 8, 99, 4096)
    pieces = ttpf.template_pieces(pool, record, layout.size)
    # DGTX keeps the format flags and clears the low 21 address bits.
    # The runtime planner assigns a new page address after the stock data.
    template = bytearray(record)
    template[8:11] = bytes((0, 0, template[10] & 0xE0))
    for role, (_, name, key) in ALBEDOS.items():
        item = dgtex.read_dgtex(mods / TEXTURES[role])
        if not (item["action"] == dgtex.ADD and item["key"] == key == dgtex.mm3_64(name)
                and key > pool["keys"][-1] and key & 3 == 2 and item["record"] == template
                and item["pool_rel"].replace("\\", "/") == STORE and item["align"] == 4096
                and item["pieces"] == pieces and len(item["data"]) == layout.size and any(item["data"])):
            raise ValueError(f"Invalid additive texture: {role}")


def build_textures(game, images, out):
    from PIL import Image
    dgtex, ttpf = sdk()
    pool = ttpf.read_pool_directory(game / STORE)
    record = pool["records"][pool["index_of"][TEMPLATE]]
    for role, (stem, name, key) in ALBEDOS.items():
        png = (images if stem.startswith("crb_kingfisher_") else images.parent / "flock") / (stem + ".png")
        with Image.open(png) as im:
            if im.size != (512, 512) or im.mode != "RGBA":
                raise ValueError(f"Expected 512x512 RGBA: {png}")
        if dgtex.mm3_64(name) != key or key <= pool["keys"][-1]:
            raise ValueError(f"Invalid VISE append key: {name}")
        *_, data, layout = ttpf.encode_png(png, 99, 8, 4096)
        pieces = ttpf.template_pieces(pool, record, len(data))
        if not pieces or len(data) != layout.size:
            raise ValueError("Cannot match stock mip chunks")
        path = out / TEXTURES[role]
        path.parent.mkdir(parents=True, exist_ok=True)
        dgtex.write_dgtex(path, action=dgtex.ADD, key=key, record=record, align=4096,
                          pool_rel=STORE.replace("/", "\\"), data=data, pieces=pieces)
        print(f"VISE add {name} {key:016X} ({path.stat().st_size} bytes)")
    verify_textures(game, out)
