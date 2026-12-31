# Adapted for Grand Bird Watch from Enhanced Trucks and
# SirReborn/leonida-outfitters @ 597b7e9f407794fe20122b2c9b797ff09f474658
# Copyright (c) 2026 SirReborn. See THIRD_PARTY.md.
import ctypes
from ctypes import wintypes as wt
from dataclasses import dataclass, field
import json
import os
from pathlib import Path
import re
import stat

HERE = os.path.dirname(os.path.abspath(__file__))
EXE = 'game_scarlett_master.exe'
TEQUILA = 'tequila.exe'
VODKA_FORK = ('vodka-continued.exe', 'vodka-continued-znver5.exe')
VODKA_EXES = ('vodka.exe', 'vodka-znver5.exe') + VODKA_FORK
LMB_EXES = ('larp.exe', 'larp-znver5.exe')
RUNNERS = (TEQUILA,) + LMB_EXES + VODKA_EXES
GAME_IMAGES = RUNNERS + (EXE, 'tequila-native.exe', 'vodka-native.exe')

class Fail(Exception):
    advice = ''      # what the player can do about it; easy.py shows it below the message
    guess = False


class Log:
    def __init__(s):
        s.lines, s.subst, s.f = [], [], None
        s.echo = lambda t: print(t, flush=True)      # easy.py shows only its own progress lines

    def redact(s, t):
        t = str(t)
        low = t.lower() if t.isascii() else None     # some tools write 12 MB: a plain search first, the slow one only if it finds something
        for a, b in s.subst:
            for v in {a, a.replace('\\', '/'), a.replace('/', '\\')}:
                if low is not None and v.isascii() and v.lower() not in low: continue
                t = re.sub(re.escape(v), b.replace('\\', '\\\\'), t, flags=re.I)
        return t

    def __call__(s, *a):
        t = s.redact(' '.join(str(x) for x in a))
        s.echo(t)
        s.lines.append(t)
        if s.f: s.f.write(t + '\n'); s.f.flush()

    def open(s, path, append=False):
        s.f = open(path, 'a' if append else 'w', encoding='utf-8', newline='\n')
        for l in s.lines: s.f.write(l + '\n')


log = Log()

def setup_subst(**dirs):
    pairs = [(os.path.abspath(v), f'<{k}>') for k, v in dirs.items() if v]
    pairs += [(HERE, '<setup>')]
    for env, tag in (('USERPROFILE', '<user>'), ('LOCALAPPDATA', '<localappdata>'), ('TEMP', '<temp>')):
        if os.environ.get(env): pairs.append((os.environ[env], tag))
    log.subst = sorted(pairs, key=lambda p: -len(p[0]))


@dataclass(frozen=True)
class Process:
    pid: int
    exe: Path
    ticks: int  # UTC DateTime ticks, as in tools/manage.py
    modules: tuple[Path, ...] = field(compare=False)


@dataclass(frozen=True)
class Session(Process):
    vise: Path


# Read-only Toolhelp snapshots keep the last check before a write cheap.
# Missing process rights or a disappearing process must not look like offline.
class _ProcessEntry(ctypes.Structure):
    _fields_ = [('size', wt.DWORD), ('usage', wt.DWORD), ('pid', wt.DWORD),
                ('heap', ctypes.c_size_t), ('module', wt.DWORD), ('threads', wt.DWORD),
                ('parent', wt.DWORD), ('priority', wt.LONG), ('flags', wt.DWORD),
                ('name', wt.WCHAR * 260)]


class _ModuleEntry(ctypes.Structure):
    _fields_ = [('size', wt.DWORD), ('module', wt.DWORD), ('pid', wt.DWORD),
                ('global_refs', wt.DWORD), ('refs', wt.DWORD), ('base', wt.LPVOID),
                ('length', wt.DWORD), ('handle', wt.HMODULE), ('name', wt.WCHAR * 256),
                ('path', wt.WCHAR * 260)]


