import type { StudioState } from "./api";

type MetricSet = Record<string, number | string | boolean | null | undefined>;
interface CoreDevice {
  index: number;
  id: string;
  online?: boolean;
  sleeping?: boolean;
  capabilities?: string[] | null;
  providers?: string[] | null;
  neighbors?: string[] | null;
  metrics?: MetricSet | null;
  energy?: MetricSet | null;
}
interface Snapshot {
  devices?: CoreDevice[];
  time_ns?: number;
}

function shown(value: unknown): string {
  if (value === undefined || value === null) return "未知";
  if (typeof value === "boolean") return value ? "是" : "否";
  if (Array.isArray(value)) return value.length ? value.join("、") : "无";
  return String(value);
}

function Group({ title, data }: { title: string; data?: MetricSet | null }) {
  if (data == null) return <p>{title}：未知</p>;
  const entries = Object.entries(data);
  return (
    <section>
      <h3>{title}</h3>
      {entries.length ? (
        <dl>
          {entries.map(([key, value]) => (
            <div key={key}>
              <dt>{key}</dt>
              <dd>{shown(value)}</dd>
            </div>
          ))}
        </dl>
      ) : (
        <p>未知</p>
      )}
    </section>
  );
}

export function Inspector({
  state,
  index,
}: {
  state: StudioState;
  index: number;
}) {
  const snapshot = state.snapshot as unknown as Snapshot | null;
  const device = snapshot?.devices?.find((item) => item.index === index);
  return (
    <section aria-label="设备检查器" className="device-inspector">
      <h2>设备检查器</h2>
      {!device ? (
        <p>等待 Worker 提供设备快照</p>
      ) : (
        <>
          <dl>
            <div><dt>Core 设备 ID</dt><dd>{device.id}</dd></div>
            <div><dt>设备序号</dt><dd>{device.index}</dd></div>
            <div><dt>在线</dt><dd>{shown(device.online)}</dd></div>
            <div><dt>休眠</dt><dd>{shown(device.sleeping)}</dd></div>
            <div><dt>Provider 能力</dt><dd>{shown(device.capabilities)}</dd></div>
            <div><dt>Provider ID</dt><dd>{shown(device.providers)}</dd></div>
            <div><dt>Core 邻居</dt><dd>{shown(device.neighbors)}</dd></div>
            <div><dt>快照虚拟时间</dt><dd>{shown(snapshot?.time_ns)} ns</dd></div>
          </dl>
          <Group title="Runtime 与内存指标" data={device.metrics} />
          <Group title="虚拟能源（µJ）" data={device.energy} />
          <p>任务结果按 Core executor 身份未能可靠关联到所选设备，暂不显示设备级归属。</p>
        </>
      )}
    </section>
  );
}
