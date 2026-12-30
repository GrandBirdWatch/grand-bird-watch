"""Publish Bird ID 20 and its native menu through the targeted file watchers.

The default is read-only. The existing native controller version stays in
GBW.json so session.py can still match its live TLS and material records.
"""
import argparse
import ctypes
from datetime import datetime
import hashlib
import io
import json
import os
from pathlib import Path
import re
import runpy
import sys
import tempfile
import zipfile

ROOT = Path(__file__).resolve().parents[2]
MANUAL = ROOT.parent / "build/tequila-072/universal/all-mods-manual/Tequila原生PC/观鸟"
OUT = ROOT / "dist/GBW-Bird-ID-Tequila-v20"
HOME = "plugins/GBWHome15.asi"
GUARD = "plugins/KingfisherMenu17.asi"
LOCALE = "plugins/GBWLocale18.asi"
TRANSITION = ROOT / "build/birdid/v20/transition"
LAB = ROOT / "build/birdid"
ARCHIVE = "GrandBirdWatch-Tequila.zip"
ASI = "plugins/Kingfisher.asi"
CONTROLLER = "0f513f794e22a1b554ebde9ff5a468e093f58213294af4341c7a2aa7b6360707"
PHONE = "scripts/KingfisherBirdID_App000000000020.luau"
MENU = "plugins/GBWPhone8.asi"
EVENTS = "plugins/GBWCalls7.asi"
GRID = "plugins/GBWGrid.asi"
GRID_ASSET = "plugins/GBWAssets/grid/progressdataset_core_kf_w94sfza.zmt"
SECTIONS = "plugins/GBWSections9.asi"
COMPANION = "plugins/GBWSections10.asi"
GRID10 = "plugins/GBWGrid10.asi"
PAGES = "plugins/KingfisherMenu20.asi"
ADDITIONS = (PAGES, PHONE)
RESIDENT = "scripts/KingfisherBirdID_App00000000019.luau"
RESIDENTS = {RESIDENT: "9c47a117e04a21705b7707fb9b9ffba59b11003609b72413f178bdf8782d6889"}
OLD_MANAGER = "2aa9b69b31dd67b6ea710ebfae41f7ee857475fae69e66ccacad4330d179d37f"
OLD_ZIP = "b16d83d85e16956d3a69b1f0e4ca30ba866313101f04822c8ad43cb5e8730060"
VERSION = "0.8.0-alpha.10+tequila.5"
PHONE_VERSION = 20
CAPACITY = 30
BASE = LAB / "tequila-v19-base"
HOST_VERSION = "0.8.2"
HOST_BUILD = "dc9231d5cbbd-20261229012030"
HOST_FILES = (
    "c100cde167f4e09a5cb5eeddc9890dea95ec8300675af73766b5810e5459b37d",
    "02c47c2b2dabdb9aa8c332f1b96b91d9624c757b77bde9c136a20b144fabb545",
    "849c42176d2832620e211970ec3fb33a65a8794968d9223801cd6f984cedb8bb",
)


def need(value, message):
    if not value:
        raise RuntimeError(message)


def sha(data):
    return hashlib.sha256(data).hexdigest()


def manager(folder, pin):
    path = folder / "manage.py"
    need(path.resolve() == path and sha(path.read_bytes()) == pin, "本地观鸟管理工具版本已改变")
    return runpy.run_path(str(path))


def original():
    if not BASE.exists():
        old = manager(MANUAL, OLD_MANAGER)
        for name, key in ((ARCHIVE, OLD_ZIP), ("manage.py", OLD_MANAGER)):
            data = old["safe"](MANUAL / name).read_bytes()
            need(sha(data) == key, "源包变化")
            old["put"](BASE / name, data)
    return manager(BASE, OLD_MANAGER)


def tools_for(active):
    # This dictionary belongs to the GBW invocation of runpy only. Do not
    # alter the shared verifier or the compatibility matrix of other mods.
    base, tools = active["read_tools"]()
    base["HOSTS"][HOST_FILES] = HOST_VERSION
    return base, tools


def current_session(base):
    run, mods, log, sw = base["context"]()
    need(run[-1] == HOST_VERSION and base["live"](log, run[2]), "未确认本机 Tequila 原生版会话")
    native = base["safe"](base["APP"] / "logs/tequila-native.log")
    with native.open("rb") as stream:
        start = stream.read(65536).decode("utf-8-sig", errors="replace")
    stamp, _, msg = start.splitlines()[0].partition(" ")
    boot = (int(run[1]) - 116444736000000000) / 10_000_000
    need(stamp.endswith("Z") and abs(datetime.fromisoformat(stamp[:-1]+"+00:00").timestamp() - boot) < 5
         and msg.strip() == "INFO tequila_pc::start: the game's PC version, build " + HOST_BUILD
         and f"handed hustler2 image to vise_core_set_game_image base={run[2]} mapped_size=0xb073000"
         in start.lower(), "本次启动批次或原生映像与运行中的游戏不一致")
    return run, mods, log, sw


def manager_code(pin, count):
    raw = (BASE / "manage.py").read_bytes()
    need(sha(raw) == OLD_MANAGER, "观鸟管理工具基线已变化")
    code = raw.decode("utf8")
    allowed = repr(LOCALE) + ","
    for before, after in ((OLD_ZIP, pin), ("==105 and", f"=={count} and"),
                          (allowed, allowed + repr(PAGES) + ",")):
        need(code.count(before) == 1, "管理工具基线变化")
        code = code.replace(before, after)
    return code.encode("utf8")


def check_controller(active, run, mods):
    generation, image = mods["Kingfisher"]
    need(generation > 0 and image.parent == active["ROOT"] / "plugins/.vise-hot"
         and image.name == f"Kingfisher.{generation}.{run[0]}.asi"
         and active["digest"](image) == CONTROLLER, "当前控制器不匹配")


def calls_provider():
    work = LAB / "voice7"
    build = json.loads((work / "tested.json").read_bytes())
    need(all(sha((ROOT / "kingfisher/phone" / f).read_bytes()) == build[f]
             for f in ("GBWCalls7.cpp", "test_calls.cpp")), "重新构建并验证鸣声提供者")
    data = (work / "GBWCalls7.dll").read_bytes()
    need(build["binary"] == sha(data) and build["controller"] == CONTROLLER
         and b"gbw:bird_calls_7" in data, "鸣声提供者成品与测试不一致")
    return data


def menu_provider():
    work = LAB / "v8"
    proof = json.loads((work / "tested.json").read_bytes())
    for name in ("GBWPhone8.cpp", "test_menu.cpp", "build_menu.py"):
        need(sha((ROOT / "kingfisher/phone" / name).read_bytes()) == proof[name], "菜单插件需要重新测试")
    binary = (work / "GBWPhone8.dll").read_bytes()
    need(sha(binary) == proof["binary"] and b"kingfisher_debug" in binary
         and b"gbw:bird_menu_8" in binary and b"gbw:bird_status_8" in binary, "主菜单插件校验失败")
    return binary


