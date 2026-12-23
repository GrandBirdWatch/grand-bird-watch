"""Index the local game's bird clips. Emit IDs and timings, never motion data."""
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
import argparse
import string
import subprocess
import sys

SDK = Path(__file__).resolve().parents[2] / "build/deps/VISE-0.9.5/scripts/stream-anim"
sys.path.insert(0, str(SDK))
import zcd_inspect


def index(game, tool, names):
    def run(*args):
        return subprocess.check_output([tool, *args, "--names", names])

    files = [p for p in run("ls", game / "anim.rpf", "-r").decode().splitlines()
             if "@sparrow@" in p and p.endswith(".zcd")]

    def read(p):
        blob = run("cat", "--loose", game / p)
        # The game uses a multi-page system image for takeoff.
        info = zcd_inspect.inspect_bytes(blob[16:], raw=True)
        if blob[:4] != b"RSC8" or not info["valid"] or info["dict_name"] != Path(p).stem:
            raise ValueError(f"Unsupported dictionary {p}")
        group = Path(p).stem.split("@sparrow@")[1]
        for clip in info["clips"]:
            name = Path(clip["name"]).stem
            if group.startswith("carried@"):
                # ped1 animates the human hand, ped2 is the sparrow.
                if name == "carriedbyhuman_exp_ped1":
                    continue
                if not all("@crb_sparrow_house_" in a["name"] for a in clip["anims"]):
                    raise ValueError("Unexpected carried rig")
            yield (group, name), (info["dict_hash"], clip["hash"], round(1000 * clip["duration"]))

    with ThreadPoolExecutor(4) as pool:
        pairs = [pair for entries in pool.map(lambda p: list(read(p)), files) for pair in entries]
    if len(files) != 55 or len(pairs) != 81 or len(dict(pairs)) != 81:
        raise ValueError("Expected 81 bird clips in 55 stock dictionaries")
    return dict(pairs)


def generate(clips):
    lines = ["// Local stock IDs and duration in milliseconds."]
    groups = []

    def group(label, *keys):
        rows = []
        for key in keys:
            if isinstance(key, str):
                rows.append(key)
            else:
                d, c, ms = clips.pop(key)
                rows.append(f"{{0x{d:08X}u,0x{c:08X}u,{ms}}}")
        lines.append(f"constexpr Motion {label}[] = {{" + ",".join(rows) + "};")
        groups.append(label)

    def variants(folder, names):
        return [(folder, name) for name in names.split()]

    group("Takeoff", *variants("air@takeoff", "fwd_0 fwd_60"))
    group("Flap", *variants("air@flap@medium", "move move_up move_down"))
    group("Accelerate", *variants("air@accel", "move move_up"))
    group("Bound", ("air@flap@medium@bound", "bound"))
    group("Flutter", ("air@flutter", "move"))
    group("Landing", ("air@landing", "fwd_0"))
    for label in ("Perch", "Bathe", "Drink", "Eat"):
        root = "land@" + ("perched" if label == "Perch" else label.lower()) + "@"
        group(label, (root+"base", "base"),
              *[(root+"idle", "idle_"+v) for v in ("abcd" if label == "Bathe" else "abc")],
              (root+"stand_enter", "enter"), (root+"stand_exit", "exit"))
    group("Idle", ("land@idle", "idle"), *[("land@idle@variation@idle_"+i, "idle")
                                          for i in string.ascii_lowercase[:18]])
    group("Turn", *variants("land@idle@turn", "turn_-180 turn_-90 turn_-0 turn_0 turn_90 turn_180"))
    for label, speed in (("Walk", "slow"), ("Run", "fast")):
        root = "land@" + label.lower() + "@"
        group(label, (root+"start@"+speed, "fwd_0"), *variants(root+speed, "move turn_l2 turn_r2"),
              (root+"stop@"+speed, "fwd_0"))
    group("Death", *variants("land@dead", "dying dead_left dead_right dead_up dead_down"))
    group("Carried", *variants("carried@lh", "carriedbyhuman_exp_ped2"),
          *variants("carried@rh", "carriedbyhuman_exp_ped2"))
    group("LOD", *[("land@"+x+"@base@lod", "base") for x in ("perched","bathe","drink","eat")])
    group("Kingfisher", "hunt", "carry", "eat")
    if clips:
        raise ValueError(f"Unmapped sparrow clips: {list(clips)}")
    lines.append("constexpr Group groups[] = {")
    lines.extend(f'    {{"{g}", {g}, std::size({g})}},' for g in groups)
    return "\n".join(lines + ["};", ""])


if __name__ == "__main__":
    ap = argparse.ArgumentParser(description=__doc__)
    for opt in ("game", "tool", "names", "out"):
        ap.add_argument("--"+opt, required=True, type=Path)
    args = ap.parse_args()
    if args.out.resolve().is_relative_to(args.game.resolve()):
        ap.error("Output must be outside the game")
    args.out.write_text(generate(index(args.game, args.tool, args.names)), encoding="ascii")
    print("PASS 75 regular sparrow clips, 4 LOD, 2 carried bird poses and 3 Kingfisher clips")
