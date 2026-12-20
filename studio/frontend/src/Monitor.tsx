import { useState, useEffect } from "react";
import type { StudioState } from "./api";

type Row = {
  id: number;
  saved: string;
  status: string;
  scenario_id: string;
  seed: string;
  event_count: number;
};
type Stored = StudioState & {
  build: { checkout: string; worker_sha256: string };
  events_truncated: boolean;
};
const metrics: Record<string, string> = {
  tasks_succeeded: "成功任务",
  tasks_failed: "失败任务",
  tasks_unknown: "未知任务",
  frames_accepted: "接收帧",
  frames_delivered: "交付帧",
  frames_dropped: "丢弃帧",
  temperature_mean_millic: "温度均值 · m°C",
  humidity_mean_milli_percent: "湿度均值 · m%",
  pressure_mean_pa: "气压均值 · Pa",
};
function Result({ record }: { record: StudioState }) {
  return (
    <>
      {record.result && (
        <dl>
          {Object.entries(metrics).map(([key, label]) => (
            <div key={key}>
              <dt>{label}</dt>
              <dd>{String(record.result?.[key] ?? "未知")}</dd>
            </div>
          ))}
        </dl>
      )}
      <div className="scroll">
        <table>
          <thead>
            <tr>
              <th>序号</th>
              <th>虚拟时间 ns</th>
              <th>事件</th>
              <th>详情</th>
            </tr>
          </thead>
          <tbody>
            {record.events
              .slice(-256)
              .reverse()
              .map((e) => (
                <tr key={String(e.seq)}>
                  <td>{String(e.seq)}</td>
                  <td>{String(e.time_ns)}</td>
                  <td>{String(e.kind)}</td>
                  <td>
                    <details>
                      <summary>查看</summary>
                      {JSON.stringify(e)}
                    </details>
                  </td>
                </tr>
              ))}
          </tbody>
        </table>
      </div>
    </>
  );
}
export function Monitor({
  state,
  online,
}: {
  state: StudioState | null;
  online: boolean;
}) {
  const [rows, setRows] = useState<Row[]>([]);
  const [before, setBefore] = useState<number>();
  const [selected, setSelected] = useState<number>();
  const [record, setRecord] = useState<Stored>();
  const [failure, setFailure] = useState("");
  useEffect(() => {
    if (!online) return;
    const ctrl = new AbortController();
    setFailure("");
    setRecord(undefined);
    async function read() {
      const url = "/api/experiments";
      const res = await fetch(
        selected
          ? url + "/" + selected
          : url + (before ? "?before=" + before : ""),
        { signal: ctrl.signal },
      );
      if (!res.ok) throw Error();
      const data = await res.json();
      if (!ctrl.signal.aborted) selected ? setRecord(data) : setRows(data);
    }
    read().catch(() => {
      if (!ctrl.signal.aborted) setFailure("无法读取实验记录");
    });
    return () => ctrl.abort();
  }, [online, state?.instance, state?.experiment_id, before, selected]);
  return (
    <>
      {state?.storage_error && <p role="alert">{state.storage_error}</p>}
      {state?.scenario && (
        <article>
          <h2>运行监控 · 最近 256 条事件</h2>
          <Result record={state} />
        </article>
      )}
      <article>
        <h2>实验记录</h2>
        {failure && <p role="alert">{failure}</p>}
        {selected ? (
          <>
            <button onClick={() => setSelected(undefined)}>返回记录列表</button>
            {record && (
              <>
                <h3>
                  #{selected} · {record.scenario?.scenario_id} · {record.status}
                </h3>
                <p>
                  构建 · {record.build.checkout?.slice(0, 12) ?? "未知"} ·
                  随机种子 {record.scenario?.random.seed}
                </p>
                {record.error && <p>{record.error}</p>}
                {record.events_truncated && (
                  <p>归档日志超过 16 MiB，仅保留前段</p>
                )}
                <a href={"/api/experiments/" + selected + "?download=true"}>
                  导出场景、结果与日志 JSON
                </a>
                <Result record={record} />
              </>
            )}
          </>
        ) : (
          <>
            {!rows.length ? (
              <p>暂无实验记录</p>
            ) : (
              <div className="scroll">
                <table>
                  <thead>
                    <tr>
                      <th>场景</th>
                      <th>保存时间 UTC</th>
                      <th>状态</th>
                      <th>事件</th>
                      <th>随机种子</th>
                    </tr>
                  </thead>
                  <tbody>
                    {rows.map((r) => (
                      <tr key={r.id}>
                        <td>
                          <button
                            disabled={!online}
                            onClick={() => setSelected(r.id)}
                          >
                            #{r.id} · {r.scenario_id}
                          </button>
                        </td>
                        <td>{r.saved}</td>
                        <td>{r.status}</td>
                        <td>{r.event_count}</td>
                        <td>{r.seed}</td>
                      </tr>
                    ))}
                  </tbody>
                </table>
              </div>
            )}
            {before && (
              <button onClick={() => setBefore(undefined)}>最新记录</button>
            )}
            {rows.length === 25 && (
              <button onClick={() => setBefore(rows.at(-1)?.id)}>
                更早记录
              </button>
            )}
          </>
        )}
      </article>
    </>
  );
}
