#!/usr/bin/env python3
"""Identity-linked cross-layer trace validator for JSON Lines sidecars."""
from __future__ import annotations
from collections import Counter, defaultdict
import json
from pathlib import Path
from typing import Iterable

KNOWN = {
    "CORE_MESSAGE", "UDP_TX", "UDP_RX", "CORE_DELIVER",
    "DATAGRAM", "FRAG1_TX", "FRAGN_TX", "FRAG1_RX", "FRAGN_RX",
    "MAC_TX_REQUEST", "TX_ARM_CALL", "TX_ARM_RETURN", "MAC_TX_START", "MAC_TX_FRAME_COMPLETE", "MAC_TX_COMPLETE", "MAC_TX_ERROR", "MAC_RX_FRAME",
    "ACK_REQUESTED", "ACK_GENERATED", "ACK_SUBMITTED", "ACK_ARM_RETURN",
    "ACK_TX_START", "ACK_TX_COMPLETE", "ACK_RX_START", "ACK_RX_COMPLETE",
    "ACK_DSN_MATCH", "ACK_DSN_MISMATCH", "ACK_REJECTED", "ACK_TIMEOUT",
    "CCA_IDLE", "CCA_BUSY", "BACKOFF_START", "BACKOFF_END", "RETRY",
    "RETRY_EXHAUSTED", "REASSEMBLY_COMPLETE", "REASSEMBLY_TIMEOUT",
    "REASSEMBLY_FAILED", "RADIO_EVENT", "RING_STATUS", "UDP_TX_ERROR", "UDP_RX_ERROR",
    "CORE_SEND_ERROR", "CORE_RECEIVE", "ACK_RX_CALLBACK", "CCA_RESULT", "BACKOFF_WAIT",
}
TERMINAL_TX = {"MAC_TX_COMPLETE", "MAC_TX_ERROR", "RETRY_EXHAUSTED"}

def load_jsonl(paths: Iterable[str | Path]) -> list[dict]:
    result = []
    for path in paths:
        for line_no, line in enumerate(Path(path).read_text().splitlines(), 1):
            if line.strip():
                row = json.loads(line)
                row["_source"] = f"{path}:{line_no}"
                result.append(row)
    return result

