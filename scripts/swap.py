#!/usr/bin/env python3
"""Exchange a finished staging tree with the installed files, or change nothing.

usage: swap.py STAGED PREFIX VERSION_DIRECTORY... -- PATH...
Every path is relative to both trees. Replaced entries end up in STAGED. Files that the
old manifest does not list stay in the version directories. Exit 1 means that PREFIX is
as it was before. After exit 2, STAGED still holds a part of the old installation.
"""
import ctypes
import errno
import os
from pathlib import Path
import shutil
import signal
import sys

RENAMEAT2, AT_FDCWD, RENAME_EXCHANGE = 316, -100, 2


def exchange(a, b):
    libc = ctypes.CDLL(None, use_errno=True)
    if libc.syscall(RENAMEAT2, AT_FDCWD, os.fsencode(a), AT_FDCWD, os.fsencode(b), RENAME_EXCHANGE) == 0:
        return
    error = ctypes.get_errno()
    if error not in (errno.EINVAL, errno.ENOSYS):
        raise OSError(error, os.strerror(error), str(b))
    # Not every filesystem can exchange names. Here only SIGKILL could stop in between.
    spare = Path(str(a)+".old")
    os.rename(b, spare)
    try:
        os.rename(a, b)
    except OSError:
        os.rename(spare, b)
        raise
    os.rename(spare, a)


def listed(manifest):
    if not manifest.is_file():
        return set()
    return {line[2:].split(" -> ")[0] for line in manifest.read_text().splitlines()}


def keep(staged, prefix, directory, tracked):
    """Link unrelated files and empty directories into the new tree."""
    def folder(rel):
        if not os.path.lexists(staged/rel):
            folder(rel.parent)
            os.mkdir(staged/rel)
            shutil.copystat(prefix/rel, staged/rel)

    for top, names, files in os.walk(prefix/directory):
        rel = Path(top).relative_to(prefix)
        links = [name for name in names if os.path.islink(os.path.join(top, name))]
        for name in files+links:
            path = rel/name
            if str(path) in tracked or os.path.lexists(staged/path):
                continue
            folder(rel)
            try:
                os.link(prefix/path, staged/path, follow_symlinks=False)
            except OSError:
                shutil.copy2(prefix/path, staged/path, follow_symlinks=False)
        if not files and not names:
            folder(rel)


def main(staged, prefix, *rest):
    staged, prefix = Path(staged), Path(prefix)
    directories = rest[:rest.index("--")]
    done = []
    try:
        tracked = set().union(*(listed(prefix/d/"MANIFEST.files") for d in directories))
        for directory in directories:
            keep(staged, prefix, directory, tracked)
        for number in (signal.SIGINT, signal.SIGTERM, signal.SIGHUP):
            signal.signal(number, signal.SIG_IGN)
        for path in (*directories, *rest[len(directories)+1:]):
            new, old = staged/path, prefix/path
            if path not in directories and old.is_dir() and not old.is_symlink():
                raise IsADirectoryError(errno.EISDIR, os.strerror(errno.EISDIR), str(old))
            old.parent.mkdir(parents=True, exist_ok=True)
            present = os.path.lexists(old)
            exchange(new, old) if present else os.rename(new, old)
            done.append((new, old, present))
    except OSError as problem:
        try:
            for new, old, present in reversed(done):
                exchange(new, old) if present else os.rename(old, new)
        except OSError as worse:
            print(f"npklibc: cannot restore {prefix}: {worse}", file=sys.stderr)
            return 2
        print(f"npklibc: cannot install: {problem}", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main(*sys.argv[1:]))