def additions(files):
    work = LAB / "v9"
    menu = json.loads((work / "sections-tested.json").read_bytes())
    grid = json.loads((work / "grid-perf/tested.json").read_bytes())
    for proof, src, names in (
        (menu, "phone", ("GBWSections9.cpp", "test_sections.cpp", "build_sections.py")),
        (grid, "grid10", ("build.py", "grid.cpp", "policy.hpp", "BridgeProbe.cpp", "HostProbe.cpp", "PolicyProbe.cpp")),
    ):
        for name in names:
            need(sha((ROOT / "kingfisher" / src / name).read_bytes()) == proof[name], "需重新编译并测试 " + name)
    need(files[EVENTS] == sha(calls_provider()) and files[MENU] == sha(menu_provider()) == menu["GBWPhone8.dll"]
         and files[ASI] == CONTROLLER == menu["Kingfisher.dll"] and "PASS GBWSections9" in menu["result"]
         and files[GRID] == grid["baseline"] and files[GRID_ASSET] == grid["asset"], "旧版依赖已改变")
    data = {}
    for name, proof, folder in ((SECTIONS, menu, work), (GRID10, grid, work / "grid-perf")):
        file = folder / Path(name).name
        data[name] = file.read_bytes()
        need(sha(data[name]) == proof["binary"] and data[name] == file.with_suffix(".dll").read_bytes(),
             "实物与测试记录不一致 " + name)
    need(all(sha(blob) == files[name] for name, blob in data.items()), "旧分组或图鉴插件已变化")
    folder = LAB / "v10/sections"
    proof = json.loads((folder / "sections-tested.json").read_bytes())
    for name in ("GBWSections10.cpp", "test_sections10.cpp", "build_sections10.py"):
        need(sha((ROOT / "kingfisher/phone" / name).read_bytes()) == proof[name], "需重新测试 " + name)
    module = (folder / "GBWSections10.asi").read_bytes()
    need(sha(module) == proof["binary"] and module == (folder / "GBWSections10.dll").read_bytes()
         and proof["GBWSections9.dll"] == files[SECTIONS] and "PASS GBWSections10" in proof["result"]
         and b"GBWSections10: ready" in module, "扩展分组的双版本回归未通过")
    need(sha(module) == files[COMPANION], "菜单兼容组件非原版本")
    verify_home(files)
    need(files[GUARD] == sha(menu_guard()), "已绑定的菜单修复组件变化")
    need(files[LOCALE] == sha(locale_plugin(files)), "原生语言组件变化")
    return {PAGES: native_pages(files), PHONE: linked_source()}


def native_pages(files):
    work = LAB / "v20/menu"
    proof = json.loads((work / "tested.json").read_bytes())
    inputs = proof["sources"]
    need({"KingfisherMenu20.cpp", "build_menu20.py", "test_menu20.cpp", "MenuText20.h",
          "GlyphCompat20.h", "MenuText18.h", "GBWLocale18.cpp", "Language18.h", "../runtime/StandardText.h"}
         <= inputs.keys(), "分组或字形测试来源缺失")
    for name, pin in inputs.items():
        path = (ROOT / "kingfisher/phone" / name).resolve()
        need(path.is_relative_to(ROOT / "kingfisher") and sha(path.read_bytes()) == pin, "菜单需重测 " + name)
    for path in (ASI, MENU, SECTIONS, COMPANION, GUARD, LOCALE):
        need(proof["peers"][Path(path).stem+".dll"] == files[path], "当前菜单依赖变化 " + path)
    data = (work / "KingfisherMenu20.asi").read_bytes()
    need(sha(data) == proof["binary"] and data == (work/"KingfisherMenu20.dll").read_bytes()
         and b"gbw:menu_pages_20" in data and b"KingfisherMenu20: ready" in data
         and proof["result"].count("0/800 leaked frames")==2
         and all(f"PASS Menu20 layout {n}, 13 languages, 4 roots" in proof["result"] for n in (9, 10)),
         "当前菜单成品未通过两套宿主的兼容性验证")
    return data


def locale_plugin(files):
    work = LAB / "v18/menu"
    proof = json.loads((work / "tested.json").read_bytes())
    for name in ("GBWLocale18.cpp", "test_locale18.cpp", "build_locale18.py", "Language18.h", "MenuText18.h",
                 "../runtime/StandardText.h"):
        need(sha((ROOT / "kingfisher/phone" / name).read_bytes()) == proof[name], "语言组件需重新测试 " + name)
    for path in (ASI, MENU, SECTIONS, COMPANION, GUARD):
        need(proof[Path(path).stem+".dll"] == files[path], "菜单语言测试宿主变化 " + path)
    binary = (work / "GBWLocale18.asi").read_bytes()
    need(sha(binary) == proof["binary"] and binary == (work / "GBWLocale18.dll").read_bytes()
         and b"GBWLocale18: ready" in binary and b"gbw:menu_locale_18" in binary
         and all(f"PASS GBWLocale18 layout {layout}, 13 languages" in proof["result"] for layout in (9, 10)),
         "未通过两套菜单的语言校验")
    return binary


def menu_guard():
    work = LAB / "v17"
    proof = json.loads((work / "tested.json").read_bytes())
    for name in ("KingfisherMenu17.cpp", "test_menu17.cpp", "build_menu17.py"):
        need(sha((ROOT / "kingfisher/phone" / name).read_bytes()) == proof[name], "菜单实物需要复测 " + name)
    blob = (work / "KingfisherMenu17.asi").read_bytes()
    need(sha(blob) == proof["binary"] and blob == (work / "KingfisherMenu17.dll").read_bytes()
         and "PASS" in proof["result"] and b"KingfisherMenu17: ready" in blob
         and b"gbw:menu_after_fibers_17" in blob, "菜单帧末校验组件未通过验证")
    return blob


def linked_source():
    source = (ROOT / "kingfisher/KingfisherBirdID.luau").read_bytes()
    # The Tequila host supplies its own Unicode service. Omit the 0.9.5-only asset path.
    left, start, rest = source.partition(b"-- Standard VISE 0.9.5 has no supplemental glyph service.")
    _, end, right = rest.partition(b"-- End standard glyph support.")
    need(start and end, "标准版与新版字体接口边界不符")
    source = left + right.lstrip(b"\r\n")
    for key, value in ((b"local kingfisherUV = nil", b"local kingfisherUV = {0.166875, 0, 0.833125, 1}"),
                       (b"local gridOwnsPictures = false", b"local gridOwnsPictures = true")):
        need(source.count(key) == 1, "检查原生版构建参数")
        source = source.replace(key, value)
    return source


