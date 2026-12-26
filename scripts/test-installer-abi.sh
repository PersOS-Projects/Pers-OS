#!/usr/bin/env bash
set -euo pipefail
root=$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)
source "$root/scripts/check-installer-abi.sh"

mock_pacman() {
    local name="${@: -1}"
    printf '%s %s\n' "$name" "${versions[$name]}"
}
declare -A versions=([boost-libs]=1.93.0-1 [python]=3.14.2-1 [kpmcore]=26.12.0-1 [yaml-cpp]=0.9.0-1 [qt6-base]=6.10.1-1 [qt6-declarative]=6.10.1-1)
pkginfo=
for name in "${installer_abi_names[@]}"; do
    pkginfo+="depend = $name=${versions[$name]}"$'\n'
done
check_installer_abi "$pkginfo" mock_pacman
if check_installer_abi "${pkginfo/1.93.0-1/1.92.0-1}" mock_pacman 2> /dev/null; then
    echo 'Stale Boost ABI accepted!' >&2
    exit 1
fi
if check_installer_abi "depend = kpmcore=26.12.0-1" mock_pacman 2>/dev/null; then
    echo 'Stale installer without ABI pins accepted!' >&2
    exit 1
fi
echo 'Installer ABI checks passed.'