if os.name == 'nt':
    _win = ctypes.WinDLL('kernel32', use_last_error=True)
    _win.CreateToolhelp32Snapshot.restype = _win.OpenProcess.restype = wt.HANDLE
    _win.CreateToolhelp32Snapshot.argtypes = [wt.DWORD, wt.DWORD]
    _win.OpenProcess.argtypes = [wt.DWORD, wt.BOOL, wt.DWORD]
    _win.CloseHandle.argtypes = [wt.HANDLE]
    _win.QueryFullProcessImageNameW.argtypes = [wt.HANDLE, wt.DWORD, wt.LPWSTR, wt.LPDWORD]
    _win.GetProcessTimes.argtypes = [wt.HANDLE] + [ctypes.POINTER(ctypes.c_uint64)] * 4
    _win.WaitForSingleObject.argtypes = [wt.HANDLE, wt.DWORD]
    for _kind, _entry in (('Process', _ProcessEntry), ('Module', _ModuleEntry)):
        for _op in ('First', 'Next'):
            getattr(_win, _kind + '32' + _op + 'W').argtypes = [wt.HANDLE, ctypes.POINTER(_entry)]


def _snapshot(pid=0):
    # TH32CS_SNAPPROCESS or TH32CS_SNAPMODULE | TH32CS_SNAPMODULE32
    for attempt in range(3):
        handle = _win.CreateToolhelp32Snapshot(0x18 if pid else 0x02, pid)
        if handle != wt.HANDLE(-1).value:
            break
        error = ctypes.get_last_error()
        if not pid or error != 24 or attempt == 2:  # ERROR_BAD_LENGTH during DLL loading
            raise ctypes.WinError(error)
    try:
        entry = _ModuleEntry() if pid else _ProcessEntry()
        entry.size = ctypes.sizeof(entry)
        first, more = ((_win.Module32FirstW, _win.Module32NextW) if pid else
                       (_win.Process32FirstW, _win.Process32NextW))
        if not first(handle, ctypes.byref(entry)):
            raise ctypes.WinError(ctypes.get_last_error())
        rows = []
        while True:
            rows.append(Path(entry.path) if pid else (entry.pid, entry.name.lower()))
            if not more(handle, ctypes.byref(entry)):
                error = ctypes.get_last_error()
                if error != 18:  # ERROR_NO_MORE_FILES
                    raise ctypes.WinError(error)
                return tuple(rows)
    finally:
        _win.CloseHandle(handle)


def _process(pid, name):
    handle = _win.OpenProcess(0x101000, False, pid)  # SYNCHRONIZE | PROCESS_QUERY_LIMITED_INFORMATION
    if not handle:
        raise ctypes.WinError(ctypes.get_last_error())
    try:
        path = ctypes.create_unicode_buffer(32768)
        size = wt.DWORD(len(path))
        if not _win.QueryFullProcessImageNameW(handle, 0, path, ctypes.byref(size)):
            raise ctypes.WinError(ctypes.get_last_error())
        image = Path(path.value)
        times = [ctypes.c_uint64() for _ in range(4)]
        if not _win.GetProcessTimes(handle, *map(ctypes.byref, times)):
            raise ctypes.WinError(ctypes.get_last_error())
        modules = _snapshot(pid)
        if (image.name.lower() != name or not image.is_absolute() or image not in modules
                or _win.WaitForSingleObject(handle, 0) != 258):  # WAIT_TIMEOUT = still running
            raise Fail(f'Game process {pid} changed during setup. Please try again.')
        return Process(pid, image, times[0].value + 504911232000000000, modules)
    finally:
        _win.CloseHandle(handle)


def _processes(names=GAME_IMAGES):
    if os.name != 'nt':
        raise Fail('Use the Windows version of Grand Bird Watch setup.')
    try:
        return tuple(_process(pid, name) for pid, name in _snapshot() if name in names)
    except OSError as error:
        raise Fail(f'Could not verify the game processes. Check access and try again. {error}') from error


