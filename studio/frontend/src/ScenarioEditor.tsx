import { useMemo, useState } from "react";
import type { Scenario } from "./api";

type Topology = "chain" | "ring" | "grid" | "star" | "explicit";

function linksFromText(text: string, count: number) {
  if (!text.trim()) throw new Error("自定义拓扑至少需要一条链路");
  const pairs = text.split(",").map((item) => {
    const match = /^\s*(\d+)\s*-\s*(\d+)\s*$/.exec(item);
    if (!match) throw new Error("自定义链路格式应为 0-1, 1-2");
    const first = Number(match[1]);
    const second = Number(match[2]);
    if (first >= count || second >= count || first === second)
      throw new Error("链路设备序号必须在范围内且不能自连");
    return [first, second];
  });
  const unique = new Set(
    pairs.map(([a, b]) => [Math.min(a, b), Math.max(a, b)].join("-")),
  );
  if (unique.size !== pairs.length) throw new Error("自定义链路不能重复");
  return pairs;
}

export function makeScenario(options: {
  id: string;
  count: number;
  topology: Topology;
  columns: number;
  links: string;
  seed: string;
  duration: number;
  period: number;
  latency: number;
}): Scenario {
  const {
    id,
    count,
    topology,
    columns,
    links,
    seed,
    duration,
    period,
    latency,
  } = options;
  if (!/^[A-Za-z0-9][A-Za-z0-9._-]{0,127}$/.test(id))
    throw new Error(
      "场景 ID 需以字母或数字开头，并只使用字母、数字、点、下划线或连字符",
    );
  if (!Number.isInteger(count) || count < 2 || count > 100)
    throw new Error("设备数必须在 2 到 100 之间");
  if (
    topology === "grid" &&
    (!Number.isInteger(columns) || columns < 1 || columns > count)
  )
    throw new Error("网格列数必须在 1 到设备数之间");
  if (!/^\d{1,20}$/.test(seed)) throw new Error("随机种子需为 1 到 20 位数字");
  for (const [name, value] of Object.entries({ duration, period, latency }))
    if (!Number.isSafeInteger(value) || value < 1)
      throw new Error(`${name} 必须是正整数`);
  const explicitLinks =
    topology === "explicit" ? linksFromText(links, count) : undefined;
  return {
    schema_version: 1,
    scenario_id: id,
    random: { algorithm: "pcg32-xsh-rr-v1", seed },
    simulation: {
      initial_time_ns: 0,
      duration_ns: duration,
      period_ns: period,
      time_domain_id: 1,
      epoch_id: 1,
      max_events_per_run: 100000,
    },
    devices: Array.from({ length: count }, (_, index) =>
      index === 0
        ? {
            id: "coordinator-0",
            type: "core",
            capabilities: [],
            resources: { allocator_budget_bytes: 1048576, task_capacity: 16 },
            initial_state: "online",
          }
        : {
            id: `sensor-${String(index).padStart(3, "0")}`,
            type: "temperature_sensor",
            capabilities: ["temperature.v1"],
            resources: { allocator_budget_bytes: 1048576, task_capacity: 16 },
            initial_state: "online",
            initial_temperature_millic: 20000 + index * 250,
            temperature_step_millic: 100,
            temperature_noise_millic: 0,
          },
    ),
    network: {
      topology,
      ...(topology === "grid" ? { grid_columns: columns } : {}),
      ...(explicitLinks ? { links: explicitLinks } : {}),
      latency_ns: latency,
      packet_capacity: 256,
      drop_every_n: 0,
      duplicate_every_n: 0,
      reorder_delay_ns: 0,
    },
    workload: {
      type: "remote_temperature_read_v1",
      task_count: 1,
      concurrency: 1,
    },
    events: [],
    energy: {
      tx_uj_per_frame: 1,
      rx_uj_per_delivered_frame: 1,
      compute_uj_per_host_service: 0,
      idle_power_uw: 0,
      sleep_power_uw: 0,
    },
  };
}

