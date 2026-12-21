// @vitest-environment jsdom
import { it, expect, vi } from "vitest";
import {
  render,
  screen,
  act,
  fireEvent,
  waitFor,
} from "@testing-library/react";
import { App } from "./App";

it("等待 Worker 状态，未收到运行消息时不显示成功，断开后禁用操作", async () => {
  let socket!: WebSocket;
  vi.stubGlobal(
    "WebSocket",
    class {
      constructor() {
        socket = this as unknown as WebSocket;
      }
      close() {}
    },
  );
  const fetcher = vi.fn(async (url: RequestInfo | URL) =>
    Response.json(
      String(url).includes("/storage?")
        ? {
            database_exists: false,
            database_bytes: 0,
            page_size: 0,
            page_count: 0,
            allocated_bytes: 0,
            free_bytes: 0,
            record_count: 0,
            payload_bytes: 0,
            event_count: 0,
            retention_days: 90,
            older_record_count: 0,
            older_payload_bytes: 0,
            oldest_older_saved: null,
            unknown_age_count: 0,
            preview_records: [],
            preview_truncated: false,
            unclassified_record_count: 0,
            protected_record_count: 0,
            cleanup_eligible_count: 0,
            cleanup_candidate_bytes: 0,
            cleanup_preview_records: [],
            cleanup_preview_truncated: false,
            cleanup_snapshot_token: null,
          }
        : [],
    ),
  );
  vi.stubGlobal("fetch", fetcher);
  const ui = render(<App />);
  try {
    await act(async () => {
      socket.onmessage!(
        new MessageEvent("message", {
          data: JSON.stringify({
            status: "loaded",
            instance: "test-instance",
            generation: 1,
            scenario: null,
          }),
        }),
      );
    });
    const start = screen.getByText("启动") as HTMLButtonElement;
    expect(start.disabled).toBe(false);
    fireEvent.click(start);
    await waitFor(() =>
      expect(fetcher).toHaveBeenCalledWith("/api/start", expect.any(Object)),
    );
    expect(screen.queryByText("已完成")).toBeNull();
    act(() => socket.onclose!(new CloseEvent("close")));
    expect(start.disabled).toBe(true);
    expect(screen.getByRole("alert").textContent).toContain("过期");
  } finally {
    ui.unmount();
    vi.unstubAllGlobals();
  }
});