def running_paths(names):
    return [str(p.exe) for p in _processes(names)]


def _read_config(path, part):
    try:
        path = Path(path)
        if _plain_dir(path.parent) and _plain(path):
            with path.open(encoding='utf-8-sig') as f:
                value = json.load(f).get(part)
            if isinstance(value, dict):
                return value
    except (OSError, ValueError, AttributeError):
        pass
    return {}


def vodka_config(part='paths'):
    """One part of VODKA's launcher-config.json (%APPDATA%\\app.skuza.vodka, or beside the launcher; on Linux ~/.config/vodka,
    with Linux paths in it)."""
    linux = wine()
    places = [os.path.join(h, '.config', n, 'launcher-config.json') for h in linux_homes() for n in ('vodka', 'app.skuza.vodka')] if linux else []
    if os.environ.get('APPDATA'): places.append(os.path.join(os.environ['APPDATA'], 'app.skuza.vodka', 'launcher-config.json'))
    for d in vodka_dirs(): places.append(os.path.join(d, 'launcher-config.json'))
    for p in places:
        d = _read_config(p, part)
        if d:
            return {k: typed_path(v) if linux and isinstance(v, str) else v for k, v in d.items()} if part == 'paths' else d
    return {}


def vodka_dirs():
    out = []
    try:
        import winreg
        with winreg.OpenKey(winreg.HKEY_CURRENT_USER, r'Software\VODKA') as k:
            path = winreg.QueryValueEx(k, 'InstallDir')[0]
            if isinstance(path, str) and Path(path).is_absolute():
                out.append(path)
    except (OSError, ImportError):
        pass
    return out


def tequila_config(part='paths'):
    """One part of the launcher-config.json of Tequila's launcher; {} when it is not there or cannot be read."""
    app = os.getenv('APPDATA')
    return _read_config(Path(app) / 'app.tequila.launcher/launcher-config.json', part) if app else {}


def tequila_native(d):
    """True when d is the folder of Tequila's native version: `native`, with Tequila's own program above it."""
    d = os.path.abspath(d)
    return os.path.basename(d).lower() == 'native' and os.path.isfile(os.path.join(os.path.dirname(d), TEQUILA))


def wine():
    """True on Linux (Wine or Proton). PowerShell is an empty stand-in there: it does nothing and reports success."""
    try: return hasattr(ctypes.WinDLL('ntdll'), 'wine_get_version')
    except (OSError, AttributeError): return False


def typed_path(t):
    """A path as the player typed, pasted or dragged it in; a Linux one (/home/me/Games) as Wine names it (Z:\\home\\me\\Games)."""
    t = t.strip()
    if len(t) > 1 and t[0] == t[-1] and t[0] in '"\'': t = t[1:-1]
    elif t.startswith('/'): t = re.sub(r'\\(.)', r'\1', t)      # a terminal puts \ before a space
    if t.lower().startswith('file://'):
        import urllib.parse
        t = urllib.parse.unquote(t[7:])
    if t.startswith('~/') and linux_homes(): t = linux_homes()[0] + t[1:]
    if t.startswith('/'): t = 'Z:' + t
    return os.path.normpath(t) if t else ''


def linux_homes():
    """The Linux home folders, the player's own first. Wine shows the whole Linux disk as Z:."""
    import glob
    own = re.sub(r'^\\\?\?\\(unix(?=\\))?', lambda m: 'Z:' if m[1] else '', os.environ.get('WINEHOMEDIR', ''))
    out = []
    for d in [own] + sorted(glob.glob('Z:\\home\\*') + glob.glob('Z:\\var\\home\\*')):
        if d and os.path.isdir(d) and not any(same(d, x) for x in out): out.append(d)
    return out


