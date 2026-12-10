#!/usr/bin/env bash
# Publish a finished build as GitHub release assets.
#
# Actions artifact storage is 500 MB on a free private repository, and a release
# asset must be under 2 GiB, so the ~2.9 GB ISO can be hosted neither as an
# artifact nor as one release file. It is published in < 2 GiB parts on a single
# rolling release, next to the checksums, signature files and boot logs.
#
# Usage: scripts/publish-release.sh [out-dir] [staging-dir] [boot-log-dir] [--dry-run]
# Env:   GH_TOKEN, GITHUB_SHA, GITHUB_REPOSITORY, GITHUB_SERVER_URL, GITHUB_RUN_ID
#        RELEASE_TAG (default iso-latest), ISO_CHUNK_BYTES (default 1900 MiB)
set -euo pipefail

dry_run=0
args=()
for arg in "$@"; do
    case $arg in
        --dry-run) dry_run=1 ;;
        *) args+=("$arg") ;;
    esac
done
out=${args[0]:-out}
staging=${args[1]:-release}
logs=${args[2]:-boot-logs}
tag=${RELEASE_TAG:-iso-latest}
chunk=${ISO_CHUNK_BYTES:-1992294400}

shopt -s nullglob
isos=("$out"/*.iso)
shopt -u nullglob
[[ ${#isos[@]} == 1 ]] || {
    echo "Expected exactly one ISO in $out, found ${#isos[@]}" >&2
    exit 1
}
iso=${isos[0]}
for required in SHA256SUMS SOURCE_COMMIT; do
    [[ -f $out/$required ]] || { echo "Missing $out/$required" >&2; exit 1; }
done
if (( ! dry_run )) && [[ -z ${GH_TOKEN:-} ]]; then
    echo 'GH_TOKEN is required to publish a release' >&2
    exit 1
fi

size=$(stat -c %s -- "$iso")
parts=$(( (size + chunk - 1) / chunk ))
name=$(basename -- "$iso")

rm -rf -- "$staging"
mkdir -p -- "$staging"
for file in SHA256SUMS SOURCE_COMMIT pers-build.gpg PERS_SIGNING_FINGERPRINT; do
    [[ -f $out/$file ]] && cp -- "$out/$file" "$staging/$file"
done
if [[ -d $logs ]] && compgen -G "$logs/*" >/dev/null; then
    zip -qr "$staging/boot-logs.zip" "$logs"
fi

server=${GITHUB_SERVER_URL:-https://github.com}
repo=${GITHUB_REPOSITORY:-PersOS-Projects/Pers-OS}
release_url="$server/$repo/releases/tag/$tag"
notes=$(cat <<EOF
Rolling build of Pers Linux, replaced on every push to main.

- Commit: ${GITHUB_SHA:-local}
- Run: $server/$repo/actions/runs/${GITHUB_RUN_ID:-local}
- ISO: $name ($size bytes), split into $parts part(s) under 2 GiB each.

Download and verify:

\`\`\`sh
sha256sum --check PARTS_SHA256SUMS
cat "$name".part-* > "$name"
sha256sum --check SHA256SUMS
\`\`\`
EOF
)

gh_run() {
    if (( dry_run )); then
        printf '[dry-run] gh %s\n' "$*"
        return 0
    fi
    gh "$@"
}

if (( dry_run )); then
    echo "[dry-run] would prepare release $tag with $parts part(s) of $name"
else
    notes_file=$(mktemp)
    trap 'rm -f -- "$notes_file"' EXIT
    printf '%s\n' "$notes" >"$notes_file"
    if gh release view "$tag" >/dev/null 2>&1; then
        gh release edit "$tag" --notes-file "$notes_file"
    else
        gh release create "$tag" --target "${GITHUB_SHA:?}" \
            --title 'Pers Linux ISO (latest build)' --notes-file "$notes_file"
    fi
fi

small=()
for file in "$staging"/*; do
    case $file in
        *.part-*) continue ;;
    esac
    small+=("$file")
done
if ((${#small[@]})); then
    gh_run release upload "$tag" "${small[@]}" --clobber
fi

: >"$staging/PARTS_SHA256SUMS"
for ((i = 0; i < parts; i++)); do
    offset=$(( i * chunk ))
    remaining=$(( size - offset ))
    length=$(( remaining < chunk ? remaining : chunk ))
    part=$(printf '%s.part-%02d' "$name" "$i")
    dd if="$iso" of="$staging/$part" bs=1M iflag=skip_bytes,count_bytes \
        skip="$offset" count="$length" status=none
    (cd "$staging" && sha256sum "$part" >>PARTS_SHA256SUMS)
    gh_run release upload "$tag" "$staging/$part" --clobber
    (( dry_run )) || rm -f -- "$staging/$part"
done
gh_run release upload "$tag" "$staging/PARTS_SHA256SUMS" --clobber

echo "Published $name ($size bytes in $parts parts) to $release_url"
if [[ -n ${GITHUB_STEP_SUMMARY:-} ]] && (( ! dry_run )); then
    {
        echo '## Pers Linux ISO'
        echo
        echo "[Download the $name build]($release_url) — $parts part(s) plus checksums."
        echo
        echo '```sh'
        echo 'sha256sum --check PARTS_SHA256SUMS'
        echo "cat \"$name\".part-* > \"$name\""
        echo 'sha256sum --check SHA256SUMS'
        echo '```'
    } >>"$GITHUB_STEP_SUMMARY"
fi
