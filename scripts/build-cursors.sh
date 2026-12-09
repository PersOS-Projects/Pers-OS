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
make_cursor nwse-resize resize-nwse 16 16
make_cursor nesw-resize resize-nesw 16 16
alias_cursor() {
    local target=$1 alias
    shift
    for alias in "$@"; do
        if [[ $alias == "$target" ]]; then continue; fi
        ln -sfn "$target" "$destination/cursors/$alias"
    done
}
# Every standard Xcursor name resolves inside PersCursor itself. XFCE and the
# labwc Wayland session draw no pointer at all when a name they ask for is
# missing, so the neutral shapes are mapped here instead of left to Breeze,
# which is not installed on an XFCE-only system.
alias_cursor left_ptr left_ptr default arrow top_left_arrow left_arrow \
    right_ptr context-menu copy alias \
    move fleur all-scroll watch wait progress left_ptr_watch \
    help question_arrow whats_this not-allowed no-drop crossed_circle forbidden
alias_cursor hand2 hand2 hand1 pointer pointing_hand \
    openhand closedhand grab grabbing dnd-none dnd-move dnd-copy dnd-link dnd-ask
alias_cursor xterm xterm text ibeam vertical-text
alias_cursor crosshair crosshair cross cross_reverse tcross cell plus zoom-in zoom-out
alias_cursor sb_h_double_arrow sb_h_double_arrow ew-resize col-resize size_hor \
    h_double_arrow e-resize w-resize
alias_cursor sb_v_double_arrow sb_v_double_arrow ns-resize row-resize size_ver \
    v_double_arrow n-resize s-resize
alias_cursor nwse-resize nwse-resize nw-resize se-resize size_fdiag \
    top_left_corner bottom_right_corner
alias_cursor nesw-resize ne-resize sw-resize size_bdiag \
    top_right_corner bottom_left_corner
