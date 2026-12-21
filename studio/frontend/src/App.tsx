import { Monitor } from "./Monitor";
import { useRef } from "react";
import {
  Boxes,
  Upload,
  Play,
  Square,
  Pause,
  RotateCcw,
  StepForward,
  FileJson,
  Timer,
  AlertCircle,
  ChevronRight,
  Radio,
} from "lucide-react";
import { useStudio } from "./api";
import { Workspace } from "./Workspace";
import { ScenarioEditor } from "./ScenarioEditor";

const labels: Record<string, string> = {
  idle: "待加载",
  loaded: "已加载",
  running: "运行中",
  pausing: "正在暂停",
  paused: "已暂停",
  resuming: "正在继续",
  stepping: "步进中",
  stopping: "停止中",
  saving: "保存实验记录",
  stopped: "已停止",
  completed: "已完成",
  unknown: "结果未知",
  failed: "运行失败",
};
const examplesTitle: Record<string, string> = {
  "three-device-chain": "三设备链式网络",
  "four-device-heterogeneous-environment": "温湿压异构协作",
  "one-hundred-chain-baseline": "百节点链式基线",
  "one-hundred-chain-partition-recovery": "百节点分区与恢复",
  "invalid-version": "无效版本校验",
};

export function App() {
  const { state, online, examples, busy, error, send } = useStudio();
  const file = useRef<HTMLInputElement>(null);
  const disabled = !online || busy;
  const locked =
    disabled ||
    state?.status === "running" ||
    state?.status === "paused" ||
    state?.status === "pausing" ||
    state?.status === "resuming" ||
    state?.status === "stepping" ||
    state?.status === "stopping" ||
    state?.status === "saving";
  return (
    <>
      <header>
        <strong>
          <Boxes size={25} />
          UIM Studio
        </strong>
        <span>仿真工作台</span>
        <span className={online ? "live" : "offline"}>
          <Radio size={16} />
          {online ? "服务已连接" : "连接中"}
        </span>
      </header>
      <main>
        <aside>
          <h2>场景管理</h2>
          <ScenarioEditor
            locked={locked}
            onLoad={(scenario) => {
              void send(
                "load",
                new File(
                  [JSON.stringify(scenario)],
                  `${scenario.scenario_id}.json`,
                  { type: "application/json" },
                ),
              );
            }}
          />
          <input
            ref={file}
            type="file"
            accept=".json,application/json"
            hidden
            onChange={(e) => {
              const f = e.target.files?.[0];
              if (f) void send("load", f);
              e.target.value = "";
            }}
          />
          <button
            disabled={locked}
            className="import"
            onClick={() => file.current?.click()}
          >
            <Upload />
            导入 JSON 场景
          </button>
          <h3>示例场景</h3>
          {examples.map((name) => (
            <button
              className="example"
              disabled={locked}
              key={name}
              title={name}
              onClick={() => send("load", name)}
            >
              <FileJson />
              <span>{examplesTitle[name.replace(/\.json$/, "")] ?? name}</span>
              <ChevronRight />
            </button>
          ))}
        </aside>
        <section>
          <div className="toolbar">
            <span
              className="status"
              data-state={online ? state?.status : "unknown"}
            >
              {online && state ? (labels[state.status] ?? "未知") : "未同步"}
            </span>
            <span className="clock">
              <Timer size={16} />
              虚拟时间 <b>{state?.time_ns?.toLocaleString() ?? "—"}</b> ns
            </span>
            <button
              className="start"
              disabled={disabled || state?.status !== "loaded"}
              onClick={() => send("start")}
            >
              <Play />
              启动
            </button>
            <button
              disabled={disabled || state?.status !== "running"}
              onClick={() => send("pause")}
              aria-label="暂停仿真"
            >
              <Pause />
              暂停
            </button>
            <button
              disabled={disabled || state?.status !== "paused"}
              onClick={() => send("resume")}
              aria-label="继续仿真"
            >
              <RotateCcw />
              继续
            </button>
            <button
              disabled={disabled || state?.status !== "paused"}
              onClick={() => send("step-event")}
              aria-label="单步事件"
            >
              <StepForward />
              事件步进
            </button>
            <button
              disabled={disabled || state?.status !== "paused"}
              onClick={() => send("step-time")}
              aria-label="时间步进"
            >
              <Timer />
              时间 +1000 ns
            </button>
            <button
              disabled={
                disabled ||
                !["running", "paused", "stepping"].includes(state?.status ?? "")
              }
              onClick={() => send("stop")}
            >
              <Square />
              停止
            </button>
          </div>
          {!online && (
            <p role="alert">
              <AlertCircle />
              {state ? "连接中断，当前数据已过期" : "正在连接本地仿真服务"}
            </p>
          )}
          {(error || state?.error) && (
            <p role="alert">
              <AlertCircle />
              {error || state?.error}
            </p>
          )}
          {state?.scenario ? (
            <Workspace state={state} />
          ) : (
            <div className="empty">
              <div>
                <Boxes size={46} />
                <h1>加载仿真场景</h1>选择示例场景或导入本地 JSON
                文件，校验通过后即可启动。
              </div>
            </div>
          )}
          <Monitor state={state} online={online} />
        </section>
      </main>
    </>
  );
}
