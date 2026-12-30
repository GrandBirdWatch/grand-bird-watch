"""Check the Bird ID lookups against the installed GTA VI text archives.

Only keys, byte lengths and counts are retained. Decoded archive content is
kept in an isolated temporary directory and discarded before the next language.
"""
from pathlib import Path
import argparse
import json
import re
import runpy
import subprocess
import tempfile

here = Path(__file__).resolve().parent
groups = runpy.run_path(str(here / "locale_hashes.py"))["GROUPS"]
p = argparse.ArgumentParser(description=__doc__)
p.add_argument("--game", type=Path, required=True)
p.add_argument("--tool", type=Path, required=True)
p.add_argument("--script", type=Path, default=Path(__file__).resolve().parents[1] / "scripts/BirdID.luau")
p.add_argument("--out", type=Path, default=here / "key_counts.json")
args = p.parse_args()
roster = re.findall(r'\{\s*"[^"]+",\s*"[^"]+",\s*"\w+",\s*(0x[\dA-F]{8}),\s*"[\dA-F]{16}"',args.script.read_text("utf-8-sig"))
assert len(roster) == 75, len(roster)
offguide = "0xA986D6EC 0x17B919F4 0xC491966E 0x6D96DC11 0xDE6B234D 0xAABFB011 0xD2281996".split()
prompts = dict(back="0x30E1321B", cancel="0x34B5C157", details="0x249059B1", stop="0x0C26ABE4")
keys = roster[:60] + offguide + list(prompts.values())
assert len(set(keys)) == 71
data = {"source": "GTA VI 1.0.2.1 data.rpf/data/lang/<archive>_final.rpf/global.zldbmt",
        "roster_1_60":roster[:60],"roster_65_71":offguide,"prompts":prompts,"counts":{}}
combined = set()
for group in groups:
    tag, archive = group.split()[:2]
    with tempfile.TemporaryDirectory(dir=here) as td:
        src=args.game / f"data.rpf/data/lang/{archive}_final.rpf/global.zldbmt"
        subprocess.run([args.tool,"convert",src,"-o",td],capture_output=True,check=True)
        table=json.loads(next(Path(td).rglob("*.zldbmt.json")).read_text("utf-8"))
    def present(key):
        val=table.get(key)
        return isinstance(val,str) and val.strip() not in ("","NULL","INVALID") and "\x00" not in val
    missing = [k for k in keys if not present(k)]
    found = [table[k] for k in keys if present(k)]
    charset={ch for s in found for ch in s if ord(ch)>127}
    combined.update(charset)
    metrics=data["counts"][tag]={
        "archive":archive,
        "roster_1_60":sum(map(present,roster[:60])),
        "roster_65_71":sum(map(present,offguide)),
        "prompts":sum(map(present,prompts.values())),
        "missing":missing,
        "max_utf8_bytes":max(len(s.encode()) for s in found),
        "max_characters":max(map(len,found)),
        "non_ascii_characters":len(charset),
        "supplementary_characters":sum(ord(ch)>0xFFFF for ch in charset),
        "native_keys_colliding_with_61_64":[k for k in roster[60:64] if k in table],
    }
    print(tag, metrics)
data["unique_non_ascii_across_languages"]=len(combined)
args.out.write_text(json.dumps(data,indent=2,ensure_ascii=False)+"\n",encoding="utf8",newline="\n")
print("non-ASCII characters in all 13 archives",len(combined))
assert len(groups)==13 and not any(m["missing"] or m["max_utf8_bytes"]>=256 or m["native_keys_colliding_with_61_64"] for m in data["counts"].values())
