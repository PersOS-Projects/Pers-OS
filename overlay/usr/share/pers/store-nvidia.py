#!/usr/bin/python3
"""Read PCI GPU information and plan a signed Arch NVIDIA driver transaction."""
import json
import os
from pathlib import Path
import subprocess
import sys

DATA = Path("/usr/share/pers/nvidia-pci.tsv")
PCI = Path("/sys/bus/pci/devices")
MODULES = Path("/usr/lib/modules")
KERNEL_DRIVERS = {"linux": "extra/nvidia-open", "linux-lts": "extra/nvidia-open-lts"}
HEADERS = {"linux": "linux-headers", "linux-lts": "linux-lts-headers",
           "linux-zen": "linux-zen-headers", "linux-hardened": "linux-hardened-headers"}


def read(path):
    try:
        return path.read_text().strip()
    except OSError:
        return ""


def support_table(path):
    table = {}
    for line in path.read_text().splitlines():
        if line.startswith("#") or not line.strip():
            continue
        key, name = line.split("\t", 1)
        table[tuple(key.lower().split())] = name
    return table


def detect(pci, table):
    devices = []
    for path in sorted(pci.iterdir()):
        if read(path / "vendor").lower() != "0x10de" or not read(path / "class").startswith("0x03"):
            continue
        device, vendor, sub = [read(path / field).lower().removeprefix("0x")
                               for field in ("device", "subsystem_vendor", "subsystem_device")]
        name = table.get((device, vendor, sub)) or table.get((device,))
        try:
            driver = (path / "driver").readlink().name
        except OSError:
            driver = "none"
        devices.append({"pci": path.name, "id": device, "name": name or f"NVIDIA GPU (10de:{device})",
                        "supported": bool(name), "driver": driver})
    return devices


def targets(devices, kernels, installed, multilib):
    if not devices:
        raise ValueError("No NVIDIA display GPU detected.")
    if not all(gpu["supported"] for gpu in devices):
        raise ValueError("At least one NVIDIA GPU is legacy or unrecognized. Automatic installation is disabled.")
    if not kernels or kernels - HEADERS.keys():
        raise ValueError("An installed kernel is unknown or unsupported by the automatic driver installer.")
    packages = ["extra/nvidia-utils"]
    if kernels <= KERNEL_DRIVERS.keys() and "nvidia-open-dkms" not in installed:
        packages.extend(KERNEL_DRIVERS[kernel] for kernel in sorted(kernels))
    else:
        packages.append("extra/nvidia-open-dkms")
        packages.extend(HEADERS[kernel] for kernel in sorted(kernels))
    if multilib:
        packages.append("multilib/lib32-nvidia-utils")
    return packages


def command(*args):
    return subprocess.check_output(args, text=True, timeout=10).splitlines()


def secure_boot_enabled():
    for path in Path("/sys/firmware/efi/efivars").glob("SecureBoot-*"):
        try:
            value = path.read_bytes()
            if len(value) >= 5 and value[4] == 1:
                return True
        except OSError:
            pass
    return False


def plan():
    devices = detect(PCI, support_table(DATA))
    result = {"devices": devices, "packages": [], "installed": False, "reason": ""}
    if not devices:
        return result
    try:
        if Path("/run/archiso").exists():
            raise ValueError("Install Pers OS before installing NVIDIA drivers; live-session changes are temporary.")
        installed = set(command("/usr/bin/pacman", "-Qq"))
        kernels = {read(path / "pkgbase") for path in MODULES.iterdir()} - {""}
        kernels |= set(HEADERS).intersection(installed)
        if not (MODULES / os.uname().release / "pkgbase").exists():
            raise ValueError("Running kernel files are missing. Reboot into the installed kernel and try again.")
        if secure_boot_enabled():
            raise ValueError("Secure Boot is enabled. Automatic installation is unavailable until driver signing is configured.")
        repos = command("/usr/bin/pacman-conf", "--repo-list")
        packages = targets(devices, kernels, installed, "multilib" in repos)
        result["packages"] = packages
        result["installed"] = all(package.split("/")[-1] in installed for package in packages)
    except (ValueError, OSError, subprocess.SubprocessError) as error:
        result["reason"] = str(error)
    return result


def main():
    if sys.argv[1:] == ["--detect"]:
        print(json.dumps(plan()))
        return
    if sys.argv[1:] != ["--install"] or os.geteuid() != 0:
        raise ValueError("Administrator authentication is required for driver installation.")
    # Re-detect hardware and kernel as root. The GUI cannot supply package names or flags.
    info = plan()
    if not info["packages"]:
        raise ValueError(info["reason"] or "No NVIDIA display GPU detected.")
    args = ["/usr/bin/pacman", "-Syu", "--needed", "--color", "never",
            "--noprogressbar", "--", *info["packages"]]
    os.execv(args[0], args)


if __name__ == "__main__":
    try:
        main()
    except (OSError, ValueError, subprocess.SubprocessError) as error:
        print(f"NVIDIA driver: {error}", file=sys.stderr)
        sys.exit(1)
