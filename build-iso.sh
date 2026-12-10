#!/usr/bin/env bash
set -euo pipefail
# Build only the ISO from artifacts that already exist in build/: the native
# apps (pers-welcome, pers-keys, pers-emojys) and the Calamares package with its
# repository database. Nothing is compiled here; run `make packages` first.
root=$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)
exec bash "$root/build.sh" --iso-only
