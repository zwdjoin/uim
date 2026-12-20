import { useState, type ReactNode } from "react";
import type { StudioState } from "./api";
import "./topology.css";

interface Device {
  id: string;
  index: number;
  online?: boolean;
  sleeping?: boolean;
  neighbors?: string[] | null;
}
interface Snapshot {
  time_ns: number;
  devices: Device[];
  links: [number, number][] | null;
}

function status(device: Device) {
  if (device.sleeping) return "休眠";
  if (device.online === false) return "离线";
  return device.online ? "在线" : "未知";
}

// A serpentine layout keeps long chains legible without moving nodes on a fault.
function position(index: number, columns: number) {
  const row = Math.floor(index / columns);
  const col = index % columns;
  return {
    x: 25 + 67 * (row % 2 ? columns - col - 1 : col),
    y: 25 + row * 48,
  };
}

export function Topology({
  state,
  children,
}: {
  state: StudioState;
  children?: (index: number) => ReactNode;
}) {
  const [selected, select] = useState(0);
  const [query, search] = useState("");
  const frame = state.snapshot as unknown as Snapshot | null;
  if (!frame)
    return (
      <article>
        <h2>传输拓扑</h2>等待 Worker 提供运行快照
      </article>
    );
  const { devices, links } = frame;
  const device = devices[selected];
  const dense = links && links.length > 250;
  const visible = dense
    ? links.filter((pair) => pair.includes(selected))
    : links;
  const columns = Math.min(10, devices.length);
  const rows = Math.ceil(devices.length / columns);
  const matches = (node: Device) =>
    node.id.toLowerCase().includes(query.trim().toLowerCase());
  const filtered = devices.filter(matches);
  return (
    <article className="topology">
      <div className="map-title">
        <h2>{state.status === "running" ? "实时传输拓扑" : "最近传输快照"}</h2>
        <span>
          {devices.length} 节点 · {links?.length ?? "未知"} 条链路 ·{" "}
          {frame.time_ns.toLocaleString()} ns
        </span>
      </div>
      <div className="map-tools">
        <label>
          筛选设备{" "}
          <input
            type="search"
            value={query}
            onChange={(e) => search(e.target.value)}
            placeholder="设备 ID"
          />
        </label>
        <select
          aria-label="选择设备"
          value={filtered.some((d) => d.index === selected) ? selected : ""}
          onChange={(e) => select(Number(e.target.value))}
        >
          <option value="" disabled>
            {filtered.length ? "选择匹配设备" : "没有匹配设备"}
          </option>
          {filtered.map((node) => (
            <option value={node.index} key={node.index}>
              {node.index} · {node.id}
            </option>
          ))}
        </select>
        <span className="legend">
          在线 · <b>休眠</b> · <em>离线</em>
        </span>
      </div>
      {dense && <small>密集网络仅绘制所选设备的直接链路</small>}
      {links == null && <small>传输链路未知</small>}
      <div className="network">
        <svg
          role="group"
          aria-label="仿真传输网络"
          viewBox={`0 0 ${50 + (columns - 1) * 67} ${50 + (rows - 1) * 48}`}
          style={{ width: 50 + (columns - 1) * 67 }}
        >
          {visible?.map(([a, b]) => {
            const from = position(a, columns),
              to = position(b, columns);
            return (
              <line
                key={a + "-" + b}
                x1={from.x}
                y1={from.y}
                x2={to.x}
                y2={to.y}
                stroke={
                  a === selected || b === selected ? "#0a887d" : "#afc6d6"
                }
                strokeWidth={2}
              />
            );
          })}
          {devices.map((node) => {
            const { x, y } = position(node.index, columns);
            return (
              <g
                key={node.index}
                role="button"
                tabIndex={0}
                aria-label={node.id + " " + status(node)}
                aria-pressed={node.index === selected}
                opacity={matches(node) ? 1 : 0.22}
                transform={`translate(${x},${y})`}
                data-status={status(node)}
                onClick={() => select(node.index)}
                onKeyDown={(e) => {
                  if (e.key === "Enter" || e.key === " ") {
                    e.preventDefault();
                    select(node.index);
                  }
                }}
              >
                <title>
                  {node.id} · {status(node)}
                </title>
                <circle r="15" />
                <text y="4" textAnchor="middle">
                  {node.index}
                </text>
              </g>
            );
          })}
        </svg>
      </div>
      {device && (
        <div className="node-summary">
          <strong>
            {device.id} · {status(device)}
          </strong>
          <span>
            传输直连{" "}
            {links?.filter((pair) => pair.includes(selected)).length ?? "未知"}
          </span>
          <span>Core 认知邻居 {device.neighbors?.length ?? "未知"}</span>
        </div>
      )}
      {device && children?.(selected)}
    </article>
  );
}
