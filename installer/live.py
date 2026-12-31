"""Read-only VISE observations for the player installer's transaction.

The caller owns staging, publication and rollback. No VISE command is sent.
"""
from pathlib import Path
import re
import time

import manage as k
import setup as S


TIMEOUT = 25.0
POLL = 0.25
BOOT = "vise_core bootstrap started"
NATIVE_PHONE = "scripts/KingfisherBirdID_App000000000020.luau"
OLD_PHONE = "scripts/KingfisherBirdID_App00000000019.luau"
TYPES = {".zdd": 4, ".zft": 3, ".zkit": 113, ".zcd": 67, ".ztyp": 74, ".zdr": 2}
SERVICES = ("vise-luau", "vise-menu", "vise-vfs")


def _norm(value):
    return str(value).replace("\\", "/").lower()


def _last(log, expression):
    matches = re.findall(expression, log, re.M)
    return matches[-1] if matches else ""


def _mapped(root, live, stem):
    """Ignore leftover shadow files. VISE can pin several loaded generations."""
    plugins = root / "plugins"
    pattern = re.compile(rf"{re.escape(stem)}\.(\d+)\.{live.pid}\.asi", re.I)
    found = {}
    for path in live.modules:
        match = pattern.fullmatch(path.name)
        if match and path.parent == plugins / ".vise-hot":
            generation = int(match[1])
        elif path == plugins / (stem + ".asi"):
            generation = 0
        else:
            continue
        k.require(generation not in found, f"Ambiguous VISE generation for {stem}.")
        found[generation] = path
    k.require(found, f"Waiting for VISE to load {stem}.asi for PID {live.pid}.")
    top = max(found)
    return top, found[top]


def _resources(root, log, records, native, pid):
    """Read registrations from this provider only. A rescan alone proves nothing."""
    vfs = log.rsplit("reloaded plugin 'vise-vfs.asi'", 1)[-1].rsplit("[vise-vfs] initial scan:", 1)[-1]
    k.require(not re.search(r"\[vise-vfs\] (?:unloaded|hook inactive|stream hook inactive|"
                            r"hook retirement did not complete|loose-file redirection disabled)", vfs),
              "The VISE resource provider is inactive.")
    tables = set(k.table_delta.BASES) - {k.GRID[0]}
    k.require(tables <= records.keys() and k.MOTIONS <= records.keys(),
              "The installed GBW tables or motion generation do not support a live switch.")
    redirects = dict(re.findall(r"\[vise-vfs\] redirect (\S+) -> (.+)", vfs))
    for name in sorted(tables):
        key = name[5:].replace("/", ":/", 1)
        k.require(redirects.get(key) == _norm(root / name), f"Missing VISE table binding for {name}.")

    # One entry per logical model. An earlier LOD may still have its own file.
    streams = {}
    for name in sorted(records):
        if name.startswith("mods/stream/Kingfisher/") and name not in k.RETAINED:
            streams.setdefault(Path(name).name.lower(), name)
    if k.GRID[0] in records:
        streams[Path(k.GRID[0]).name.lower()] = k.GRID[0]
    bound = set()
    for event, path, detail in re.findall(r"\[stream:(\w+)\] (.+?\.\w+)(?: \((.*)\))?$", vfs, re.M):
        leaf = path.rsplit("/", 1)[-1]
        if leaf not in streams or event == "requested_map_types":
            continue
        name = streams[leaf]
        slot = 11 if name == k.GRID[0] else TYPES[Path(name).suffix]
        allowed = ("intercepted_at_mount", "replaced_late") if slot == 11 else ("registered_addon", "replaced_late")
        if (event in allowed and path == _norm(root / name)
                and (re.search(rf"\btypeid={slot}\b", detail) or detail == "registered")):
            bound.add(leaf)
        elif event in allowed or "fail" in event or event == "sync_error":
            bound.discard(leaf)
    missing = streams.keys() - bound
    k.require(not missing, "Missing VISE stream bindings: " + ", ".join(sorted(missing)[:4]))

    if native:
        generation = _last(log, r"\[gbw-textures\] gbwtextures \S+ loaded pid=(\d+) generation=(\d+)")
        k.require(generation and generation[0] == str(pid), "Missing current GBW texture provider.")
        pool = log.rsplit("[gbw-textures] gbwtextures ", 1)[-1]
        service = _last(pool, r"\[gbw-textures\] serving pid=(\d+) generation=(\d+)")
        k.require(service == generation and not re.search(r"\[gbw-textures\] (?:standby|unloaded)", pool),
                  "The GBW texture provider is not serving this generation.")
        # The native provider reports the same 12 keys and pool under its own name.
        lines = [line.replace("served the chunk table of ", "swapped the chunk table of ")
                 for line in pool.splitlines() if "[gbw-textures]" in line]
        grid = rf"verified pid={pid}\b.*key=35659497 typeid=11\b"
        k.require(any(re.search(grid, _last(log, name + r": (.+)")) for name in ("gbwgrid", "gbwgrid10")),
                  "No verified native Progress registration for this game.")
    else:
        lines = k.texture_session(log.rsplit("reloaded plugin 'vise-textures.asi'", 1)[-1].splitlines())
    k.verify_pool(lines)


