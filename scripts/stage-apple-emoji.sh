#!/usr/bin/env bash
# Stage the pinned font in Emojy's private application data directory.
set -euo pipefail
root=$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)
header="$root/apps/welcome/apple-emoji-font.h"
image=${1:?Usage: stage-apple-emoji.sh IMAGE_ROOT [LOCAL_TTF]}
local_font=${2:-}
url=$(sed -n 's/^constexpr auto fontUrl = "\(.*\)";$/\1/p' "$header")
sha=$(sed -n 's/^constexpr auto fontDigest = "\(.*\)";$/\1/p' "$header")
bytes=$(sed -n 's/^constexpr qint64 fontBytes = \([0-9]*\);$/\1/p' "$header")
[[ $url == https://github.com/* && $sha =~ ^[0-9a-f]{64}$ && $bytes =~ ^[0-9]+$ ]]
dir="$image/usr/share/pers/emojys"
install -d -m755 "$dir"
tmp=$(mktemp "$dir/.AppleColorEmoji-Linux.ttf.XXXXXX")
trap 'rm -f -- "$tmp"' EXIT
if [[ -n $local_font ]]; then
    cp -- "$local_font" "$tmp"
else
    echo "Downloading the pinned Apple emoji font for Emojy's..."
    curl --disable --fail --location --retry 3 --connect-timeout 20 \
        --proto '=https' --proto-redir '=https' --max-filesize "$bytes" \
        --output "$tmp" "$url"
fi
[[ $(stat -c %s "$tmp") == "$bytes" ]] || { echo 'Incorrect Apple emoji font size.' >&2; exit 1; }
printf '%s  %s\n' "$sha" "$tmp" | sha256sum --check -
chmod 644 "$tmp"
mv -f -- "$tmp" "$dir/AppleColorEmoji-Linux.ttf"