def prepare(old, folder):
    """Build the new archive and its matching owner manifest in dist only."""
    safe = old["safe"]
    info, _ = old["package"](False)
    need(old["PIN"] == OLD_ZIP and info["version"] == "0.8.0-alpha.10+tequila.5", "基线不符")
    need(info.get("home") == 15 and info["phone"] == 19 and info.get("locale") == 18
         and info["menuGuard"] == 17 and info["gridObserver"] == 10 and info["files"][ASI] == CONTROLLER
         and all(info["files"].get(name) == digest for name, digest in RESIDENTS.items()), "手机基线不符")
    safe(folder).mkdir(parents=True, exist_ok=True)
    with zipfile.ZipFile(BASE / ARCHIVE) as z:
        files = {name: z.read(name) for name in z.namelist()}
    extra = additions(info["files"])
    need(set(extra) == set(ADDITIONS) and not set(extra).intersection(files), "同名文件已存在")
    script = extra[PHONE]
    files.update(extra)
    info["files"].update({name: sha(data) for name, data in extra.items()})
    if folder == OUT:
        for name, digest in RESIDENTS.items():
            need(sha(files.pop(name)) == digest and info["files"].pop(name) == digest, "旧版手机归属不符")
    # This installation uses a 3:2 photo. Use a centred square texture
    # rectangle, leaving the original Progress card and its file untouched.
    need(sha(files["scripts/KingfisherGrid/kingfisher.jpg"]) ==
         "1ad76452e37848a777adee9de0745d06a5e14cdb6686b321e5144499180d8271", "翠鸟图片已变化")
    keys = re.findall(rb'([a-z_]+) = "(0x[0-9a-f]{16})"', files["scripts/KingfisherGrid.luau"])
    need(len(keys) == 4, "图鉴图片键数量不符")
    for code, key in keys:
        need(b'"' + code + b'", "' + key + b'"' in script, "应用与图鉴图片不匹配")
    info["phone"] = PHONE_VERSION
    info["pages"] = 20
    files["GBW.json"] = json.dumps(info, sort_keys=True, indent=2).encode()
    output = io.BytesIO()
    with zipfile.ZipFile(output, "w") as z:
        for name, data in sorted(files.items()):
            z.writestr(zipfile.ZipInfo(name, (2026, 12, 30, 0, 0, 0)), data, zipfile.ZIP_DEFLATED)
    data = output.getvalue()
    code = manager_code(sha(data), len(info["files"]))
    safe(folder / ARCHIVE).write_bytes(data)
    safe(folder / "manage.py").write_bytes(code)
    safe(folder / "release.json").write_text(json.dumps({"package": sha(data), "manager": sha(code)}))
    print("工作区原生版候选包", VERSION, len(info["files"]), sha(data))


def read_candidate(folder=OUT):
    safe = original()["safe"]
    hashes = json.loads(safe(folder / "release.json").read_bytes())
    code = safe(folder / "manage.py").read_bytes()
    count = 106 if folder == OUT else 107
    need(sha(safe(folder / ARCHIVE).read_bytes()) == hashes["package"]
         and code == manager_code(hashes["package"], count), "候选包与工具不符")
    fresh = manager(folder, hashes["manager"])
    need(fresh["PIN"] == hashes["package"], "新包与管理工具不匹配")
    meta, data = fresh["package"](False)
    old, _ = original()["package"](False)
    expected = old["files"] | {n: sha(d) for n, d in additions(old["files"]).items()}
    if folder == OUT:
        for name in RESIDENTS:
            del expected[name]
    need(meta["version"] == VERSION and meta["phone"] == PHONE_VERSION and meta["gridObserver"] == 10 and len(meta["files"]) == count
         and meta.get("home") == 15 and meta.get("menuGuard") == 17 and meta.get("locale") == 18 and meta.get("pages") == 20
         and meta["files"] == expected and meta["delta"] == old["delta"] and meta["keys"] == old["keys"],
         "清单变化超出观鸟手机及调试菜单范围")
    need(data[EVENTS] == calls_provider() and data[MENU] == menu_provider() and data[PHONE] == linked_source()
         and b"0x397CA033246E825A" in data[PHONE] and b"L.guide(L.lang, changed)" in data[PHONE]
         and b"history.billTick" in data[PHONE] and b"Track.rows()" in data[PHONE]
         and b"scanner=20" in data[PHONE] and b"Track.toggle" in data[PHONE] and b"gbw_calls_v1" in data[PHONE]
         and f"limit={CAPACITY},".encode() in data[PHONE] and b'edge("alt")' in data[PHONE]
         and b'local action="extra"' in data[PHONE] and b'extra=action' in data[PHONE]
         and b'if detail then "accept" else "extra"' not in data[PHONE]
         and b'if detail then "list" else "details"' in data[PHONE]
         and b'T.hoverPaused=true' in data[PHONE] and b'choice and not Track.hoverPaused' in data[PHONE]
         and b'gbw_bird_last_call_20"' in data[PHONE] and b'gbw_bird_contact_20"' in data[PHONE]
         and b"L.trackingPrompts" in data[PHONE] and b'fixedRange(T.target)' in data[PHONE]
         and b'Track.live or Track.target or guiding' in data[PHONE]
         and b'not opened or returning or candidates' in data[PHONE]
         and b'KingfisherMenu20: ready' in data[PAGES]
         and b"history.erase()" in data[PHONE] and b"cleared bird locations scanner=20" in data[PHONE]
         and b'PROMPT.attribute,"i32,i32,b->",id,61,true' in data[PHONE]
         and b'PROMPT.priority,"i32,i32->",id,4' in data[PHONE]
         and b'g.phone.select_watch,0xE15DE0A1' in data[PHONE] and b'g.phone.select_poll' not in data[PHONE]
         and b'Home.capture(false)' in data[PHONE] and b'Home.capture(true,dt)' in data[PHONE]
         and b"0xE2C0533AD878339E" in data[PHONE] and b"0xE224B6D0A7FBE8EF" in data[PHONE]
         and b"gbw_bird_last_call" in data[PHONE] and data[PHONE].count(b"Track.toggle(r)") == 1
         and b"gbw_phone_debug" not in data[PHONE] and b"0x85C4987B" not in data[PHONE]
         and b"MAP::BLIP_ADD_FOR_ENTITY" in data[PHONE] and b'gbw_bird_contact' in data[PHONE]
         and sha(data["scripts/KingfisherGrid/blackbird.jpg"])=="228af14020accd6011db5bf99d3482c5718a927141245f3e97d4ffcb545b8a64",
         "手机脚本或头像校验失败")
    return fresh, meta, data


def replace(src, dst, backup):
    # Keep the original file ID in the backup so a rollback restores the
    # existing receipt exactly. Both paths are on the same NTFS volume.
    dll = ctypes.WinDLL("kernel32", use_last_error=True)
    if not dll.ReplaceFileW(str(dst), str(src), str(backup), 0, None, None):
        raise ctypes.WinError(ctypes.get_last_error())


def journal_path(script):
    return "scripts/.data/" + Path(script).stem + ".json"


def journal_snapshot(owner, root, script):
    """VISE isolates its saves by script stem. Copy only our validated locations."""
    path = owner["safe"](root / journal_path(script))
    if not path.exists():
        return None, []
    need(path.stat().st_size <= 65536, "手机存储大于已验证容量，保持原状")
    data = path.read_bytes()
    save = json.loads(data)
    if save == {}:
        return data, []
    need(isinstance(save, dict) and set(save) == {"gbw_calls_v1"}, "手机存储结构变化")
    blocks = save["gbw_calls_v1"]
    need(isinstance(blocks, list) and blocks, "手机位置记录为空")
    rows = []
    for block in blocks:
        need(isinstance(block, str) and block.isascii() and len(block) <= 16384 and block.endswith("\n"),
             "手机位置记录不完整")
        for row in block[:-1].split("\n"):
            code, x, y, z = row.split(",")
            need(re.fullmatch(r"\d{1,2}", code) and 1 <= int(code) <= 75
                 and all(re.fullmatch(r"[+-]?(?:\d+(?:\.\d*)?|\.\d+)(?:[eE][+-]?\d+)?", s) for s in (x,y,z))
                 and abs(float(x)) < 32768 and abs(float(y)) < 32768 and abs(float(z)) < 2700,
                 "手机位置记录无法读取")
            rows.append(row)
    return data, rows


