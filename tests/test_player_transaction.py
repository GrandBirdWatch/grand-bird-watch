"""Player installation fault injection in private disposable directories."""
from contextlib import redirect_stdout
from hashlib import sha256
import io
import os
from pathlib import Path
import sys
import tempfile
import unittest
from unittest.mock import Mock, patch

ROOT = Path(__file__).resolve().parents[1]
sys.path[:0] = [str(ROOT / d) for d in ("tools", "installer", "setup")]
import install
import manage as k
import transaction as tx


def hash_map(contents):
    return {name: sha256(blob).hexdigest() for name, blob in contents.items()}


def ok():
    pass


class TequilaHostTests(unittest.TestCase):
    def test_known_pairs_only(self):
        original = install.NATIVE_HOST
        rc2 = {**original, **install.RC2_HOST}
        with tempfile.TemporaryDirectory() as folder:
            root = Path(folder)
            for name in original:
                tx.put(root, name, b"test host")
            observed = dict(original)
            with patch.object(k, "digest", side_effect=lambda f: observed[f.relative_to(root).as_posix()]):
                for pair in (original, rc2):
                    observed.update(pair)
                    install.verify_native_host(root, None)
                    install.verify_native_host(root, True)
                for key in install.RC2_HOST:
                    observed.update(rc2)
                    observed[key] = original[key]
                    with self.assertRaisesRegex(ValueError, "Incompatible Tequila"):
                        install.verify_native_host(root, None)
                observed.update(rc2)
                observed["vise_core.dll"] = "0" * 64
                with self.assertRaisesRegex(ValueError, "vise_core"):
                    install.verify_native_host(root, None)


