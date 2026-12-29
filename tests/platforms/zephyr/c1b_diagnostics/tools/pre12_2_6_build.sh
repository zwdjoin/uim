#!/bin/zsh
# Uses only pre-existing local dependencies. All paths are supplied by the caller.
set -eu
: "${UIM_ROOT:?}" "${ZEPHYR_BASE:?}" "${ZEPHYR_SDK_INSTALL_DIR:?}" "${ZEPHYR_MODULES:?}"
: "${PYTHON:?}" "${MONOCYPHER:?}" "${PSA_CRYPTO:?}" "${BUILD_ROOT:?}"
export ZEPHYR_TOOLCHAIN_VARIANT=zephyr
profile=$1
size=$2
mode=$3
source_dir="$UIM_ROOT/tests/platforms/zephyr/c1b_diagnostics/wireless"
for role in A B; do
  build="$BUILD_ROOT/${profile}-${mode}-${size}-${role}"
  simultaneous=ON
  alternating=OFF
  if [[ "$mode" = alternating ]]; then simultaneous=OFF; alternating=ON; fi
  cmake -S "$source_dir" -B "$build" -G Ninja \
    -DZEPHYR_BASE="$ZEPHYR_BASE" -DPython3_EXECUTABLE="$PYTHON" -DBOARD=nrf52840dk/nrf52840 \
    -DUIM_ROOT="$UIM_ROOT" -DZEPHYR_MODULES="$ZEPHYR_MODULES" \
    "-DEXTRA_CONF_FILE=$source_dir/perf.conf;$source_dir/pre12_2_6_profiles/$profile.conf" \
    -DC1B_ROLE="$role" -DC1B_PAYLOAD_SIZE="$size" -DC1B_SIMULTANEOUS="$simultaneous" \
    -DC1B_READY_BARRIER=ON -DC1B_CONCURRENT_CONTINUOUS=ON -DC1B_TRACE=OFF \
    -DC1B_PERF=ON -DC1B_PERF_ALTERNATING="$alternating" \
    -DC1B_SCHED_CAUSES="${4:-OFF}" \
    -DFETCHCONTENT_FULLY_DISCONNECTED=ON \
    -DFETCHCONTENT_SOURCE_DIR_UIM_MONOCYPHER="$MONOCYPHER" \
    -DFETCHCONTENT_SOURCE_DIR_UIM_TF_PSA_CRYPTO="$PSA_CRYPTO" > "$build-config.log" 2>&1
  cmake --build "$build" --clean-first -j 4 > "$build-build.log" 2>&1
  echo "built $profile $mode $size $role"
done