def _scripts(log, records, native, current):
    """Check registration and service handshakes without requiring a phone launch."""
    scripts = log.rsplit("reloaded plugin 'vise-luau.asi'", 1)[-1]
    if k.PERCH in records:
        k.require("kingfisherperches: ready" in scripts, "Waiting for the GBW map script.")
    if k.PLUMAGE in records:
        k.require(_last(scripts, r"kingfisherplumage: (ready|stopped)") == "ready",
                  "Waiting for the GBW plumage script.")
    if k.GRID[-1] in records:
        if native:
            k.require(_last(scripts, r"kingfishergrid: (begin|end|labels=4 pictures=4)") == "labels=4 pictures=4",
                      "Waiting for the four native Progress photos.")
        else:
            photos = set(re.findall(r"kingfishergrid: picture ready 0x[0-9a-f]+ (\w+)", scripts))
            k.require({"kingfisher", "blackbird", "nightheron", "nightjar"} <= photos,
                      "Waiting for the four GBW Progress photos.")
    if k.PHONE_HOME in records:
        k.require(_last(log, r"gbwhome15: (ready phone_screen_state\+grid uihomescreenapp|binding fault)")
                  .startswith("ready"), "Waiting for the GBW phone home bridge.")
    if k.PHONE_MENU in records:
        k.require("gbwphone8: 4 rows attached to kingfisher_debug" in log and
                  "gbwphone8: phone status received" in log, "Waiting for the GBW phone menu.")
    if (NATIVE_PHONE if native else k.PHONE) in records:
        phone = scripts.rsplit("kingfisherbirdid: unloaded", 1)[-1].rsplit("kingfisherbirdid: tile lost", 1)[-1]
        scanner = _last(phone, r"kingfisherbirdid: tile registered id=[1-9]\d* scanner=(\d+)\b")
        k.require(scanner and (not current or scanner == "20") and
                  f"kingfisherbirdid: menu linked kingfisher_debug scanner={scanner}" in phone,
                  "Waiting for Bird ID registration and menu binding.")
        if native:
            k.require(_last(phone, rf"kingfisherbirdid: scanner={scanner} gbw voice source=(true|false)") == "true",
                      "Waiting for the native GBW call service.")