export function ScenarioEditor({
  locked,
  onLoad,
}: {
  locked: boolean;
  onLoad: (scenario: Scenario) => void;
}) {
  const [id, setId] = useState("studio-new-scenario-v1");
  const [count, setCount] = useState(4);
  const [topology, setTopology] = useState<Topology>("chain");
  const [columns, setColumns] = useState(2);
  const [links, setLinks] = useState("0-1, 1-2, 2-3");
  const [seed, setSeed] = useState("20261221");
  const [duration, setDuration] = useState(1100000);
  const [period, setPeriod] = useState(10000);
  const [latency, setLatency] = useState(1);
  const [feedback, setFeedback] = useState("");
  const scenario = useMemo(() => {
    try {
      return makeScenario({
        id,
        count,
        topology,
        columns,
        links,
        seed,
        duration,
        period,
        latency,
      });
    } catch (error) {
      return error instanceof Error ? error : new Error("场景参数无效");
    }
  }, [id, count, topology, columns, links, seed, duration, period, latency]);

  function save() {
    if (scenario instanceof Error) {
      setFeedback(scenario.message);
      return;
    }
    const url = URL.createObjectURL(
      new Blob([JSON.stringify(scenario, null, 2) + "\n"], {
        type: "application/json",
      }),
    );
    const anchor = document.createElement("a");
    anchor.href = url;
    anchor.download = `${scenario.scenario_id}.json`;
    anchor.click();
    URL.revokeObjectURL(url);
    setFeedback("场景 JSON 已导出；加载时仍由 Backend 与 Worker 校验");
  }

  return (
    <details className="scenario-editor">
      <summary>新建场景</summary>
      <div className="editor-fields">
        <label>
          场景 ID
          <input value={id} onChange={(event) => setId(event.target.value)} />
        </label>
        <label>
          设备数（2–100）
          <input
            type="number"
            min={2}
            max={100}
            value={count}
            onChange={(event) => setCount(Number(event.target.value))}
          />
        </label>
        <label>
          拓扑
          <select
            value={topology}
            onChange={(event) => setTopology(event.target.value as Topology)}
          >
            <option value="chain">链式</option>
            <option value="ring">环形</option>
            <option value="grid">网格</option>
            <option value="star">星形</option>
            <option value="explicit">自定义链路</option>
          </select>
        </label>
        {topology === "grid" && (
          <label>
            网格列数
            <input
              type="number"
              min={1}
              max={100}
              value={columns}
              onChange={(event) => setColumns(Number(event.target.value))}
            />
          </label>
        )}
        {topology === "explicit" && (
          <label>
            自定义链路（设备序号）
            <input
              aria-label="自定义链路"
              value={links}
              placeholder="0-1, 1-2"
              onChange={(event) => setLinks(event.target.value)}
            />
          </label>
        )}
        <label>
          随机种子
          <input
            value={seed}
            onChange={(event) => setSeed(event.target.value)}
          />
        </label>
        <label>
          仿真时长 ns
          <input
            type="number"
            min={1}
            value={duration}
            onChange={(event) => setDuration(Number(event.target.value))}
          />
        </label>
        <label>
          仿真周期 ns
          <input
            type="number"
            min={1}
            value={period}
            onChange={(event) => setPeriod(Number(event.target.value))}
          />
        </label>
        <label>
          链路延迟 ns
          <input
            type="number"
            min={1}
            value={latency}
            onChange={(event) => setLatency(Number(event.target.value))}
          />
        </label>
        <div className="editor-actions">
          <button
            disabled={locked || scenario instanceof Error}
            onClick={() => {
              if (scenario instanceof Error) return;
              setFeedback("等待 Backend 与 Worker 校验");
              onLoad(scenario);
            }}
          >
            校验并加载场景
          </button>
          <button disabled={scenario instanceof Error} onClick={save}>
            导出场景 JSON
          </button>
        </div>
        <p role="status" data-testid="scenario-editor-feedback">
          {scenario instanceof Error ? scenario.message : feedback}
        </p>
        <p>新建配置仅作为输入；运行状态始终读取 Worker 返回的真实场景。</p>
      </div>
    </details>
  );
}
