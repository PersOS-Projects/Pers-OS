#!/usr/bin/env bash
set -euo pipefail
[[ $EUID != 0 ]] || { echo 'Sign packages as an unprivileged user.' >&2; exit 1; }
repo=$(realpath "${1:?Usage: sign-packages.sh path/to/repo}")
shopt -s nullglob
packages=("$repo"/calamares-[0-9]*.pkg.tar.zst)
(( ${#packages[@]} == 1 )) || { echo 'Expected one runtime package before signing.' >&2; exit 1; }

# The CI key is only a build key: never commit or upload a private key.
# A maintainer can instead set PERS_SIGNING_FPR to an existing local key.
if [[ -z ${PERS_SIGNING_FPR:-} ]]; then
    ephemeral=$(mktemp -d)
    chmod 700 "$ephemeral"
    export GNUPGHOME="$ephemeral"
    cleanup() {
        gpgconf --homedir "$ephemeral" --kill gpg-agent || true
        rm -rf -- "$ephemeral"
    }
    trap cleanup EXIT
    gpg --batch --pinentry-mode loopback --passphrase '' --quick-generate-key \
        'Pers OS Build Signing (ephemeral CI key)' ed25519 sign 0
    fingerprint=$(gpg --batch --with-colons --list-secret-keys | awk -F: '$1=="fpr" && !seen++ {print $10}')
else
    fingerprint=${PERS_SIGNING_FPR^^}
    gpg --list-secret-keys "$fingerprint" >/dev/null
fi
[[ $fingerprint =~ ^[A-F0-9]{40}$ ]] || { echo 'Invalid signing fingerprint.' >&2; exit 1; }
gpg --batch --yes --local-user "$fingerprint" --output "${packages[0]}.sig" --detach-sign "${packages[0]}"
# Fresh database for this build: only include the signed runtime package.
# repo-add uses the same signing identity for its database signature.
rm -f -- "$repo/pers.db" "$repo/pers.db.sig" "$repo/pers.db.tar.gz" "$repo/pers.db.tar.gz.sig" \
    "$repo/pers.files" "$repo/pers.files.sig" "$repo/pers.files.tar.gz" "$repo/pers.files.tar.gz.sig"
repo-add --sign --key "$fingerprint" "$repo/pers.db.tar.gz" "${packages[0]}"
gpg --batch --export "$fingerprint" > "$repo/pers.gpg"
printf '%s\n' "$fingerprint" > "$repo/PERS_SIGNING_FINGERPRINT"
printf '%s:4:\n' "$fingerprint" > "$repo/pers-trusted"
test -s "$repo/pers.db.tar.gz.sig"
gpg --batch --verify "${packages[0]}.sig" "${packages[0]}"
gpg --batch --verify "$repo/pers.db.tar.gz.sig" "$repo/pers.db.tar.gz"
echo "Signed package and repository database: $fingerprint"
