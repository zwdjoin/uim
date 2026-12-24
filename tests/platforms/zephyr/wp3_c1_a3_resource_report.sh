#!/usr/bin/env bash
set -euo pipefail

if [[ $# -ne 1 ]]; then
  echo "usage: $0 <zephyr-build-directory>" >&2
  exit 2
fi

build_dir=$1
elf="$build_dir/zephyr/zephyr.elf"
config="$build_dir/zephyr/.config"
map="$build_dir/zephyr/zephyr.map"
tool_prefix=${ZEPHYR_ARM_TOOL_PREFIX:-arm-zephyr-eabi-}

for input in "$elf" "$config" "$map"; do
  if [[ ! -f "$input" ]]; then
    echo "missing build artifact: $input" >&2
    exit 1
  fi
done

size_tool="${tool_prefix}size"
compiler_tool="${tool_prefix}gcc"
command -v "$size_tool" >/dev/null
command -v "$compiler_tool" >/dev/null

echo "build_dir=$build_dir"
echo "elf_sha256=$(sha256sum "$elf" | awk '{print $1}')"
echo "toolchain=$($compiler_tool --version | head -n 1)"
echo "elf_section_summary:"
"$size_tool" "$elf"
echo "elf_sections:"
"$size_tool" -A "$elf"
echo "resource_config:"
rg '^(CONFIG_(HEAP_MEM_POOL_SIZE|ISR_STACK_SIZE|UIM_ZEPHYR_OWNER_STACK_SIZE|UIM_ZEPHYR_UDP_RX_STACK_SIZE|NET_RX_STACK_SIZE|NET_TX_STACK_SIZE|NET_PKT_RX_COUNT|NET_PKT_TX_COUNT|NET_BUF_RX_COUNT|NET_BUF_TX_COUNT|NET_BUF_DATA_SIZE|NET_TC_RX_COUNT|NET_TC_TX_COUNT|THREAD_ANALYZER|THREAD_STACK_INFO|INIT_STACKS|MEM_SLAB_TRACE_MAX_UTILIZATION|NET_BUF_POOL_USAGE)=|# CONFIG_(MEM_SLAB_TRACE_MAX_UTILIZATION|NET_CONTEXT_NET_PKT_POOL) is not set)' "$config" || true
echo "zephyr_memory_regions:"
sed -n '/Memory Configuration/,/Linker script/p' "$map"
echo "linked_map_sha256=$(sha256sum "$map" | awk '{print $1}')"
