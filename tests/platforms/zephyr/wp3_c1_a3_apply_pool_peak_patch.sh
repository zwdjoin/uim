#!/usr/bin/env bash
set -euo pipefail

if [[ $# -ne 1 ]]; then
  echo "usage: $0 <zephyr-v3.7.0-source-directory>" >&2
  exit 2
fi
zephyr_root=$(realpath "$1")
expected_sha=36940db938a8f4a1e919496793ed439850a221c2
actual_sha=$(git -C "$zephyr_root" rev-parse HEAD)
if [[ "$actual_sha" != "$expected_sha" ]]; then
  echo "unexpected Zephyr source SHA: $actual_sha (expected $expected_sha)" >&2
  exit 1
fi
patch_file="$(dirname "$0")/wp3_c1_a3_pool_peak.patch"
if grep -q 'max_used_count' "$zephyr_root/include/zephyr/net/buf.h"; then
  if git -C "$zephyr_root" apply --reverse --check "$(realpath "$patch_file")"; then
    echo "pool peak instrumentation already applied"
    exit 0
  fi
  echo "Zephyr source contains an unexpected or partial pool peak patch" >&2
  exit 1
fi
git -C "$zephyr_root" apply --check "$(realpath "$patch_file")"
git -C "$zephyr_root" apply "$(realpath "$patch_file")"
echo "applied exact pool peak instrumentation to Zephyr $actual_sha"
