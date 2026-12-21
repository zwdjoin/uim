import { useEffect, useState } from "react";

export interface Scenario {
  scenario_id: string;
  schema_version: number;
  simulation: {
    duration_ns: number;
    initial_time_ns: number;
    period_ns: number;
    time_domain_id: number;
    epoch_id: number;
    max_events_per_run: number;
  };
  random: { algorithm: string; seed: string };
  devices: {
    id: string;
    type: string;
    capabilities: string[];
    initial_state: string;
    resources: { allocator_budget_bytes: number; task_capacity: number };
    initial_temperature_millic?: number;
    temperature_step_millic?: number;
    temperature_noise_millic?: number;
  }[];
  network: {
    topology: string;
    grid_columns?: number;
    links?: number[][];
    latency_ns: number;
    packet_capacity: number;
    drop_every_n: number;
    duplicate_every_n: number;
    reorder_delay_ns: number;
  };
  workload: { type: string; task_count: number; concurrency: number };
  events: {
    kind: string;
    time_ns: number;
    first_device?: number;
    second_device?: number;
  }[];
  energy: {
    tx_uj_per_frame: number;
    rx_uj_per_delivered_frame: number;
    compute_uj_per_host_service: number;
    idle_power_uw: number;
    sleep_power_uw: number;
  };
}

export interface StudioState {
  experiment_id?: number;
  storage_error?: string;
  instance: string;
  generation: number;
  status: string;
  time_ns: number;
  scenario: Scenario | null;
  snapshot: Record<string, unknown> | null;
  events: Record<string, unknown>[];
  result: Record<string, unknown> | null;
  error: string | null;
}

async function request(path: string, body?: string) {
  const response = await fetch("/api/" + path, {
    signal: AbortSignal.timeout(15000),
    ...(body === undefined
      ? {}
      : {
          method: "POST",
          headers: { "Content-Type": "application/json" },
          body,
        }),
  });
  if (!response.ok) {
    const data = await response.json().catch(() => null);
    const issue = data?.detail ?? data?.error ?? response.statusText;
    throw new Error(typeof issue === "string" ? issue : JSON.stringify(issue));
  }
  return response.json();
}

export function useStudio() {
  const [state, setState] = useState<StudioState | null>(null);
  const [online, setOnline] = useState(false);
  const [examples, setExamples] = useState<string[]>([]);
  const [busy, setBusy] = useState(false);
  const [error, setError] = useState("");
  useEffect(() => {
    let closed = false;
    let socket: WebSocket;
    let timer: number;
    let heartbeat: number;
    const connect = () => {
      socket = new WebSocket(
        (location.protocol === "https:" ? "wss://" : "ws://") +
          location.host +
          "/api/ws",
      );
      const watch = () => {
        window.clearTimeout(heartbeat);
        heartbeat = window.setTimeout(() => socket.close(), 5000);
      };
      watch();
      socket.onmessage = (e) => {
        watch();
        if (closed) return;
        try {
          const next = JSON.parse(e.data);
          if (
            typeof next.status !== "string" ||
            !Number.isInteger(next.generation)
          )
            throw Error();
          setState(next);
          setOnline(true);
        } catch {
          socket.close();
        }
      };
      socket.onclose = () => {
        window.clearTimeout(heartbeat);
        if (!closed) {
          setOnline(false);
          timer = window.setTimeout(connect, 1500);
        }
      };
    };
    connect();
    return () => {
      closed = true;
      window.clearTimeout(heartbeat);
      window.clearTimeout(timer);
      socket.close();
    };
  }, []);
  useEffect(() => {
    if (online)
      request("examples")
        .then(setExamples)
        .catch(() => setError("读取示例列表失败，请刷新页面"));
  }, [online]);

  async function send(
    action:
      | "load"
      | "start"
      | "stop"
      | "pause"
      | "resume"
      | "step-event"
      | "step-time",
    source?: string | File,
  ) {
    if (!online || !state || busy) return;
    setBusy(true);
    setError("");
    try {
      let body: string;
      if (action === "load") {
        if (source instanceof File) {
          if (source.size > 4 * 1024 * 1024) throw Error("场景文件超过 4 MiB");
          body = await source.text();
        } else if (source) {
          body = JSON.stringify(
            await request("examples/" + encodeURIComponent(source)),
          );
        } else return;
      } else {
        body = JSON.stringify({
          instance: state.instance,
          generation: state.generation,
          request_id: crypto.randomUUID(),
          ...(action === "step-time" ? { step_ns: 1000 } : {}),
        });
      }
      await request(action, body);
      // Only the authoritative stream determines the displayed outcome.
    } catch (err) {
      setError(
        err instanceof Error && err.name === "Error"
          ? err.message
          : "请求结果未确认，请核对会话状态",
      );
    } finally {
      setBusy(false);
    }
  }
  return { state, online, examples, busy, error, send };
}