class NativeV20Transaction(unittest.TestCase):
    """Exercise the same-name script migration without a packaged release or launcher."""

    def setUp(self):
        self.enterContext(redirect_stdout(io.StringIO()))
        self.base = Path(self.enterContext(tempfile.TemporaryDirectory())).resolve()
        self.package = self.base / "package"
        self.package.mkdir()
        self.root = self.base / "runner"
        self.root.mkdir()
        self.receipt = install.NATIVE_RECEIPT
        self.old = {k.PLUGIN: b"controller", "plugins/KingfisherMenu20.asi": b"menu",
                    install.PHONE: b"v20 with highlight"}
        self.payload = {install.PHONE: b"v20 without highlight"}
        self.before = hash_map(self.old)
        self.after = hash_map(self.old | self.payload)
        self.enterContext(patch.object(install, "PREVIOUS_V20_PHONE", self.before[install.PHONE]))
        self.enterContext(patch.object(install, "LEGACY_PLUGINS", {k.PLUGIN: self.before[k.PLUGIN]}))
        self.catalog = {"archive": sha256(k.encode(self.after)).hexdigest()}
        journals = {
            f"scripts/.data/{Path(install.OLD_PHONE).stem}.json": b'{"gbw_calls_v1":["28,10,12,14\\n"]}',
            f"scripts/.data/{Path(install.PHONE).stem}.json": b'{ "gbw_calls_v1": ["64,3.00,2,1\\n","61,0,2,9\\n"] }\n',
        }
        for name, data in (self.old | journals).items():
            tx.put(self.root, name, data)
        self.record = self.make_receipt(install.PREVIOUS_V20)
        tx.put(self.root, self.receipt, self.record)
        self.names = [*self.old, *journals, self.receipt]
        self.original = self.snapshot()

    def make_receipt(self, archive):
        ids = {n: install.stamp(self.root / n) for n in self.old}
        return k.encode({"root": str(self.root), "ids": ids, "archive": archive})

    def snapshot(self):
        return {n: (install.stamp(self.root / n), (self.root / n).read_bytes()) for n in self.names}

    def installed(self):
        return install.installed(self.root, self.receipt, self.catalog, self.after)

    def assert_restored(self):
        for name, state in self.snapshot().items():
            self.assertEqual(state, self.original[name], name)
        self.assertEqual(self.installed(), (self.before, self.record))

    def upgrade(self, postcheck=ok, live=None):
        old, raw = self.installed()
        self.assertEqual((old, raw), (self.before, self.record))
        self.assertIsNone(install.seed_calls(self.root, old))
        archive = self.catalog["archive"]

        def verify():
            self.assertEqual(self.installed(), (self.after, self.make_receipt(archive)))
            current = self.snapshot()
            self.assertEqual({n for n in self.names if current[n] != self.original[n]},
                             {self.receipt, install.PHONE})
            postcheck()

        tx.apply(self.root, old, self.after, self.payload, self.receipt, raw,
                 lambda: self.make_receipt(archive), verify, ok, live=live, package=self.package)

    def test_v20_same_name_upgrade_only_replaces_phone_and_receipt(self):
        self.upgrade()
        backup, = (self.package / "Backups").glob("Kingfisher-backup-*")
        self.assertFalse(any(self.root.glob("Kingfisher-backup-*")))
        tx.verify(backup, hash_map({**self.old, self.receipt: self.record}))
        self.assertFalse((backup / "scripts/.data").exists())
        self.assertFalse((self.root / ".gbw-transaction").exists())

    def test_v20_live_upgrade_does_not_reseed_a_cleared_journal_from_v19(self):
        current = f"scripts/.data/{Path(install.PHONE).stem}.json"
        (self.root / current).unlink()
        self.names.remove(current)
        self.original = self.snapshot()
        watcher = Mock()
        self.upgrade(live=watcher)
        watcher.verify.assert_called_once_with(self.after)
        self.assertFalse((self.root / current).exists())
        self.assertFalse((self.root / ".gbw-transaction").exists())

    def test_v20_failure_after_receipt_restores_native_identity(self):
        with self.assertRaisesRegex(OSError, "postcheck"):
            self.upgrade(postcheck=Mock(side_effect=OSError("postcheck")))
        self.assert_restored()
        self.assertFalse((self.root / ".gbw-transaction").exists())

    def test_v20_live_failure_after_receipt_restores_both_file_ids(self):
        watcher = Mock()
        with self.assertRaisesRegex((OSError, ValueError), "postcheck"):
            self.upgrade(postcheck=Mock(side_effect=OSError("postcheck")), live=watcher)
        watcher.verify.assert_called_once_with(self.after)
        self.assert_restored()

    def test_v20_live_timeout_restores_the_original_script_id_and_journals(self):
        watcher = Mock()

        def timeout(records):
            self.assertEqual(records, self.after)
            self.assertEqual((self.root / install.PHONE).read_bytes(), self.payload[install.PHONE])
            raise ValueError("phone timeout")

        watcher.verify.side_effect = timeout
        with self.assertRaisesRegex(ValueError, "phone timeout"):
            self.upgrade(live=watcher)
        watcher.verify.assert_called_once_with(self.after)
        self.assert_restored()

    def test_v20_requires_both_the_recorded_file_id_and_old_script_digest(self):
        script = self.root / install.PHONE
        script.rename(self.root / "original")
        script.write_bytes(self.old[install.PHONE])
        with self.assertRaisesRegex(ValueError, "Changed native file"):
            self.installed()
        script.write_bytes(b"player edit")
        (self.root / self.receipt).write_bytes(self.make_receipt(install.PREVIOUS_V20))
        with self.assertRaisesRegex(ValueError, "changed file"):
            self.installed()
        self.assertEqual(script.read_bytes(), b"player edit")