def journal_seed(data, rows):
    """Keep the V19 ordering and repeated locations. Leave its file untouched."""
    if len(rows) <= CAPACITY:
        return data
    blocks = []
    remaining = CAPACITY
    for block in json.loads(data)["gbw_calls_v1"]:
        lines = block.splitlines(keepends=True)[:remaining]
        blocks.append("".join(lines))
        remaining -= len(lines)
        if not remaining:
            break
    return json.dumps({"gbw_calls_v1": blocks}, separators=(",", ":")).encode()


def check_journal(owner, root, log=None):
    _, previous = journal_snapshot(owner, root, RESIDENT)
    data, current = journal_snapshot(owner, root, PHONE)
    expected = previous[:CAPACITY]
    need(len(current) <= CAPACITY, "新版位置记录超出上限")
    if log is not None:
        recent = log.rsplit("reloaded plugin 'vise-luau.asi'", 1)[-1].rsplit("KingfisherBirdID: unloaded scanner=20", 1)[-1]
        if expected:
            events = list(re.finditer(r"KingfisherBirdID: restored bird locations=(\d+) scanner=20\b", recent))
            need(events and int(events[-1][1]) == len(expected), "没有确认新版手机完整读回前 30 条以内的旧记录")
            recent = recent[events[-1].end():]
        cleared = "KingfisherBirdID: cleared bird locations scanner=20"
        if cleared in recent:
            need(data is not None, "未确认新版清空后的存储")
            expected = []
            recent = recent.rsplit(cleared, 1)[-1]
            print("已确认玩家清空新版列表，旧存储保留")
        # A user can open the new tile before the previous VM is retired.
        # Fresh calls precede the old prefix. Restored entries have no live handles.
        saves = re.findall(r"KingfisherBirdID: saved bird locations=(\d+) archived=(\d+) scanner=20\b", recent)
        if saves:
            total, archived = map(int, saves[-1])
            added = total-archived
            need(total == len(current) and 0 < added <= total and current[added:] == expected[:CAPACITY-added],
                 "接续时新增记录与已保存位置不符")
            print("新版已加入鸣叫记录，旧记录按容量保留", archived)
            return
    need(current == expected, "位置记录或顺序变化，先保留两代手机与存储")
    print("已核对鸣叫位置及顺序", len(expected), "旧版原档保留", len(previous))


def publish(old, fresh, manual, root, before, after, payload, backup, switch=replace, add=os.rename):
    """Keep all resident files. Only the new script gets a copy of the journal."""
    safe, put, stamp = old["safe"], old["put"], old["stamp"]
    old["verify_receipt"](root, before["files"])
    need(not any(safe(root / p).exists() for p in ADDITIONS) and old["PIN"] == OLD_ZIP, "已有同名文件或版本变化，保留现状")
    diff = {k for k in before["files"].keys() | after["files"].keys()
            if before["files"].get(k) != after["files"].get(k)}
    need(diff == set(ADDITIONS) and before["delta"] == after["delta"] and before["keys"] == after["keys"]
         and all(p not in before["files"] and sha(payload[p]) == after["files"][p] for p in ADDITIONS),
         "增量含其他模组资源或流文件")
    receipt = safe(root / old["RECEIPT"])
    previous = receipt.read_bytes()
    marker = json.loads(previous)
    marker["archive"] = fresh["PIN"]
    stage = safe(backup / "stage")
    for component in ADDITIONS:
        put(stage / component, payload[component])
        marker["ids"][component] = stamp(stage / component)
    put(stage / old["RECEIPT"], json.dumps(marker, sort_keys=True).encode())
    for name in (ARCHIVE, "manage.py"):
        put(stage / name, safe(TRANSITION / name).read_bytes())
    need(old["digest"](stage / ARCHIVE) == fresh["PIN"] and
         old["digest"](stage / "manage.py") == old["digest"](fresh["HERE"] / "manage.py"),
         "候选包在暂存期间变化")
    # Existing plugin generations and script VMs are never renamed or touched.
    plan = [(manual, ARCHIVE, OLD_ZIP), (manual, "manage.py", OLD_MANAGER),
            (root, old["RECEIPT"], sha(previous))]
    journal, rows = journal_snapshot(old, root, RESIDENT)
    seed = journal_seed(journal, rows)
    target = journal_path(PHONE)
    need(not safe(root / target).exists(), "保留已有位置记录，未覆盖")
    if seed is not None:
        put(stage / target, seed)
        plan.append((root, target, None))
    plan.extend((root, component, None) for component in ADDITIONS)
    done = []
    try:
        for parent, name, expected in plan:
            src, dst, saved = safe(stage / name), safe(parent / name), safe(backup / "before" / name)
            saved.parent.mkdir(exist_ok=True, parents=True)
            new = old["digest"](src)
            if expected is None:
                if name == PHONE:
                    need(journal_snapshot(old, root, RESIDENT)[0] == journal, "旧记录变化，请保留当前代际")
                    need(journal_snapshot(old, root, PHONE) == (seed, rows[:CAPACITY]), "新记录变化，停止新增脚本")
                add(src, dst)  # refuses an occupied name on Windows
            else:
                need(old["digest"](dst) == expected, "文件已有变化，停止更新 " + name)
                switch(src, dst, saved)
            done.append((dst, src, saved, new, expected))
            need(old["digest"](dst) == new, "写入复核失败 " + name)
        fresh["verify_receipt"](root, after["files"])
        print("本地复制鸣叫位置", min(CAPACITY, len(rows)), "旧版原档保留", len(rows), "未写入分发包")
    except BaseException:
        for dst, src, saved, new, expected in reversed(done):
            if old["digest"](dst) != new:
                print("保留并发变更", dst)
                continue
            if expected is None:
                os.rename(dst, src)
            else:
                replace(saved, dst, src)
        raise


def retire(old, fresh, manual, root, before, after, backup, move=os.rename):
    """Keep every retired file and its original NTFS identity in the workspace."""
    safe, put, stamp, digest = (old[k] for k in ("safe", "put", "stamp", "digest"))
    old["verify_receipt"](root, before["files"])
    need(set(before["files"]) - set(after["files"]) == set(RESIDENTS)
         and all(before["files"].get(p) == h for p, h in after["files"].items())
         and before["delta"] == after["delta"] and before["keys"] == after["keys"], "退役清单不符")
    receipt = safe(root / old["RECEIPT"])
    original_record = receipt.read_bytes()
    marker = json.loads(original_record)
    original_ids = {name: marker["ids"].pop(name) for name in RESIDENTS}
    marker["archive"] = fresh["PIN"]
    stage = safe(backup / "stage")
    put(stage / old["RECEIPT"], json.dumps(marker, sort_keys=True).encode())
    for name in (ARCHIVE, "manage.py"):
        put(stage / name, safe(OUT / name).read_bytes())
    plan = [(manual, name, digest(TRANSITION / name)) for name in (ARCHIVE, "manage.py")]
    plan.append((root, old["RECEIPT"], sha(original_record)))
    changed, moved = [], []
    try:
        for parent, name, expected in plan:
            src, dst, saved = safe(stage / name), safe(parent / name), safe(backup / "before" / name)
            saved.parent.mkdir(exist_ok=True, parents=True)
            need(digest(dst) == expected, "文件已有变化 " + name)
            new = digest(src)
            replace(src, dst, saved)
            changed.append((dst, src, saved, new))
            need(digest(dst) == new, "写后核对失败 " + name)
        # Both versions must be idle with the new tile and its dependencies
        # verified. The watcher's removal callback frees the old phone tile.
        for name, pin in RESIDENTS.items():
            src, saved = safe(root / name), safe(backup / "before" / name)
            saved.parent.mkdir(exist_ok=True, parents=True)
            need(src.parent == root / "scripts" and saved.is_relative_to(LAB) and not saved.exists()
                 and digest(src) == pin and stamp(src) == original_ids[name], "旧手机文件已变化 " + name)
            move(src, saved)
            moved.append((src, saved, pin))
            need(digest(saved) == pin and stamp(saved) == original_ids[name], "备份不符 " + name)
        fresh["verify_receipt"](root, after["files"])
    except BaseException:
        for src, saved, pin in reversed(moved):
            if not src.exists() and digest(saved) == pin:
                os.rename(saved, src)
        for dst, src, saved, new in reversed(changed):
            if digest(dst) == new:
                replace(saved, dst, src)
        raise


