#!/usr/bin/env bash
set -euo pipefail
root=$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)
output=${1:-"$root/build"}
[[ $EUID != 0 ]] || { echo "Run package compilation as a normal user." >&2; exit 1; }
mkdir -p "$output"
output=$(realpath "$output")
mkdir -p "$output/repo" "$output/native" "$output/calamares-src"
cmake -S "$root/apps/welcome" -B "$output/native" -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build "$output/native" --parallel 3
ctest --test-dir "$output/native" --output-on-failure
install -m644 "$root/packaging/calamares/PKGBUILD" "$output/calamares-src/PKGBUILD"
install -Dm644 "$root"/packaging/calamares/persdesktop/* -t "$output/calamares-src/persdesktop"
cd "$output/calamares-src"
makepkg --syncdeps --noconfirm --cleanbuild --clean --force
shopt -s nullglob
count=0
for package in ./*.pkg.tar.zst; do
    package_name=$(bsdtar -xOf "$package" .PKGINFO | awk -F ' = ' '$1=="pkgname" {print $2}')
    [[ $package_name == calamares ]] || continue
    install -m644 "$package" "$output/repo/"
    ((count+=1))
done
(( count == 1 )) || { echo "Expected exactly one runtime Calamares package, found $count" >&2; exit 1; }
bash "$root/scripts/sign-packages.sh" "$output/repo"
