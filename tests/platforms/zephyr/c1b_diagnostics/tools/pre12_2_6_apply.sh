#!/bin/sh
# Apply experimental patches to a clean, independently prepared Zephyr worktree.
set -eu
if [ "$#" -lt 1 ] || [ "$#" -gt 2 ] || { [ "$#" -eq 2 ] && [ "$2" != "--event-pacing" ] && [ "$2" != "--access-priority" ] && [ "$2" != "--paced-no-boost" ]; }; then
    echo "usage: $0 /absolute/path/to/clean/zephyr [--event-pacing|--access-priority|--paced-no-boost]" >&2
    exit 2
fi
zephyr=$1
root=$(CDPATH= cd -- "$(dirname -- "$0")/../../../../.." && pwd)
reports="$root/engineering/reports/product-mvp/wp3-c1-b"
base=7665c3ca0f634696a723883eab7368a2f2ff61e6
[ "$(git -C "$zephyr" rev-parse HEAD)" = "$base" ] || { echo "Unexpected Zephyr HEAD" >&2; exit 1; }
[ -z "$(git -C "$zephyr" status --porcelain)" ] || { echo "Zephyr worktree is not clean" >&2; exit 1; }
for patch in \
    "$reports/pre12-2-5/patches/zephyr-experiment.patch" \
    "$reports/pre12-2-6/patches/combined-cca.patch" \
    "$reports/pre12-2-6/patches/contention-memory.patch" \
    "$reports/pre12-2-6/patches/sticky-and-capability.patch" \
    "$reports/pre12-2-6/patches/airtime-experiment.patch" \
    "$reports/pre12-2-6/patches/pacing-experiment.patch" \
    "$reports/pre12-2-6/patches/receive-recovery-experiment.patch" \
    "$reports/pre12-2-6/patches/receive-trace.patch" \
    "$reports/pre12-2-6/patches/request-recovery-tests.patch" \
    "$reports/pre12-2-6/patches/event-branch-normalization.patch" \
    "$reports/pre12-2-6/patches/event-retry-experiment.patch" \
    "$root/platforms/zephyr/patches/v3.7.0-socket-ancillary-truncation.patch"
do
    git -C "$zephyr" apply --check "$patch"
    git -C "$zephyr" apply "$patch"
    echo "Applied $patch"
done
if [ -n "${2:-}" ]; then
    case "$2" in
        --event-pacing) patch="$reports/pre12-2-6/patches/event-airtime-pacing-experiment.patch" ;;
        --access-priority) patch="$reports/pre12-2-6/patches/access-priority-experiment.patch" ;;
        --paced-no-boost) patch="$reports/pre12-2-6/patches/event-airtime-pacing-experiment.patch" ;;
    esac
    git -C "$zephyr" apply --check "$patch"
    git -C "$zephyr" apply "$patch"
    echo "Applied $patch"
    if [ "$2" = "--paced-no-boost" ]; then
        patch="$reports/pre12-2-6/patches/pacing-no-boost-experiment.patch"
        git -C "$zephyr" apply --check "$patch"
        git -C "$zephyr" apply "$patch"
        echo "Applied $patch"
    fi
fi
echo "Experimental changes are uncommitted. Review git status before building."
