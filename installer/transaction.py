"""Commit on the runner volume and save verified upgrades with the extracted package."""
import json
import os
from pathlib import Path
import stat
from uuid import uuid4

import launcher

import manage as k


def plain_dirs(folder):
    k.require(folder.is_absolute() and '..' not in folder.parts, f"Invalid folder: {folder}")
    for part in (*reversed(folder.parents), folder):
        try:
            info = part.lstat()
        except FileNotFoundError:
            return
        k.require(stat.S_ISDIR(info.st_mode) and
                  not getattr(info, 'st_file_attributes', 0) & stat.FILE_ATTRIBUTE_REPARSE_POINT,
                  f"Linked or unexpected folder preserved: {part}")


def safe(root, name):
    """Only the paths VISE loads need the engine's 250-byte limit."""
    rel = Path(name)
    k.require(rel.parts and not rel.anchor and rel.as_posix() == name and not rel.is_reserved()
              and all(part != '..' and part == part.rstrip('. ') and ':' not in part for part in rel.parts),
              f"Invalid target name: {name}")
    path = root / rel
    plain_dirs(path.parent)
    try:
        info = path.lstat()
    except FileNotFoundError:
        return path
    k.require(stat.S_ISREG(info.st_mode) and info.st_nlink == 1 and
              not getattr(info, 'st_file_attributes', 0) & stat.FILE_ATTRIBUTE_REPARSE_POINT,
              f"Linked or unexpected file preserved: {path}")
    return path


def owned_pool(root):
    """Inspect only VODKA's own junction receipt. Never follow it for writes."""
    plain_dirs(root / 'data')
    record = safe(root, k.LINK_RECORD)
    if not record.exists():
        return None
    raw = record.read_bytes()
    entries = json.loads(raw)
    k.require(isinstance(entries, dict) and isinstance(entries.get("target"), str),
              "Invalid GBW texture junction receipt. Files preserved.")
    target = Path(entries["target"])
    path = root / "data/ttdb"
    k.require(raw == k.encode({"target": str(target)}) and target.is_absolute()
              and target.parts[-2:] == ('data', 'ttdb') and os.path.isjunction(path)
              and path.resolve(strict=True) == target and (target.parent.parent / k.STORE).is_file(),
              "GBW texture junction or receipt changed. Files preserved.")
    return target


def remove_pool(root, expected):
    k.require(owned_pool(root) == expected, "Texture junction changed. Setup stopped.")
    k.unlink_pool(root)
    k.require(not os.path.lexists(root / 'data/ttdb') and not os.path.lexists(root / k.LINK_RECORD),
              "Could not verify texture junction removal.")


def verify(root, records):
    for name, expected in records.items():
        p = safe(root, name)
        k.require(p.is_file() and k.digest(p) == expected,
                  f"Missing or changed file preserved: {name}. Check the installation and any personal edits.")


def put(root, name, data):
    path = safe(root, name)
    path.parent.mkdir(parents=True, exist_ok=True)
    with path.open("xb") as f:
        f.write(data)
    return path


def clean_stage(stage, pending):
    """Leave unknown, replaced or modified files alone, even inside our lock."""
    folders = {stage}
    for name, digest in pending.items():
        file = safe(stage, name)
        if file.exists() and digest is not None:
            verify(stage, {name: digest})
            file.unlink()
        folders.update(p for p in file.parents if p.is_relative_to(stage))
    for folder in sorted(folders, key=lambda p: -len(p.parts)):
        plain_dirs(folder)
        if folder.exists():
            folder.rmdir()  # Empty folders only. Never recurse through unowned items.


