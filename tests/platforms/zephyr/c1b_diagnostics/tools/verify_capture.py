#!/usr/bin/env python3
"""Correlate receive-side 6LoWPAN observations with captured MAC attempts."""
import argparse
from collections import Counter
import json
from pathlib import Path
import re
from check_wireless import inspect, is_ack

FRAG = re.compile(r"C1B_FRAG i=(\d+) cycle=(\d+) dispatch=(\d+) size=(\d+) tag=(\d+) offset=(\d+) len=(\d+) verdict=(-?\d+)(?: outlen=(-?\d+))? src=([0-9a-f]*) dst=([0-9a-f]*)")
STACK = re.compile(r"C1B_STACK id=(\d+) name=(\S*) size=(\d+) unused=(\d+) rc=(-?\d+)")
RADIO_META = re.compile(r"C1B_RADIO i=(\d+) .*? irq=(\d+) radio_events=(\d+) isr=(\d+)")

def verify(a, b, run_id):
    base = inspect(a, b, run_id)
    problems = list(base["integrity_errors"])
    received, stack, radio_meta = {}, {}, {}
    for node, text in (("A",a),("B",b)):
        for ring in ("TRACE", "RADIO", "FRAG", "STACK"):
            for edge in ("BEGIN", "END"):
                marker = f"C1B_{ring}_{edge}"
                if text.count(marker) != 1:
                    problems.append(f"{node}: missing or duplicate {marker}")
        m = re.search(r"C1B_FRAG_BEGIN capacity=(\d+) peak=(\d+) count=(\d+) dropped=(\d+)",text)
        end = re.search(r"C1B_FRAG_END count=(\d+) dropped=(\d+)",text)
        rows = []
        for x in FRAG.finditer(text):
            row = dict(zip(("i","cycle","dispatch","size","tag","offset","length","verdict"),
                           map(int,x.groups()[:8])))
            row.update(outlen=int(x[9]) if x[9] is not None else None, src=x[10],dst=x[11])
            rows.append(row)
        if not m or not end:
            problems.append(f"{node}: missing fragment ring")
        else:
            cap, peak, count, dropped = map(int,m.groups())
            if dropped or int(end[2]) or count != int(end[1]) or count > peak or peak > cap or [r["i"] for r in rows] != list(range(count)):
                problems.append(f"{node}: fragment ring incomplete")
        received[node] = rows
        sm = re.search(r"C1B_STACK_BEGIN capacity=(\d+) count=(\d+) dropped=(\d+)",text)
        se = re.search(r"C1B_STACK_END count=(\d+) dropped=(\d+)",text)
        sr = [dict(id=int(x[1]),name=x[2],size=int(x[3]),unused=int(x[4]),rc=int(x[5])) for x in STACK.finditer(text)]
        if not sm or not se or int(sm[3]) or int(se[2]) or len(sr) != int(sm[2]) or len(sr) != int(se[1]) or any(r["rc"] or r["unused"] > r["size"] for r in sr):
            problems.append(f"{node}: stack snapshot incomplete")
        stack[node] = sr
        rm = [dict(i=int(x[1]),irq=int(x[2]),events=int(x[3]),isr=int(x[4])) for x in RADIO_META.finditer(text)]
        radio_meta[node] = rm
        if node in base["nodes"] and ([r["i"] for r in rm] != list(range(len(base["nodes"][node]["radio_events"])))
                or any(r["isr"] not in (0,1) or r["events"] > 63 for r in rm)):
            problems.append(f"{node}: missing or invalid RADIO context")
    # Local event order is meaningful within one ring. Cross-node clocks
    # are never used to associate packets.
    for x in base.get("associations", []):
        node = x["node"]
        events = base["nodes"][node]["radio_events"]
        attempts = [e for e in events if e["attempt"] == x["attempt"]]
        starts = [e for e in attempts if e["kind"] == 11]
        if len(starts) != 1:
            problems.append(f"{node}: missing or duplicate TX start")
            continue
        tx = starts[0]
        cca = [e for e in events if e["channel"] == tx["channel"] and e["kind"] in (16,17,18)]
        kinds = [e["kind"] for e in cca]
        if not kinds or kinds[0] != 17 or kinds[-1] != 18 or 16 not in kinds[1:-1] or cca[-1]["i"] >= tx["i"]:
            problems.append(f"{node}: unknown CCA/CSMA ordering")
        terminal = [e for e in attempts if e["kind"] in (12,13,15) and e["raw"] == tx["raw"]]
        if not terminal or any(e["i"] <= tx["i"] for e in terminal):
            problems.append(f"{node}: unknown TX outcome ordering")
        elif [e["kind"] for e in terminal] not in ([12,15], [13]):
            problems.append(f"{node}: duplicate or unexpected TX outcome")
    links = []
    for node, rows in received.items():
        peer = "B" if node == "A" else "A"
        known = {(x["node"], *x["fragment_id"][:4]) for x in base.get("associations",[])
                 if x.get("fragment_id") is not None}
        tx = [f for f in base.get("fragments",[]) if f["node"] == peer and
              (f["node"],f["source"],f["destination"],f["size"],f["tag"]) in known]
        for r in rows:
            # MAC short addresses in this profile are displayed in canonical order
            # at RX and decoded little endian at TX.
            matches = [f for f in tx if f["size"] == r["size"] and f["tag"] == r["tag"]
                       and f["offset"] == r["offset"] and f["source"] == int(r["src"] or "0",16)
                       and f["destination"] == int(r["dst"] or "0",16)
                       and f["length"] - 9 == r["length"]]
            if len(matches) == 1:
                f = matches[0]
                events = base["nodes"][peer]["radio_events"]
                attempt = [e for e in events if e["attempt"] == f["attempt"]]
                raw = next((e["raw"] for e in attempt if e["kind"] == 11), "")
                success = any(e["kind"] == 13 and e["raw"] == raw for e in attempt)
                ack = any(e["kind"] == 14 and is_ack(e["raw"], f["dsn"]) for e in attempt)
                failure = [e["result"] for e in attempt if e["kind"] == 15 and e["raw"] == raw]
                links.append(dict(receiver=node,rx_index=r["i"],sender=peer,attempt=f["attempt"],
                                  size=r["size"],tag=r["tag"],offset=r["offset"],length=r["length"],
                                  dsn=f["dsn"],fcf=f["fcf"],tx_success=success,ack_match=ack,
                                  tx_failure=failure,verdict=r["verdict"]))
            # Other traffic is not assigned to a UIM datagram.
            elif matches:
                problems.append(f"{node}: ambiguous fragment {r['tag']}/{r['offset']}")
        counts = Counter((r["src"],r["dst"],r["size"],r["tag"],r["offset"]) for r in rows)
        if any(n > 1 for n in counts.values()):
            problems.append(f"{node}: duplicate fragment reception")
    for x in base.get("associations",[]):
        if x.get("fragment_id") is None:
            continue
        if not any(l["sender"] == x["node"] and l["attempt"] == x["attempt"] and l["offset"] == 0 for l in links):
            problems.append(f'{x["node"]}: UIM FRAG1 receive not correlated for attempt {x["attempt"]}')
    ack_chains = []
    for x in base.get("associations",[]):
        kinds = x["state_events"]
        peer_kinds = [k for k in x.get("peer_ack_events",[]) if k in (1,2,3,4,5)]
        if not problems and x.get("unique_dsn_candidate") and x.get("ack_arm_results") == [1] and peer_kinds == [1,2,3,4,5] and 13 in kinds and 14 in kinds:
            ack_chains.append(dict(node=x["node"],attempt=x["attempt"],dsn=x["dsn"]))
    reassembled = []
    for node, rows in received.items():
        groups = {}
        for r in rows:
            groups.setdefault((r["src"],r["dst"],r["size"],r["tag"]),[]).append(r)
        for key, group in groups.items():
            offsets = [r["offset"] for r in group]
            linked = [l for l in links if l["receiver"] == node and l["size"] == key[2] and l["tag"] == key[3]]
            if (len(set(offsets)) >= 2 and 0 in offsets and any(r["verdict"] == 1 for r in group)
                    and len(linked) == len(group) and all(l["tx_success"] and l["ack_match"] for l in linked)
                    and not problems and base.get("complete")):
                reassembled.append(dict(receiver=node,key=list(key),offsets=offsets))
    return dict(run_id=run_id, observed_trace_complete=not problems, problems=problems,
                delivery_complete=base.get("complete",False), delivery_errors=base["errors"],
                successful_ack_chains=ack_chains, reassembled_uim_datagrams=reassembled,
                fragment_receive=received, fragment_links=links, stack=stack,
                radio_metadata=radio_meta, associations=base.get("associations",[]),
                ring={n:{k:v for k,v in d.items() if k not in ("radio_events","core")}
                      for n,d in base.get("nodes",{}).items()})

if __name__ == "__main__":
    p=argparse.ArgumentParser()
    p.add_argument("a",type=Path); p.add_argument("b",type=Path)
    p.add_argument("--run-id",required=True)
    args=p.parse_args()
    result=verify(args.a.read_text(),args.b.read_text(),args.run_id)
    print(json.dumps(result,indent=2))
    raise SystemExit(not result["observed_trace_complete"])