def same(a, b):
    """The same folder; on Linux one folder can have two names (C:\\... and Z:\\home\\...\\drive_c\\...)."""
    if os.path.abspath(a).lower() == os.path.abspath(b).lower(): return True
    try: return os.path.samefile(a, b)
    except OSError: return False


def _plain(path, *, directory=False, optional=False):
    try:
        info = path.lstat()
    except FileNotFoundError:
        return optional
    if getattr(info, 'st_file_attributes', 0) & stat.FILE_ATTRIBUTE_REPARSE_POINT:
        return False
    return (stat.S_ISDIR if directory else stat.S_ISREG)(info.st_mode)


def _plain_dir(path):
    return (path.is_absolute() and '..' not in path.parts and
            all(_plain(p, directory=True) for p in (*reversed(path.parents), path)))


def _live(processes, selected=None):
    """Group Tequila's wrapper and native child under the same external VISE root."""
    groups = {}
    for p in processes:
        name = p.exe.name.lower()
        if name not in GAME_IMAGES:
            continue  # A launcher window is not a game.
        if not p.exe.is_absolute() or p.pid < 1 or p.ticks < 1 or name == EXE:
            raise Fail('Could not identify the game runner. No offline changes are safe.')
        d = p.exe.parent
        try:
            if not _plain_dir(d) or not _plain(p.exe):
                raise Fail(f'Game executable missing or linked: {p.exe}. Check the launcher and try again.')
        except OSError as error:
            raise Fail(f'Cannot verify the game executable: {error}') from error
        if d.name.lower() == 'native' and name in (TEQUILA, 'tequila-native.exe', 'vodka-native.exe'):
            d = d.parent
        if selected is not None and not same(d, selected):
            continue
        groups.setdefault(d, []).append(p)

    for d, group in groups.items():
        if not valid_root(d):
            raise Fail(f'Cannot validate the external VISE folder for the running game at {d}.')
        # Both tequila.exe processes can load vise_core.dll. Only native\tequila.exe
        # owns the game. A wrapper alone also occurs during startup.
        games = [p for p in group if p.exe != d / TEQUILA]
        if not games:
            raise Fail('No Tequila Native game child yet. Wait until the game is ready and try again.')
        if len(games) != 1 or len(group) > 2:
            raise Fail(f'Multiple game processes share {d}. No unique session.')
        p = games[0]
        if p.exe.name.lower() not in RUNNERS or (len(group) == 2 and p.exe != d / 'native' / TEQUILA):
            raise Fail(f'Could not identify the running game in {d}.')
        cores = [m for m in p.modules if m.name.lower() == 'vise_core.dll']
        if cores != [d / 'vise_core.dll']:
            raise Fail(f'No matching VISE core for game process {p.pid}. Check VISE and try again.')
        yield d, Session(p.pid, p.exe, p.ticks, p.modules, cores[0])


def session(root):
    """Recheck immediately before a write. None means no game for this runner."""
    root = Path(root).absolute()
    if not valid_root(root):
        raise Fail(f'Invalid or unsafe VISE folder: {root}')
    sessions = list(_live(_processes(), root))
    if len(sessions) > 1:
        raise Fail(f'Multiple sessions share {root}.')
    return sessions[0][1] if sessions else None


