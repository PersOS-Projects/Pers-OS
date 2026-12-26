#!/usr/bin/env bash
# Test the privileged helper's argument handling using a harmless recorder.
set -euo pipefail
root=$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
helper="$root/overlay/usr/local/bin/pers-store-transaction"
# Never invoke a real pacman transaction during testing.
cat >"$tmp/recorder" <<'STUB'
#!/usr/bin/bash
printf '%s\n' "$@"
STUB
chmod 700 "$tmp/recorder"
sed -e 's/^\[\[ \$EUID -eq 0 \]\].*$/true/' \
    -e "s|exec /usr/bin/pacman |exec \"$tmp/recorder\" |" \
    -e "s|exec /usr/bin/python3 -I /usr/share/pers/store-mirrors.py |exec \"$tmp/recorder\" |" \
    -e "s|exec /usr/bin/python3 -I /usr/share/pers/store-nvidia.py |exec \"$tmp/recorder\" |" "$helper" > "$tmp/helper"
# Require all privileged execs to have been redirected before running the copy.
if grep -Eq '/usr/bin/(pacman|python3)' "$tmp/helper"; then
    echo 'Transaction test failed to replace the real package manager.' >&2
    exit 1
fi
check() {
    local expected=$1
    shift
    [[ $(bash "$tmp/helper" "$@") == "$expected" ]]
}
check $'-Syu\n--needed\n--color\nnever\n--noprogressbar\n--\nextra/libreoffice-fresh' install extra/libreoffice-fresh
check $'-Sw\n--color\nnever\n--noprogressbar\n--\nextra/pkg+test' download extra/pkg+test
check $'-R\n--color\nnever\n--noprogressbar\n--\npkg@name' remove pkg@name
check $'-Syu\n--color\nnever\n--noprogressbar' update
check $'mirrors-save\nServer = https://example.invalid/$repo/os/$arch' mirrors-save 'Server = https://example.invalid/$repo/os/$arch'
check 'mirrors-restore' mirrors-restore
check '--install' nvidia-install
reject() {
    if bash "$tmp/helper" "$@" >/dev/null 2>&1; then
        echo "Unexpected acceptance: $*" >&2
        exit 1
    fi
}
reject install --noconfirm
reject install extra/-Syu
reject install extra/pkg --overwrite
reject install https://example.invalid/package.pkg.tar.zst
reject install 'extra/pkg;touch /tmp/test'
reject remove --nodeps
reject remove extra/pkg
reject update --dbpath /tmp
reject mirrors-save
reject mirrors-save one two
reject mirrors-restore unexpected
reject nvidia-install extra/untrusted
reject unknown
reject
echo 'Store transaction arguments passed.'

# Exercise the editor against a temporary mirror list. No system files are used.
python3 - "$root/overlay/usr/share/pers/store-mirrors.py" "$tmp" <<'PYTEST'
import pathlib
import runpy
import sys
module = runpy.run_path(sys.argv[1])
change = module["change"]
directory = pathlib.Path(sys.argv[2])
lock = directory / "pacman.lock"
current = directory / "mirrorlist"
backup = directory / "mirrorlist.pers-store-backup"
old = b"Server = https://old.invalid/$repo/os/$arch\n"
new = b"# test\nServer = https://geo.mirror.pkgbuild.com/$repo/os/$arch\n"
current.write_bytes(old)
assert change(directory, lock, "mirrors-save", new)
assert current.read_bytes() == new and backup.read_bytes() == old
assert change(directory, lock, "mirrors-restore")
assert current.read_bytes() == old and backup.read_bytes() == new
assert not change(directory, lock, "mirrors-save", old)
for bad in (b"", b"# disabled", b"SigLevel = Never\n" + new,
            b"Include = /tmp/bad\n" + new, b"Server = file:///tmp/$repo/os/$arch",
            b"Server = https://name:password@host/$repo/os/$arch",
            b"Server = https://host/no-placeholders", b"x" * (96 * 1024 + 1)):
    try:
        change(directory, lock, "mirrors-save", bad)
    except ValueError:
        pass
    else:
        raise AssertionError("Invalid mirror list accepted")
    assert current.read_bytes() == old and backup.read_bytes() == new
lock.touch()
try:
    change(directory, lock, "mirrors-save", new)
except ValueError:
    pass
else:
    raise AssertionError("Changed a mirror during a package transaction")
lock.unlink()
current.unlink()
current.symlink_to(backup)
try:
    change(directory, lock, "mirrors-save", new)
except OSError:
    pass
else:
    raise AssertionError("Followed a symlink")
assert backup.read_bytes() == new
print("Mirror validation, backup, restore, locking and symlink tests passed.")
PYTEST

# NVIDIA selection tests with synthetic PCI directories and a fixed kernel inventory.
python3 - "$root/overlay/usr/share/pers/store-nvidia.py" "$root/overlay/usr/share/pers/nvidia-pci.tsv" "$tmp" <<'PYTEST'
import pathlib
import runpy
import sys
module = runpy.run_path(sys.argv[1])
table = module["support_table"](pathlib.Path(sys.argv[2]))
detect, targets = module["detect"], module["targets"]
pci = pathlib.Path(sys.argv[3]) / "pci"
pci.mkdir()

def gpu(address, device, vendor="10de", cls="030000", subsystem_vendor="0000", subsystem_device="0000"):
    path = pci / address
    path.mkdir()
    for field, value in (("vendor", vendor), ("device", device), ("class", cls),
                         ("subsystem_vendor", subsystem_vendor), ("subsystem_device", subsystem_device)):
        (path / field).write_text("0x" + value + "\n")
    (path / "driver").symlink_to("/sys/bus/pci/drivers/nouveau")

gpu("0000:01:00.0", "2882")
gpu("0000:01:00.1", "228e", cls="040300")  # HDMI audio is not a GPU.
gpu("0000:00:02.0", "1234", vendor="8086")
devices = detect(pci, table)
assert len(devices) == 1 and "RTX 4060" in devices[0]["name"]
assert devices[0]["driver"] == "nouveau"
assert targets(devices, {"linux"}, set(), False) == ["extra/nvidia-utils", "extra/nvidia-open"]
assert "extra/nvidia-open-lts" in targets(devices, {"linux-lts"}, set(), False)
assert "multilib/lib32-nvidia-utils" in targets(devices, {"linux"}, set(), True)
assert targets(devices, {"linux", "linux-zen"}, set(), False) == [
    "extra/nvidia-utils", "extra/nvidia-open-dkms", "linux-headers", "linux-zen-headers"]
assert "extra/nvidia-open-dkms" in targets(devices, {"linux"}, {"nvidia-open-dkms"}, False)
gpu("0000:02:00.0", "25a2")
assert "RTX 3050" in detect(pci, table)[1]["name"]
gpu("0000:03:00.0", "25a2", subsystem_vendor="1028", subsystem_device="0baf")
assert "RTX 3050 Ti" in detect(pci, table)[2]["name"]
gpu("0000:04:00.0", "1b80")  # Pascal GTX 1080: no current open driver.
legacy = detect(pci, table)
assert not legacy[-1]["supported"]
for bad_devices, kernels in ((legacy, {"linux"}), ([], {"linux"}), (devices, {"custom-linux"}), (devices, set())):
    try:
        targets(bad_devices, kernels, set(), False)
    except ValueError:
        pass
    else:
        raise AssertionError("Unsafe automatic driver selection")
print("NVIDIA GPU identification, subsystem matching, kernel selection and legacy rejection passed.")
PYTEST
