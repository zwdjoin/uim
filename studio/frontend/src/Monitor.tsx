import { useState, useEffect } from "react";
import type { StudioState } from "./api";
import { ExperimentCompare } from "./ExperimentCompare";

type Row = {
  id: number;
  saved: string;
  status: string;
  scenario_id: string;
  seed: string;
  event_count: number;
  evidence_classification: "unknown" | "protected" | "ordinary";
};
type Stored = StudioState & {
  build: { checkout: string; worker_sha256: string };
  events_truncated: boolean;
};
type StorageOverview = {
  database_exists: boolean;
  database_bytes: number;
  page_size: number;
  page_count: number;
  allocated_bytes: number;
  free_bytes: number;
  record_count: number;
  payload_bytes: number;
  event_count: number;
  retention_days: number;
  older_record_count: number;
  older_payload_bytes: number;
  oldest_older_saved: string | null;
  unknown_age_count: number;
  preview_records: {
    id: number;
    saved: string | null;
    scenario_id: string | null;
    status: string | null;
    event_count: number | null;
    payload_bytes: number | null;
    evidence_classification: "unknown" | "protected" | "ordinary";
  }[];
  preview_truncated: boolean;
  unclassified_record_count: number;
  cleanup_eligible_count: number;
  protected_record_count: number;
  cleanup_candidate_bytes: number;
  cleanup_preview_records: {
    id: number;
    saved: string | null;
    scenario_id: string | null;
    status: string | null;
    event_count: number | null;
    payload_bytes: number | null;
    evidence_classification: "ordinary";
  }[];
  cleanup_preview_truncated: boolean;
  cleanup_snapshot_token: string | null;
};
const number = (value: number) => new Intl.NumberFormat("zh-CN").format(value);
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
  const [storage, setStorage] = useState<StorageOverview>();
  const [storageFailure, setStorageFailure] = useState("");
  const [retentionDays, setRetentionDays] = useState(90);
  const [archiveFeedback, setArchiveFeedback] = useState("");
  const [archiveBusy, setArchiveBusy] = useState(false);
  const [refresh, setRefresh] = useState(0);
  const [cleanupFeedback, setCleanupFeedback] = useState("");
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
  }, [
    online,
    state?.instance,
    state?.experiment_id,
    before,
    selected,
    refresh,
  ]);
  useEffect(() => {
    if (!online) return;
    const ctrl = new AbortController();
    setStorageFailure("");
    fetch(`/api/experiments/storage?retention_days=${retentionDays}`, {
      signal: ctrl.signal,
    })
      .then(async (response) => {
        if (!response.ok) throw Error();
        return response.json() as Promise<StorageOverview>;
      })
      .then((data) => {
        if (!ctrl.signal.aborted) setStorage(data);
      })
      .catch(() => {
        if (!ctrl.signal.aborted) setStorageFailure("无法读取实验库容量统计");
      });
    return () => ctrl.abort();
  }, [online, state?.experiment_id, retentionDays, refresh]);

  async function restoreArchive(file?: File) {
    if (!file) return;
    setArchiveFeedback("");
    if (file.size > 64 * 1024 * 1024) {
      setArchiveFeedback("归档超过 64 MiB，未导入");
      return;
    }
    setArchiveBusy(true);
    try {
      const response = await fetch("/api/experiments/restore", {
        method: "POST",
        headers: { "Content-Type": "application/json" },
        body: await file.text(),
      });
      const result = await response.json().catch(() => null);
      if (!response.ok) {
        const detail = result?.detail;
        throw Error(typeof detail === "string" ? detail : "归档校验或恢复失败");
      }
      setArchiveFeedback(
        result.status === "already_present"
          ? "该记录已存在，未重复导入"
          : "归档已恢复到当前实验数据库",
      );
      setBefore(undefined);
      setSelected(undefined);
      setRefresh((value) => value + 1);
    } catch (error) {
      setArchiveFeedback(
        error instanceof Error ? error.message : "归档恢复结果未知",
      );
    } finally {
      setArchiveBusy(false);
    }
  }
  async function setClassification(
    id: number,
    classification: "ordinary" | "protected",
  ) {
    if (
      classification === "ordinary" &&
      !window.confirm(
        `请先检查实验 #${id}。仅当它不是测试或验收证据时，才将其标记为普通记录。继续？`,
      )
    )
      return;
    setCleanupFeedback("");
    try {
      const response = await fetch(`/api/experiments/${id}/classification`, {
        method: "POST",
        headers: { "Content-Type": "application/json" },
        body: JSON.stringify({
          classification,
          confirmation:
            classification === "ordinary"
              ? "I reviewed this record and it is not test or acceptance evidence"
              : "",
        }),
      });
      const result = await response.json().catch(() => null);
      if (!response.ok) throw Error(result?.detail ?? "无法更新保护分类");
      setRefresh((value) => value + 1);
    } catch (error) {
      setCleanupFeedback(
        error instanceof Error ? error.message : "保护分类更新失败",
      );
    }
  }
  async function cleanupRecord(id: number) {
    const token = storage?.cleanup_snapshot_token;
    if (
      !token ||
      !window.confirm(`将仅删除普通记录 #${id}。此操作不可撤销，继续？`)
    )
      return;
    setCleanupFeedback("");
    try {
      const response = await fetch(`/api/experiments/${id}`, {
        method: "DELETE",
        headers: { "Content-Type": "application/json" },
        body: JSON.stringify({
          retention_days: retentionDays,
          snapshot_token: token,
          confirmation: `DELETE #${id}`,
        }),
      });
      const result = await response.json().catch(() => null);
      if (!response.ok) throw Error(result?.detail ?? "清理失败，请重新预览");
      setCleanupFeedback(`普通记录 #${id} 已从本地实验库删除`);
      setRefresh((value) => value + 1);
    } catch (error) {
      setCleanupFeedback(
        error instanceof Error ? error.message : "清理结果未知",
      );
      setRefresh((value) => value + 1);
    }
  }
  return (
    <>
      {state?.storage_error && <p role="alert">{state.storage_error}</p>}
      {state?.scenario && (
        <article>
          <h2>运行监控 · 最近 256 条事件</h2>
          <Result record={state} />
        </article>
      )}
      <article aria-label="实验数据生命周期">
        <h2>实验库容量与保留预览</h2>
        {storageFailure && <p role="alert">{storageFailure}</p>}
        {storage && (
          <>
            <dl>
              <div>
                <dt>数据库文件</dt>
                <dd>{number(storage.database_bytes)} B</dd>
              </div>
              <div>
                <dt>已分配页面</dt>
                <dd>{number(storage.allocated_bytes)} B</dd>
              </div>
              <div>
                <dt>空闲页面</dt>
                <dd>{number(storage.free_bytes)} B</dd>
              </div>
              <div>
                <dt>实验记录数</dt>
                <dd data-testid="storage-record-count">
                  {number(storage.record_count)}
                </dd>
              </div>
              <div>
                <dt>记录数据量</dt>
                <dd>{number(storage.payload_bytes)} B</dd>
              </div>
              <div>
                <dt>归档事件总数</dt>
                <dd>{number(storage.event_count)}</dd>
              </div>
            </dl>
            <label>
              模拟保留期限（仅预览，天）
              <input
                type="number"
                min={1}
                max={36500}
                value={retentionDays}
                onChange={(event) => {
                  const value = Number(event.target.value);
                  if (Number.isInteger(value) && value >= 1 && value <= 36500)
                    setRetentionDays(value);
                }}
              />
            </label>
            <p>
              超过 {storage.retention_days} 天：
              {number(storage.older_record_count)}
              条，{number(storage.older_payload_bytes)} B；保护分类未知的记录：
              {number(storage.unclassified_record_count)} 条未知、
              {number(storage.protected_record_count)}{" "}
              条受保护。未知和受保护记录默认保留；仅显式标为普通记录的过期条目可逐条清理：
              {number(storage.cleanup_eligible_count)} 条，
              {number(storage.cleanup_candidate_bytes)} B。
            </p>
            {cleanupFeedback && <p role="status">{cleanupFeedback}</p>}
            {storage.unknown_age_count > 0 && (
              <p role="status">
                {number(storage.unknown_age_count)}{" "}
                条记录缺少可识别时间，保留且不纳入期限预览。
              </p>
            )}
            {storage.preview_records.length > 0 && (
              <div className="scroll">
                <table>
                  <thead>
                    <tr>
                      <th>预览记录</th>
                      <th>保存时间 UTC</th>
                      <th>场景</th>
                      <th>数据量</th>
                      <th>处理</th>
                    </tr>
                  </thead>
                  <tbody>
                    {storage.preview_records.map((row) => (
                      <tr key={row.id}>
                        <td>#{row.id}</td>
                        <td>{row.saved ?? "未知"}</td>
                        <td>{row.scenario_id ?? "未知"}</td>
                        <td>{number(row.payload_bytes ?? 0)} B</td>
                        <td>
                          {row.evidence_classification === "ordinary" ? (
                            <>
                              普通记录 · 可清理
                              <button
                                onClick={() => void cleanupRecord(row.id)}
                              >
                                清理 #{row.id}
                              </button>
                              <button
                                onClick={() =>
                                  void setClassification(row.id, "protected")
                                }
                              >
                                保护
                              </button>
                            </>
                          ) : (
                            <>
                              {row.evidence_classification === "protected"
                                ? "受保护"
                                : "未知，默认保留"}
                              <button
                                onClick={() =>
                                  void setClassification(row.id, "ordinary")
                                }
                              >
                                检查并标为普通
                              </button>
                            </>
                          )}
                        </td>
                      </tr>
                    ))}
                  </tbody>
                </table>
                {storage.preview_truncated && <p>仅显示最早的 25 条预览记录</p>}
              </div>
            )}
            {(storage.cleanup_preview_records ?? []).length > 0 && (
              <div className="scroll">
                <h3>逐条清理候选</h3>
                <p>预览令牌绑定当前全部实验记录；状态变化后必须重新预览。</p>
                <table>
                  <thead>
                    <tr>
                      <th>普通记录</th>
                      <th>保存时间 UTC</th>
                      <th>数据量</th>
                      <th>操作</th>
                    </tr>
                  </thead>
                  <tbody>
                    {(storage.cleanup_preview_records ?? []).map((row) => (
                      <tr key={row.id}>
                        <td>
                          #{row.id} · {row.scenario_id ?? "未知场景"}
                        </td>
                        <td>{row.saved ?? "未知"}</td>
                        <td>{number(row.payload_bytes ?? 0)} B</td>
                        <td>
                          <button onClick={() => void cleanupRecord(row.id)}>
                            清理 #{row.id}
                          </button>
                          <button
                            onClick={() =>
                              void setClassification(row.id, "protected")
                            }
                          >
                            保护
                          </button>
                        </td>
                      </tr>
                    ))}
                  </tbody>
                </table>
                {storage.cleanup_preview_truncated && (
                  <p>仅显示前 25 条清理候选</p>
                )}
              </div>
            )}
            <p>
              {storage.database_exists
                ? "统计直接读取本地 SQLite 文件；预览只读，不会清理记录。"
                : "数据库尚未创建；预览只读，不会创建或清理记录。"}
            </p>
          </>
        )}
      </article>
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
                <a href={"/api/experiments/" + selected + "/archive"}>
                  导出可校验归档
                </a>
                <Result record={record} />
              </>
            )}
          </>
        ) : (
          <>
            <ExperimentCompare rows={rows} online={online} />
            <label>
              导入单条实验归档（最多 64 MiB）
              <input
                type="file"
                accept=".json,application/json"
                aria-label="导入单条实验归档"
                disabled={!online || archiveBusy}
                onChange={(event) => {
                  void restoreArchive(event.target.files?.[0]);
                  event.target.value = "";
                }}
              />
            </label>
            {archiveFeedback && (
              <p role="status" data-testid="archive-feedback">
                {archiveFeedback}
              </p>
            )}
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
                      <th>证据保护</th>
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
                        <td>
                          {r.evidence_classification === "ordinary"
                            ? "普通记录"
                            : r.evidence_classification === "protected"
                              ? "受保护"
                              : "未知，默认保留"}
                          {r.evidence_classification !== "protected" && (
                            <button
                              onClick={() =>
                                void setClassification(r.id, "protected")
                              }
                            >
                              保护
                            </button>
                          )}
                          {r.evidence_classification !== "ordinary" && (
                            <button
                              onClick={() =>
                                void setClassification(r.id, "ordinary")
                              }
                            >
                              检查并标为普通
                            </button>
                          )}
                        </td>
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