class PlayerTransaction(unittest.TestCase):
    def setUp(self):
        self.enterContext(redirect_stdout(io.StringIO()))
        self.base = Path(self.enterContext(tempfile.TemporaryDirectory())).resolve()
        self.root = self.base / "runner"
        self.root.mkdir()
        self.package = self.base / "package"
        self.package.mkdir()
        self.lock = self.root / ".gbw-transaction"
        self.old = {k.PLUGIN: b"previous", "mods/asset": b"keep", "scripts/obsolete.luau": b"previous"}
        self.files = {k.PLUGIN: b"next", "mods/asset": b"keep", "scripts/app.luau": b"new"}
        self.record = k.encode(hash_map(self.old))
        self.parent = {"scripts/.data/journal.json": b"player save", "plugins/Other.asi": b"other"}
        self.initial = {**self.old, **self.parent, k.RECEIPT: self.record}
        for name, blob in self.initial.items():
            tx.put(self.root, name, blob)
        self.original = self.snapshot()

    def snapshot(self):
        return {name: (install.stamp(self.root / name), (self.root / name).read_bytes()) for name in self.initial}

    def apply(self, guard=ok, check=ok, live=None, seed=None):
        return tx.apply(self.root, hash_map(self.old), hash_map(self.files), self.files.copy(), k.RECEIPT,
                        self.record, lambda: k.encode(hash_map(self.files)), check, guard, live=live, seed=seed,
                        package=self.package)

    def assert_restored(self):
        self.assertEqual(self.snapshot(), self.original)
        self.assertFalse(self.lock.exists())
        self.assertFalse((self.root / "scripts/app.luau").exists())

    def test_cross_volume_backup_never_used_for_rename(self):
        # Simulate a different package volume for both the live switch and rollback.
        self.files = {**self.old, k.PLUGIN: b"next"}
        original_rename, original_replace = os.rename, os.replace

        def within_runner(operation):
            def move(source, target):
                for path in (source, target):
                    self.assertTrue(Path(path).is_relative_to(self.root), f"Cross-volume rename: {path}")
                return operation(source, target)
            return move

        watcher = Mock()
        watcher.verify.side_effect = ValueError("timeout")
        with (patch.object(os, "rename", side_effect=within_runner(original_rename)),
              patch.object(os, "replace", side_effect=within_runner(original_replace)) as replace,
              self.assertRaisesRegex(ValueError, "timeout.*Disk rollback verified")):
            self.apply(live=watcher)
        self.assertGreaterEqual(replace.call_count, 2)
        backup, = (self.package / "Backups").iterdir()
        tx.verify(backup, hash_map({**self.old, k.RECEIPT: self.record}))
        tx.verify(self.root, hash_map(self.initial))

    def test_redirected_backup_folder_blocks_upgrade(self):
        outside = self.base / "outside"
        outside.mkdir()
        link = self.package / "Backups"
        if os.name == "nt":
            import _winapi
            _winapi.CreateJunction(str(outside), str(link))
        else:
            link.symlink_to(outside, target_is_directory=True)
        try:
            with self.assertRaises((OSError, ValueError)):
                self.apply()
            self.assert_restored()
            self.assertFalse(any(outside.iterdir()))
        finally:
            link.rmdir() if os.name == "nt" else link.unlink()

    def test_before_switch_session_changed(self):
        count = 0
        def guard():
            nonlocal count
            count += 1
            if count >= 2:
                raise ValueError("runner changed")
        with self.assertRaisesRegex(ValueError, "runner changed"):
            self.apply(guard=guard)
        self.assert_restored()

    def test_failure_during_commit_restores_ids_and_retains_backup(self):
        rename = Path.rename
        def interrupted(src, dest):
            if src == self.lock / k.PLUGIN:
                raise OSError("disk full")
            return rename(src, dest)
        with patch.object(Path, "rename", interrupted), self.assertRaisesRegex(OSError, "disk full"):
            self.apply(seed=("scripts/.data/migration.json", b"saved calls"))
        self.assert_restored()
        self.assertFalse((self.root / "scripts/.data/migration.json").exists())
        backup, = (self.package / "Backups").glob("Kingfisher-backup-*")
        self.assertFalse(any(self.root.glob("Kingfisher-backup-*")))
        tx.verify(backup, hash_map({**self.old, k.RECEIPT: self.record}))

    def test_postcheck_failure_and_interruption_roll_back(self):
        with self.assertRaises(KeyboardInterrupt):
            self.apply(check=Mock(side_effect=KeyboardInterrupt))
        self.assert_restored()

    def test_changed_destination_prevents_commit(self):
        (self.root / k.PLUGIN).write_bytes(b"mine")
        original = self.snapshot()
        with self.assertRaisesRegex(ValueError, "changed file"):
            self.apply()
        self.assertEqual(original, self.snapshot())
        self.assertFalse(self.lock.exists())

    def test_new_session_during_commit_cannot_receive_old_files(self):
        def guard():
            if (self.root / "scripts/app.luau").exists():
                raise ValueError("game started")
        with self.assertRaisesRegex(ValueError, "game started.*Recovery incomplete"):
            self.apply(guard=guard)
        self.assertEqual(self.snapshot(), self.original)
        self.assertTrue(self.lock.is_dir())
        self.assertEqual((self.root / "scripts/app.luau").read_bytes(), b"new")
        with self.assertRaisesRegex(ValueError, "interrupted operation"):
            self.apply()

    def test_hot_timeout_checks_rollback_but_does_not_claim_live_ownership(self):
        self.files = {**self.old, k.PLUGIN: b"update"}
        watcher = Mock()
        watcher.verify.side_effect = ValueError("timeout")
        with self.assertRaisesRegex(ValueError, "timeout.*Disk rollback verified.*Live ownership"):
            self.apply(live=watcher)
        tx.verify(self.root, hash_map(self.initial))
        self.assertTrue(self.lock.is_dir())
        watcher.verify.assert_called_once_with(hash_map(self.files))

    def test_changed_stage_preserved_before_commit(self):
        put = tx.put
        def corrupt(folder, name, blob):
            p = put(folder, name, blob)
            if name == k.PLUGIN:
                p.write_bytes(b"changed")
            return p
        with patch.object(tx, "put", corrupt), self.assertRaisesRegex(ValueError, "Staging files changed"):
            self.apply()
        self.assertEqual(self.snapshot(), self.original)
        self.assertEqual((self.lock / k.PLUGIN).read_bytes(), b"changed")

    def test_cleanup_never_deletes_foreign_files(self):
        def write_foreign():
            (self.lock / "keep").write_bytes(b"unrelated")
        with self.assertRaisesRegex(ValueError, "left behind"):
            self.apply(check=write_foreign)
        self.assertEqual((self.lock / "keep").read_bytes(), b"unrelated")
        tx.verify(self.root, hash_map(self.files))

    def test_no_traversal_alias_or_hard_link(self):
        for name in ("../keep", "plugins/../plugins/x", "/outside", "logs:x", "a./x", "x "):
            with self.subTest(name=name), self.assertRaises(ValueError):
                tx.safe(self.root, name)
        os.link(self.root / k.PLUGIN, self.base / "hard-link")
        with self.assertRaisesRegex(ValueError, "Linked"):
            self.apply()
        self.assert_restored()
        if os.name == "nt":
            import _winapi
            alias = self.base / "alias"
            _winapi.CreateJunction(str(self.root), str(alias))
            try:
                with self.assertRaisesRegex(ValueError, "Linked"):
                    tx.safe(alias, "scripts/new.json")
            finally:
                alias.rmdir()

    def test_unowned_pool_record_survives_non_vodka_uninstall(self):
        record = tx.put(self.root, k.LINK_RECORD, b"belongs to someone else")
        tx.apply(self.root, hash_map(self.old), None, {}, k.RECEIPT, self.record, None, ok, ok)
        self.assertEqual(record.read_bytes(), b"belongs to someone else")
        self.assertFalse(self.lock.exists())
        tx.verify(self.root, hash_map(self.parent))

    def test_changed_pool_receipt_does_not_remove_junction(self):
        if os.name != "nt":
            return
        game = self.base / "stock"
        original = tx.put(game, k.STORE, b"read only")
        folder = game / "data/ttdb"
        k.link_pool(self.root, folder)
        link = self.root / "data/ttdb"
        try:
            self.assertEqual(tx.owned_pool(self.root), folder)
            record = self.root / k.LINK_RECORD
            record.write_bytes(record.read_bytes() + b" ")
            with self.assertRaisesRegex(ValueError, "receipt changed"):
                tx.remove_pool(self.root, folder)
            self.assertTrue(os.path.isjunction(link))
            self.assertEqual(original.read_bytes(), b"read only")
        finally:
            if os.path.isjunction(link):
                link.rmdir()


if __name__ == "__main__":
    unittest.main()