def rehearsal():
    old = original()
    middle, stage, data = read_candidate(TRANSITION)
    fresh, final, _ = read_candidate()
    before, source = old["package"]()
    with tempfile.TemporaryDirectory(dir=LAB) as tmp:
        root, manual = Path(tmp) / "runner", Path(tmp) / "manual"
        for name, blob in source.items():
            old["put"](root / name, blob)
        record = dict(root=str(root), archive=OLD_ZIP, ids={n: old["stamp"](root / n) for n in source})
        old["put"](root / old["RECEIPT"], json.dumps(record).encode())
        for name in (ARCHIVE, "manage.py"):
            old["put"](manual / name, (BASE / name).read_bytes())

        def fail(src, dst, backup):
            if dst == root / old["RECEIPT"]:
                raise InterruptedError("simulated receipt interruption")
            replace(src, dst, backup)

        def stop_move(src, dst):
            if src == root / RESIDENT:
                raise InterruptedError("simulated retirement interruption")
            os.rename(src, dst)

        seed = json.dumps({"gbw_calls_v1": ["28,10,12,14\n28,10,12,14\n", "63,-12.3,15,16\n"]}).encode()
        old["put"](root / journal_path(RESIDENT), seed)
        args = (old, middle, manual, root, before, stage, data)
        try:
            publish(*args, Path(tmp) / "interrupted", fail)
        except InterruptedError:
            old["verify_receipt"](root, before["files"])
            need(not any((root / p).exists() for p in ADDITIONS), "手机增量未回退")
        else:
            raise RuntimeError("未覆盖新增中断")
        def stop_add(src, dst):
            if dst == root / PHONE:
                raise InterruptedError("simulated phone interruption")
            os.rename(src, dst)

        try:
            publish(*args, Path(tmp) / "partial", add=stop_add)
        except InterruptedError:
            old["verify_receipt"](root, before["files"])
            need(not any((root / p).exists() for p in ADDITIONS)
                 and not (root / journal_path(PHONE)).exists()
                 and manager(manual, OLD_MANAGER)["package"]()[0] == before, "接续存储或脚本未回退")
        else:
            raise RuntimeError("未覆盖手机新增中断")
        publish(*args, Path(tmp) / "success")
        check_journal(middle, root, "KingfisherBirdID: restored bird locations=3 scanner=20")
        need((root / journal_path(PHONE)).read_bytes() == seed, "离线记录不一致")
        args = (middle, fresh, manual, root, stage, final)
        try:
            retire(*args, Path(tmp) / "cancel", stop_move)
        except InterruptedError:
            middle["verify_receipt"](root, stage["files"])
        else:
            raise RuntimeError("未覆盖退役中断")
        retire(*args, Path(tmp) / "retired")
        need(manager(manual, old["digest"](OUT / "manage.py"))["package"]()[0] == final, "用户包读取失败")
        check_journal(fresh, root)
        verify_journal_cases(fresh, root)
        print("PASS 105 -> 107 -> 106，新增与退役中断回退、原始文件标识、增量包及最终收据")
    verify_log_cases()
    verify_home_cases()


def verify_journal_cases(owner, root):
    # Called exclusively on the disposable installation from rehearsal().
    old, new = (root / journal_path(n) for n in (RESIDENT, PHONE))
    def pack(rows):
        return json.dumps({"gbw_calls_v1": ["".join(rows[i:i+11]) for i in range(0, len(rows), 11)]}).encode()

    def reject(fn, *args):
        try:
            fn(*args)
        except (RuntimeError, ValueError):
            return
        raise AssertionError("损坏的存储或不匹配的交接记录被接受")

    for path in (old, new):
        path.write_bytes(b"{}")
    need(journal_snapshot(owner, root, PHONE) == (b"{}", []), "清空后的存储格式不符")
    check_journal(owner, root, "")
    rows = ["28,1,2,3\n"] * 2 + [f"63,{i},-12.3,1e1\n" for i in range(2, 103)]
    for count in (1, 30, 31, 103):
        raw = pack(rows[:count])
        old.write_bytes(raw)
        seed = journal_seed(*journal_snapshot(owner, root, RESIDENT))
        new.write_bytes(seed)
        size = min(count, CAPACITY)
        proof = f"KingfisherBirdID: restored bird locations={size} scanner=20\n"
        check_journal(owner, root, proof)
        need(old.read_bytes() == raw and (size < count or seed == raw), "旧档或未满档发生改写")
    reject(check_journal, owner, root, proof.replace("=30", "=31"))
    reject(check_journal, owner, root, proof + "KingfisherBirdID: unloaded scanner=20")
    used = (proof + "KingfisherBirdID: launch scanner=20 claim=true\nKingfisherBirdID: scanner=20 cue=voice\n"
            "KingfisherBirdID: saved bird locations=30 archived=29 scanner=20\n")
    for invalid in (rows[:31], rows[1:30], rows[1:31], list(reversed(rows[:30]))):
        new.write_bytes(pack(invalid))
        reject(check_journal, owner, root, proof)
        reject(check_journal, owner, root, used)
    new.write_bytes(pack(rows[30:31] + rows[:29]))
    reject(check_journal, owner, root, proof)
    check_journal(owner, root, used)
    new.write_bytes(b"{}")
    clear = "KingfisherBirdID: cleared bird locations scanner=20\n"
    reject(check_journal, owner, root, clear + proof)
    reject(check_journal, owner, root, proof + clear.replace("=20", "=19"))
    check_journal(owner, root, used + clear)
    new.write_bytes(pack(rows[:2]))
    reject(check_journal, owner, root, used + clear)
    check_journal(owner, root, used + clear + "KingfisherBirdID: saved bird locations=2 archived=0 scanner=20")
    for bad in ("1_2", "nan", "32768", "1,2", ""):
        old.write_bytes(pack(rows + [f"28,{bad},1,2\n"]))
        reject(journal_snapshot, owner, root, RESIDENT)
    print("PASS 旧档 0/1/30/31/103 条、同点重复、损坏尾部、接续期间新增和主动清空")


