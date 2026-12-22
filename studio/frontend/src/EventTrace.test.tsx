// @vitest-environment jsdom
import { fireEvent, render, screen, waitFor } from "@testing-library/react";
import { expect, it, vi } from "vitest";
import { EventTrace } from "./EventTrace";

const page = {
  record_id: 17,
  offset: 0,
  limit: 100,
  total_matching: 2,
  stored_event_count: 4,
  event_count: 6,
  payload_event_count: 6,
  events_truncated: true,
  sequence_order_valid: true,
  sequence_gaps: [{ after: 2, before: 4, missing: 1 }],
  events: [
    { seq: 1, time_ns: 10, kind: "link_down", device_ids: ["sensor-0"] },
    { seq: 2, time_ns: 10, kind: "link_up", device_ids: ["sensor-0"] },
  ],
  next_offset: null,
};

it("shows persisted sequence order, truncation and applies filters", async () => {
  const fetcher = vi.fn(async () => Response.json(page));
  vi.stubGlobal("fetch", fetcher);
  const ui = render(<EventTrace recordId={17} />);
  try {
    expect(await screen.findByText("link_down")).toBeTruthy();
    expect(screen.getByText(/归档已截断/)).toBeTruthy();
    expect(screen.getByText(/序号有 1 处缺口/)).toBeTruthy();
    expect(screen.getAllByText("10")).toHaveLength(2);
    fireEvent.change(screen.getByLabelText("事件类型"), {
      target: { value: "link_up" },
    });
    fireEvent.click(screen.getByRole("button", { name: "应用筛选" }));
    await waitFor(() =>
      expect(fetcher).toHaveBeenLastCalledWith(
        "/api/experiments/17/events?offset=0&limit=100&kind=link_up",
        expect.any(Object),
      ),
    );
  } finally {
    ui.unmount();
    vi.unstubAllGlobals();
  }
});
