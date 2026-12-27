#!/bin/bash
set -eu
: "${UIM_ROOT:?}" "${UIM_TOOLS_ROOT:?}" "${HAL_ROOT:?}" "${OUTPUT_ROOT:?}"
D="$UIM_TOOLS_ROOT"
# Zephyr reserves TOOLCHAIN_ROOT for its own CMake modules.
unset TOOLCHAIN_ROOT
export PATH="$D/venv/bin:$D/sdk/zephyr-sdk-0.17.4:$PATH"
export ZEPHYR_BASE="$D/zephyr-local/zephyr" ZEPHYR_SDK_INSTALL_DIR="$D/sdk/zephyr-sdk-0.17.4" ZEPHYR_TOOLCHAIN_VARIANT=zephyr
mkdir -p "$OUTPUT_ROOT"
for trace in OFF ON; do
 for size in 0 456 1024; do
  for role in A B; do
   out="$OUTPUT_ROOT/fw-$size-$role-$trace"
   cmake -S "$UIM_ROOT/tests/platforms/zephyr/c1b_diagnostics/wireless" -B "$out" -GNinja \
    -DBOARD=nrf52840dk/nrf52840 -DUIM_ROOT="$UIM_ROOT" -DC1B_ROLE="$role" \
    -DC1B_PAYLOAD_SIZE="$size" -DC1B_TRACE="$trace" \
    -DZEPHYR_MODULES="$HAL_ROOT;$D/zephyr-local/modules/hal/cmsis;$D/zephyr-local/modules/crypto/mbedtls" \
    -DFETCHCONTENT_FULLY_DISCONNECTED=ON \
    -DFETCHCONTENT_SOURCE_DIR_UIM_MONOCYPHER="$D/crypto-deps/monocypher" \
    -DFETCHCONTENT_SOURCE_DIR_UIM_TF_PSA_CRYPTO="$D/crypto-deps/tf-psa-crypto" > "$out-config.log" 2>&1
   cmake --build "$out" -j 6 > "$out-build.log" 2>&1
   shasum -a 256 "$out/zephyr/zephyr.elf"
  done
 done
done
