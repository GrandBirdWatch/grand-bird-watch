"""Grand Bird Watch backend for the shared Enhanced Trucks setup UI."""
from hashlib import sha256
import json
import os
from pathlib import Path
import re

import bases
import manage as k
import launcher
import setup as S
import transaction as tx
from deploy import require
from live import Live

CATALOG = "@catalog@"
NATIVE_RECEIPT = ".gbw-native-081.json"
PREVIOUS = "b16d83d85e16956d3a69b1f0e4ca30ba866313101f04822c8ad43cb5e8730060"
PREVIOUS_V20 = "5cc4e65256bdb3dae541794673a090920c490b4c326362798edb11ba90e90444"
PREVIOUS_V20_PHONE = "30f439348698a97c03a06428c2d91bd4980edaafb6cb74ce732a51b89983da52"
NO_FOCUS = "5d595326e4a44e84b83617caf87be51024918f167ba07f3678a267b5cdb0aa88"
NO_FOCUS_PHONE = "442fcf6f22b777c58bdf2a29cb977cdb25252387dd263f32e17145a7e8c8ad9f"
LEGACY_PLUGINS = {
    k.PLUGIN: "0f513f794e22a1b554ebde9ff5a468e093f58213294af4341c7a2aa7b6360707",
    k.PHONE_MENU: "160a353913ac3f12162affe00b4c5b47a28aed7fd9db71bbebd9c4194f64c597",
}
OLD_PHONE = "scripts/KingfisherBirdID_App00000000019.luau"
PHONE = "scripts/KingfisherBirdID_App000000000020.luau"
NATIVE_VERSION = "0.8.0-alpha.13+tequila.7"

# The Tequila controller, its texture provider and its grid bridge are a set.
# Keep the tested VISE integration out of generic or mixed launcher trees.
NATIVE_HOST = {
    "tequila.exe": "a66959132ced9b140ac7fb92a4d37578949227238c0cb5080751b906bed7dd1a",
    "native/tequila.exe": "87727e60d35e6ed9d9d68d0b9e2c795c97054a3d9170c09aab33e7d96e698b14",
    "native/tequila_native.dll": "c691fb3a883b64655e2dca88e5d277a3f96446f465f45575b7fc392e3e96ef1e",
    "vise_core.dll": "a6651556d28a47e885c646d39a0126f80bf26df468030cbd034b14ec56a455a9",
    "plugins/vise-vfs.asi": "d143925cc244fe4201f402201348c50ff61c713034af8b404c506adb28b62a9f",
    "plugins/vise-luau.asi": "ef5f02fe979e9c710a0e7053baea1f783dfbf9b8a508637ea6a77ac6a59354c3",
    "plugins/vise-menu.asi": "86f99490b0fba2d9e6a101ab8466478aa1923494486e96dd6968b8d673ce7109",
    "plugins/vise-textures.asi": "a9ae49e05d2fb6021badfab1dd6d779444023d4b58d41bb3caa7931f04ce5f08",
    "scripts/lib/game_ui.luau": "4872cc3b3cc1cb414fcf9c06b5a89ff8a98559f49a2df7664a13400e236d114c",
}


# The rc2 update ships a matched wrapper and native bridge. The VISE files
# and generated game image are identical across both supported host builds.
RC2_HOST = {
    "tequila.exe": "9d8de7e2c9a08b100f05ed02dd672565a02a66a2fa8a500e519acfcf20f93aca",
    "native/tequila_native.dll": "36764f3cddb7d62417f56d47cd5c539e9624780074d3c5557847b29c488b4ff4",
}


def verify_native_host(root, session):
    matches = [NATIVE_HOST, {**NATIVE_HOST, **RC2_HOST}]
    for name in NATIVE_HOST:
        f = tx.safe(root, name)
        if name.startswith("native/") and not session and not f.exists():
            continue  # Tequila prepares its native child on first launch.
        actual = k.digest(f) if f.is_file() else None
        matches = [host for host in matches if host[name] == actual]
        require(matches, f"Incompatible Tequila Native build ({name}). Use a matching GBW release. Existing files preserved.")


def read_catalog(folder):
    raw = tx.safe(folder, "setup/catalog.json").read_bytes()
    require(sha256(raw).hexdigest() == CATALOG, "Package manifest changed. Extract a fresh Windows player ZIP.")
    catalog = json.loads(raw)
    for name, digest in catalog["hashes"].items():
        path = tx.safe(folder, name)
        require(path.is_file() and k.digest(path) == digest,
                f"Missing or damaged {name}. Extract the complete Windows player ZIP again.")
    return catalog


def stamp(path):
    s = path.stat()
    return [s.st_dev, s.st_ino, s.st_size, s.st_mtime_ns]


