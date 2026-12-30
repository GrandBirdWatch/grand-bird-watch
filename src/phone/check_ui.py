"""Run the delivered Luau with VISE draw/input/font and an offline phone."""
import argparse
import json
import re
import struct
import sys
from pathlib import Path
import subprocess
import tempfile

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]


def joaat(s):
    h = 0
    for ch in s.lower().encode("ascii"):
        h = ((h + ch) * 1025) & 0xffffffff
        h ^= h >> 6
    h = (h * 9) & 0xffffffff
    return ((h ^ (h >> 11)) * 32769) & 0xffffffff


def catalogue(script, mods):
    sys.path.insert(0, str(ROOT / "tools"))
    import flock
    import guide
    import registration
    sdk = ROOT / "build/deps/VISE-0.9.5/plugins/vise-menu/src/ped_catalog_data.hpp"
    models = {}
    for name, key in re.findall(r'\{"crb_(\w+)_[fm]_\d\d", 4u, 0x(\w+)ULL', sdk.read_text("utf8")):
        models.setdefault(name, []).append(key)
    assert sum(map(len, models.values())) == 79
    models["kingfisher"] = [f"{registration.NEW_MODEL:016X}"]
    for bird in flock.EXTRA:
        models[bird.code] = [f"{bird.model:016X}"]
    entries, ids = [], {}
    for cn, en, family, label, keys, name in re.findall(
            r'\{ "([^"]+)", "([^"]+)", "(\w+)", 0x([0-9A-F]{8}), (.+?) \}, -- (\w+)', script):
        expected = models.pop(name)
        assert re.findall(r'"([0-9A-F]{16})"', keys) == expected, name
        entries.append([cn, en, int(label, 16), name, expected])
        for key in expected:
            assert int(key, 16) not in ids
            ids[int(key, 16)] = len(entries)
    assert len(entries) == 75 and len(ids) == 83 and not models
    if mods:
        labels = guide.birds((mods / "common/data/ai/discoverablecollections.meta").read_bytes())
        assert len(labels) == 64 and [joaat(s) for s in labels] == [e[2] for e in entries[:64]]
        data = (mods / "platform/packs/base/data/metapeds.zmt").read_bytes()
        ref, count, cap = struct.unpack_from("<QHH", data, 0x30)
        assert ref == 2 and count == cap == 2718
        seen = set()
        for i in range(count):
            offset = 0x40 + i*384
            model, = struct.unpack_from("<Q", data, offset)
            label, = struct.unpack_from("<I", data, offset+184)
            if label in {e[2] for e in entries[:64]}:
                assert model in ids, f"missing model {model:016X}"
            if model not in ids:
                continue
            cn, en, expected, name, keys = entries[ids[model] - 1]
            if name.startswith("chicken_"):
                assert label in (0x6FB0ADE9, 0xFC21C64E) if name.endswith("cubalaya") else label in (0xC2EA22EC, 0xF9BD37B0)
            elif expected:
                assert label == expected, (name, label, expected)
            seen.add(model)
        assert len(seen) == 76 and {ids[k] for k in seen} == set(range(1, 72))
        print("PASS metapeds 2718 rows, 60 story birds + 4 GBW, 76 present models incl. off-guide, 7 catalogue-only IDs")
    return "local roster = {\n" + "".join(
        "    {" + json.dumps(cn, ensure_ascii=False) + ", " + json.dumps(en) + ", {"
        + ", ".join(json.dumps(key) for key in keys) + "}},\n"
        for cn, en, _, _, keys in entries) + "}"


