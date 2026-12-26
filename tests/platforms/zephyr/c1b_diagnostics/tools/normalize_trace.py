#!/usr/bin/env python3
"""Normalize multi-node C1B UART sidecars into stable JSONL identities."""
from __future__ import annotations
import argparse
from collections import defaultdict
import hashlib
import json
from pathlib import Path
import re
from check_wireless import decode, is_ack

CORE = re.compile(r"C1B_EVENT i=(\d+) cycle=(\d+) stage=(\d+) src=(\d+) dst=(\d+) gen=(\d+) seq=(\d+) len=(\d+) hash=(\d+)")
RADIO = re.compile(r"C1B_RADIO i=(\d+) cycle=(\d+) attempt=(\d+) channel=(\d+) state=(\d+) kind=(\d+)(?: event=([^ ]+))? result=(-?\d+) bytes=([0-9a-f]*)")
FRAG = re.compile(r"C1B_FRAG i=(\d+) cycle=(\d+) dispatch=(\d+) size=(\d+) tag=(\d+) offset=(\d+) len=(\d+) verdict=(-?\d+)(?: outlen=(\d+))? src=([0-9a-f]*) dst=([0-9a-f]*)")
STATUS = re.compile(r"framehash=(\d+) rc=(-?\d+) errno=(\d+) localport=(\d+) peerport=(\d+) local=([0-9a-f]{32}) peer=([0-9a-f]{32})")
RINGS = {
    "core": (re.compile(r"C1B_TRACE_BEGIN capacity=(\d+) peak=(\d+) dropped=(\d+) count=(\d+) rc=(-?\d+)"),
             re.compile(r"C1B_TRACE_END count=(\d+) dropped=(\d+)")),
    "radio": (re.compile(r"C1B_RADIO_BEGIN capacity=(\d+) count=(\d+) dropped=(\d+) rc=(-?\d+)"),
              re.compile(r"C1B_RADIO_END count=(\d+) dropped=(\d+)")),
    "fragment": (re.compile(r"C1B_FRAG_BEGIN capacity=(\d+) peak=(\d+) count=(\d+) dropped=(\d+)"),
                 re.compile(r"C1B_FRAG_END count=(\d+) dropped=(\d+)")),
}

def mac_frame_id(run_id: str, decoded: dict, raw: str) -> str:
    digest=hashlib.sha256(bytes.fromhex(raw)).hexdigest()[:16]
    return f"{run_id}:{decoded['source']:04x}:{decoded['destination']:04x}:{decoded['dsn']:02x}:{decoded['fcf']:04x}:{digest}"

