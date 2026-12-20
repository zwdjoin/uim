// @vitest-environment jsdom
import { render, fireEvent } from "@testing-library/react";
import { it, expect } from "vitest";
import type { StudioState } from "./api";
import { Topology } from "./Topology";

it("keeps selected node across partition, recovery and sleep", () => {
  const devices = Array.from({ length: 100 }, (_, index) => ({
    index,
    id: "sensor-" + index,
    online: true,
    sleeping: false,
    neighbors: [],
  }));
  const links = devices.slice(1).map((_, i) => [i, i + 1]);
  const scene = (edges: number[][] | null) => (
    <Topology
      state={
        {
          status: "running",
          snapshot: { time_ns: 2200, devices, links: edges },
        } as unknown as StudioState
      }
    >
      {(i) => <output>{i}</output>}
    </Topology>
  );
  const view = render(scene(links));
  expect(view.getAllByRole("button")).toHaveLength(100);
  fireEvent.click(view.getByRole("button", { name: "sensor-49 在线" }));
  expect(view.getByRole("status").textContent).toBe("49");
  view.rerender(scene(links.filter(([a]) => a !== 49)));
  expect(view.container.querySelectorAll("line")).toHaveLength(98);
  expect(view.getByText("传输直连 1")).toBeTruthy();
  devices[49].sleeping = true;
  view.rerender(scene(links));
  expect(
    view.getByText("sensor-49 · 休眠", { selector: "strong" }),
  ).toBeTruthy();
  expect(view.container.querySelectorAll("line")).toHaveLength(99);
  view.rerender(scene(null));
  expect(view.getByText("传输链路未知")).toBeTruthy();
  view.rerender(
    scene(
      devices.flatMap((_, i) => devices.slice(i + 1).map((d) => [i, d.index])),
    ),
  );
  expect(view.container.querySelectorAll("line")).toHaveLength(99);
  expect(view.getByText(/4950 条链路/)).toBeTruthy();
  view.unmount();
});