def check(luau, lib, script, mods, peer=None, voice_event=None):
    source = script.read_text("utf-8-sig")
    parts = [catalogue(source, mods),
             "local borrowed = " + ("true" if "local gridOwnsPictures = true" in source else "false")]
    if voice_event:
        payload = voice_event.read_text("ascii").strip()
        assert re.fullmatch("[0-9a-f]{240}", payload)
        parts.append("local recordedEvent = " + json.dumps(payload))
    else:
        parts.append("local recordedEvent = nil")
    modules = {name: lib / f"ui_kit_{name}.luau" for name in ("font", "draw", "input", "look", "parts")}
    modules.update(phone=lib / "phone_app.luau", game=lib / "ui_kit_game.luau",
                   menu=lib / "menu_bridge.luau", app=script)
    map_libs = ("game_ui", "game_ui_native", "list_menu_helpers", "prompt_helpers")
    modules.update({name: lib / f"{name}.luau" for name in map_libs})
    for marker in ('Input.name(', 'Input.device(', 'UI.hints(', 'btn_',
                   'Input.pressed("tab_', '"SHIFT"', '"SPACE"', 'gbwBase', 'gbw_phone_debug', 'menu_bridge', 'vise.menu.'):
        assert marker not in source, "non-native hint or phone debug shortcut: " + marker
    assert 'TrackKey.poll()' in source and 'edge("alt")' in source and "history.erase()" in source
    assert 'edge(action)' in source and 'if Input.pressed(action) then return "game" end' in source
    assert "Track.toggle(r)" in source and 'g.phone.select_watch,0xE15DE0A1' in source
    assert "g.phone.select_poll" not in source
    resident_bases = set()
    if peer:
        for i, resident in enumerate(sorted(peer, key=lambda p: p.name.lower())):
            previous = resident.read_text("utf8")
            assert i < 6 and ("scanner=19" in previous if len(peer)==1 else f"scanner={len(peer)+2-i}" in previous)
            if len(peer) == 1:
                versions = set(re.findall(r"scanner=(\d+)\b", previous))
                assert len(versions) == 1, versions
                parts.append("local singlePeerVersion = " + json.dumps("v" + versions.pop()))
            old_base = re.search(r'local gbwBase = (\d+)', previous)
            if old_base:
                resident_bases.add("[" + old_base[1] + "]=true")
            assert script.name < resident.name and script.name.lower() < resident.name.lower()
            modules["peer"+str(i)] = resident
    parts.append("local retired = {" + ",".join(sorted(resident_bases)) + "}")
    for name, path in modules.items():
        data = path.read_text("utf-8-sig")
        if name == "app":
            # Fixture accessors live inside the test wrapper, never in a published script.
            data += """
function vise.observedLocale() return L, name, text end
function vise.observedLock() return Track.target,Track.live end
function vise.observedHistory() return heard, rows[selected()], time, pulses, history.kinds end
function vise.resetHistoryFixture()
    table.clear(heard)
    table.clear(pulses)
    history.byKey,history.species,history.kinds={}, {},0
    focus,detail=nil,false
end
"""
        parts += [f"local function make_{name}(vise, require)", data, "end"]
    parts.append("local mapLibraries = {" + ",".join(f"{key}=make_{key}" for key in map_libs) + "}")
    parts.append((HERE / "test_phone.luau").read_text("utf8"))
    with tempfile.TemporaryDirectory(dir=ROOT / "build") as tmp:
        file = Path(tmp) / "offline.luau"
        file.write_text("\n".join(parts), encoding="utf8")
        subprocess.run([luau, file], check=True)


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--luau", type=Path, default=ROOT / "build/legacy-gta6mod/build/kf095/test-grid/luau.exe")
    p.add_argument("--lib", type=Path, default=ROOT / "build/deps/VISE-0.9.5/scripts/lib")
    p.add_argument("--script", type=Path, default=HERE.parent / "scripts/BirdID.luau")
    p.add_argument("--mods", type=Path, help="Optional read-only external GBW mods folder")
    p.add_argument("--peer", type=Path, action="append", help="Also tick the resident Tequila scripts on the same host")
    p.add_argument("--voice-event", type=Path, help="Replay GBWCalls7's offline fixture packet")
    check(**vars(p.parse_args()))
