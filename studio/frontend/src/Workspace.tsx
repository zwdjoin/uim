import { Topology } from "./Topology";
import type { StudioState } from "./api";
import { Inspector } from "./Inspector";

export function Workspace({ state }: { state: StudioState }) {
  const scene = state.scenario!;
  return (
    <>
      <article>
        <h3 title={String(state.generation)}>
          当前场景 · 会话 #
          {state.generation.toString(16).slice(-6).toUpperCase()}
        </h3>
        <h1>{scene.scenario_id}</h1>
        <dl>
          {Object.entries({
            配置设备: scene.devices.length,
            配置拓扑: scene.network.topology,
            任务数量: scene.workload.task_count,
            预设事件: scene.events.length,
            仿真时长: scene.simulation.duration_ns + " ns",
            随机种子: scene.random.seed,
          }).map(([label, value]) => (
            <div key={label}>
              <dt>{label}</dt>
              <dd>{value}</dd>
            </div>
          ))}
        </dl>
      </article>
      <Topology key={state.instance + ":" + state.generation} state={state}>
        {(index) => <Inspector state={state} index={index} />}
      </Topology>
      <article>
        <h2>设备配置</h2>
        <div className="scroll">
          <table>
            <thead>
              <tr>
                <th>设备 ID</th>
                <th>类型</th>
                <th>配置能力</th>
                <th>初始状态</th>
              </tr>
            </thead>
            <tbody>
              {scene.devices.map((device) => (
                <tr key={device.id}>
                  <td>{device.id}</td>
                  <td>{device.type}</td>
                  <td>{device.capabilities?.join(" · ") || "—"}</td>
                  <td>{device.initial_state ?? "—"}</td>
                </tr>
              ))}
            </tbody>
          </table>
        </div>
      </article>
    </>
  );
}