def verify_log_cases():
    def reject(fn, *args):
        try:
            fn(*args)
        except (ValueError, RuntimeError):
            return
        raise AssertionError("陈旧回执被接受")
    mods = {"Kingfisher": (9, None), "GBWPhone8": (5, None), "GBWSections9": (6, None)}
    old = "GBWSections9: waiting for verified GBW rows\n"
    current = "GBWSections10: ready page=20 bird=9 phone=5 roots=2 rows=56+4 phoneRows=117,118,119,120 peer=6"
    need(section_state(old+current, mods) == current, "当前布局回执解析失败")
    reject(section_state, old+current.replace("peer=6", "peer=8"), mods)
    reject(section_state, old+current.replace("117,118", "118,118"), mods)
    reject(section_state, old+current+"\nGBWSections10: waiting for verified GBW rows", mods)
    contiguous = ("GBWSections9: ready page=20 bird=9 phone=5 roots=2 rows=56+4\n"
                  "GBWSections10: standby contiguous rows; GBWSections9 owns layout")
    need(section_state(contiguous, mods).startswith("GBWSections9:"), "连续布局误判")
    mods.update(GBWSections10=(7, None))
    for trace, owner, generation in ((contiguous, 9, 6), (old+current, 10, 7)):
        layout = section_state(trace, mods)
        marker = "loaded plugin 'KingfisherMenu17.asi'\n"
        ready = f"KingfisherMenu17: ready page=20 bird=9 phone=5 layout={owner} owner={generation} phase=after-fibers"
        record = marker + ready + "\n"
        need(guard_state(record, mods, layout).startswith(ready), "当前菜单所有者识别失败")
        for stale in (record + marker, record + "KingfisherMenu17: released, awaiting verified group",
                      record.replace("page=20", "page=28"), record.replace("bird=9", "bird=1"),
                      record.replace(f"owner={generation}", "owner=1"), record.replace("phone=5", "phone=8")):
            reject(guard_state, stale, mods, layout)
        add = "loaded plugin 'GBWLocale18.asi'\n"
        notice = ("KingfisherBirdID: scanner=20 language=zh-CN native=true hash=327133100\n"
                  "KingfisherBirdID: scanner=20 guide language=12 accepted=8/8\n")
        check = ready.replace("KingfisherMenu17", "GBWLocale18").replace("phase=after-fibers","lang=12")
        valid = add + check + "\n" + notice
        need(locale_state(valid, mods, layout).startswith(check), "语言回执解析失败")
        resident = valid.replace("scanner=20", "scanner=19")
        need(locale_state(resident, mods, layout, 19).startswith(check), "旧版语言回执解析失败")
        reject(locale_state, resident, mods, layout)
        language = locale_state(valid, mods, layout)
        started = "loaded plugin 'KingfisherMenu20.asi'\n"
        shown = started + check.replace("GBWLocale18:", "KingfisherMenu20:") + " text=12 roots=4 rows=60\n"
        need(pages_state(shown, language).endswith("roots=4 rows=60"), "菜单归属回执不匹配")
        for bad in (shown+started, shown + "KingfisherMenu20: released", shown.replace("text=12", "text=10"),
                    shown.replace("roots=4","roots=2"), shown.replace("bird=9","bird=1"), shown.replace("phone=5","phone=2")):
            reject(pages_state, bad, language)
        for bad in (valid + add, valid.replace("scanner=20 guide", "guide"), valid + "GBWLocale18: released", valid.replace("8/8", "7/8"),
                    valid.replace("327133100", "140877528"), valid + notice.splitlines()[0],
                    valid.replace("native=true", "native=false"), valid.replace("lang=12", "lang=10"),
                    valid.replace("page=20", "page=93"), valid.replace("phone=5", "phone=3")):
            reject(locale_state, bad, mods, layout)
    log = "\n".join("KingfisherBirdID: " + x for x in (
        "menu linked kingfisher_debug scanner=20", "scanner=20 GBW voice source=true",
        "tile registered id=52 scanner=20 tracking_map=true", "scanner=20 idle",
        "scanner=20 map avatar ready style=123 preview=124"))
    need(phone_log(log, 20, True) == 52, "已注册手机被误拒绝")
    reject(phone_log, log.replace("tracking_map=true", "tracking_map=false"), 20, True)
    reject(phone_log, log.replace("map avatar ready", "map avatar pending"), 20, True)
    reject(phone_log, log.replace(" preview=124", ""), 20, True)
    reject(phone_log, log.replace("preview=124", "preview=123"), 20, True)
    for invalid in ("unloaded scanner=20", "launch scanner=20", "tile lost",
                    "scanner=20 GBW voice source=false", "launch scanner=19"):
        reject(phone_log, log + "\nKingfisherBirdID: " + invalid, 20, True)
    reject(phone_log, log + "\nreloaded plugin 'vise-luau.asi'", 20)
    started = log + "\nKingfisherBirdID: tracking started bird=38 scanner=20 range=300 seconds=180\n"
    reject(no_lock, started + "KingfisherBirdID: scanner=20 idle")
    no_lock(started + "KingfisherBirdID: tracking stopped bird=38 reason=time")
    print("PASS 旧代际、错误句柄、服务断开和正在使用的手机不得用于交接")


def verify_home(files):
    parent = original()
    safe = parent["safe"]
    work = LAB / "v15/guard"
    proof = json.loads(safe(work / "tested.json").read_bytes())
    for name in ("GBWHome15.cpp", "test_home.cpp", "build_home.py"):
        need(proof[name] == parent["digest"](ROOT / "kingfisher/phone" / name), "请重新验证桌面提示组件")
    binary = safe(work / "GBWHome15.asi").read_bytes()
    need(sha(binary) == proof["binary"] and binary == safe(work / "GBWHome15.dll").read_bytes()
         and "PASS Home byte" in proof["result"] and "PASS GBWHome15 exact binary" in proof["result"]
         and b"GBWHome15: ready" in binary and b"GBW Bird ID" in binary, "桌面提示组件未验证")
    need(sha(binary) == files[HOME], "桌面提示组件与已发布成品不一致")


def verify_home_cases():
    ready = "loaded plugin 'GBWHome15.asi'\nGBWHome15: ready phone_screen_state+grid UiHomeScreenApp\n"
    launch = "KingfisherBirdID: launch scanner=20 claim=true\n"
    hidden = "GBWHome15: hidden tile=42 fill=17 inputs=0 watch=1\n"
    released = "GBWHome15: released tile=42 fill=17 inputs=1 watch=0\n"
    sample = ready + launch + hidden + released
    need(home_status(sample, 42) == (True, True) and home_status(sample, 43) == (False, False)
         and home_status(sample + launch, 42) == (False, False)
         and home_status(sample + hidden, 42) == (True, False)
         and home_status(sample + ready, 42) == (False, False)
         and home_status(ready + launch + released + hidden, 42) == (True, False)
         and home_status(ready + launch + hidden + released.replace("fill=17", "fill=18"), 42) == (True, False),
         "桌面提示回执范围不符")
    print("PASS Home 15 当前手机代际的打开、隐藏和恢复回读")


def home_status(log, tile, version=PHONE_VERSION):
    _, loaded, last = log.rpartition("loaded plugin 'GBWHome15.asi'")
    need(loaded and "GBWHome15: ready phone_screen_state+grid UiHomeScreenApp" in last
         and "GBWHome15: binding fault" not in last,
         "尚未确认 GBWHome15 当前代际手机接口就绪")
    current = last.rsplit("KingfisherBirdID: tile registered", 1)[-1]
    _, launched, latest = current.rpartition(f"KingfisherBirdID: launch scanner={version} claim=true")
    if not launched:
        return False, False
    seen = re.findall(rf"GBWHome15: (hidden|reapplied|released) tile={tile} fill=(\d+) inputs=(-?\d+) watch=(\d+)", latest)
    hidden, restored = None, False
    for kind, gen, value, watch in seen:
        if kind == "released":
            restored = gen == hidden and (value, watch) == ("1", "0")
        else:
            hidden = gen if (value, watch) == ("0", "1") else None
            restored = False
    return hidden is not None, restored


