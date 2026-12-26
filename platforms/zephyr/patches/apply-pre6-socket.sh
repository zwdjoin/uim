#!/usr/bin/env bash
set -euo pipefail

if [[ $# != 2 || ( "$1" != --check && "$1" != --apply ) ]]; then
  echo "usage: $0 --check|--apply <Zephyr git checkout>" >&2
  exit 2
fi
mode=$1
root=$(cd "$2" && pwd -P)
patch_file="$(cd "$(dirname "$0")" && pwd)/v3.7.0-socket-ancillary-truncation.patch"
expected=36940db938a8f4a1e919496793ed439850a221c2
target=subsys/net/lib/sockets/sockets.c
actual=$(git -C "$root" rev-parse HEAD)
if [[ "$actual" != "$expected" || "$(git -C "$root" rev-parse --show-toplevel)" != "$root" ]]; then
  echo "Expected Zephyr checkout at $expected, got $actual" >&2
  exit 1
fi
if ! git -C "$root" diff --quiet -- "$target" ||
   ! git -C "$root" diff --cached --quiet -- "$target"; then
  echo "Refusing to modify an already changed socket source" >&2
  exit 1
fi
git -C "$root" apply --check "$patch_file"
if [[ "$mode" == --apply ]]; then
  git -C "$root" apply "$patch_file"
fi
