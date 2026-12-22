#!/usr/bin/env bash
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
APP="$ROOT/app"
OUT="${WP3A_OUT:-$ROOT/out}"
: "${ZEPHYR_BASE:?set ZEPHYR_BASE to a Zephyr 3.7.0 checkout}"
: "${ZEPHYR_SDK_INSTALL_DIR:?set ZEPHYR_SDK_INSTALL_DIR to Zephyr SDK 0.17.4}"
: "${RENODE_BIN:?set RENODE_BIN to Renode 1.17.1 executable}"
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
	local suffix="$1"
	local a="$OUT/build-${suffix}-a/zephyr/zephyr.elf"
	local b="$OUT/build-${suffix}-b/zephyr/zephyr.elf"
	local run="$OUT/run-${suffix}"
  mkdir -p "$run"
  sed \
    -e "s|__NODE_A_ELF__|$a|g" \
    -e "s|__NODE_B_ELF__|$b|g" \
    -e "s|__NODE_A_UART__|$run/node_a.uart.log|g" \
    -e "s|__NODE_B_UART__|$run/node_b.uart.log|g" \
    "$ROOT/renode/two-node.resc.in" >"$run/two-node.resc"
  # The console is held open for a bounded interval because Zephyr's initiator
  # deliberately exposes a missing TX completion as a model capability result.
  (sleep 20; echo quit) | "$RENODE_BIN" --disable-xwt --console \
    --execute "include @$run/two-node.resc" >"$run/renode.log" 2>&1
}

build_pair aloha aloha.conf
run_pair aloha
build_pair ack ack.conf
run_pair ack
build_pair csma csma.conf
run_pair csma

grep -q 'B_RX_OK seq=7 payload=UIM-REQ' "$OUT/run-aloha/node_b.uart.log"
grep -q 'B_TX_START seq=8 payload=UIM-RSP' "$OUT/run-aloha/node_b.uart.log"
grep -q 'A_SENDING' "$OUT/run-aloha/node_a.uart.log"
if grep -q 'A_TX_DONE' "$OUT/run-aloha/node_a.uart.log"; then
  echo 'Unexpected TX completion observed; update the expected model result.' >&2
  exit 1
fi
if grep -q 'A_RX_OK seq=8 payload=UIM-RSP' "$OUT/run-aloha/node_a.uart.log"; then
  echo 'OBSERVED: ALOHA request/response is bidirectional.'
else
  echo 'MODEL_LIMITATION: ALOHA reverse response was not observed.'
fi
grep -q 'B_RX_OK seq=7 payload=UIM-REQ' "$OUT/run-ack/node_b.uart.log"
grep -q 'B_TX_START seq=8 payload=UIM-RSP' "$OUT/run-ack/node_b.uart.log"
grep -q 'A_SENDING' "$OUT/run-ack/node_a.uart.log"
if grep -q 'A_TX_DONE' "$OUT/run-ack/node_a.uart.log"; then
  echo 'Unexpected ACK-profile TX completion observed; update expected result.' >&2
  exit 1
fi
if grep -q 'A_RX_OK seq=8 payload=UIM-RSP' "$OUT/run-ack/node_a.uart.log"; then
  echo 'OBSERVED: ACK-request profile delivered a reverse response.'
else
  echo 'MODEL_LIMITATION: ACK-request profile reverse response was not observed.'
fi
grep -Eq 'CCAEDTHRES|CCABusy|CCAIdle' "$OUT/run-csma/renode.log"
if grep -q 'B_RX_OK' "$OUT/run-csma/node_b.uart.log"; then
  echo 'CSMA run delivered a frame; update the expected model result.' >&2
  exit 1
fi
printf '%s\n' \
  'REPRODUCED: ALOHA without ACK request delivers the request PSDU to node B; node A TX completion is absent.' \
  'REPRODUCED: ALOHA with ACK-request FCF delivers the request PSDU to node B; ACK/TX completion remains unobservable.' \
  'REPRODUCED: CSMA-CA does not deliver the frame; Renode reports unhandled CCA registers.'
