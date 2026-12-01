"""
osm_cache.py - Keeps the importer's download cache (.osm_cache) under a size
limit.

A cached file's recency is its modification time: every write sets it and
every reuse calls touch(). trim() runs after an import and deletes the least
recently used files until the cache fits `cache.max_gb` in osm_golf_config.json.
Files used since the process started are never deleted, and contact_sheets/
(the importer's own output, not a download) is left alone.
"""

import json
import os
import sys
import time
from pathlib import Path

KEEP_FOLDERS = ("contact_sheets",)
_STARTED = time.time()


def touch(path: Path) -> None:
    """Counts a reuse of `path` as the most recent use."""
    try:
        os.utime(path)
    except OSError:
        pass


def limit_bytes(config_path: Path) -> int | None:
    """The size limit in the generator config, or None when it sets none."""
    try:
        gigabytes = json.loads(Path(config_path).read_text(encoding="utf-8"))["cache"]["max_gb"]
    except (OSError, ValueError, KeyError, TypeError):
        return None
    return int(gigabytes * 1024 ** 3)


def trim(cache_dir: Path, limit: int, in_use_since: float | None = None) -> int:
    """Deletes least recently used files until `cache_dir` holds at most
    `limit` bytes; returns the bytes freed. Files modified at or after
    `in_use_since` (default: this process's start) are kept."""
    since = _STARTED if in_use_since is None else in_use_since
    files = []
    total = 0
    for path in Path(cache_dir).rglob("*"):
        if not path.is_file() or KEEP_FOLDERS and path.relative_to(cache_dir).parts[0] in KEEP_FOLDERS:
            continue
        stat = path.stat()
        total += stat.st_size
        if stat.st_mtime < since:
            files.append((stat.st_mtime, stat.st_size, path))
    freed = 0
    for _, size, path in sorted(files):
        if total - freed <= limit:
            break
        try:
            path.unlink()
        except OSError:
            continue
        freed += size
    if freed:
        print(f"  Cache over {limit / 1024 ** 3:g} GB: removed {freed / 1024 ** 2:.0f} MB of the "
              f"least recently used files from {cache_dir}", file=sys.stderr)
    return freed