def find_game(mods):
    """Use the active launcher's own config, never a different installed launcher."""
    mods = Path(mods).absolute()
    if not valid_root(mods):
        return None
    tries = []

    def add(source, value, nested=False):
        if not isinstance(value, (str, Path)) or not value or not Path(value).is_absolute():
            return
        # LMB accepts both the game folder itself and its container.
        for child in (('', 'game', 'GTA6', 'content') if nested else ('',)):
            root = Path(value) / child
            if is_game(root) and not any(same(root, d) for _, d in tries):
                tries.append((source, str(root)))

    if any((mods / name).is_file() for name in LMB_EXES):
        for name in ('VISE_GAME_DIR', 'LARP_GAME_DIR'):
            add(name, os.getenv(name), True)
        for name in ('larp-game-dir.txt', 'game-dir.txt'):
            hint = mods / name
            if _plain(hint):
                with hint.open(encoding='utf-8-sig') as f:
                    add(name, f.readline().strip().strip('"'), True)
    else:
        tequila = (mods / TEQUILA).is_file()
        configs = [tequila_config() if tequila else vodka_config(),
                   _read_config(mods / 'launcher-config.json', 'paths')]
        for cfg in configs:
            exe = cfg.get('larpExe') or cfg.get('modsDir')
            if exe:
                if not isinstance(exe, str) or not Path(exe).is_absolute():
                    continue
                directory = Path(exe).parent
                if tequila and tequila_native(directory):
                    directory = directory.parent
                if not same(directory, mods):
                    continue
            add('launcher-config paths.gameDir', cfg.get('gameDir'))
        if not tequila:
            add('sibling game', mods.parent / 'game')
            # An existing VODKA texture junction is a read-only hint, never a
            # destination. Check the exact target layout without traversing it.
            link = mods / 'data/ttdb'
            if _plain(link.parent, directory=True) and os.path.isjunction(link):
                target = Path(os.readlink(link).removeprefix('\\\\?\\'))
                if target.name.lower() == 'ttdb' and target.parent.name.lower() == 'data':
                    if _plain_dir(target):
                        add('VODKA stock textures', target.parent.parent)
    return tries[0] if len(tries) == 1 else None


def is_game(d):
    try:
        return (bool(d) and _plain_dir(Path(d)) and
                all(_plain(Path(d) / n) for n in (EXE, 'audio.rpf')))
    except (OSError, ValueError):
        return False


def linux_roots(homes=None, disk='Z:\\'):
    """(folder, how deep) to search on Linux: the Windows disks of Steam, Lutris, Bottles, Heroic, PortProton and plain Wine (many
    are in folders that start with a dot, which the search skips), then the home folders and other drives."""
    import glob
    look = lambda base, *pats: [p for q in pats for p in sorted(glob.glob(os.path.join(glob.escape(base), *q.split('/'))))]
    disks, near = [], []
    for h in linux_homes() if homes is None else homes:
        steam = [f'{s}/steamapps/compatdata/*/pfx/drive_c' for s in ('.local/share/Steam', '.steam/steam', '.var/app/com.valvesoftware.Steam/.local/share/Steam')]
        disks += look(h, '.wine/drive_c', '.local/share/vodka/*/drive_c', '.local/share/vodka/*/pfx/drive_c', 'Games/*/drive_c', 'Games/umu/*/drive_c', 'Games/Heroic/Prefixes/*/drive_c', 'Games/Heroic/Prefixes/default/*/drive_c',
                      '.local/share/bottles/bottles/*/drive_c', '.var/app/com.usebottles.bottles/data/bottles/bottles/*/drive_c',
                      'PortProton/data/prefixes/*/drive_c', '.local/share/PortProton/data/prefixes/*/drive_c', *steam)
        near += [(h, 4), (os.path.join(h, '.local', 'share'), 2)]
    near += [(d, 4) for d in look(disk, 'run/media/*/*', 'media/*/*', 'mnt/*')]
    # the disks come before the homes: a folder is read once, and from the home a disk in Games would not be read deep enough
    return [(d, 2) for c in disks for d in look(c, 'users/*/AppData/Local', 'Program Files', 'Program Files (x86)')] + [(c, 3) for c in disks] + near

_seen = None
SKIP_DIRS = {'dosdevices', 'windows', 'program files', 'program files (x86)', 'programdata', 'node_modules', 'system volume information', 'appdata'}