def files_installed(active):
    base, tools = tools_for(active)
    active["host"](base)
    root = active["ROOT"]
    before, _ = active["package"](False)
    active["verify_receipt"](root, before["files"])
    active["conflicts"](root, tools, before["files"])
    for folder, pattern in (("scripts", "KingfisherBirdID*.luau"), ("plugins", "GBWSections*.asi"),
                            ("plugins", "GBWHome*.asi"), ("plugins", "KingfisherMenu*.asi"),
                            ("plugins", "GBWLocale*.asi")):
        real = {active["safe"](p).relative_to(root).as_posix() for p in (root / folder).glob(pattern)}
        listed = {p for p in before["files"] if Path(p).match(pattern)}
        need(real == listed, "发现不在当前观鸟清单的同名文件 " + pattern)
    settings = active["safe"](root / "vise.ini").read_text("utf-8-sig")
    for key in ("enable_luau_watch", "enable_plugin_watch"):
        need(re.findall(r"(?im)^[ \t]*" + key + r"\s*=\s*(\w+)", settings) == ["true"], "没有定向监视 " + key)
    for name in ("ui_kit.luau", "ui_kit_input.luau", "ui_kit_draw.luau", "ui_kit_atlas.png", "ui_kit_font.luau",
                 "phone_app.luau", "ui_kit_game.luau", "ui_kit_parts.luau", "ui_kit_look.luau", "game_ui.luau",
                 "game_ui_native.luau", "prompt_helpers.luau", "list_menu_helpers.luau"):
        need(active["safe"](root / "scripts/lib" / name).stat().st_size, "缺少界面库 " + name)
    print("已核对观鸟外置文件、安装收据与定向监视配置", len(before["files"]))
    return base, before


def phone_log(log, v, idle=False):
    """Do not infer a live launch from a prior generation or a different scanner."""
    recent = log.rsplit("reloaded plugin 'vise-luau.asi'", 1)[-1]
    current = recent.rsplit(f"KingfisherBirdID: unloaded scanner={v}", 1)[-1]
    need(f"KingfisherBirdID: menu linked kingfisher_debug scanner={v}" in current, "未确认手机菜单")
    need(f"KingfisherBirdID: scanner={v} GBW voice source=true" in
         current.rsplit(f"scanner={v} GBW voice source=false", 1)[-1], "手机未接到鸣声订阅")
    tiles = current.rsplit("KingfisherBirdID: tile lost", 1)[-1]
    regs = list(re.finditer(rf"KingfisherBirdID: tile registered id=([1-9]\d*) scanner={v}\b", tiles))
    need(regs, "当前手机尚未注册")
    last = tiles[regs[-1].start():]
    need("KingfisherBirdID: phone unavailable" not in last.rsplit(f"scanner={v} idle", 1)[-1],
         "手机脚本发生异常，保留并存代际")
    if idle:
        need(f"scanner={v} idle" in last.rsplit("KingfisherBirdID: launch scanner=", 1)[-1],
             "上次操作后还没有空闲回执，保留当前版本")
    if v in (19, PHONE_VERSION):
        need("tracking_map=true" in last.splitlines()[0], "未确认新版手机的地图组件就绪")
        styles = re.search(rf"KingfisherBirdID: scanner={v} map avatar ready style=([1-9]\d*) preview=([1-9]\d*)\b", last)
        need(styles and styles[1] != styles[2], "尚未确认追踪与鸣叫点两种地图头像样式")
    if v == PHONE_VERSION:
        sys.path.insert(0, str(ROOT / "kingfisher"))
        import manage
        manage.live_phone(recent.lower().splitlines())
    return int(regs[-1][1])


def section_state(log, mods):
    """Exactly one grouping owner, for the two current GBW provider images."""
    bird, phone, peer = (mods[name][0] for name in ("Kingfisher", "GBWPhone8", "GBWSections9"))
    def last(name):
        events = re.findall(rf"{name}: (?:ready |waiting |standby |menu unavailable)[^\r\n]*", log)
        return events[-1] if events else ""
    v9, v10 = last("GBWSections9"), last("GBWSections10")
    pattern = rf"ready page=([1-9]\d*) bird={bird} phone={phone} roots=2 rows=56\+4"
    if re.fullmatch("GBWSections9: " + pattern, v9):
        need("standby contiguous" in v10, "分组插件未确认让位")
        return v9
    m = re.fullmatch("GBWSections10: " + pattern + rf" phoneRows=(\d+),(\d+),(\d+),(\d+) peer={peer}", v10)
    need(m and "waiting" in v9, "等待非连续菜单接管或旧版恢复")
    page, a, b, c, d = map(int, m.groups())
    need(page+56 < a < b < c < d and d>page+60, "手机控件布局不符")
    return v10


def guard_state(log, mods, layout):
    """Correlate only the current menu companion and the active layout owner."""
    parsed = re.match(r"GBWSections(9|10): ready page=(\d+) bird=(\d+) phone=(\d+) ", layout)
    need(parsed, "未确认分组所有者")
    owner, page, bird, phone = parsed.groups()
    group = mods["GBWSections" + owner][0]
    _, loaded, events = log.rpartition("loaded plugin 'KingfisherMenu17.asi'")
    ready = (f"KingfisherMenu17: ready page={page} bird={bird} phone={phone} "
             f"layout={owner} owner={group} phase=after-fibers")
    signals = re.findall(r"KingfisherMenu17: (?:ready |released)[^\r\n]*", events)
    need(loaded and signals and signals[-1] == ready, "尚未确认菜单组件绑定本代观鸟页")
    opened = "KingfisherMenu17: menu open, group visibility reconciled" in events.rsplit(ready, 1)[-1]
    return ready + " 本代打开后回读 " + str(opened)


def locale_state(log, mods, layout, v=PHONE_VERSION):
    # Bind the script and the companion to the same language and menu generation.
    recent = log.rsplit("reloaded plugin 'vise-luau.asi'", 1)[-1].rsplit(f"KingfisherBirdID: unloaded scanner={v}", 1)[-1]
    mapping = runpy.run_path(str(ROOT / "kingfisher/phone/locale_hashes.py"))["mappings"]
    last = recent.rpartition(f"KingfisherBirdID: scanner={v} language=")[2]
    language = re.match(r"([\w-]+) native=true hash=(\d+)\b", last)
    need(language, "游戏的原生语言尚未就绪")
    tag, code = language.groups()
    index = next((i for i, name, ids in mapping() if name == tag and int(code) in ids), None)
    need(index is not None, "游戏语言与原生哈希不匹配")
    guide = re.findall(rf"KingfisherBirdID: scanner={v} guide language=(\d+) accepted=(\d+)/8", last)
    need(guide and guide[-1] == (str(index), "8"), "等待同一语种的图鉴名称和说明")
    parsed = re.match(r"GBWSections(9|10): ready page=(\d+) bird=(\d+) phone=(\d+) ", layout)
    need(parsed, "菜单布局缺失")
    owner, page, bird, phone = parsed.groups()
    group = mods["GBWSections" + owner][0]
    _, loaded, events = log.rpartition("loaded plugin 'GBWLocale18.asi'")
    ready = (f"GBWLocale18: ready page={page} bird={bird} phone={phone} "
             f"layout={owner} owner={group} lang={index}")
    signals = re.findall(r"GBWLocale18: (?:ready |released)[^\r\n]*", events)
    need(loaded and signals and signals[-1] == ready, "等待语言组件与当前菜单、手机语言一致")
    return f"{ready} 游戏语言 {tag} 图鉴文字 8/8"


