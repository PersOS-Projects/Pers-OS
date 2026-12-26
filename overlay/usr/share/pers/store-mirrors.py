#!/usr/bin/python3
"""Privileged editor for the standard Arch mirror list."""
import fcntl
import os
from pathlib import Path
import re
import stat
import sys
import tempfile
from urllib.parse import urlsplit

MAX_SIZE = 96 * 1024
DIRECTORY = Path("/etc/pacman.d")
PACMAN_LOCK = Path("/var/lib/pacman/db.lck")


def validate(data):
    if not data or len(data) > MAX_SIZE:
        raise ValueError("Mirror list must be nonempty and at most 96 KiB.")
    text = data.decode("utf-8")
    if any(ord(c) < 32 and c not in "\t\r\n" for c in text) or "\x7f" in text:
        raise ValueError("Invalid control character in mirror list.")
    count = 0
    for number, line in enumerate(text.splitlines(), 1):
        line = line.strip()
        if not line or line.startswith("#"):
            continue
        match = re.fullmatch(r"Server\s*=\s*(https?://[^\s#]+)", line)
        if not match:
            raise ValueError(f"Line {number}: use Server = https://host/path/$repo/os/$arch.")
        url = match.group(1)
        parts = urlsplit(url)
        if (not parts.hostname or parts.username is not None or parts.password is not None
                or parts.query or parts.fragment or "\\" in url
                or not parts.path.endswith("/$repo/os/$arch")):
            raise ValueError(f"Line {number}: invalid mirror URL or missing /$repo/os/$arch.")
        _ = parts.port
        count += 1
    if not count:
        raise ValueError("Enable at least one mirror (remove its leading #).")
    return (text.rstrip("\r\n") + "\n").encode("utf-8")


def read_regular(path):
    with os.fdopen(os.open(path, os.O_RDONLY | os.O_NOFOLLOW | os.O_NONBLOCK), "rb") as stream:
        if not stat.S_ISREG(os.fstat(stream.fileno()).st_mode):
            raise ValueError(f"{path.name} must be a regular file.")
        data = stream.read(MAX_SIZE + 1)
        if len(data) > MAX_SIZE:
            raise ValueError(f"{path.name} exceeds the 96 KiB limit.")
        return data


def write_atomic(path, data):
    fd, name = tempfile.mkstemp(prefix=".pers-store-", dir=path.parent)
    try:
        with os.fdopen(fd, "wb") as stream:
            os.fchmod(stream.fileno(), 0o644)
            stream.write(data)
            stream.flush()
            os.fsync(stream.fileno())
        os.replace(name, path)
    finally:
        if os.path.exists(name):
            os.unlink(name)


def change(directory, lock, operation, data=None):
    if operation == "mirrors-save":
        new = validate(data)
    elif operation != "mirrors-restore":
        raise ValueError("Unknown mirror operation.")
    current = directory / "mirrorlist"
    backup = directory / "mirrorlist.pers-store-backup"
    fd = os.open(directory / ".pers-store-mirror.lock",
                 os.O_RDWR | os.O_CREAT | os.O_NOFOLLOW | os.O_NONBLOCK, 0o600)
    with os.fdopen(fd, "rb") as guard:
        if not stat.S_ISREG(os.fstat(guard.fileno()).st_mode):
            raise ValueError("Invalid mirror editor lock.")
        fcntl.flock(guard, fcntl.LOCK_EX | fcntl.LOCK_NB)
        if lock.exists():
            raise ValueError("A package transaction is running. Try again when it finishes.")
        old = read_regular(current)
        if operation == "mirrors-restore":
            new = read_regular(backup)
        if new == old:
            return False
        write_atomic(backup, old)
        write_atomic(current, new)
        return True


def main():
    if os.geteuid() != 0:
        raise ValueError("Administrator authentication is required.")
    args = sys.argv[1:]
    if len(args) == 2 and args[0] == "mirrors-save":
        changed = change(DIRECTORY, PACMAN_LOCK, args[0], args[1].encode("utf-8"))
    elif args == ["mirrors-restore"]:
        changed = change(DIRECTORY, PACMAN_LOCK, args[0])
    else:
        raise ValueError("Invalid mirror operation.")
    print("Mirror list updated. Previous list backed up." if changed else "Mirror list unchanged.")


if __name__ == "__main__":
    try:
        main()
    except (OSError, ValueError) as error:
        print(f"Mirror settings: {error}", file=sys.stderr)
        sys.exit(1)
