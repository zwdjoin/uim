#!/bin/zsh
set -e
n=$1
name=$2
out=$B/$name
mkdir -p $out
cmake -S "$S/reass_cache_test" -B "$out" -G Ninja -DZEPHYR_BASE="$Z" -DPython3_EXECUTABLE="$PYTHON" -DBOARD=nrf52840dk/nrf52840 -DZEPHYR_MODULES="$ZEPHYR_MODULES" -DCONFIG_NET_L2_IEEE802154_FRAGMENT_REASS_CACHE_SIZE=$n > "$out/config.log" 2>&1
cmake --build "$out" -j 4 > "$out/build.log" 2>&1
"$RENODE/renode-test" --skip-building --robot-framework-remote-server-port 0 --save-logs always --renode-config "$RENODE_CONFIG" -r "$out/robot" --variable "RENODE_ROOT:$RENODE" --variable "ELF:$out/zephyr/zephyr.elf" --variable "UARTLOG:$out/uart.log" "$S/tools/pre12_2_6_ztest.robot" > "$out/run.log" 2>&1
