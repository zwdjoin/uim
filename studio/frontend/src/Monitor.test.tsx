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
    },
  ],
  preview_truncated: false,
  unclassified_record_count: 1,
  cleanup_eligible_count: 0,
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
    expect(screen.getByText(/所有记录继续保留/)).toBeTruthy();
    expect(screen.getByText("未分类，保留")).toBeTruthy();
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