class Live:
    def __init__(self, root: Path, session: S.Session, native: bool, version: str):
        self.root, self.session = root, session
        self.native, self.version = native, version.lower()
        self.baseline = None
        self.generations = {}

    def _read(self):
        try:
            live = S.session(self.root)
            k.require(live is not None and live == self.session, "Game session changed. Switch cancelled.")
            file = k.checked(self.root, "vise.log")
            info = file.stat()
            k.require(info.st_mtime_ns >= (live.ticks - 621355968000000000) * 100,
                      "The VISE log predates the game process.")
            data = file.read_bytes()
        except (S.Fail, OSError) as exc:
            raise ValueError(f"Cannot verify the current VISE session: {exc}") from exc
        identity = (info.st_dev, info.st_ino)
        if self.baseline is not None:
            k.require(identity == self.identity and data.startswith(self.baseline),
                      "The VISE log changed during the switch.")
        text = _norm(data.decode("utf-8-sig", errors="replace")).replace("\r", "")
        _, marker, log = text.rpartition(BOOT)
        header, _, log = log.partition("\n")
        k.require(marker and header.partition("root=")[2].strip() == _norm(self.root)
                  and "vise_core shutdown" not in log, "No current VISE bootstrap for this folder.")
        fresh = ""
        if self.baseline is not None:
            fresh = _norm(data[len(self.baseline):].decode("utf-8", errors="replace")).replace("\r", "")
            k.require(BOOT not in fresh and "native plugin reload failed" not in fresh and
                      not re.search(r"(?:re|un)loaded plugin 'vise-(?:menu|vfs|luau|textures)\.asi'", fresh),
                      "A VISE provider changed or a plugin reload failed during the switch.")
        return live, log, fresh, data, identity

    def _watch(self, log):
        config = _last(log, r"loaded config [^\n]*")
        ini = k.read_settings(k.checked(self.root, "vise.ini"), "vise")
        for ext, key in ((".asi", "enable_plugin_watch"), (".luau", "enable_luau_watch")):
            if not any(name.endswith(ext) for name in self.changed):
                continue
            k.require(re.findall(rf"\b{key}=(\w+)", config) == ["true"] and
                      ini.get(key, "true").lower() not in ("false", "0", "off", "no"),
                      f"VISE has no confirmed {key} for this game. Check the runner's watcher settings.")
            if ext == ".luau":
                watched = _last(log, r"luau directory watch active: '(.+)'")
                k.require(watched == _norm(self.root / "scripts"), "No active Luau watcher for these scripts.")

    def _check(self, live, log, fresh, records, *, after):
        modules = {name for name in records if name.endswith(".asi")}
        providers = SERVICES if self.native else (*SERVICES, "vise-textures")
        gens = {}
        for stem in providers:
            generation, path = _mapped(self.root, live, stem)
            gens[stem] = generation
            if generation:
                file = k.checked(self.root, path.relative_to(self.root).as_posix())
                source = k.checked(self.root, "plugins/" + stem + ".asi")
                k.require(k.digest(file) == k.digest(source), f"Loaded VISE provider differs from {source.name}.")
            if after:
                k.require(generation == self.generations[stem], f"VISE provider changed: {stem}.")
        for name in sorted(modules):
            stem = Path(name).stem
            generation, path = _mapped(self.root, live, stem)
            gens[stem] = generation
            filename = Path(name).name.lower()
            event = _last(log, rf"\b((?:re|un)?loaded) plugin '{re.escape(filename)}'")
            k.require(event in ("loaded", "reloaded"), f"No active VISE registration for {filename}.")
            if name in self.changed:
                k.require(generation > (self.generations.get(stem, 0) if after else 0),
                          f"Waiting for an independent VISE shadow for {filename}.")
                if after:
                    expected = "reloaded" if stem in self.generations else "loaded"
                    k.require(re.search(rf"\b{expected} plugin '{re.escape(filename)}'", fresh),
                              f"Waiting for VISE to confirm {filename}.")
            elif after:
                k.require(generation == self.generations[stem], f"GBW generation changed: {filename}.")
            file = k.checked(self.root, path.relative_to(self.root).as_posix())
            k.require(generation or file.stat().st_mtime_ns <= (live.ticks - 621355968000000000) * 100,
                      f"Cannot verify an in-place edit of the running {filename}.")
            k.require(k.digest(file) == records[name], f"Loaded GBW image does not match {filename}.")
        banner = k.latest_banner(log.splitlines())
        k.require(re.search(rf"\bpid={live.pid}\b", banner), "GBW process ID does not match the active game.")
        if after or k.PLUGIN not in self.changed:
            k.require(f"kingfisher: {self.version} spawn tls slot " in banner,
                      f"Waiting for GBW controller {self.version}.")
        k.require("kingfisher: vise debug menu ready" in log.rsplit(banner, 1)[-1],
                  "Waiting for this GBW controller's menu.")
        _resources(self.root, log, records, self.native, live.pid)
        _scripts(log, records, self.native, after or k.PHONE not in self.changed)
        if self.native:
            self._native(log, gens, banner)
        if after:
            self._fresh(fresh, records)
        return gens

    def _native(self, log, generations, banner):
        k.require("Kingfisher" in generations and "GBWPhone8" in generations,
                  "The native GBW controller or phone extension is missing.")
        if "+tequila.7 spawn tls slot " in banner:
            # The controller now publishes its own menu and audio. The
            # previous readers must not be mistaken for a new attachment.
            current = log.rsplit(banner, 1)[-1]
            k.require("kingfisher: bird id voice source ready gbw:bird_calls_7" in current,
                      "Waiting for the current controller to publish bird calls.")
            k.require("kingfisher: native menu ready: 4 sections, 500 m finder, phone tab 9" in current,
                      "Waiting for native GBW menu groups on this controller.")
            k.require(_last(current, r"kingfisher: tequila ecology (enabled, 4 models and 12 textures|paused)")
                      == "enabled, 4 models and 12 textures", "The native GBW ecology is not active.")
            return
        controller = f"kingfisher.{generations['Kingfisher']}.{self.session.pid}.asi"
        k.require(_last(log, r"gbwcalls7: (bound \S+|voice source released)") == "bound " + controller,
                  "Native bird calls are not bound to this GBW controller.")
        menu = _last(log, r"kingfishermenu20: (ready [^\n]*|released)")
        layout = re.search(rf"bird={generations['Kingfisher']} phone={generations['GBWPhone8']} "
                           r"layout=(9|10) owner=(\d+) .*roots=4 rows=60\b", menu)
        k.require(layout and int(layout[2]) == generations.get("GBWSections" + layout[1]),
                  "Waiting for native GBW menu groups on this controller.")

    def _fresh(self, fresh, records):
        if not self.changed:
            return
        if k.PLUGIN in self.changed:
            k.require(k.latest_banner(fresh.splitlines()), "Waiting for a new controller startup.")
        if self.old_scanner:
            k.require(re.search(rf"kingfisherbirdid: unloaded scanner={self.old_scanner}\b", fresh),
                      "Waiting for the previous Bird ID script to release the phone tile.")
        if {k.PLUGIN, k.PLUMAGE} & self.changed:
            latest = fresh.rsplit(" spawn tls slot ", 1)[-1].rsplit("kingfisherplumage: ready", 1)[-1]
            k.require(_last(latest, r"kingfisher: plumage (mask=\w+ provider=\w+|provider \w+)") ==
                      "mask=fff provider=serving", "Waiting for a current GBW texture service reply.")
        _scripts(fresh, self.changed & records.keys(), self.native, True)

    def before(self, old: dict[str, str] | None, new: dict[str, str] | None):
        """Validate the old session before the caller stages or publishes any file."""
        self.baseline = None
        if not old or not new:
            operation = "uninstall" if old else "first installation"
            raise ValueError(f"Live {operation} unavailable: VISE cannot safely detach or rebind the mounted "
                             "GBW shared tables and texture pool. The existing installation is preserved.")
        self.new = dict(new)
        self.changed = {name for name in new if new[name] != old.get(name)}
        if self.native and OLD_PHONE in old and NATIVE_PHONE in new:
            raise ValueError("Tequila Bird ID 19 needs a separate journal handover and confirmed tile retirement "
                             "before switching to 20. Both the installed app and its records are preserved.")
        allowed = {NATIVE_PHONE, k.PLUGIN, k.PHONE_MENU} if self.native else set(k.HOT)
        if self.native and self.changed & {k.PLUGIN, k.PHONE_MENU}:
            k.require({k.PLUGIN, k.PHONE_MENU} <= old.keys() and {k.PLUGIN, k.PHONE_MENU} <= new.keys(),
                      "Both native GBW providers must already be present.")
        k.require(not old.keys() - new.keys() and self.changed <= allowed,
                  "This change requires replacing resident GBW resources without a safe live handover.")
        live, log, _, data, identity = self._read()
        self.old_scanner = ""
        app = NATIVE_PHONE if self.native else k.PHONE
        if app in self.changed and app in old:
            phone = log.rsplit("kingfisherbirdid: unloaded", 1)[-1]
            self.old_scanner = _last(phone, r"kingfisherbirdid: tile registered id=[1-9]\d* scanner=(\d+)\b")
            action = _last(phone, r"kingfisherbirdid: (launch scanner=|scanner=\d+ idle|display closed)")
            tracking = _last(phone, r"kingfisherbirdid: tracking (started|stopped) bird=")
            k.require(action != "launch scanner=" and tracking != "started",
                      "Bird ID is in use. Finish tracking and return to the phone home screen before updating it.")
        try:
            self._watch(log)
            self.generations = self._check(live, log, "", old, after=False)
        except OSError as exc:
            raise ValueError(f"Cannot verify the installed GBW generation: {exc}") from exc
        self.baseline, self.identity = data, identity

    def verify(self, new: dict[str, str]):
        """Wait for the changed GBW components only, preserving rollback on timeout."""
        k.require(self.baseline is not None and self.new == new, "GBW live plan changed. Switch cancelled.")
        deadline = time.monotonic() + TIMEOUT
        while True:
            live, log, fresh, _, _ = self._read()
            self._watch(log)
            try:
                self._check(live, log, fresh, new, after=True)
                return
            except (OSError, ValueError) as exc:
                if not self.changed or time.monotonic() >= deadline:
                    raise ValueError(f"VISE did not confirm the GBW switch. {exc}") from exc
                time.sleep(POLL)
