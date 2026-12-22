import { useEffect, useState, type FormEvent } from "react";

type TraceEvent = Record<string, unknown> & { device_ids?: string[] };
type EventPage = {
  record_id: number;
  offset: number;
  limit: number;
  total_matching: number;
  stored_event_count: number;
  event_count: number;
  payload_event_count: number | null;
  events_truncated: boolean | null;
  sequence_order_valid: boolean;
  sequence_gaps: { after: number; before: number; missing: number }[] | null;
  events: TraceEvent[];
  next_offset: number | null;
};

export function EventTrace({ recordId }: { recordId: number }) {
  const [page, setPage] = useState<EventPage>();
  const [offset, setOffset] = useState(0);
  const [refresh, setRefresh] = useState(0);
  const [kindInput, setKindInput] = useState("");
  const [deviceInput, setDeviceInput] = useState("");
  const [fromInput, setFromInput] = useState("");
  const [toInput, setToInput] = useState("");
  const [filters, setFilters] = useState({
    kind: "",
    device: "",
    from: "",
    to: "",
  });
  const [failure, setFailure] = useState("");

  useEffect(() => {
    const controller = new AbortController();
    const query = new URLSearchParams({ offset: String(offset), limit: "100" });
    if (filters.kind) query.set("kind", filters.kind);
    if (filters.device) query.set("device_id", filters.device);
    if (filters.from) query.set("from_ns", filters.from);
    if (filters.to) query.set("to_ns", filters.to);
    fetch(`/api/experiments/${recordId}/events?${query}`, {
      signal: controller.signal,
    })
      .then(async (response) => {
        const data = await response.json().catch(() => null);
        if (!response.ok) throw Error(data?.detail ?? "无法读取持久化事件");
        return data as EventPage;
      })
      .then((data) => {
        if (!controller.signal.aborted) {
          setPage(data);
          setFailure("");
        }
      })
      .catch((error) => {
        if (!controller.signal.aborted)
          setFailure(error instanceof Error ? error.message : "读取事件失败");
      });
    return () => controller.abort();
  }, [recordId, offset, refresh, filters]);

  function applyFilters(event: FormEvent<HTMLFormElement>) {
    event.preventDefault();
    setFilters({
      kind: kindInput.trim(),
      device: deviceInput.trim(),
      from: fromInput.trim(),
      to: toInput.trim(),
    });
    setOffset(0);
    setRefresh((value) => value + 1);
  }

  return (
    <section aria-label="持久化事件追踪" className="event-trace">
      <h4>持久化事件追踪</h4>
      <p>
        查询保存于实验记录中的事件；运行中的最近 256 条事件属于另一份实时视图。
      </p>
      {page && (
        <p>
          显示匹配 {page.total_matching} 条；已保存 {page.stored_event_count} /
          总计 {page.event_count} 条。
          {page.events_truncated === true
            ? "归档已截断，历史尾部可能缺失。"
            : page.events_truncated === false
              ? "归档未截断。"
              : "截断状态未知。"}
        </p>
      )}
      {page && page.payload_event_count !== page.event_count && (
        <p role="status">
          事件总数在数据库元数据与记录载荷之间不一致；原始值已保留，完整性状态未知。
        </p>
      )}
      <form className="toolbar" onSubmit={applyFilters}>
        <label>
          事件类型
          <input
            value={kindInput}
            onChange={(event) => setKindInput(event.target.value)}
          />
        </label>
        <label>
          设备 ID
          <input
            value={deviceInput}
            onChange={(event) => setDeviceInput(event.target.value)}
            placeholder="场景设备 ID 或 Core ID"
          />
        </label>
        <label>
          起始虚拟时间 ns
          <input
            inputMode="numeric"
            value={fromInput}
            onChange={(event) => setFromInput(event.target.value)}
          />
        </label>
        <label>
          结束虚拟时间 ns
          <input
            inputMode="numeric"
            value={toInput}
            onChange={(event) => setToInput(event.target.value)}
          />
        </label>
        <button type="submit">应用筛选</button>
      </form>
      {failure && <p role="alert">{failure}</p>}
      {page?.sequence_order_valid === false && (
        <p role="status">事件序号存在乱序或缺失，按原始保存顺序展示。</p>
      )}
      {!!page?.sequence_gaps?.length && (
        <p role="status">
          持久化事件序号有 {page.sequence_gaps.length}{" "}
          处缺口；缺口不会被推测补齐。
        </p>
      )}
      <div className="scroll">
        <table>
          <thead>
            <tr>
              <th>序号</th>
              <th>虚拟时间 ns</th>
              <th>事件</th>
              <th>设备</th>
              <th>载荷</th>
            </tr>
          </thead>
          <tbody>
            {page?.events.map((item, index) => (
              <tr key={`${String(item.seq ?? "unknown")}-${offset}-${index}`}>
                <td>{item.seq == null ? "未知" : String(item.seq)}</td>
                <td>{item.time_ns == null ? "未知" : String(item.time_ns)}</td>
                <td>{item.kind == null ? "未知" : String(item.kind)}</td>
                <td>{item.device_ids?.join(", ") || "未知"}</td>
                <td>
                  <details>
                    <summary>查看载荷</summary>
                    <pre>{JSON.stringify(item, null, 2)}</pre>
                  </details>
                </td>
              </tr>
            ))}
          </tbody>
        </table>
      </div>
      <div className="toolbar">
        <button
          disabled={!offset}
          onClick={() => setOffset(Math.max(0, offset - 100))}
        >
          上一页
        </button>
        <span>偏移 {offset}</span>
        <button
          disabled={page?.next_offset == null}
          onClick={() =>
            page?.next_offset != null && setOffset(page.next_offset)
          }
        >
          下一页
        </button>
      </div>
    </section>
  );
}
