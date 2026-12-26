#!/usr/bin/env bash
# Read the installer package metadata, and compare it with the package
# versions available to the ISO transaction, before downloading the image.
installer_abi_names=(boost-libs python kpmcore yaml-cpp qt6-base qt6-declarative)

check_installer_abi() {
    local pkginfo=$1
    shift
    local name pin version actual failed=0
    for name in "${installer_abi_names[@]}"; do
        pin=$(awk -v prefix="depend = $name=" 'index($0, prefix)==1 {print substr($0,length(prefix)+1)}' <<< "$pkginfo")
        if [[ -z $pin || $pin == *$'\n'* ]]; then
            printf 'Calamares artifact lacks an exact ABI dependency for %s.\n' "$name" >&2
            failed=1
            continue
        fi
        # Double -d skips dependency expansion for this query only; no
        # package is installed and the real transaction retains all checks.
        actual=$("$@" -Sddp --print-format '%n %v' -- "$name" 2>/dev/null) || actual=
        version=$(awk -v name="$name" '$1==name {print $2}' <<< "$actual")
        if [[ $pin != "$version" ]]; then
            printf 'Calamares ABI mismatch: %s built with %s, repository offers %s.\n' "$name" "$pin" "${version:-unavailable}" >&2
            failed=1
        fi
    done
    if (( failed )); then
        printf '%s\n' 'Update the Arch build host with sudo pacman -Syu, then run make packages as a normal user and make iso-only.' >&2
        return 1
    fi
}
