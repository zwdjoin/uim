// @vitest-environment jsdom
import { fireEvent, render, screen } from "@testing-library/react";
import { expect, it, vi } from "vitest";
import { ExperimentCompare, type ExperimentRow } from "./ExperimentCompare";

const rows: ExperimentRow[] = [
  {
    id: 1,
    saved: "2026-12-22 09:00:00",
    status: "completed",
    scenario_id: "chain-a",
    seed: "7",
    event_count: 4,
  },
  {
    id: 2,
    saved: "2026-12-22 09:01:00",
    status: "unknown",
    scenario_id: "ring-b",
    seed: "9",
    event_count: 6,
  },
  {
    id: 3,
    saved: "2026-12-22 09:02:00",
    status: "failed",
    scenario_id: "grid-c",
    seed: "11",
    event_count: 8,
  },
];

const record = (
  id: number,
  scenarioId: string,
  topology: string,
  schemaVersion = 1,
) => ({
  record_id: id,
  saved: `2026-12-22 09:0${id}:00`,
  scenario_id: scenarioId,
  seed: String(id * 2 + 5),
  status: "completed",
  event_count: 4,
  payload_version: 1,
  scenario: {
    schema_version: schemaVersion,
    scenario_id: scenarioId,
    random: { seed: String(id * 2 + 5) },
    network: { topology },
  },
  result: { tasks_succeeded: id, tasks_unknown: null },
  build: { checkout: `checkout-${id}`, worker_sha256: `worker-${id}` },
  events_truncated: false,
  stored_event_count: 4,
  metadata_matches: {
    scenario_id: true,
    seed: true,
    status: true,
    event_count: true,
  },
  source_sha256: `source-${id}`,
});

it("compares selected saved records and presents only recorded values", async () => {
  const fetcher = vi.fn(async () =>
    Response.json({
      records: [record(1, "chain-a", "chain"), record(2, "ring-b", "ring")],
    }),
  );
  vi.stubGlobal("fetch", fetcher);
  const ui = render(<ExperimentCompare rows={rows} online />);
  try {
    fireEvent.click(screen.getByLabelText("选择实验 #1"));
    fireEvent.click(screen.getByLabelText("选择实验 #2"));
    fireEvent.click(
      screen.getByRole("button", { name: "比较所选记录（2/4）" }),
    );
    expect(await screen.findByText("场景配置差异")).toBeTruthy();
    expect(screen.getByText("/network/topology")).toBeTruthy();
    expect(screen.getByText('"worker-1"')).toBeTruthy();
    expect(screen.getByText('"source-2"')).toBeTruthy();
    expect(fetcher).toHaveBeenCalledWith(
      "/api/experiments/compare?ids=1&ids=2",
    );
  } finally {
    ui.unmount();
    vi.unstubAllGlobals();
  }
});

it("marks unknown schema as incomparable instead of assuming v1", async () => {
  vi.stubGlobal(
    "fetch",
    vi.fn(async () =>
      Response.json({
        records: [
          record(1, "chain-a", "chain"),
          record(2, "future-schema", "ring", 2),
        ],
      }),
    ),
  );
  const ui = render(<ExperimentCompare rows={rows} online />);
  try {
    fireEvent.click(screen.getByLabelText("选择实验 #1"));
    fireEvent.click(screen.getByLabelText("选择实验 #2"));
    fireEvent.click(
      screen.getByRole("button", { name: "比较所选记录（2/4）" }),
    );
    expect(await screen.findByText(/不作跨版本场景语义比较/)).toBeTruthy();
    expect(screen.queryByText("场景配置差异")).toBeNull();
  } finally {
    ui.unmount();
    vi.unstubAllGlobals();
  }
});

it("does not present conflicted scenario or event metadata as verified", async () => {
  const first = record(1, "chain-a", "chain");
  first.metadata_matches.scenario_id = false;
  first.metadata_matches.event_count = false;
  first.metadata_matches.seed = false;
  vi.stubGlobal(
    "fetch",
    vi.fn(async () =>
      Response.json({ records: [first, record(2, "ring-b", "ring")] }),
    ),
  );
  const ui = render(<ExperimentCompare rows={rows} online />);
  try {
    fireEvent.click(screen.getByLabelText("选择实验 #1"));
    fireEvent.click(screen.getByLabelText("选择实验 #2"));
    fireEvent.click(
      screen.getByRole("button", { name: "比较所选记录（2/4）" }),
    );
    expect(await screen.findAllByText('"未知（元数据冲突）"')).toHaveLength(3);
    let markdown: Blob | undefined;
    vi.spyOn(HTMLAnchorElement.prototype, "click").mockImplementation(() => {});
    vi.stubGlobal("URL", {
      createObjectURL: (blob: Blob) => {
        markdown = blob;
        return "blob:test";
      },
      revokeObjectURL: () => {},
    });
    fireEvent.click(screen.getByRole("button", { name: "导出 Markdown" }));
    const exportedText = await new Promise<string>((resolve) => {
      const reader = new FileReader();
      reader.onload = () => resolve(String(reader.result));
      reader.readAsText(markdown!);
    });
    expect(exportedText).toContain(
      "| #1 | 2026-12-22 09:01:00 | 未知（元数据冲突） | 未知（元数据冲突） | completed |",
    );
  } finally {
    ui.unmount();
    vi.restoreAllMocks();
    vi.unstubAllGlobals();
  }
});

it("limits selection to four records", () => {
  const fiveRows = [...rows, { ...rows[0], id: 4 }, { ...rows[0], id: 5 }];
  const ui = render(<ExperimentCompare rows={fiveRows} online />);
  try {
    for (const id of [1, 2, 3, 4])
      fireEvent.click(screen.getByLabelText(`选择实验 #${id}`));
    expect(
      (screen.getByLabelText("选择实验 #5") as HTMLInputElement).disabled,
    ).toBe(true);
    expect(
      (screen.getByLabelText("选择实验 #4") as HTMLInputElement).disabled,
    ).toBe(false);
  } finally {
    ui.unmount();
  }
});