def pages_state(log, locale):
    ready = locale.split(" 游戏语言", 1)[0].replace("GBWLocale18:", "KingfisherMenu20:")
    _, loaded, events = log.rpartition("loaded plugin 'KingfisherMenu20.asi'")
    signals = re.findall(r"KingfisherMenu20: (?:ready |released)[^\r\n]*", events)
    match = signals and re.fullmatch(re.escape(ready) + r" text=(\d+) roots=4 rows=60", signals[-1])
    need(loaded and match, "等待四个原生分组与当前观鸟菜单、控制器和语言绑定")
    language = int(ready.rsplit("lang=", 1)[1])
    actual = int(match[1])
    need(language == actual or (language in (8, 9, 10, 12) and actual == 0)
         or (language == 9 and actual == 12), "菜单显示语种与可用字体不符")
    return signals[-1]


def no_lock(log):
    # Tracking continues after Back. An idle desktop alone is insufficient.
    states = re.findall(r"KingfisherBirdID: tracking (started|stopped) bird=", log)
    need(not states or states[-1] == "stopped", "当前有持续追踪，保持现有目标")


def current_state(active, idle=False, stage=False):
    base, before = files_installed(active)
    if stage:
        # May only add an independent version. Never retire a resident file
        # without the live generation and actual registration receipts.
        active["stopped"]()
        return base, None, {}, before
    run, mods, log, _ = current_session(base)
    for key, name in (("LUAU", "vise-luau"), ("MENU", "vise-menu")):
        need(base["provider"](name, base[key], mods, log), "服务版本不符 " + name)
    starting = active["PIN"] == OLD_ZIP
    needed = (ASI, EVENTS, MENU, SECTIONS, COMPANION, HOME, GUARD, LOCALE) + (() if starting else (PAGES,))
    for name in needed:
        need(base["mapped"](name, before["files"][name], mods, log), "实载副本不匹配 " + name)
        generation, image = mods[Path(name).stem]
        need(image.parent == active["ROOT"] / "plugins/.vise-hot"
             and image.name == f"{Path(name).stem}.{generation}.{run[0]}.asi", "插件代际不符 " + name)
    check_controller(active, run, mods)
    for signal in ("enable_luau_watch=true", "enable_plugin_watch=true", "phone_app_events=ready",
                   "pictures=ready", "map=ready", "_POOL_SNAPSHOT*", "luau directory watch active:",
                   "Luau custom UI/HUD bridge bound"):
        need(signal in log, "会话内服务未就绪 " + signal)
    grid_log = log.rsplit("KingfisherGrid: begin tequila.2", 1)[-1]
    need("KingfisherGrid: labels=4 pictures=4" in grid_log and "KingfisherGrid: end " not in grid_log,
         "现有图鉴未提供四张照片")
    voice = log.rsplit("GBWCalls7: voice source released", 1)[-1]
    need("GBWCalls7: bound " + mods["Kingfisher"][1].name in voice, "鸣声组件未接通")
    need("GBWPhone8: 4 rows attached to kingfisher_debug" in log and
         "GBWPhone8: phone status received" in log, "已有手机菜单尚未就绪")
    v = before["phone"]
    tile = phone_log(log, v, idle)
    if idle:
        no_lock(log)
    print("本轮原生会话", run[0], "听声图标", tile, "scanner", v, "主菜单及鸣声事件已接通")
    layout = section_state(log, mods)
    print(layout)
    if GUARD in before["files"]:
        print(guard_state(log, mods, layout))
    language = locale_state(log, mods, layout, v)
    print(language)
    if not starting:
        print(pages_state(log, language))
    if HOME in before["files"]:
        hidden, restored = home_status(log, tile, v)
        print("桌面组件", mods["GBWHome15"][1].name, "就绪", "本次输入关闭回读", hidden, "同桌面恢复回读", restored)
    if not starting and RESIDENT in before["files"]:
        check_journal(active, active["ROOT"], log)
        if idle:
            last = log.rsplit("KingfisherBirdID: launch scanner=19", 1)[-1]
            need("KingfisherBirdID: scanner=19 idle" in last, "第 19 版尚未空闲")
    menu = Path(os.environ["LOCALAPPDATA"]) / "VISE/custom_menu.json"
    if menu.exists():
        need(b"gbw_phone_debug" not in active["safe"](menu).read_bytes(), "独立菜单还未撤回")
    return base, run, mods, before


def main():
    options = argparse.ArgumentParser(description=__doc__)
    group = options.add_mutually_exclusive_group()
    for flag in ("prepare", "check", "rehearse", "add", "retire", "preview", "stage", "files"):
        group.add_argument("--" + flag, action="store_true")
    args = options.parse_args()
    if args.prepare or args.preview:
        for folder in (TRANSITION, OUT):
            prepare(original(), folder)
        if not args.preview:
            return
    if args.rehearse or args.preview:
        rehearsal()
        return
    middle, stage, data = read_candidate(TRANSITION)
    fresh, final, _ = read_candidate()
    pin = original()["digest"](MANUAL / "manage.py")
    allowed = {OLD_MANAGER, original()["digest"](TRANSITION / "manage.py"), original()["digest"](OUT / "manage.py")}
    need(pin in allowed, "观鸟安装工具已改变")
    active = manager(MANUAL, pin)
    if args.files:
        files_installed(active)
        return
    update = args.add or args.retire or args.stage
    base, run, mods, before = current_state(active, update, args.stage)
    if not update:
        return
    root = active["ROOT"]
    with base["single_update"]():
        _, live, latest, current = current_state(active, update, args.stage)
        need(live == run and current == before and all(latest.get(n) == mods.get(n)
             for n in ("Kingfisher", "GBWPhone8", "GBWCalls7", "GBWSections9", "GBWSections10", "GBWHome15",
                       "KingfisherMenu17", "GBWLocale18", "KingfisherMenu20", "vise-luau", "vise-menu"))
             and read_candidate(TRANSITION)[1:] == (stage, data) and read_candidate()[1] == final,
             "本轮观鸟映射或候选包已变化")
        backup = Path(tempfile.mkdtemp(dir=LAB, prefix="rollback-phone20-"))
        print("备份目录", backup)
        if args.add or args.stage:
            need(active["PIN"] == OLD_ZIP, "保留已发布的版本")
            publish(active, middle, MANUAL, root, before, stage, data, backup)
            print("新增手机脚本与菜单并接续存储，保留原代际，尚待核对注册")
        else:
            need(active["PIN"] == middle["PIN"], "过渡版本不符")
            retire(active, fresh, MANUAL, root, before, final, backup)
            print("仅将已空闲的旧版手机移入工作区备份，尚待核对图标及订阅")


if __name__ == "__main__":
    main()
