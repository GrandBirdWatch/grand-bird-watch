"""Assemble or deploy the independent KINGFISHER files for VISE 0.9.5.

The original archives are never written. A conflicting override aborts before
installation. Uninstall only removes byte-identical files recorded at install.
"""
import argparse
import hashlib
from pathlib import Path
import shutil
import struct
from flock import EXTRA
from textures import STORE, TARGET_ALBEDOS, TEXTURES

BIRD = "crb_kingfisher_m_00"
MODEL_FILES = [f"{BIRD}_{p}_00{lod}.zdd" for p in ("body","feather","teeth")
               for lod in ("","+hi","+lo")] + [BIRD + ".zkit", "crb_kingfisher_rig_00.zft"]
for bird in EXTRA:
    MODEL_FILES.extend([file.replace("kingfisher", bird.code) for file in MODEL_FILES[:11]])
TABLES = ["platform/packs/base/" + s for s in
          ("data/kitped_definitions.zmt","data/metapeds.zmt",
           "models/metaped_textures_c.zmt","models/metapeds_c.zmt")]
POOL = "platform/data/ai/ambientpedmodelsets.zmt"
COLLECTION = "common/data/ai/discoverablecollections.meta"
STATS = "story000/data/metadata/progression/stats_story000.zmt"
# Never shadow the game's language archives. Even one rebuilt global table
# can break startup before VISE scripts get a chance to run.
GUIDE = [COLLECTION, STATS]
FILES = list(TEXTURES.values()) + ["stream/Kingfisher/addon/" + f for f in MODEL_FILES] + TABLES + GUIDE


def require(test, msg):
    if not test:
        raise ValueError(msg)


def outside_game(path):
    path = path.resolve()
    for folder in (path, *path.parents):
        # A downloads directory may contain a loose EXE alongside other projects.
        exe = (folder/"game_scarlett_master.exe").exists()
        archives = (folder/"data.rpf").exists() or (folder/"common.rpf").exists()
        game_root = (exe and (folder in (path, path.parent) or archives or (folder/STORE).exists())
                     or ((folder/"data.rpf").exists() and (folder/"common.rpf").exists()))
        require(not game_root,
                f"Game directory is read-only. Choose an external path outside {folder}")
    return path


def digest(p):
    with p.open("rb") as f:
        return hashlib.file_digest(f, "sha256").hexdigest()


def checked(root, rel):
    p = root / rel
    require(p.resolve() == p.absolute() and p.resolve().is_relative_to(root), f"unsafe path: {p}")
    require(len(str(p).encode()) <= 250, f"VISE path too long: {p}")
    return p


def make_package(args):
    out = outside_game(args.package)
    require(not out.exists(), "use a new empty destination for the package")
    sources = {}
    for rel in FILES:
        old = Path("stream")/Path(rel).name if rel.startswith("stream/") else Path(rel)
        source = args.pop if rel in TEXTURES.values() else args.code
        if rel in GUIDE:
            source = args.guide
        file = source / old
        require(file.is_file(), "missing " + str(file))
        sources[rel] = file
    out.mkdir(parents=True)
    for rel, original in sources.items():
        dest = checked(out/"mods",rel)
        dest.parent.mkdir(parents=True,exist_ok=True)
        shutil.copyfile(original,dest)
    print("Assembled",len(FILES),"files under",out)


def texture_session(lines):
    # A global SDK reload creates a new vise-textures instance in .vise-hot.
    # Never credit it with reads from a provider that has since shut down.
    recent = []
    for line in lines:
        line = line.lower().replace("\\", "/")
        if "[vise-textures]" not in line:
            continue
        if "unloaded cleanly" in line or ("vise-textures " in line and " loaded (" in line):
            recent.clear()
        recent.append(line)
    return recent


def verify_pool(lines):
    require(lines and not any("standby" in line or "unloaded cleanly" in line or
                              "hook not active" in line for line in lines),
            "Texture provider inactive. Global plugin reload may have disconnected the texture pool.")
    for marker in ("swapped the chunk table of ", "served the keys of "):
        require(any(marker + STORE in line for line in lines),
                f"Waiting for VISE '{marker}{STORE}' on the current texture provider.")
    for role, key in TARGET_ALBEDOS.items():
        require(any(f"adding {key:016x} " in line for line in lines), f"Missing texture registration: {role}")


def verify_loader(mods, live=False):
    root = mods.parent
    require(not (root/"plugins/texswap.asi").exists(), "Use only vise-textures.asi, disable texswap.asi")
    for prefix in ("g", "rpf"):
        require(not (mods/prefix/STORE).exists(), f"Conflicting full texture pool: mods/{prefix}/{STORE}")
    for file in (mods/"textures").rglob("*.dgtex"):
        if file.relative_to(mods).as_posix() in TEXTURES.values():
            continue
        with file.open("rb") as f:
            header = f.read(24)
        if len(header) == 24 and header.startswith(b"DGTX"):
            require(struct.unpack_from("<Q", header, 16)[0] not in TARGET_ALBEDOS.values(),
                    f"Another mod uses a Kingfisher texture key: {file}")
    if not live:
        return
    log = (root/"vise.log").read_text(encoding="utf8", errors="replace").lower()
    session = log.rsplit("vise_core bootstrap started", 1)[-1]
    lines = texture_session(session.splitlines())
    verify_pool(lines)
    reads = []
    for role, key in TARGET_ALBEDOS.items():
        if any(f"read {key:016x}:" in line for line in lines):
            reads.append(role)
    for prefix in [""] + [b.code + "_" for b in EXTRA]:
        require(prefix + "feather" in reads and any(r.startswith(prefix + "body") for r in reads),
                f"Waiting for a visible {prefix or 'kingfisher'} bird. Texture reads so far: {reads}")
    print("PASS VISE texture reads:", ", ".join(reads))


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("mode", choices=["package"])
    p.add_argument("--package",type=Path,required=True)
    p.add_argument("--code",type=Path,required=True)
    p.add_argument("--pop",type=Path,required=True)
    p.add_argument("--guide",type=Path,required=True)
    args = p.parse_args()
    make_package(args)