def search_game(seconds=None):
    """{exe name: [full paths]} of the game unzipped in a usual place (no launcher, nothing registered):
    Desktop, Downloads, Documents, Games, Program Files and every fixed drive, a few folders deep, for at most `seconds`
    (15, on Linux 30). Reads folder names only."""
    global _seen
    if _seen is not None: return _seen
    import time
    want = {EXE.lower()}
    _seen = {w: [] for w in want}
    linux = wine()
    end, home, done = time.monotonic() + (seconds or (30 if linux else 15)), os.path.expanduser('~'), set()
    roots = linux_roots() if linux else []
    roots += [(os.path.join(home, n), 4) for n in ('Desktop', 'Downloads', 'Documents', 'Games')]
    if os.environ.get('OneDrive'): roots += [(os.path.join(os.environ['OneDrive'], n), 4) for n in ('Desktop', 'Documents')]
    roots += [(os.environ[k], 3) for k in ('LOCALAPPDATA', 'ProgramFiles', 'ProgramFiles(x86)') if os.environ.get(k)]
    if os.name == 'nt':
        roots += [(f'{c}:\\', 4) for c in 'CDEFGHIJKLMNOPQRSTUVWXY' + ('' if linux else 'Z') if ctypes.windll.kernel32.GetDriveTypeW(f'{c}:\\') == 3]
    for root, depth in roots:
        try:
            if not _plain_dir(Path(root)): continue
        except OSError:
            continue
        level = [root]
        for _ in range(depth + 1):
            below = []
            for d in level:
                if time.monotonic() > end:
                    partial, _seen = _seen, None  # a later game search may have a longer budget
                    return partial
                if d.lower() in done: continue
                done.add(d.lower())
                try:
                    with os.scandir(d) as it:
                        for e in it:
                            n = e.name.lower()
                            if n in want and e.is_file(follow_symlinks=False):
                                if e.path not in _seen[n]: _seen[n].append(e.path)
                            elif (n not in SKIP_DIRS and n[:1] not in '.$' and
                                  not n.startswith(('backup', 'vodka-backup', 'kingfisher-backup')) and
                                  not e.is_junction() and e.is_dir(follow_symlinks=False)):
                                below.append(e.path)
                except OSError:
                    continue
            level = below
    return _seen



def valid_root(d):
    """Recognize an external VISE installation. Recheck owned leaf files on write."""
    try:
        root = Path(d)
        if not _plain_dir(root) or tequila_native(root):
            return False
        if root.name.lower() == 'bin' and any((root.parent / name).is_file() for name in LMB_EXES):
            return False  # stale LMB VISE installation
        if not all(_plain(root / name) for name in ('vise_core.dll', 'vise-bundle.json')):
            return False
        if not _plain(root / 'plugins', directory=True):
            return False
        if not all(_plain(root / name, directory=True, optional=True) for name in ('scripts', 'mods')):
            return False
        for parent in (root, *root.parents):
            # Downloads may hold an unrelated, loose game executable.
            game_exe = (parent / EXE).is_file()
            data = (parent / 'data.rpf').is_file()
            common = (parent / 'common.rpf').is_file()
            if ((parent / 'audio.rpf').is_file() or (data and common) or
                    (game_exe and (root == parent or data or common or
                                   (parent / 'packs.rpf').is_file() or
                                   (parent / 'appdata0.rpf').is_file() or
                                   (parent / 'data/ttdb').is_dir()))):
                return False
        families = set()
        for name in RUNNERS:
            if not _plain(root / name, optional=True):
                return False
            if (root / name).is_file():
                families.add(re.split('[-.]', name)[0])
        if len(families) != 1:
            return False
        if 'tequila' in families:
            # Tequila generates its native child on the player's machine. A
            # fresh, offline install may precede this. _live verifies the image.
            return (_plain(root / 'native', directory=True, optional=True) and
                    _plain(root / 'native' / TEQUILA, optional=True))
        if 'larp' in families:
            return _plain(root / 'larp_runtime.dll')
        return True
    except (OSError, ValueError, TypeError):
        return False
