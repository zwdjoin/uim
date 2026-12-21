import { describe, expect, it } from "vitest";
import { makeScenario } from "./ScenarioEditor";

const defaults = {
  id: "new-scene",
  count: 4,
  topology: "chain" as const,
  columns: 2,
  links: "0-1, 1-2",
  seed: "42",
  duration: 5000,
  period: 100,
  latency: 2,
};

describe("makeScenario", () => {
  it("builds a versioned scenario with the requested topology and device count", () => {
    const scenario = makeScenario({
      ...defaults,
      topology: "grid",
      columns: 3,
    });
    expect(scenario.schema_version).toBe(1);
    expect(scenario.devices).toHaveLength(4);
    expect(scenario.network).toMatchObject({
      topology: "grid",
      grid_columns: 3,
    });
    expect(scenario.workload.type).toBe("remote_temperature_read_v1");
  });

  it("parses custom links and rejects out of-range or duplicate links", () => {
    expect(
      makeScenario({ ...defaults, topology: "explicit" }).network.links,
    ).toEqual([
      [0, 1],
      [1, 2],
    ]);
    expect(() =>
      makeScenario({ ...defaults, topology: "explicit", links: "0-4" }),
    ).toThrow(/范围内/);
    expect(() =>
      makeScenario({ ...defaults, topology: "explicit", links: "0-1, 1-0" }),
    ).toThrow(/不能重复/);
    expect(() =>
      makeScenario({ ...defaults, topology: "explicit", links: " " }),
    ).toThrow(/至少需要一条/);
  });

  it("rejects invalid dimensions and scenario identifiers", () => {
    expect(() => makeScenario({ ...defaults, count: 101 })).toThrow(/2 到 100/);
    expect(() => makeScenario({ ...defaults, id: "../bad" })).toThrow(
      /场景 ID/,
    );
    expect(() =>
      makeScenario({ ...defaults, topology: "grid", columns: 5 }),
    ).toThrow(/网格列数/);
  });
});