def normalize(run_id: str, inputs: dict[str, str]) -> list[dict]:
    rows = []
    core_events = {}
    radio_events = {}
    node_id = {"A": "uim-node-a", "B": "uim-node-b"}
    for node, text in inputs.items():
        core_rows = []
        log_lines = text.splitlines()
        for m in CORE.finditer(text):
            i, cycle, stage, src, dst, gen, seq, length, phash = map(int, m.groups())
            line = next(x for x in log_lines if x.startswith(f"C1B_EVENT i={i} "))
            status = STATUS.search(line)
            framehash = int(status[1]) if status else None
            mid = f"{src:016x}:{gen}:{seq}"
            dg = f"{run_id}:{mid}:{framehash}" if framehash is not None else f"{run_id}:{mid}"
            kind = {1:"CORE_MESSAGE",2:"UDP_TX",3:"UDP_RX",4:"CORE_DELIVER",5:"CORE_RECEIVE",
                    6:"UDP_TX_ERROR",7:"UDP_RX_ERROR",8:"CORE_SEND_ERROR"}.get(stage,"UNKNOWN")
            e = dict(run_id=run_id,node_id=node_id[node],event_id=f"{node}:core:{i}",
                     seq=i,cycle=cycle,event=kind,message_id=mid,datagram_id=dg,
                     source_locator=f"{src:016x}",destination_locator=f"{dst:016x}",
                     session_generation=gen,sequence=seq,payload_hash=f"{phash:08x}",length=length,frame_hash=framehash)
            if stage in (2,3) and status:
                e.update(rc=int(status[2]),errno=int(status[3]),
                         source_endpoint=status[6],destination_endpoint=status[7],
                         source_port=int(status[4]),destination_port=int(status[5]))
            core_rows.append(e)
            core_events[(node, stage, src, dst, gen, seq)] = e
            rows.append(e)
        radio_rows=[]
        for m in RADIO.finditer(text):
            i,cycle,attempt,channel,state,kind,event,result,raw=m.groups()
            i,cycle,attempt,channel,state,kind,result=map(int,(i,cycle,attempt,channel,state,kind,result))
            decoded=decode(bytes.fromhex(raw)) if raw else None
            radio_rows.append(dict(i=i,cycle=cycle,attempt=attempt,channel=channel,state=state,
                                   kind=kind,event=event,result=result,raw=raw,decoded=decoded))
        tx_by_attempt={}
        core_by_lowpan={}
        for r in radio_rows:
            if r["kind"] == 11 and r["decoded"]:
                d=r["decoded"]
                frame_id=mac_frame_id(run_id,d,r["raw"])
                msg=next((e for e in core_rows if e["event"]=="UDP_TX" and
                          d.get("message_id")==[int(e["source_locator"],16),int(e["destination_locator"],16),
                                                e["session_generation"],e["sequence"]]),None)
                if msg and d.get("fragment"):
                    core_by_lowpan[(d["source"],d["destination"],d["size"],d["tag"])] = msg
                if msg is None and d.get("fragment"):
                    msg=core_by_lowpan.get((d["source"],d["destination"],d["size"],d["tag"]))
                tx_by_attempt[r["attempt"]]=(frame_id,d,msg)
        for attempt_key,(frame_id,d,msg) in list(tx_by_attempt.items()):
            if msg is None and d.get("fragment"):
                related=[x[2] for x in tx_by_attempt.values() if x[2] is not None and x[1].get("fragment")
                         and all(x[1].get(k)==d.get(k) for k in ("source","destination","size","tag"))]
                if len(related)==1:
                    tx_by_attempt[attempt_key]=(frame_id,d,related[0])
        for r in radio_rows:
            frame_info=tx_by_attempt.get(r["attempt"])
            decoded=r["decoded"]
            frame_id=frame_info[0] if frame_info else None
            if r["kind"]==11 and decoded:
                d=decoded
                frame_id=mac_frame_id(run_id,d,r["raw"])
            elif r["kind"]==22 and decoded:
                d=decoded
                frame_id=mac_frame_id(run_id,d,r["raw"])
            event={1:"ACK_GENERATED",2:"ACK_SUBMITTED",3:"ACK_ARM_RETURN",
                   4:"ACK_TX_START",5:"ACK_TX_COMPLETE",6:"CCA_IDLE",7:"CCA_BUSY",
                   8:"ACK_RX_START",9:"ACK_RX_CALLBACK",10:"ACK_REJECTED",
                   11:"MAC_TX_REQUEST",12:"ACK_TIMEOUT",13:"MAC_TX_COMPLETE",
                   14:"ACK_RX_COMPLETE",15:"MAC_TX_ERROR",16:"CCA_RESULT",
                   17:"BACKOFF_START",18:"BACKOFF_END",19:"BACKOFF_WAIT",
                   20:"MAC_TX_START",21:"MAC_TX_FRAME_COMPLETE",22:"MAC_RX_FRAME",
                   23:"TX_ARM_CALL",24:"TX_ARM_RETURN"}.get(r["kind"],"RADIO_EVENT")
            if r["kind"]==16: event="CCA_IDLE" if r["result"] else "CCA_BUSY"
            e=dict(run_id=run_id,node_id=node_id[node],event_id=f"{node}:radio:{r['i']}",
                   seq=r["i"],cycle=r["cycle"],event=event,
                   frame_id=frame_id,result=r["result"],radio_state=r["state"],channel=r["channel"],
                   raw_frame=r["raw"])
            if r["attempt"] > 0 and r["kind"] not in {1,2,3,4,5,22}:
                e["attempt_id"] = f"{run_id}:{node}:{r['attempt']}"
            if decoded:
                e.update(dsn=decoded.get("dsn"),fcf=decoded.get("fcf"),
                         mac_source=decoded.get("source"),mac_destination=decoded.get("destination"),
                         frame_length=decoded.get("length"))
            if r["kind"] in {1,2,3,4,5,14} and r["raw"] and len(r["raw"]) >= 6:
                e.setdefault("dsn",int(r["raw"][4:6],16))
            if event=="MAC_TX_REQUEST" and decoded:
                e["ack_requested"]=bool(decoded["fcf"] & 0x20)
                e["direction"]="tx"
            elif event=="ACK_ARM_RETURN":
                e["accepted"]=bool(r["result"])
            elif event in {"ACK_GENERATED","ACK_SUBMITTED","ACK_ARM_RETURN","ACK_TX_START","ACK_TX_COMPLETE"} and r["raw"]:
                e["ack_raw"]=r["raw"]
            elif event=="ACK_RX_COMPLETE" and decoded:
                e["ack_dsn"]=decoded.get("dsn")
            if frame_info and frame_info[2]:
                e.update(datagram_id=frame_info[2]["datagram_id"],
                         message_id=frame_info[2]["message_id"],
                         sixlowpan_datagram_id=frame_info[2].get("sixlowpan_datagram_id"))
            rows.append(e)
            radio_events[(node,r["i"])]=e
        frag_matches = list(FRAG.finditer(text))
        for m in frag_matches:
            i,cycle,dispatch,size,tag,offset,length,verdict,outlen,src,dst=m.groups()
            frag_event=dict(run_id=run_id,node_id=node_id[node],event_id=f"{node}:frag:{i}",seq=int(i),
                cycle=int(cycle),event="FRAG1_RX" if int(dispatch)==0xc0 else "FRAGN_RX",
                datagram_id=f"{run_id}:lowpan:{int(src or '0',16):04x}:{int(dst or '0',16):04x}:{size}:{tag}",
                fragment_tag=int(tag),datagram_size=int(size),fragment_offset=int(offset),
                wire_payload_length=int(length),verdict={0:"NET_OK",1:"NET_CONTINUE",2:"NET_DROP"}.get(int(verdict),"UNKNOWN"),
                source=src,destination=dst,byte_offset=int(offset),direction="rx")
            if outlen is not None:
                frag_event["reassembled_length"]=int(outlen)
            rows.append(frag_event)
            if int(verdict)==1:
                rows.append(dict(run_id=run_id,node_id=node_id[node],event_id=f"{node}:reassembly:{i}",
                    seq=int(i),event="REASSEMBLY_COMPLETE",datagram_id=frag_event["datagram_id"],
                    fragment_tag=int(tag),datagram_size=int(size),reassembled_length=int(outlen) if outlen else None,
                    parent_event_id=frag_event["event_id"]))
            elif int(verdict)==2:
                rows.append(dict(run_id=run_id,node_id=node_id[node],event_id=f"{node}:reassembly:{i}",
                    seq=int(i),event="REASSEMBLY_FAILED",datagram_id=frag_event["datagram_id"],
                    fragment_tag=int(tag),datagram_size=int(size),parent_event_id=frag_event["event_id"]))
        observed={"core":len(core_rows),"radio":len(radio_rows),"fragment":len(frag_matches)}
        for ring,(start_re,end_re) in RINGS.items():
            starts=list(start_re.finditer(text)); ends=list(end_re.finditer(text)); issues=[]
            capacity=peak=count=dropped=None
            if len(starts)!=1 or len(ends)!=1:
                issues.append(f"expected one {ring} ring boundary pair, got {len(starts)} starts/{len(ends)} ends")
            elif ring=="core":
                capacity,peak,dropped,count,rc=map(int,starts[0].groups())
                end_count,end_dropped=map(int,ends[0].groups())
            elif ring=="radio":
                capacity,count,dropped,rc=map(int,starts[0].groups()); peak=count
                end_count,end_dropped=map(int,ends[0].groups())
            else:
                capacity,peak,count,dropped=map(int,starts[0].groups())
                end_count,end_dropped=map(int,ends[0].groups())
            if len(starts)==1 and len(ends)==1:
                if dropped or end_dropped: issues.append(f"{ring} ring dropped records")
                if count!=end_count or dropped!=end_dropped: issues.append(f"{ring} ring start/end counts differ")
                if count!=observed[ring]: issues.append(f"{ring} ring count {count} != parsed {observed[ring]}")
                if capacity is not None and (count>capacity or (peak is not None and peak>capacity)):
                    issues.append(f"{ring} ring occupancy exceeds capacity")
            rows.append(dict(run_id=run_id,node_id=node_id[node],
                event_id=f"{node}:ring:{ring}",event="RING_STATUS",ring=ring,
                capacity=capacity,peak=peak,count=count,dropped=dropped,
                valid=not issues,issues=issues))
    # Attach Core, UDP and MAC records by stable message/frame identity.
    for (node,stage,src,dst,gen,seq), current in list(core_events.items()):
        if stage == 2:
            parent = core_events.get((node,1,src,dst,gen,seq))
            if parent: current["parent_event_id"] = parent["event_id"]
        elif stage == 3:
            tx = core_events.get(("B" if node=="A" else "A",2,src,dst,gen,seq))
            if tx and tx.get("frame_hash")==current.get("frame_hash"):
                current["parent_event_id"] = tx["event_id"]
                current["parent_node_id"] = tx["node_id"]
        elif stage == 4:
            rx = core_events.get((node,3,src,dst,gen,seq))
            if rx: current["parent_event_id"] = rx["event_id"]
        elif stage == 5:
            deliver = core_events.get((node,4,src,dst,gen,seq))
            if deliver: current["parent_event_id"] = deliver["event_id"]
    tx_frames = [(node,e) for (node,_),e in radio_events.items()
                 if e["event"]=="MAC_TX_REQUEST" and e.get("frame_id")]
    tx_by_frame = defaultdict(list)
    for _, e in tx_frames:
        tx_by_frame[e["frame_id"]].append(e)
    for node,tx in tx_frames:
        if tx.get("message_id"):
            core_tx=next((e for e in core_events.values() if e.get("event")=="UDP_TX"
                          and e.get("node_id")==tx["node_id"] and e.get("message_id")==tx["message_id"]
                          and e.get("datagram_id")==tx.get("datagram_id")),None)
            if core_tx:
                tx["parent_event_id"]=core_tx["event_id"]
    rx_mac = [e for e in radio_events.values() if e["event"] == "MAC_RX_FRAME"]
    frag_rows = [e for e in rows if e["event"] in {"FRAG1_RX", "FRAGN_RX"}]
    for frag in frag_rows:
        try:
            src, dst = int(frag["source"],16), int(frag["destination"],16)
        except (TypeError, ValueError):
            continue
        matches = []
        for mac in rx_mac:
            d = decode(bytes.fromhex(mac["raw_frame"])) if mac.get("raw_frame") else None
            if mac.get("node_id") == frag["node_id"] and d and d.get("fragment") and d.get("source") == src and d.get("destination") == dst \
                    and d.get("tag") == frag["fragment_tag"] and d.get("size") == frag["datagram_size"] \
                    and d.get("offset") == frag["fragment_offset"]:
                matches.append((mac,d))
        if len(matches) == 1:
            mac, _ = matches[0]
            frag["mac_frame_id"] = mac["frame_id"]
            requests = tx_by_frame.get(mac["frame_id"], [])
            if len(requests) == 1:
                request = requests[0]
                frag["datagram_id"] = request.get("datagram_id", frag["datagram_id"])
                frag["message_id"] = request.get("message_id")
                frag["sixlowpan_datagram_id"] = request.get("sixlowpan_datagram_id")
                frag["parent_event_id"] = request["event_id"]
                frag["parent_node_id"] = request["node_id"]
                frag["tx_attempt_id"] = request.get("attempt_id")
                frag["association_status"] = "unique_tx_attempt"
            elif len(requests) > 1:
                datagram_ids = {x.get("datagram_id") for x in requests}
                message_ids = {x.get("message_id") for x in requests}
                lowpan_ids = {x.get("sixlowpan_datagram_id") for x in requests}
                if len(datagram_ids) == 1:
                    frag["datagram_id"] = next(iter(datagram_ids))
                if len(message_ids) == 1:
                    frag["message_id"] = next(iter(message_ids))
                if len(lowpan_ids) == 1:
                    frag["sixlowpan_datagram_id"] = next(iter(lowpan_ids))
                frag["tx_attempt_candidates"] = sorted(x.get("attempt_id") for x in requests)
                frag["association_status"] = "ambiguous_tx_attempt"
            frag["fragment_id"] = f"{frag['datagram_id']}:{frag['fragment_tag']}:{frag['fragment_offset']}"
        elif len(matches) > 1:
            frag["association_candidates"] = len(matches)
    for node, request in tx_frames:
        d = decode(bytes.fromhex(request["raw_frame"])) if request.get("raw_frame") else None
        if not d or not d.get("fragment"):
            continue
        sixlowpan_id=f"{run_id}:6lowpan:{d['source']:04x}:{d['destination']:04x}:{d['size']}:{d['tag']}"
        request["sixlowpan_datagram_id"]=sixlowpan_id
        if request.get("datagram_id"):
            for core_tx in core_events.values():
                if core_tx.get("event")=="UDP_TX" and core_tx.get("datagram_id")==request["datagram_id"]:
                    core_tx["sixlowpan_datagram_id"]=sixlowpan_id
        rows.append(dict(run_id=request["run_id"], node_id=request["node_id"],
            event_id=f"{node}:frag-tx:{request['seq']}", seq=request["seq"],
            event="FRAG1_TX" if d["fragment"]=="first" else "FRAGN_TX",
            frame_id=request["frame_id"], mac_frame_id=request["frame_id"],
            attempt_id=request.get("attempt_id"), datagram_id=request.get("datagram_id"),
            message_id=request.get("message_id"), sixlowpan_datagram_id=sixlowpan_id,
            parent_event_id=request["event_id"],
            fragment_tag=d["tag"],
            datagram_size=d["size"], byte_offset=d["offset"], payload_length=None, direction="tx"))
    for (node,_),e in radio_events.items():
        if e["event"] in {"ACK_GENERATED","ACK_SUBMITTED","ACK_ARM_RETURN","ACK_TX_START","ACK_TX_COMPLETE"}:
            dsn = e.get("dsn")
            candidates = [(n,t) for n,t in tx_frames if n != node and t.get("dsn")==dsn
                          and t.get("ack_requested")]
            if len(candidates)==1:
                _, tx = candidates[0]
                e["ack_for_frame_id"] = tx["frame_id"]
                e["ack_id"] = f"{run_id}:{tx['attempt_id']}:ack:{dsn:02x}"
                e["datagram_id"] = tx.get("datagram_id")
        if e["event"] in {"ACK_RX_COMPLETE","ACK_RX_START","ACK_REJECTED","ACK_TIMEOUT"}:
            tx = next((t for n,t in tx_frames if n==node and t["attempt_id"]==e["attempt_id"]),None)
            if tx:
                e["frame_id"],e["dsn"],e["ack_requested"] = tx["frame_id"],tx.get("dsn"),tx.get("ack_requested")
                e["datagram_id"] = tx.get("datagram_id")
                if e["event"]=="ACK_RX_COMPLETE":
                    ack_dsn = int(e["raw_frame"][4:6],16) if len(e["raw_frame"])>=6 else None
                    e["ack_dsn"] = ack_dsn
    request_by_attempt={(node,e.get("attempt_id")):e for node,e in tx_frames}
    for (node,_),e in radio_events.items():
        request=request_by_attempt.get((node,e.get("attempt_id"))) if e.get("attempt_id") else None
        if request and e is not request:
            e["parent_event_id"]=request["event_id"]
        if e["event"]=="MAC_TX_REQUEST" and e.get("ack_requested"):
            rows.append(dict(run_id=e["run_id"],node_id=e["node_id"],
                event_id=f"{node}:ack-requested:{e['seq']}",seq=e["seq"],cycle=e.get("cycle"),
                event="ACK_REQUESTED",frame_id=e.get("frame_id"),attempt_id=e.get("attempt_id"),
                dsn=e.get("dsn"),datagram_id=e.get("datagram_id"),message_id=e.get("message_id"),
                parent_event_id=e["event_id"]))
    for node,tx in tx_frames:
        peers=[e for e in radio_events.values() if e.get("ack_for_frame_id")==tx["frame_id"]
               and e.get("dsn")==tx.get("dsn")]
        if tx.get("ack_requested") and len(peers)==1:
            ack_id=peers[0].get("ack_id")
            tx["ack_id"]=ack_id
            for e in rows:
                if e.get("event")=="ACK_REQUESTED" and e.get("parent_event_id")==tx["event_id"]:
                    e["ack_id"]=ack_id
            for (peer_node,_),e in radio_events.items():
                if e.get("attempt_id")==tx.get("attempt_id") and e.get("node_id")==tx.get("node_id") \
                        and e["event"] in {"ACK_TIMEOUT","ACK_DSN_MATCH","ACK_DSN_MISMATCH","ACK_RX_START","ACK_RX_CALLBACK","ACK_REJECTED"}:
                    e["ack_id"]=ack_id
            peers.sort(key=lambda x:x.get("seq",-1))
            previous=tx
            for phase in ("ACK_GENERATED","ACK_SUBMITTED","ACK_ARM_RETURN","ACK_TX_START","ACK_TX_COMPLETE"):
                matches=[x for x in peers if x["event"]==phase]
                if len(matches)==1:
                    matches[0]["parent_event_id"]=previous["event_id"]
                    matches[0]["parent_node_id"]=previous["node_id"]
                    previous=matches[0]
    # Keep the observed receive-completion event and emit a separate semantic
    # DSN result. Consumers can then distinguish missing RX from mismatch.
    for (node, _), e in list(radio_events.items()):
        if e["event"] != "ACK_RX_COMPLETE":
            continue
        matched = e.get("ack_dsn") == e.get("dsn")
        rows.append(dict(e, event_id=f"{e['event_id']}:dsn",
                         event="ACK_DSN_MATCH" if matched else "ACK_DSN_MISMATCH",
                         parent_event_id=e.get("event_id"), parent_node_id=e.get("node_id")))
    for mac in radio_events.values():
        if mac["event"]=="MAC_RX_FRAME" and mac.get("frame_id"):
            peers=[tx for node,tx in tx_frames if node!=mac["node_id"] and tx.get("frame_id")==mac["frame_id"]]
            if len(peers)==1:
                mac["parent_event_id"]=peers[0]["event_id"]
                mac["parent_node_id"]=peers[0]["node_id"]
    core_tx_by_id={e["datagram_id"]:e for e in core_events.values() if e.get("event")=="UDP_TX"}
    udp_rx_events=[e for e in core_events.values() if e.get("event")=="UDP_RX"]
    for rx in udp_rx_events:
        parent=next((x for x in core_tx_by_id.values() if x["event_id"]==rx.get("parent_event_id")),None)
        if parent:
            rx["sixlowpan_datagram_id"]=parent.get("sixlowpan_datagram_id",f"{run_id}:6lowpan:{parent['datagram_id']}")
    for tx in core_tx_by_id.values():
        lowpan=tx.get("sixlowpan_datagram_id",f"{run_id}:6lowpan:{tx['datagram_id']}")
        tx["sixlowpan_datagram_id"]=lowpan
        rows.append(dict(run_id=run_id,node_id=tx["node_id"],event_id=f"{tx['node_id']}:datagram:{tx['seq']}",
            seq=tx["seq"],event="DATAGRAM",datagram_id=tx["datagram_id"],
            sixlowpan_datagram_id=lowpan,message_id=tx["message_id"],length=tx.get("length"),
            payload_hash=tx.get("payload_hash"),parent_event_id=tx["event_id"]))
        for mac in radio_events.values():
            if mac.get("datagram_id")==tx["datagram_id"]:
                mac["sixlowpan_datagram_id"]=lowpan
        for fragment in rows:
            if fragment.get("datagram_id")==tx["datagram_id"] and fragment.get("event") in {"FRAG1_RX","FRAGN_RX","FRAG1_TX","FRAGN_TX"}:
                fragment["sixlowpan_datagram_id"]=lowpan
    return rows

def main():
    p=argparse.ArgumentParser()
    p.add_argument("--run-id",required=True)
    p.add_argument("--a",type=Path,required=True);p.add_argument("--b",type=Path,required=True)
    p.add_argument("--output",type=Path,required=True)
    args=p.parse_args()
    rows=normalize(args.run_id,{"A":args.a.read_text(errors="replace"),"B":args.b.read_text(errors="replace")})
    args.output.write_text("".join(json.dumps(x,sort_keys=True)+"\n" for x in rows))
    print(json.dumps({"run_id":args.run_id,"records":len(rows),"output":str(args.output)}))

if __name__=="__main__": main()
