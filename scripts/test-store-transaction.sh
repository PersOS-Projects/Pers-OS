#!/usr/bin/env bash
# Test the privileged helper's argument handling using a harmless recorder.
set -euo pipefail
root=$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
helper="$root/overlay/usr/local/bin/pers-store-transaction"
# Never invoke a real pacman transaction during testing.
cat >"$tmp/recorder" <<'STUB'
#!/usr/bin/bash
printf '%s\n' "$@"
STUB
chmod 700 "$tmp/recorder"
sed -e 's/^\[\[ \$EUID -eq 0 \]\].*$/true/' \
    -e "s|exec /usr/bin/pacman |exec \"$tmp/recorder\" |" "$helper" > "$tmp/helper"
# Require all privileged execs to have been redirected before running the copy.
if grep -q '/usr/bin/pacman' "$tmp/helper"; then
    echo 'Transaction test failed to replace the real package manager.' >&2
    exit 1
fi
check() {
    local expected=$1
    shift
    [[ $(bash "$tmp/helper" "$@") == "$expected" ]]
}
check $'-Syu\n--needed\n--color\nnever\n--noprogressbar\n--\nextra/libreoffice-fresh' install extra/libreoffice-fresh
check $'-Sw\n--color\nnever\n--noprogressbar\n--\nextra/pkg+test' download extra/pkg+test
check $'-R\n--color\nnever\n--noprogressbar\n--\npkg@name' remove pkg@name
check $'-Syu\n--color\nnever\n--noprogressbar' update
reject() {
    if bash "$tmp/helper" "$@" >/dev/null 2>&1; then
        echo "Unexpected acceptance: $*" >&2
        exit 1
    fi
}
reject install --noconfirm
reject install extra/-Syu
reject install extra/pkg --overwrite
reject install https://example.invalid/package.pkg.tar.zst
reject install 'extra/pkg;touch /tmp/test'
reject remove --nodeps
reject remove extra/pkg
reject update --dbpath /tmp
reject unknown
reject
echo 'Store transaction arguments passed.'
