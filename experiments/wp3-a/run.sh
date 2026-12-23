#!/usr/bin/env bash
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
APP="$ROOT/app"
OUT="${WP3A_OUT:-$ROOT/out}"
REPEATS="${WP3A_REPEATS:-3}"
RUNTIME_SECONDS="${WP3A_RUNTIME_SECONDS:-20}"
: "${ZEPHYR_BASE:?set ZEPHYR_BASE to a Zephyr 3.7.0 checkout}"
: "${ZEPHYR_SDK_INSTALL_DIR:?set ZEPHYR_SDK_INSTALL_DIR to Zephyr SDK 0.17.4}"
: "${RENODE_BIN:?set RENODE_BIN to Renode 1.17.1 executable}"
[[ "$REPEATS" =~ ^[1-9][0-9]*$ ]] || { echo "WP3A_REPEATS must be a positive integer" >&2; exit 2; }
[[ "$RUNTIME_SECONDS" =~ ^[1-9][0-9]*$ ]] || { echo "WP3A_RUNTIME_SECONDS must be a positive integer" >&2; exit 2; }
mkdir -p "$OUT"
export XDG_CONFIG_HOME="${XDG_CONFIG_HOME:-$OUT/xdg}"
mkdir -p "$XDG_CONFIG_HOME"

build_pair() {
  local suffix="$1" overlay="$2"
  west build -p auto -b nrf52840dk_nrf52840 -d "$OUT/build-${suffix}-a" "$APP" -- \
    -DCONF_FILE="prj.conf;role.conf;${overlay}"
  west build -p auto -b nrf52840dk_nrf52840 -d "$OUT/build-${suffix}-b" "$APP" -- \
    -DCONF_FILE="prj.conf;role_b.conf;${overlay}"
}

run_pair() {
	local suffix="$1" trial="$2"
	local a="$OUT/build-${suffix}-a/zephyr/zephyr.elf"
	local b="$OUT/build-${suffix}-b/zephyr/zephyr.elf"
	local run="$OUT/run-${suffix}-${trial}"
  mkdir -p "$run"
  sed \
    -e "s|__NODE_A_ELF__|$a|g" \
    -e "s|__NODE_B_ELF__|$b|g" \
    -e "s|__NODE_A_UART__|$run/node_a.uart.log|g" \
    -e "s|__NODE_B_UART__|$run/node_b.uart.log|g" \
    "$ROOT/renode/two-node.resc.in" >"$run/two-node.resc"
  # Keep every run bounded and preserve the monitor's exit status with its logs.
  local renode_status=0
  (sleep "$RUNTIME_SECONDS"; echo quit) | "$RENODE_BIN" --disable-xwt --console \
    --execute "include @$run/two-node.resc" >"$run/renode.log" 2>&1 || renode_status=$?
  printf '%s\n' "$renode_status" >"$run/renode.exit"
  if [[ "$renode_status" -ne 0 ]]; then
    echo "Renode failed in profile $suffix trial $trial (exit $renode_status)" >&2
    return "$renode_status"
  fi
}

run_profile() {
  local suffix="$1" overlay="$2" trial
  build_pair "$suffix" "$overlay"
  for ((trial = 1; trial <= REPEATS; ++trial)); do
    run_pair "$suffix" "$trial"
  done
}

run_profile aloha aloha.conf
run_profile ack ack.conf
run_profile csma csma.conf

for profile in aloha ack csma; do
  for ((trial = 1; trial <= REPEATS; ++trial)); do
    run="$OUT/run-${profile}-${trial}"
    grep -q 'A_TX_SUBMITTED seq=7' "$run/node_a.uart.log"
    grep -q 'WP3A_REQUEST_SUBMITTED' "$run/node_a.uart.log"
    grep -q 'B_RX_OK seq=7 payload=UIM-REQ' "$run/node_b.uart.log"
    grep -q 'B_TX_START seq=8 payload=UIM-RSP' "$run/node_b.uart.log"
    grep -q 'B_TX len=16' "$run/node_b.uart.log"
    grep -q 'A_RX_OK seq=8 payload=UIM-RSP' "$run/node_a.uart.log"
    grep -q '^0$' "$run/renode.exit"
    if [[ "$profile" == ack ]]; then
      grep -q 'A_TX_FCF=0x8861 ACK_REQ=1' "$run/node_a.uart.log"
      grep -q 'B_RX_FCF=0x8861 ACK_REQ=1' "$run/node_b.uart.log"
      grep -q 'B_TX_FCF=0x8861 ACK_REQ=1' "$run/node_b.uart.log"
      grep -q 'A_RX_FCF=0x8861 ACK_REQ=1' "$run/node_a.uart.log"
      # Zephyr's nRF driver maps result 5 to NRF_802154_TX_ERROR_NO_ACK.
      # Keep this as an explicit model limitation; the socket's sendto return
      # does not prove that a MAC ACK PSDU was emitted or received.
      grep -q 'Result: 5' "$run/node_a.uart.log"
      grep -q 'Result: 5' "$run/node_b.uart.log"
    elif [[ "$profile" == aloha ]]; then
      grep -q 'A_TX_FCF=0x8841 ACK_REQ=0' "$run/node_a.uart.log"
      grep -q 'Result: 0' "$run/node_a.uart.log"
    else
      grep -q 'Channel free? 1' "$run/node_a.uart.log"
      grep -q 'Result: 0' "$run/node_a.uart.log"
    fi
  done
done

printf 'PASS: bidirectional data path in %s trials for each profile; successful TX completion in ALOHA/CSMA trials only.\n' "$REPEATS"
printf 'ACK-request trials report Zephyr NRF_802154_TX_ERROR_NO_ACK (5); ACK delivery is NOT supported/verified by this model run.\n'
