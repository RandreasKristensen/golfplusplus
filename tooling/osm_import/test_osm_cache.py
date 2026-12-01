"""The importer's cache limit: least recently used files go first, files in use stay."""

import os
import tempfile
import unittest
from pathlib import Path

import osm_cache


def make(folder: Path, name: str, size: int, mtime: float) -> Path:
    path = folder / name
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_bytes(b"x" * size)
    os.utime(path, (mtime, mtime))
    return path


class CacheTrimTests(unittest.TestCase):
    def test_removes_oldest_first_until_it_fits(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            oldest = make(root, "dhm/a.tif", 100, 1000)
            middle = make(root, "dhm/b.tif", 100, 2000)
            newest = make(root, "aerial_dk/c.png", 100, 3000)
            freed = osm_cache.trim(root, 150, in_use_since=5000)
            self.assertEqual(freed, 200)
            self.assertFalse(oldest.exists() or middle.exists())
            self.assertTrue(newest.exists())

    def test_reuse_counts_as_recent(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            reused = make(root, "a.json", 100, 1000)
            other = make(root, "b.json", 100, 2000)
            os.utime(reused, (4000, 4000))
            osm_cache.trim(root, 100, in_use_since=5000)
            self.assertTrue(reused.exists())
            self.assertFalse(other.exists())

    def test_keeps_files_used_by_this_run_and_contact_sheets(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            used = make(root, "dhm/new.tif", 100, 9000)
            sheet = make(root, "contact_sheets/x.svg", 100, 1000)
            old = make(root, "dhm/old.tif", 100, 1000)
            osm_cache.trim(root, 0, in_use_since=5000)
            self.assertTrue(used.exists() and sheet.exists())
            self.assertFalse(old.exists())

    def test_no_limit_is_not_a_limit(self):
        self.assertIsNone(osm_cache.limit_bytes(Path("missing.json")))


if __name__ == "__main__":
    unittest.main()
