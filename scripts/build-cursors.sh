#!/usr/bin/env bash
set -euo pipefail
root=$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)
destination=${1:?Usage: build-cursors.sh theme-directory}
mkdir -p "$destination/cursors"
scratch=$(mktemp -d)
trap 'rm -rf -- "$scratch"' EXIT

make_cursor() {
    local name=$1 source=$2 hotx=$3 hoty=$4 size png
    local config="$scratch/$name.conf"
    : > "$config"
    for size in 24 32 48 64; do
        png="$scratch/$name-$size.png"
        rsvg-convert -w "$size" -h "$size" -o "$png" "$root/assets/cursors/$source.svg"
        printf '%d %d %d %s\n' "$size" "$(( (hotx*size+16)/32 ))" "$(( (hoty*size+16)/32 ))" "$png" >> "$config"
    done
    xcursorgen "$config" "$destination/cursors/$name"
}
make_cursor left_ptr arrow 5 3
make_cursor hand2 hand 13 3
make_cursor xterm text 16 16
make_cursor crosshair crosshair 16 16
make_cursor sb_h_double_arrow resize-h 16 16
make_cursor sb_v_double_arrow resize-v 16 16
alias_cursor() {
    local target=$1 alias
    shift
    for alias in "$@"; do ln -sfn "$target" "$destination/cursors/$alias"; done
}
alias_cursor left_ptr default arrow top_left_arrow
alias_cursor hand2 hand1 pointer pointing_hand
alias_cursor xterm text ibeam
alias_cursor crosshair cross
alias_cursor sb_h_double_arrow ew-resize col-resize size_hor
alias_cursor sb_v_double_arrow ns-resize row-resize size_ver
# Other forms inherit from Breeze instead of falling back to missing cursors.
