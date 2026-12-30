"""Correlate the GBW progress companion with the current native session."""
from pathlib import Path
import re


def grid_status(log, root, pid, generation=10):
    # The caller separately verifies the mapped plugin and the private table.
    name = f"GBWGrid{generation}"
    state, source, binding = None, None, None
    file = Path(root) / "plugins/GBWAssets/grid/progressdataset_core_kf_w94sfza.zmt"
    for line in log.rsplit("vise_core bootstrap started;", 1)[-1].splitlines():
        if f"unloaded plugin '{name}." in line or f"{name}: retired" in line:
            state = source = binding = None
        if f"{name}: armed " in line:
            state = "armed" if line.endswith(f"{name}: armed 1.1.0+tequila.{generation} pid={pid}") else None
            source = binding = None
        if not state:
            continue
        if "[stream:" in line and ("progressdataset_core.zmt" in line or file.name in line):
            return "conflicting-provider"
        if f"{name}: source" in line:
            m = re.search(rf"{name}: source pid={pid} pool=(\d+) local=(\d+) previous=0x([0-9A-F]{{8}})$", line)
            if not m or int(m[1]) >= 64 or int(m[2]) >= (1 << 22) or int(m[3], 16) == 0xffffffff:
                return "invalid-source"
            source = int(m[3], 16)
            continue
        event = re.search(rf"{name}: (\w+) pid=(\d+) key=35659497 typeId=11 strIdx=(\d+) rawIdx=(\d+) rsc=0 file=(.+)$", line)
        if not event:
            continue
        action, who, stream, raw, path = event.groups()
        if who != str(pid) or Path(path) != file:
            return "invalid-receipt"
        if action in ("submitted", "already_ours"):
            if (source is None or int(stream) >= 0x0fffffff or int(raw) >= 65535
                    or (source < 65536 if action == "submitted" else source != int(raw))):
                return "invalid-receipt"
            binding = stream, raw
        elif action in ("verified", "loaded"):
            expected = ("submitted", "already_ours") if action == "verified" else ("verified",)
            if state not in expected or binding != (stream, raw):
                return "invalid-receipt"
        state = action
    return state


def assess_companion(base, info, original):
    def assess(log, root, pid, **options):
        result = original(log, root, pid, **options)
        key = "plugins/GBWGrid10.asi"
        run, modules, current, _ = base["context"]()
        if (run[0] == pid and root == base["ROOT"] and ("vise_core bootstrap started;" + current).startswith(log)
                and base["mapped"](key, info["files"][key], modules, log)):
            status = grid_status(log, root, pid)
            if status:
                result["dataset"] = "GBWGrid10 " + status
                result["grid_slot_observed"] = status in ("verified", "loaded")
        return result
    return assess