def validate(events: list[dict]) -> dict:
    if not events:
        return _empty("UNKNOWN", "no trace records")
    errors, outcome_failures, incomplete, trace_incomplete, ack_incomplete, ack_errors = [], [], [], [], [], []
    by_id, by_attempt, by_datagram = {}, defaultdict(list), defaultdict(list)
    for e in events:
        required = ("run_id", "node_id", "event_id", "event")
        missing = [k for k in required if not e.get(k)]
        if missing:
            errors.append(f"malformed event missing {','.join(missing)}")
            continue
        if e["event"] not in KNOWN:
            errors.append(f"unknown event {e['event']}")
            continue
        key = (e["run_id"], e["node_id"], e["event_id"])
        if key in by_id:
            errors.append(f"duplicate event id {key}")
        by_id[key] = e
        if e.get("attempt_id"):
            by_attempt[(e["run_id"], e["attempt_id"])].append(e)
        if e.get("datagram_id"):
            by_datagram[(e["run_id"], e["datagram_id"])].append(e)
        if e["event"] == "RING_STATUS" and not e.get("valid", False):
            errors.extend(f"{e.get('node_id')} {e.get('ring')} ring: {x}" for x in e.get("issues", []))
    for e in events:
        parent = e.get("parent_event_id")
        if parent and (e.get("run_id"), e.get("parent_node_id", e.get("node_id")), parent) not in by_id:
            errors.append(f"missing parent {parent} for {e.get('event_id')}")
    tx_outcomes, ack_outcomes, ack_requests, fragments, reassembly, udp, core, delivered = [], [], [], [], [], [], [], []
    fragment_coverage = []
    for key, rows in by_attempt.items():
        rows.sort(key=lambda x: x.get("seq", -1))
        kinds = [x["event"] for x in rows]
        request = next((x for x in rows if x["event"] == "MAC_TX_REQUEST"), None)
        if not request:
            errors.append(f"attempt {key} lacks TX request")
            continue
        starts = [x for x in rows if x["event"] == "MAC_TX_START"]
        terminals = [x for x in rows if x["event"] in TERMINAL_TX]
        arm_calls = [x for x in rows if x["event"] == "TX_ARM_CALL"]
        arm_returns = [x for x in rows if x["event"] == "TX_ARM_RETURN"]
        if len(starts) > 1 or len(terminals) != 1:
            detail=f"attempt {key} lacks unique start/terminal"
            incomplete.append(detail); trace_incomplete.append(detail)
        if len(arm_calls) != 1 or len(arm_returns) != 1:
            detail=f"attempt {key} lacks unique TX arm call/return"
            incomplete.append(detail); trace_incomplete.append(detail)
        if starts and terminals and starts[0].get("seq", -1) >= terminals[0].get("seq", -1):
            errors.append(f"attempt {key} terminal precedes start")
        if arm_calls and arm_returns and starts and not (
                arm_calls[0].get("seq", -1) < arm_returns[0].get("seq", -1) < starts[0].get("seq", -1)):
            errors.append(f"attempt {key} TX arm/start order is invalid")
        frame_id = request.get("frame_id")
        if not frame_id:
            errors.append(f"attempt {key} lacks frame id")
        if request.get("ack_requested"):
            ack_requests.append(request)
            ack = [x for x in rows if x["event"] in {
                "ACK_RX_COMPLETE", "ACK_DSN_MATCH", "ACK_DSN_MISMATCH",
                "ACK_TIMEOUT", "ACK_REJECTED"}]
            ack_outcomes.extend(ack)
            if not ack:
                detail=f"ACK outcome absent for {key}"
                incomplete.append(detail); trace_incomplete.append(detail)
                ack_incomplete.append(detail)
            for a in ack:
                if a.get("frame_id") != frame_id or a.get("dsn") != request.get("dsn"):
                    detail=f"ACK belongs to wrong frame/DSN for {key}"
                    errors.append(detail)
                    ack_errors.append(detail)
            peer = [x for x in events if x.get("ack_for_frame_id") == frame_id
                    and x.get("dsn") == request.get("dsn")]
            if not peer:
                detail=f"peer ACK generation absent for {key}"
                incomplete.append(detail); trace_incomplete.append(detail)
                ack_incomplete.append(detail)
            else:
                peer.sort(key=lambda x: x.get("seq", -1))
                kinds = [x["event"] for x in peer]
                phases = ["ACK_GENERATED", "ACK_SUBMITTED", "ACK_ARM_RETURN", "ACK_TX_START", "ACK_TX_COMPLETE"]
                present = [x for x in phases if x in kinds]
                phase_counts = Counter(kinds)
                duplicates = [phase for phase in phases if phase_counts[phase] > 1]
                arm = next((x for x in peer if x["event"] == "ACK_ARM_RETURN"), None)
                if arm and not arm.get("accepted", False):
                    outcome_failures.append(f"peer ACK submit rejected for {key}")
                elif duplicates:
                    detail=f"peer ACK phase chain has duplicates for {key}: {duplicates}"
                    errors.append(detail)
                    ack_errors.append(detail)
                elif present != phases:
                    detail=f"peer ACK phase chain incomplete for {key}: {present}"
                    incomplete.append(detail); trace_incomplete.append(detail)
                    ack_incomplete.append(detail)
                elif [next(x["seq"] for x in peer if x["event"] == k) for k in phases] != sorted(
                        next(x["seq"] for x in peer if x["event"] == k) for k in phases):
                    detail=f"peer ACK phases out of order for {key}"
                    errors.append(detail)
                    ack_errors.append(detail)
            if any(x["event"] == "ACK_DSN_MISMATCH" for x in ack):
                outcome_failures.append(f"ACK DSN mismatch for {key}")
            if any(x["event"] in ("ACK_TIMEOUT", "ACK_REJECTED") for x in ack):
                outcome_failures.append(f"ACK failed for {key}")
            if any(x["event"] == "ACK_DSN_MATCH" for x in ack):
                required = ("ACK_RX_COMPLETE", "ACK_DSN_MATCH")
                pos = {x["event"]: x.get("seq", -1) for x in rows}
                if any(k not in pos for k in required):
                    detail=f"matched ACK lacks receive completion for {key}"
                    incomplete.append(detail); trace_incomplete.append(detail)
                    ack_incomplete.append(detail)
                if not starts or not terminals or terminals[0]["event"] != "MAC_TX_COMPLETE":
                    detail=f"matched ACK lacks successful TX completion for {key}"
                    incomplete.append(detail); trace_incomplete.append(detail)
                    ack_incomplete.append(detail)
        if terminals:
            tx_outcomes.extend(terminals)
    datagram_results = []
    mac_ids = {x.get("frame_id") for x in events
               if x.get("event") in {"MAC_TX_REQUEST","MAC_TX_START","MAC_TX_COMPLETE","MAC_TX_ERROR","MAC_RX_FRAME"}}
    for key, rows in by_datagram.items():
        rows.sort(key=lambda x: x.get("seq", -1))
        frags = [x for x in rows if x["event"] in {"FRAG1_TX","FRAGN_TX","FRAG1_RX","FRAGN_RX"}]
        fragments.extend(frags)
        if frags:
            tags = {x.get("fragment_tag") for x in frags}
            sizes = {x.get("datagram_size") for x in frags}
            if None in tags or None in sizes or len(tags) != 1 or len(sizes) != 1:
                errors.append(f"fragment identity conflict for {key}")
            for f in frags:
                if not f.get("mac_frame_id"):
                    detail=f"fragment lacks MAC association {f.get('event_id')}"
                    incomplete.append(detail); trace_incomplete.append(detail)
                elif f.get("mac_frame_id") not in mac_ids:
                    errors.append(f"fragment maps to missing MAC frame {f.get('mac_frame_id')}")
            rx = [x for x in frags if x["event"] in {"FRAG1_RX","FRAGN_RX"}]
            size = next(iter(sizes)) if len(sizes) == 1 else None
            ranges = []
            for f in rx:
                start, length = f.get("byte_offset"), f.get("payload_length")
                if start is None or length is None or length <= 0:
                    incomplete.append(f"fragment range not measured for {f.get('event_id')}")
                else:
                    ranges.append((start, start + length, f))
            if size is not None and any(a < 0 or b > size for a,b,_ in ranges):
                outcome_failures.append(f"fragment range outside datagram for {key}")
            ranges.sort(key=lambda x: (x[0], x[1]))
            for prev, current in zip(ranges, ranges[1:]):
                if current[0] < prev[1]:
                    outcome_failures.append(f"overlapping or duplicate fragment range for {key}")
            complete = bool(ranges and size is not None and ranges[0][0] == 0
                            and ranges[-1][1] == size
                            and all(a[1] == b[0] for a,b in zip(ranges,ranges[1:])))
            terminal = [x for x in rows if x["event"] in {
                "REASSEMBLY_COMPLETE","REASSEMBLY_TIMEOUT","REASSEMBLY_FAILED"}]
            observed_complete = next((x for x in terminal if x["event"] == "REASSEMBLY_COMPLETE"), None)
            if observed_complete and observed_complete.get("reassembled_length") == size:
                complete = True
            fragment_coverage.append(complete)
            if any(x["event"] in {"REASSEMBLY_TIMEOUT","REASSEMBLY_FAILED"} for x in terminal):
                outcome_failures.append(f"reassembly failed or timed out for {key}")
            elif not complete:
                incomplete.append(f"fragment byte coverage incomplete for {key}")
            if complete and not any(x["event"] == "REASSEMBLY_COMPLETE" for x in terminal):
                detail=f"complete coverage lacks reassembly verdict for {key}"
                incomplete.append(detail); trace_incomplete.append(detail)
            reassembly.extend(terminal)
        udp.extend(x for x in rows if x["event"] in {"UDP_RX","UDP_TX"})
        core.extend(x for x in rows if x["event"] in {"CORE_MESSAGE","CORE_DELIVER"})
        delivered.extend(x for x in rows if x["event"] == "CORE_DELIVER")
    if errors or outcome_failures:
        status = "FAIL"
    elif incomplete:
        status = "INCOMPLETE"
    elif not tx_outcomes:
        status = "UNKNOWN"
    else:
        status = "PASS"
    trace_status = "FAIL" if errors else "INCOMPLETE" if trace_incomplete else "PASS"
    ack_status = ("UNKNOWN" if not ack_requests else
                  "FAIL" if ack_errors or any("ACK" in x for x in outcome_failures) else
                  "INCOMPLETE" if ack_incomplete else
                  "PASS" if sum(x["event"] == "ACK_DSN_MATCH" for x in ack_outcomes) == len(ack_requests) else
                  "INCOMPLETE")
    fragment_status = ("UNKNOWN" if not fragments else
                       "FAIL" if any("fragment" in x.lower() for x in outcome_failures + errors) else
                       "PASS" if fragment_coverage and all(fragment_coverage) else "INCOMPLETE")
    reassembly_datagrams={x.get("datagram_id") for x in fragments
                          if x["event"] in {"FRAG1_RX","FRAGN_RX"}}
    completed_datagrams={x.get("datagram_id") for x in reassembly
                         if x["event"]=="REASSEMBLY_COMPLETE"}
    delivery_requests = [x for x in core if x["event"] == "CORE_MESSAGE"]
    delivery_status = ("UNKNOWN" if not delivery_requests else
                       "PASS" if all(any(d.get("message_id") == x.get("message_id") for d in delivered)
                                     for x in delivery_requests) else "INCOMPLETE")
    return {
        "status": status,
        "trace_integrity_status": trace_status,
        "ack_status": ack_status,
        "fragment_status": fragment_status,
        "reassembly_status": ("UNKNOWN" if not fragments else
                              "PASS" if reassembly and all(x["event"] == "REASSEMBLY_COMPLETE" for x in reassembly)
                              else "FAIL" if any(x["event"] in {"REASSEMBLY_TIMEOUT","REASSEMBLY_FAILED"} for x in reassembly)
                              else "INCOMPLETE"),
        "core_udp_delivery_status": delivery_status,
        "errors": errors,
        "outcome_failures": outcome_failures,
        "incomplete": incomplete,
        "trace_incomplete": trace_incomplete,
        "trace_integrity_rate": 1.0 if not errors and not trace_incomplete else 0.0,
        "ack_success_rate": _rate(ack_requests, lambda x: any(
            a["event"] == "ACK_DSN_MATCH" and a.get("frame_id") == x.get("frame_id")
            and a.get("dsn") == x.get("dsn") for a in ack_outcomes)),
        "fragment_receive_completeness": _rate(
            fragment_coverage, lambda x: bool(x)) if fragments else None,
        "datagram_reassembly_success_rate": _rate(
            list(reassembly_datagrams), lambda x: x in completed_datagrams),
        "core_udp_delivery_success_rate": _rate(
            [x for x in core if x["event"] == "CORE_MESSAGE"],
            lambda x: any(d.get("message_id") == x.get("message_id") for d in delivered)),
        "tx_outcomes": [x["event"] for x in tx_outcomes],
        "ack_outcomes": [x["event"] for x in ack_outcomes],
        "fragment_events": len(fragments),
        "reassembly_events": [x["event"] for x in reassembly],
        "udp_events": [x["event"] for x in udp],
        "core_events": [x["event"] for x in core],
    }

def _rate(rows, success):
    return None if not rows else sum(bool(success(x)) for x in rows) / len(rows)

def _fragment_rate(rows):
    if not rows:
        return None
    by_dg = defaultdict(list)
    for x in rows:
        by_dg[(x.get("run_id"), x.get("datagram_id"), x.get("direction"))].append(x)
    return sum(bool(v) for v in by_dg.values()) / len(by_dg)

def _empty(status, detail):
    return {"status":status,"errors":[],"incomplete":[detail],"trace_integrity_rate":None,
            "ack_success_rate":None,"fragment_receive_completeness":None,
            "datagram_reassembly_success_rate":None,"core_udp_delivery_success_rate":None}
