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
install -m644 "$root"/packaging/calamares/{PKGBUILD,mount-selinux.patch} -t "$output/calamares-src"
install -Dm644 "$root"/packaging/calamares/persdesktop/* -t "$output/calamares-src/persdesktop"
cd "$output/calamares-src"
# Use only artifacts from this invocation, even after a local version upgrade.
staging=$(mktemp -d "$output/.pers-packages.XXXXXX")
trap 'rm -rf -- "$staging"' EXIT
mkdir "$staging/packages" "$staging/repo" "$staging/emoji"
install -m644 "$root"/packaging/pers-color-emoji/{PKGBUILD,font.py,render.cpp,ARTWORK.txt} \
    "$root/apps/welcome/emojis.tsv" -t "$staging/emoji"
(
    cd "$staging/emoji"
    PKGDEST="$staging/repo" makepkg --syncdeps --noconfirm --cleanbuild --clean --force
)
PKGDEST="$staging/packages" makepkg --syncdeps --noconfirm --cleanbuild --clean --force
shopt -s nullglob
runtime=()
for package in "$staging/packages"/*.pkg.tar.zst; do
    package_name=$(bsdtar -xOf "$package" .PKGINFO | awk -F ' = ' '$1=="pkgname" {print $2}')
    [[ $package_name == calamares ]] || continue
    runtime+=("$package")
done
(( ${#runtime[@]} == 1 )) || {
    echo "Expected exactly one runtime Calamares package, found ${#runtime[@]}" >&2
    exit 1
}
# Refuse to publish a package built against outdated host libraries.
source "$root/scripts/check-installer-abi.sh"
check_installer_abi "$(bsdtar -xOf "${runtime[0]}" .PKGINFO)" pacman
install -m644 "${runtime[0]}" "$staging/repo/"
# Bundle the exact kpmcore package used to build Calamares. The ISO can
# otherwise fetch a different SONAME after mirror/database updates.
kpmcore_version=$(pacman -Q kpmcore)
kpmcore_version=${kpmcore_version#kpmcore }
# Query repository metadata without starting a privileged transaction.
metadata=$(pacman -Sddp --print-format '%n %v %f %h %l %g' "kpmcore=$kpmcore_version")
read -r runtime_name runtime_version runtime_filename runtime_sha runtime_url runtime_signature <<< "$metadata"
if [[ $runtime_name != kpmcore || $runtime_version != "$kpmcore_version" ||
      ! $runtime_filename =~ ^kpmcore-[^/]+\.pkg\.tar\.zst$ ||
      ! $runtime_sha =~ ^[[:xdigit:]]{64}$ ]]; then
    echo 'Could not resolve matching kpmcore metadata; update Arch and rebuild.' >&2
    exit 1
fi
runtime_archive="$staging/repo/$runtime_filename"
if [[ -r /var/cache/pacman/pkg/$runtime_filename ]]; then
    cp -- "/var/cache/pacman/pkg/$runtime_filename" "$runtime_archive"
else
    curl --fail --location --retry 3 --output "$runtime_archive" "$runtime_url"
fi
printf '%s  %s\n' "$runtime_sha" "$runtime_archive" | sha256sum --check -
if [[ -n $runtime_signature ]]; then
    printf '%s' "$runtime_signature" | base64 --decode > "$runtime_archive.sig"
fi
kpmcore_archives=("$staging/repo"/kpmcore-*.pkg.tar.zst)
(( ${#kpmcore_archives[@]} == 1 )) || {
    echo 'Could not obtain the build-time kpmcore archive; update Arch and rebuild.' >&2
    exit 1
}
# Unsigned local repository; official packages retain their signatures.
repo-add "$staging/repo/pers.db.tar.gz" "$staging/repo/"*.pkg.tar.zst

# Publish the package and its fresh database together.
# Drop older installer runtime and font packages before moving the new ones.
rm -f -- "$output/repo"/{kpmcore,pers-color-emoji}-*.pkg.tar.zst{,.sig}
package_file=${runtime[0]##*/}
mv -f -- "$staging/repo"/* "$output/repo/"
for package in "$output/repo"/calamares-[0-9]*.pkg.tar.zst; do
    [[ ${package##*/} == "$package_file" ]] || rm -f -- "$package" "$package.sig"
done
