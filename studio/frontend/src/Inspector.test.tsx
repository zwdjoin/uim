// @vitest-environment jsdom
import { render, screen } from "@testing-library/react";
import { expect, it } from "vitest";
import { Inspector } from "./Inspector";
import type { StudioState } from "./api";

const base = {
  instance: "test", generation: 1, status: "running", time_ns: 20,
  scenario: null, events: [], result: null, error: null,
} as const;

it("shows values from the selected Worker Core snapshot", () => {
  const state = { ...base, snapshot: { time_ns: 10, devices: [{ index: 3,
    id: "sensor-real-3", online: true, sleeping: false,
    capabilities: ["temperature.v1"], providers: ["17"], neighbors: ["1234"],
    metrics: { core_allocator_peak_bytes: 4096 }, energy: { tx_uj: 6 },
  }] } } as unknown as StudioState;
  render(<Inspector state={state} index={3} />);
  expect(screen.getByText("sensor-real-3")).toBeTruthy();
  expect(screen.getByText("temperature.v1")).toBeTruthy();
  expect(screen.getByText("4096")).toBeTruthy();
  expect(screen.getByText("6")).toBeTruthy();
});

it("labels a missing observation as unknown", () => {
  render(<Inspector state={{ ...base, snapshot: null } as unknown as StudioState} index={3} />);
  expect(screen.getByText("等待 Worker 提供设备快照")).toBeTruthy();
});
