import { readFileSync } from "node:fs";
import { execFileSync } from "node:child_process";
import { dirname, resolve } from "node:path";
import { fileURLToPath } from "node:url";
import { expect, test } from "@playwright/test";

test("场景导入、会话恢复和真实仿真", async ({ page }) => {
  test.setTimeout(120_000);
  await page.goto("/");
  const start = page.getByRole("button", { name: "启动", exact: true });
  const storedCount = page.getByTestId("storage-record-count");
  let storageReady = false;
  for (let attempt = 0; attempt < 3 && !storageReady; attempt += 1) {
    await page.getByText("服务已连接").waitFor({ timeout: 10000 });
    try {
      await expect(storedCount).toBeVisible({ timeout: 5000 });
      storageReady = true;
    } catch (error) {
      if (attempt === 2) throw error;
      await page.reload();
    }
  }
  const parseCount = (value: string) => Number(value.replaceAll(",", ""));
  const initialRecords = parseCount(await storedCount.innerText());
  await page
    .locator('input[type="file"]')
    .first()
    .setInputFiles("../../scenarios/runtime/invalid-version.json");
  await expect(page.getByRole("alert")).toContainText("schema_version");
  await expect(start).toBeDisabled();
  await page
    .locator('input[type="file"]')
    .first()
    .setInputFiles("../../scenarios/runtime/three-device-chain.json");
  await expect(start).toBeEnabled();
  await page.reload();
  await expect(
    page.getByRole("heading", {
      name: "three-device-chain-temperature-v1",
      exact: true,
    }),
  ).toBeVisible();
  await start.click();
  await expect(page.locator(".status")).toHaveText("已完成", {
    timeout: 30000,
  });
  await expect
    .poll(async () => parseCount(await storedCount.innerText()), {
      timeout: 15000,
    })
    .toBe(initialRecords + 1);
  await expect(page.getByText(/未知和受保护记录默认保留/)).toBeVisible();
  const databasePath = resolve(
    dirname(fileURLToPath(import.meta.url)),
    "../../../build/browser-logs.sqlite3",
  );
  const cleanupId = Number(
    execFileSync(
      "python3",
      [
        "-c",
        "import sqlite3,sys; d=sqlite3.connect(sys.argv[1]); c=d.execute(\"INSERT INTO experiments(saved,scenario_id,seed,status,event_count,data,evidence_classification) VALUES(datetime('now','-120 days'),'e2e-synthetic-ordinary','fixture','completed',0,'{}','ordinary')\"); d.commit(); print(c.lastrowid)",
        databasePath,
      ],
      { encoding: "utf8" },
    ).trim(),
  );
  await page.reload();
  const cleanupButton = page
    .getByRole("heading", { name: "逐条清理候选" })
    .locator("..")
    .getByRole("button", { name: `清理 #${cleanupId}` });
  await expect(cleanupButton).toBeVisible();
  page.once("dialog", (dialog) => dialog.accept());
  await cleanupButton.click();
  await expect(
    page.getByText(`普通记录 #${cleanupId} 已从本地实验库删除`),
  ).toBeVisible();
  expect(
    await page.evaluate(
      async (id) => (await fetch(`/api/experiments/${id}`)).status,
      cleanupId,
    ),
  ).toBe(404);
  await page
    .getByRole("button", { name: /#.*three-device-chain-temperature-v1/ })
    .first()
    .click();
  await expect(page.getByText("导出场景、结果与日志 JSON")).toBeVisible();
  const persistedTrace = page.getByLabel("持久化事件追踪");
  await expect(persistedTrace).toBeVisible();
  await expect(
    persistedTrace.getByText("scenario_loaded", { exact: true }),
  ).toBeVisible();
  await persistedTrace.getByLabel("事件类型").fill("scenario_loaded");
  await persistedTrace.getByRole("button", { name: "应用筛选" }).click();
  await expect(
    persistedTrace.getByText("scenario_loaded", { exact: true }),
  ).toBeVisible();
  const archiveDownload = page.waitForEvent("download");
  await page.getByRole("link", { name: "导出可校验归档" }).click();
  const archive = await archiveDownload;
  const archivePath = await archive.path();
  if (!archivePath) throw Error("archive download was not saved");
  await page.getByText("返回记录列表").click();
  await page.getByLabel("导入单条实验归档").setInputFiles(archivePath);
  await expect(page.getByTestId("archive-feedback")).toHaveText(
    "该记录已存在，未重复导入",
  );
  await page.getByText("新建场景").click();
  await page.getByLabel("场景 ID").fill("studio-editor-e2e");
  await page.getByLabel("设备数（2–100）").fill("4");
  await page.getByLabel("拓扑").selectOption("explicit");
  await page.getByRole("textbox", { name: "自定义链路" }).fill("0-1, 1-2, 2-3");
  const scenarioDownload = page.waitForEvent("download");
  await page.getByRole("button", { name: "导出场景 JSON" }).click();
  const scenarioFile = await scenarioDownload;
  const scenarioPath = await scenarioFile.path();
  if (!scenarioPath) throw Error("scenario export was not saved");
  await page.locator('input[type="file"]').first().setInputFiles(scenarioPath);
  await expect(
    page.getByRole("heading", { name: "studio-editor-e2e", exact: true }),
  ).toBeVisible();
  await expect(page.locator(".status")).toHaveText("已加载");
  await expect(page.getByText("配置拓扑").locator("..")).toContainText(
    "explicit",
  );
  await start.click();
  await expect(page.locator(".status")).toHaveText("已完成", {
    timeout: 30000,
  });
  const savedRuns = await page.evaluate(
    async () =>
      (await (await fetch("/api/experiments")).json()) as { id: number }[],
  );
  expect(savedRuns.length).toBeGreaterThanOrEqual(2);
  for (const row of savedRuns.slice(0, 2))
    await page.getByLabel(`选择实验 #${row.id}`).check();
  await page.getByRole("button", { name: "比较所选记录（2/4）" }).click();
  await expect(page.getByLabel("实验对比结果")).toBeVisible();
  await expect(page.getByText("源记录 SHA-256")).toBeVisible();
  const comparisonDownload = page.waitForEvent("download");
  await page.getByRole("button", { name: "导出 JSON" }).click();
  const comparison = await comparisonDownload;
  expect(comparison.suggestedFilename()).toBe("uim-experiment-comparison.json");
  for (const topology of ["chain", "ring", "grid", "star"]) {
    await page.getByLabel("拓扑").selectOption(topology);
    await page.getByRole("button", { name: "校验并加载场景" }).click();
    await expect(page.locator(".status")).toHaveText("已加载");
  }
  await page.getByText("百节点分区与恢复").click();
  await expect(
    page.getByRole("heading", {
      name: "hundred-core-chain-partition-recovery-v1",
      exact: true,
    }),
  ).toBeVisible();
  await start.click();
  await expect(page.locator(".status")).toHaveText("已完成", {
    timeout: 30000,
  });
  await expect(page.getByText(/100 节点/)).toBeVisible();
  await expect(page.getByText(/99 条链路/)).toBeVisible();
  await expect(
    page
      .getByRole("region", { name: "设备检查器" })
      .getByText("device-000", { exact: true }),
  ).toBeVisible();
  await page.getByLabel("选择设备").selectOption("50");
  await expect(
    page
      .getByRole("region", { name: "设备检查器" })
      .getByText("device-050", { exact: true }),
  ).toBeVisible();
  await expect(
    page
      .getByRole("region", { name: "设备检查器" })
      .getByText("是", { exact: true }),
  ).toBeVisible();
  const live = await page.evaluate(async () =>
    (await fetch("/api/state")).json(),
  );
  expect(live.events.map((event: { kind: string }) => event.kind)).toEqual(
    expect.arrayContaining(["link_down", "link_up"]),
  );
  const controlScenario = JSON.parse(
    readFileSync(
      new URL(
        "../../../scenarios/runtime/one-hundred-chain-baseline.json",
        import.meta.url,
      ),
      "utf8",
    ),
  );
  controlScenario.simulation.duration_ns = 50_000_000;
  await page
    .locator('input[type="file"]')
    .first()
    .setInputFiles({
      name: "one-hundred-chain-control-e2e.json",
      mimeType: "application/json",
      buffer: Buffer.from(JSON.stringify(controlScenario)),
    });
  await expect(
    page.getByRole("heading", {
      name: "one-hundred-core-chain-baseline-v1",
      exact: true,
    }),
  ).toBeVisible();
  await start.click();
  const pause = page.getByRole("button", { name: "暂停仿真" });
  await expect(pause).toBeEnabled({ timeout: 10000 });
  await pause.click();
  await expect(page.locator(".status")).toHaveText("已暂停", {
    timeout: 10000,
  });
  const clock = page.locator(".clock b");
  const getState = async () =>
    page.evaluate(async () => (await fetch("/api/state")).json());
  const pausedTime = (await getState()).time_ns;
  await page.waitForTimeout(150);
  expect((await getState()).time_ns).toBe(pausedTime);
  await page.getByRole("button", { name: "时间步进" }).click();
  await expect
    .poll(async () => {
      const state = await getState();
      return state.events.filter(
        (event: { kind: string }) => event.kind === "control_step_completed",
      ).length;
    })
    .toBe(1);
  await expect(page.locator(".status")).toHaveText("已暂停", {
    timeout: 10000,
  });
  const steppedTime = (await getState()).time_ns;
  expect(steppedTime).toBeGreaterThan(pausedTime);
  await page.getByRole("button", { name: "单步事件" }).click();
  await expect
    .poll(async () => {
      const state = await getState();
      return state.events.filter(
        (event: { kind: string }) => event.kind === "control_step_completed",
      ).length;
    })
    .toBe(2);
  await expect(page.locator(".status")).toHaveText("已暂停", {
    timeout: 10000,
  });
  const controlState = await page.evaluate(async () =>
    (await fetch("/api/state")).json(),
  );
  expect(
    controlState.events.filter(
      (event: { kind: string }) => event.kind === "control_step_completed",
    ),
  ).toHaveLength(2);
  await page.getByRole("button", { name: "继续仿真" }).click();
  await expect
    .poll(async () => {
      const state = await getState();
      return state.events.some(
        (event: { kind: string }) => event.kind === "control_resumed",
      );
    })
    .toBe(true);
  await expect
    .poll(
      async () => {
        const state = await getState();
        return state.status === "unknown"
          ? `unknown: ${state.error ?? "Worker error unspecified"}`
          : state.status;
      },
      { timeout: 90_000 },
    )
    .toBe("completed");
});
