import { useEffect, useState } from "react";

export type ExperimentRow = {
  id: number;
  saved: string | null;
  status: string | null;
  scenario_id: string | null;
  seed: string | null;
  event_count: number | null;
};

type ComparisonRecord = {
  record_id: number;
  saved: string | null;
  scenario_id: string | null;
  seed: string | null;
  status: string | null;
  event_count: number | null;
  payload_version: number | null;
  scenario: Record<string, unknown> | null;
  result: Record<string, unknown> | null;
  build: Record<string, unknown> | null;
  events_truncated: boolean | null;
  stored_event_count: number | null;
  metadata_matches: Record<string, boolean | null>;
  source_sha256: string;
};

type ComparisonResponse = { records: ComparisonRecord[] };
type LeafMap = Map<string, unknown>;
const MAX_DIFF_ROWS = 1000;

function flatten(
  value: unknown,
  path = "",
  output: LeafMap = new Map(),
): LeafMap {
  if (output.size >= MAX_DIFF_ROWS) return output;
  if (Array.isArray(value)) {
    if (value.length === 0) output.set(path || "/", []);
    value.forEach((item, index) => {
      if (output.size < MAX_DIFF_ROWS)
        flatten(item, `${path}/${index}`, output);
    });
  } else if (value && typeof value === "object") {
    const entries = Object.entries(value);
    if (entries.length === 0) output.set(path || "/", {});
    entries.forEach(([key, item]) => {
      if (output.size < MAX_DIFF_ROWS) {
        const escaped = key.replaceAll("~", "~0").replaceAll("/", "~1");
        flatten(item, `${path}/${escaped}`, output);
      }
    });
  } else {
    output.set(path || "/", value);
  }
  return output;
}

function sameValue(a: unknown, b: unknown) {
  return JSON.stringify(a) === JSON.stringify(b);
}

function display(value: unknown) {
  return value === undefined || value === null ? "未知" : JSON.stringify(value);
}

function scenarioSchema(record: ComparisonRecord) {
  const scenario = record.scenario;
  const version = scenario?.schema_version;
  return record.payload_version === 1 && version === 1;
}

function statusText(record: ComparisonRecord) {
  if (record.metadata_matches.status === false) return "未知（元数据冲突）";
  return record.status ?? "未知";
}

function metadataValue(
  record: ComparisonRecord,
  key: "scenario_id" | "event_count" | "seed",
) {
  if (record.metadata_matches[key] === false) return "未知（元数据冲突）";
  if (key === "scenario_id") return record.scenario_id;
  return key === "seed" ? record.seed : record.event_count;
}

function saveFile(name: string, type: string, body: string) {
  const blob = new Blob([body], { type });
  const url = URL.createObjectURL(blob);
  const anchor = document.createElement("a");
  anchor.href = url;
  anchor.download = name;
  anchor.click();
  URL.revokeObjectURL(url);
}

