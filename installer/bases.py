"""Supply the seven stock GTA VI 1.0.2.1 tables to a single installation."""
from contextlib import contextmanager
import os
from pathlib import Path
import shutil
import subprocess
import sys

# Source checkout. The player package places these modules beside bases.py.
if __package__ == "installer":
    sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
import table_delta
from deploy import COLLECTION, STATS, TABLES, checked, digest, outside_game, require


# Upstream vicerpf v0.7.0 Windows x64, the same build used to make the deltas.
VICERPF_SHA256 = "59461fa98c17fc881abf60a7483f1de0bd2c40fa8bfeb1d6aadbcc93bd2a842a"
EXE = "game_scarlett_master.exe"
MEMBERS = {
    **{"mods/" + name: "packs.rpf/" + name.removeprefix("platform/") for name in TABLES},
    "mods/" + COLLECTION: "common.rpf/" + COLLECTION.removeprefix("common/"),
    "mods/" + STATS: "pack/story000/story000.rpf/" + STATS.removeprefix("story000/"),
    "mods/stream/KingfisherGrid/progressdataset_core_kf_w94sfza.zmt":
        "data.rpf/data/ui/ui_content.rpf/progress/datasets/progressdataset_core.zmt",
}


def _extract(game, tool, work):
    # Isolate the reader from adjacent DLLs, user name lists and build caches.
    reader = work / "vicerpf.exe"
    with tool.open("rb") as src, reader.open("xb") as dest:
        shutil.copyfileobj(src, dest)
    require(digest(reader) == VICERPF_SHA256,
            "Unexpected vicerpf.exe. Extract the original Grand Bird Watch package again.")
    names = work / "names.txt"
    parts = {part for member in MEMBERS.values() for part in member.split("/")}
    with names.open("x", encoding="ascii") as file:
        file.write("\n".join(sorted(parts)) + "\n")
    env = {k: str(work) for k in ("TEMP", "TMP", "TMPDIR", "USERPROFILE", "HOME", "APPDATA", "LOCALAPPDATA")}
    if os.name == "nt":
        env.update(SystemRoot=os.environ["SystemRoot"],
                   PATH=str(Path(os.environ["SystemRoot"]) / "System32"))

    for name, member in MEMBERS.items():
        key = table_delta.BASES[name]
        dest = checked(work, key)
        with dest.open("xb") as output:
            try:
                result = subprocess.run(
                    [reader, "cat", game / member, "--exe", game / EXE, "--names", names],
                    cwd=work, env=env, stdin=subprocess.DEVNULL, stdout=output,
                    stderr=subprocess.PIPE, creationflags=getattr(subprocess, "CREATE_NO_WINDOW", 0),
                    timeout=120,
                )
            except subprocess.TimeoutExpired as exc:
                raise ValueError(f"Timed out reading {member}. Check the game drive and retry.") from exc
        if result.returncode:
            detail = result.stderr.decode("utf-8", errors="replace").strip()[:512]
            raise ValueError(f"Cannot read {member} from GTA VI 1.0.2.1 (vicerpf {result.returncode}). {detail}")
        require(digest(dest) == key, f"Unexpected original {member}. Choose an unmodified GTA VI 1.0.2.1 folder.")


@contextmanager
def from_game(game, tool, work):
    """Make table_delta.load use verified originals only in the calling context."""
    require(MEMBERS.keys() == table_delta.BASES.keys(), "Installer and table list differ.")
    require(game, f"Choose the original GTA VI 1.0.2.1 folder containing {EXE}.")
    require(tool, "Missing vicerpf.exe. Extract the complete Grand Bird Watch package.")
    game = Path(game).resolve(strict=True)
    tool = Path(tool).absolute()
    require(tool.resolve(strict=True) == tool and outside_game(tool) == tool,
            "Extract the bundled reader into an unlinked folder.")
    require(tool.is_file(), "Choose the vicerpf.exe included with Grand Bird Watch.")
    archives = {member.partition(".rpf/")[0] + ".rpf" for member in MEMBERS.values()}
    for name in (EXE, *sorted(archives)):
        source = game / name
        require(source.is_file() and source.resolve() == source,
                f"Choose the GTA VI 1.0.2.1 folder containing the original {name}.")

    # local_workspace owns this unique directory and its cleanup, even after a timeout.
    # Never probe a global TEMP or the developer's table cache from a player install.
    require(work.is_absolute() and work.is_dir() and outside_game(work) == work and
            tool == work.parent / "setup/vicerpf/vicerpf.exe" and not work.is_relative_to(game),
            "Invalid local workspace. Extract the player ZIP into a new writable folder.")
    _extract(game, tool, work)
    token = table_delta.temporary_bases.set(work)
    try:
        yield
    finally:
        table_delta.temporary_bases.reset(token)