def apply(root, old, new, data, receipt, receipt_bytes, make_receipt, check,
          guard, live=None, pool=None, seed=None, unlink=None, *, package=None):
    """Prepare and verify everything before enabling any new code.

    The temporary directory doubles as a lock. Unrecoverable interruption
    keeps the evidence and blocks another writer instead of guessing ownership.
    """
    original, target = dict(old or {}), dict(new or {})
    if receipt_bytes is not None:
        original[receipt] = k.sha256(receipt_bytes).hexdigest()
    changes = [n for n in target if original.get(n) != target[n]]
    changes.sort(key=lambda n: (n.endswith(('.luau', '.asi')), n == k.PLUGIN))
    if seed:
        name, content = seed
        changes.insert(0, name)
        data[name] = content
        target[name] = k.sha256(content).hexdigest()
    retired = sorted(set(old or ()) - set(target))
    stage = root / ".gbw-transaction"
    pending = {}
    for name in changes:
        k.checked(root, name)
    guard()
    plain_dirs(root)
    try:
        stage.mkdir()
    except FileExistsError:
        raise ValueError("Another setup or an interrupted operation exists. Preserve .gbw-transaction and the backup for recovery.")
    backup = None
    done, moved, created, replaced = {}, [], [], {}
    linked = preserve = False
    try:
        for name in changes:
            put(stage, name, data[name])
            pending[name] = target[name]
        verify(stage, {name: target[name] for name in changes})
        verify(root, original)
        # Copies may cross volumes. Only the rename stage and the original
        # NTFS identities needed for rollback belong on the runner volume.
        if original and new:
            k.require(package and not (package.is_relative_to(root) or root.is_relative_to(package)),
                      "Extract the player ZIP outside the selected launcher.")
            parent = launcher.local_directory(package, "Backups")
            plain_dirs(parent)
            backup = parent / ("Kingfisher-backup-" + uuid4().hex)
            backup.mkdir()
            for name in original:
                put(backup, name, safe(root, name).read_bytes())
            verify(backup, original)
            print("Verified backup:", backup)
        guard()
        if pool:
            plain_dirs(root / 'data')
            k.link_pool(root, pool)
            linked = True
            k.require(owned_pool(root) == pool, "GBW texture junction could not be verified.")
        for name in [*changes, *retired, receipt]:
            if name == receipt and new:
                verify(root, new)
                if live:
                    live.verify(new)
                content = make_receipt()
                put(stage, name, content)
                target[name] = k.sha256(content).hexdigest()
                pending[name] = target[name]
            guard()
            dest = safe(root, name)
            if name in original:
                verify(root, {name: original[name]})
            else:
                k.require(not os.path.lexists(dest), f"New conflict preserved: {name}")
            if name in target:
                verify(stage, {name: target[name]})
                for d in reversed(dest.parents):
                    if d.is_relative_to(root) and not d.exists():
                        d.mkdir()
                        created.append(d)
            if name in original and (name not in target or not live):
                # Preserve NTFS identities for the native port's original receipt.
                held = safe(stage, "previous/" + name)
                held.parent.mkdir(parents=True, exist_ok=True)
                dest.rename(held)
                pending["previous/" + name] = original[name]
                moved.append(name)
            if name in target:
                if live and name in original and receipt == ".gbw-native-081.json":
                    # Keep the old NTFS file itself, since a copy would invalidate the receipt.
                    import ctypes
                    held = safe(stage, "previous/" + name)
                    held.parent.mkdir(parents=True, exist_ok=True)
                    dll = ctypes.WinDLL("kernel32", use_last_error=True)
                    if not dll.ReplaceFileW(str(dest), str(stage / name), str(held), 0, None, None):
                        raise ctypes.WinError(ctypes.get_last_error())
                    replaced[name] = held
                    pending["previous/" + name] = original[name]
                elif live and name in original:
                    k.replace_staged(stage / name, dest, name)
                else:
                    # Windows rename is exclusive. Never overwrite a newly arrived file.
                    (stage / name).rename(dest)
                done[name] = target[name]
                pending[name] = None
        guard()
        check()
        if unlink:
            guard()
            remove_pool(root, unlink)
    except BaseException as failure:
        try:
            if done or moved or linked:
                guard()
                for name in reversed(done):
                    guard()
                    verify(root, {name: done[name]})
                    dest = safe(root, name)
                    if name in replaced:
                        verify(stage, {"previous/" + name: original[name]})
                        k.replace_staged(replaced[name], dest, name)
                        pending["previous/" + name] = None
                    elif name in original and name not in moved:
                        verify(backup, {name: original[name]})
                        restore = put(stage, "restore/" + name, (backup / name).read_bytes())
                        pending["restore/" + name] = original[name]
                        k.replace_staged(restore, dest, name)
                        pending["restore/" + name] = None
                    else:
                        dest.unlink()
                for name in reversed(moved):
                    guard()
                    verify(stage / "previous", {name: original[name]})
                    (stage / "previous" / name).rename(safe(root, name))
                    pending["previous/" + name] = None
                if linked:
                    guard()
                    remove_pool(root, pool)
                verify(root, original)
                for name in set(done) - set(original):
                    k.require(not os.path.lexists(root / name), f"Unexpected file after rollback: {name}")
                for folder in reversed(created):
                    plain_dirs(folder)
                    if not any(folder.iterdir()):
                        folder.rmdir()
                if live and done:
                    raise ValueError("Disk rollback verified. Live ownership needs confirmation.")
        except BaseException as recovery:
            preserve = True
            raise ValueError(f"{failure} Recovery incomplete: {recovery} Keep {stage} and {backup or 'the original receipt'}.") from failure
        raise
    finally:
        if not preserve:
            try:
                clean_stage(stage, pending)
            except (OSError, ValueError) as error:
                raise ValueError(f"Staging files changed or were left behind. Preserve {stage} for inspection. {error}") from error