def previous_native(current):
    old = {**current, **LEGACY_PLUGINS}
    del old[PHONE], old["plugins/KingfisherMenu20.asi"]
    old[OLD_PHONE] = "9c47a117e04a21705b7707fb9b9ffba59b11003609b72413f178bdf8782d6889"
    return old


def installed(root, receipt, catalog, current):
    path = tx.safe(root, receipt)
    if not path.exists():
        return None, None
    raw = path.read_bytes()
    info = json.loads(raw)
    require(isinstance(info, dict), "Unknown GBW installation record. Original files preserved.")
    if receipt == NATIVE_RECEIPT:
        require(set(info) == {"root", "ids", "archive"} and Path(info["root"]) == root and
                info["archive"] in (PREVIOUS, PREVIOUS_V20, NO_FOCUS, catalog["archive"]),
                "Unknown Tequila bundle. Keep its existing installation and use a compatible GBW package.")
        records = current
        if info["archive"] == PREVIOUS:
            records = previous_native(current)
        elif info["archive"] in (PREVIOUS_V20, NO_FOCUS):
            records = {**current, **LEGACY_PLUGINS,
                       PHONE: NO_FOCUS_PHONE if info["archive"] == NO_FOCUS else PREVIOUS_V20_PHONE}
        require(info["ids"].keys() == records.keys(), "Incomplete native receipt. Existing files preserved.")
        for name in records:
            require(stamp(tx.safe(root, name)) == info["ids"][name], f"Changed native file preserved: {name}")
    else:
        require(k.bird_layout(info) or set(info) in k.SINGLE + k.LEGACY,
                "Unrecognized GBW installation. Its files were preserved. Check the selected launcher.")
        records = info
    tx.verify(root, records)
    return records, raw


def seed_calls(root, old):
    """Carry v19 locations forward once. Do not erase the previous journal."""
    if not old or OLD_PHONE not in old:
        return None
    old_name, new_name = ("scripts/.data/" + Path(n).stem + ".json" for n in (OLD_PHONE, PHONE))
    src = tx.safe(root, old_name)
    if not src.exists() or tx.safe(root, new_name).exists():
        return None
    require(src.stat().st_size <= 65536, "Existing Bird ID save exceeds the known limit. Save preserved.")
    data = json.loads(src.read_bytes())
    if data == {}:
        return None
    require(isinstance(data, dict) and set(data) == {"gbw_calls_v1"} and
            isinstance(data["gbw_calls_v1"], list), "Unknown Bird ID save. Save preserved.")
    rows = []
    for block in data["gbw_calls_v1"]:
        require(isinstance(block, str) and block.isascii() and block.endswith("\n") and len(block) <= 16384,
                "Invalid call history. Existing save preserved.")
        for row in block.splitlines():
            code, x, y, z = row.split(",")
            require(re.fullmatch(r"[0-9]{1,2}", code) and 1 <= int(code) <= 75 and
                    abs(float(x)) < 32768 and abs(float(y)) < 32768 and abs(float(z)) < 2700,
                    "Invalid call location. Existing save preserved.")
            rows.append(row + "\n")
    require(rows, "Empty call history. Existing save preserved.")
    return new_name, k.encode({"gbw_calls_v1": ["".join(rows[:30])]})


def materialize(folder, layout, changes, game, work):
    delta = {k.packed_path(key): key for key in k.table_delta.BASES}
    data, tables = {}, {}
    for name in changes:
        location, digest = layout[name]
        source = tx.safe(folder, location)
        key = delta.get(location.removeprefix("resources/"))
        if key:
            tables[name] = (source, key)
        else:
            data[name] = source.read_bytes()
    if tables:
        with bases.from_game(game, folder / "setup/vicerpf/vicerpf.exe", work):
            for name, (source, key) in tables.items():
                data[name] = k.table_delta.load(source, key)
    for name, blob in data.items():
        require(sha256(blob).hexdigest() == layout[name][1], f"Cannot verify {name}. Extract a fresh player ZIP.")
    return data


def check_conflicts(root, records, old):
    for name in records:
        tx.safe(root, name)
    k.preflight(root, records, owned=old or ())
    owned = set(old or ())
    for sub, patterns in (("plugins", ("Kingfisher*.asi", "GBW*.asi")),
                          ("scripts", ("Kingfisher*.luau", "GBW*.luau"))):
        for pattern in patterns:
            for path in (root / sub).glob(pattern):
                name = path.relative_to(root).as_posix()
                require(name in owned, f"Unrecognized GBW component preserved: {name}. Check the selected launcher.")


