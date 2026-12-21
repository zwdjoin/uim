// @vitest-environment jsdom
import { fireEvent, render, screen, waitFor } from "@testing-library/react";
import { expect, it, vi } from "vitest";
import { Monitor } from "./Monitor";

const storage = (days: number) => ({
  database_exists: true,
  database_bytes: 8192,
  page_size: 4096,
  page_count: 2,
  allocated_bytes: 8192,
  free_bytes: 0,
  record_count: 2,
  payload_bytes: 1800,
  event_count: 10,
  retention_days: days,
  older_record_count: 1,
  older_payload_bytes: 900,
  oldest_older_saved: "2026-01-01 00:00:00",
  unknown_age_count: 0,
  preview_records: [
    {
      id: 1,
      saved: "2026-01-01 00:00:00",
      scenario_id: "historic-run",
      status: "completed",
      event_count: 7,
      payload_bytes: 900,
      evidence_classification: "unknown" as const,
    },
  ],
  preview_truncated: false,
  unclassified_record_count: 1,
  protected_record_count: 0,
  cleanup_eligible_count: 0,
  cleanup_candidate_bytes: 0,
  cleanup_preview_records: [],
  cleanup_preview_truncated: false,
  cleanup_snapshot_token: "snapshot",
});

it("shows database capacity and a retention preview without enabling deletion", async () => {
  const fetcher = vi.fn(async (url: RequestInfo | URL) => {
    const value = String(url).includes("storage")
      ? storage(
          Number(
            new URL(String(url), "http://localhost").searchParams.get(
              "retention_days",
            ),
          ),
        )
      : [];
    return Response.json(value);
  });
  vi.stubGlobal("fetch", fetcher);
  const ui = render(<Monitor state={null} online />);
  try {
    await screen.findAllByText("8,192 B");
    expect(screen.getByText(/未知和受保护记录默认保留/)).toBeTruthy();
    expect(screen.getByText(/未知，默认保留/)).toBeTruthy();
    const input = screen.getByLabelText("模拟保留期限（仅预览，天）");
    fireEvent.change(input, { target: { value: "30" } });
    await waitFor(() =>
      expect(fetcher).toHaveBeenCalledWith(
        "/api/experiments/storage?retention_days=30",
        expect.any(Object),
      ),
    );
    expect(screen.queryByRole("button", { name: /删除|清理/ })).toBeNull();
  } finally {
    ui.unmount();
    vi.unstubAllGlobals();
  }
});

it("restores a selected archive and refreshes history", async () => {
  const fetcher = vi.fn(async (url: RequestInfo | URL) => {
    if (String(url).endsWith("/restore"))
      return Response.json({ status: "restored", record_id: 7 });
    if (String(url).includes("storage")) return Response.json(storage(90));
    return Response.json([]);
  });
  vi.stubGlobal("fetch", fetcher);
  const ui = render(<Monitor state={null} online />);
  try {
    const archive = new File(
      ['{"format":"uim-studio-experiment"}'],
      "archive.json",
      {
        type: "application/json",
      },
    );
    Object.defineProperty(archive, "text", {
      value: async () => '{"format":"uim-studio-experiment"}',
    });
    fireEvent.change(screen.getByLabelText("导入单条实验归档"), {
      target: { files: [archive] },
    });
    expect((await screen.findByTestId("archive-feedback")).textContent).toBe(
      "归档已恢复到当前实验数据库",
    );
    await waitFor(() =>
      expect(fetcher).toHaveBeenCalledWith(
        "/api/experiments/restore",
        expect.objectContaining({ method: "POST" }),
      ),
    );
  } finally {
    ui.unmount();
    vi.unstubAllGlobals();
  }
});

it("requires a snapshot and a second confirmation before deleting one ordinary record", async () => {
  const candidate = {
    id: 8,
    saved: "2025-01-01 00:00:00",
    scenario_id: "reviewed-ordinary",
    status: "completed",
    event_count: 2,
    payload_bytes: 400,
    evidence_classification: "ordinary" as const,
  };
  const fetcher = vi.fn(async (url: RequestInfo | URL, init?: RequestInit) => {
    if (String(url).endsWith("/8") && init?.method === "DELETE")
      return Response.json({ status: "deleted", record_id: 8 });
    if (String(url).includes("storage"))
      return Response.json({
        ...storage(90),
        cleanup_eligible_count: 1,
        cleanup_candidate_bytes: 400,
        cleanup_preview_records: [candidate],
      });
    return Response.json([]);
  });
  const confirm = vi.spyOn(window, "confirm").mockReturnValue(true);
  vi.stubGlobal("fetch", fetcher);
  const ui = render(<Monitor state={null} online />);
  try {
    fireEvent.click(await screen.findByRole("button", { name: "清理 #8" }));
    await waitFor(() =>
      expect(fetcher).toHaveBeenCalledWith(
        "/api/experiments/8",
        expect.objectContaining({
          method: "DELETE",
          body: JSON.stringify({
            retention_days: 90,
            snapshot_token: "snapshot",
            confirmation: "DELETE #8",
          }),
        }),
      ),
    );
    expect(confirm).toHaveBeenCalledTimes(1);
    expect(
      await screen.findByText("普通记录 #8 已从本地实验库删除"),
    ).toBeTruthy();
  } finally {
    ui.unmount();
    confirm.mockRestore();
    vi.unstubAllGlobals();
  }
});