export function ExperimentCompare({
  rows,
  online,
}: {
  rows: ExperimentRow[];
  online: boolean;
}) {
  const [selected, setSelected] = useState<number[]>([]);
  const [comparison, setComparison] = useState<ComparisonRecord[]>();
  const [loading, setLoading] = useState(false);
  const [failure, setFailure] = useState("");

  useEffect(() => {
    setSelected([]);
    setComparison(undefined);
    setFailure("");
  }, [rows]);

  function toggle(id: number, checked: boolean) {
    setFailure("");
    setComparison(undefined);
    setSelected((current) => {
      if (checked) return current.length < 4 ? [...current, id] : current;
      return current.filter((value) => value !== id);
    });
  }

  async function compare() {
    if (selected.length < 2 || selected.length > 4) return;
    setLoading(true);
    setFailure("");
    try {
      const query = new URLSearchParams();
      selected.forEach((id) => query.append("ids", String(id)));
      const response = await fetch(`/api/experiments/compare?${query}`);
      const data = (await response.json().catch(() => null)) as
        (ComparisonResponse & { detail?: string }) | null;
      if (!response.ok || !data)
        throw Error(data?.detail ?? "无法读取所选实验记录");
      setComparison(data.records);
    } catch (error) {
      setFailure(error instanceof Error ? error.message : "对比失败");
    } finally {
      setLoading(false);
    }
  }

  const compatible = comparison?.every(scenarioSchema) ?? false;
  const diffRows = (() => {
    if (!comparison || !compatible) return [];
    const flattened = comparison.map((record) => flatten(record.scenario));
    const paths = new Set(flattened.flatMap((values) => [...values.keys()]));
    return [...paths]
      .map((path) => ({
        path,
        values: flattened.map((values) => values.get(path)),
      }))
      .filter((row) =>
        row.values.some((value) => !sameValue(value, row.values[0])),
      )
      .slice(0, MAX_DIFF_ROWS);
  })();
  const resultKeys = comparison
    ? [
        ...new Set(
          comparison.flatMap((record) => Object.keys(record.result ?? {})),
        ),
      ]
    : [];
  const summaryFields: {
    label: string;
    value: (record: ComparisonRecord) => unknown;
  }[] = [
    { label: "保存时间 UTC", value: (record) => record.saved },
    { label: "场景", value: (record) => metadataValue(record, "scenario_id") },
    {
      label: "Schema 版本",
      value: (record) => record.scenario?.schema_version,
    },
    {
      label: "随机种子",
      value: (record) => metadataValue(record, "seed"),
    },
    { label: "终态", value: statusText },
    { label: "Worker checkout", value: (record) => record.build?.checkout },
    { label: "Worker SHA-256", value: (record) => record.build?.worker_sha256 },
    {
      label: "事件总数",
      value: (record) => metadataValue(record, "event_count"),
    },
    { label: "持久化事件数", value: (record) => record.stored_event_count },
    { label: "事件截断", value: (record) => record.events_truncated },
    { label: "源记录 SHA-256", value: (record) => record.source_sha256 },
  ];

  return (
    <section aria-label="多实验对比" className="experiment-compare">
      <h3>多实验对比</h3>
      <p>从当前历史页选择 2–4 条已保存记录。对比和导出不会修改实验库。</p>
      {rows.length === 0 ? (
        <p>当前页没有可选实验记录</p>
      ) : (
        <div className="compare-run-grid">
          {rows.map((row) => (
            <label key={row.id}>
              <input
                type="checkbox"
                aria-label={`选择实验 #${row.id}`}
                checked={selected.includes(row.id)}
                disabled={
                  !online ||
                  (selected.length === 4 && !selected.includes(row.id))
                }
                onChange={(event) => toggle(row.id, event.target.checked)}
              />
              #{row.id} · {row.scenario_id ?? "未知场景"} ·{" "}
              {row.status ?? "未知"}
            </label>
          ))}
        </div>
      )}
      <button
        disabled={!online || loading || selected.length < 2}
        onClick={() => void compare()}
      >
        {loading ? "读取中…" : `比较所选记录（${selected.length}/4）`}
      </button>
      {failure && <p role="alert">{failure}</p>}
      {comparison && (
        <div className="comparison-result" aria-label="实验对比结果">
          {!compatible && (
            <p role="status">
              至少一条记录缺少已知的 v1 envelope 或场景
              Schema；保留来源字段，不作跨版本场景语义比较。
            </p>
          )}
          <div className="scroll">
            <table>
              <thead>
                <tr>
                  <th>字段</th>
                  {comparison.map((record) => (
                    <th key={record.record_id}>实验 #{record.record_id}</th>
                  ))}
                </tr>
              </thead>
              <tbody>
                {summaryFields.map((field) => (
                  <tr key={field.label}>
                    <th>{field.label}</th>
                    {comparison.map((record) => (
                      <td key={record.record_id}>
                        {display(field.value(record))}
                      </td>
                    ))}
                  </tr>
                ))}
                {resultKeys.map((key) => (
                  <tr key={`result-${key}`}>
                    <th>结果 · {key}</th>
                    {comparison.map((record) => (
                      <td key={record.record_id}>
                        {display(record.result?.[key])}
                      </td>
                    ))}
                  </tr>
                ))}
              </tbody>
            </table>
          </div>
          {compatible && (
            <div className="scroll">
              <h4>场景配置差异</h4>
              {diffRows.length === 0 ? (
                <p>所选场景配置一致</p>
              ) : (
                <table>
                  <thead>
                    <tr>
                      <th>配置路径</th>
                      {comparison.map((record) => (
                        <th key={record.record_id}>实验 #{record.record_id}</th>
                      ))}
                    </tr>
                  </thead>
                  <tbody>
                    {diffRows.map((row) => (
                      <tr key={row.path}>
                        <th>{row.path}</th>
                        {row.values.map((value, index) => (
                          <td key={comparison[index].record_id}>
                            {display(value)}
                          </td>
                        ))}
                      </tr>
                    ))}
                  </tbody>
                </table>
              )}
              {diffRows.length === MAX_DIFF_ROWS && (
                <p>差异显示达到上限；结果可能还有未显示路径。</p>
              )}
            </div>
          )}
          <div className="toolbar">
            <button
              onClick={() =>
                saveFile(
                  "uim-experiment-comparison.json",
                  "application/json",
                  JSON.stringify(
                    { report_version: 1, records: comparison },
                    null,
                    2,
                  ),
                )
              }
            >
              导出 JSON
            </button>
            <button
              onClick={() => {
                const lines = [
                  "# UIM Studio 实验对比",
                  "",
                  "| 实验 ID | 保存时间 | 场景 | 种子 | 终态 | Worker SHA-256 | 源 SHA-256 |",
                  "| --- | --- | --- | --- | --- | --- | --- |",
                ];
                comparison.forEach((record) => {
                  lines.push(
                    `| #${record.record_id} | ${record.saved ?? "未知"} | ${String(metadataValue(record, "scenario_id") ?? "未知")} | ${String(metadataValue(record, "seed") ?? "未知")} | ${statusText(record)} | ${String(record.build?.worker_sha256 ?? "未知")} | ${record.source_sha256} |`,
                  );
                });
                lines.push(
                  "",
                  "字段值来自保存记录；缺失字段保留为未知。此报告不包含未保存事件，也不修改实验库。",
                );
                saveFile(
                  "uim-experiment-comparison.md",
                  "text/markdown",
                  lines.join("\n"),
                );
              }}
            >
              导出 Markdown
            </button>
          </div>
        </div>
      )}
    </section>
  );
}