def run(folder, root, game, removing, session, progress, *, work=None):
    # Direct backend callers need the same isolated workspace as the player UI.
    if work is None:
        folder, root = Path(folder).absolute(), Path(root).absolute()
        game = Path(game).absolute() if game else None
        with launcher.local_workspace(folder, root) as private:
            return run(folder, root, game, removing, session, progress, work=private)
    require(work.parent == folder and work.resolve(strict=True) == work and work.is_dir(),
            "The installer workspace must be inside the extracted Grand Bird Watch package.")
    progress(1, "Checking the package and launcher")
    require(S.valid_root(root) and root == k.outside_game(root), "Select an external VISE folder without links.")
    require(not (root.is_relative_to(folder) or folder.is_relative_to(root)),
            "Extract the player ZIP outside your launcher.")
    native = (root / "tequila.exe").is_file()
    receipt, other = (NATIVE_RECEIPT, k.RECEIPT) if native else (k.RECEIPT, NATIVE_RECEIPT)
    require(not os.path.lexists(root / other), "Another GBW edition owns this launcher. Its files were preserved.")
    require(not os.path.lexists(root / ".gbw-transaction"), "An earlier setup is incomplete. Keep the backup and Install.log.")
    catalog = read_catalog(folder)
    layout = catalog["native" if native else "standard"]
    current = {name: entry[1] for name, entry in layout.items()}
    old, raw = installed(root, receipt, catalog, current)
    vodka = not native and k.runner_exe(root).startswith("vodka")
    existing_pool = tx.owned_pool(root) if vodka else None
    require(existing_pool is None or old, "GBW texture link without a matching installation. Files preserved.")

    def guard():
        require(S.session(root) == session, "The game session changed. Setup stopped. Check the launcher before trying again.")

    guard()
    if removing and old is None:
        check_conflicts(root, (), None)
        require(not any(os.path.lexists(root / name) for name in current),
                "Files exist without a GBW receipt. Check the selected installation. No files removed.")
        if session:
            require(not any(m.name.lower().startswith(("kingfisher", "gbw")) for m in session.modules),
                    "VISE still has a GBW module in memory. The installation record is missing.")
        guard()
        return "Already uninstalled."
    pool, seed = None, None
    if removing:
        new = None
    else:
        require(S.is_game(game) and not root.is_relative_to(game) and not game.is_relative_to(root)
                and not folder.is_relative_to(game), "Choose a separate, unmodified GTA VI 1.0.2.1 game folder.")
        k.runner_ready(root, native_tequila=native)
        if native:
            verify_native_host(root, session)
            require((game / k.STORE).is_file(), "Missing GTA VI stock texture pool. Check the selected game.")
            seed = seed_calls(root, old)
        else:
            if k.runner_exe(root).startswith("larp"):
                version = json.loads((root / "vise-bundle.json").read_text("utf-8-sig"))["version"]
                require(tuple(map(int, version.lstrip("v").split("+")[0].split("."))) >= (1, 1, 0),
                        "Native LMB requires VISE 1.1.0 or later.")
            pool = k.pool_location(root, game)
            require(not (pool and old), "Existing texture pool link missing. Keep the current installation intact.")
        new = dict(current)
        if old and not native:
            if k.GRID[0] not in old:
                for item in k.GRID:
                    del new[item]
            new[k.PHOTO] = old[k.PHOTO]
            # Already mounted generations can stay resident during a code-only update.
            if session:
                for name, alias in k.active_lods(old).items():
                    if name != alias:
                        require(old[alias] == new[name], "No safe live replacement for the mounted bird model.")
                        new[name] = old[name]
                new.update((n, v) for n, v in old.items() if n in k.RETAINED | k.MODEL_LAYERS)
        check_conflicts(root, new, old)

    live = None
    if session:
        live = Live(root, session, native, NATIVE_VERSION if native else catalog["version"])
        live.before(old, new)
    if old == new:
        if live:
            live.verify(new)
        guard()
        return "Already installed and verified."
    progress(2, "Preparing bird files" if new else "Checking file ownership")
    changes = [n for n, h in (new or {}).items() if (old or {}).get(n) != h]
    data = materialize(folder, layout, changes, game, work) if new else {}
    guard()

    def make_receipt():
        if native:
            return k.encode({"archive": catalog["archive"], "root": str(root),
                             "ids": {n: stamp(tx.safe(root, n)) for n in new}})
        return k.encode(new)

    def check():
        actual, _ = installed(root, receipt, catalog, current)
        require(actual == new, "GBW installation could not be verified.")
        for name in set(old or ()) - set(new or ()):
            require(not os.path.lexists(root / name), f"File still present: {name}")
        if new and not native:
            require(k.pool_location(root, game) is None, "Could not verify the texture pool.")
            if vodka:
                require(tx.owned_pool(root) == (existing_pool or pool), "GBW texture junction changed.")
        guard()

    progress(3, "Verifying backup and switching GBW files")
    tx.apply(root, old, new, data, receipt, raw, make_receipt, check, guard, live, pool, seed,
             unlink=existing_pool if removing else None, package=folder)
    progress(4, "Verified Grand Bird Watch")
    if removing:
        return "Uninstalled. Your saved calls and settings were kept."
    return "Updated and verified." if old else "Installed and verified."
