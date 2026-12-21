import { defineConfig } from "@playwright/test";
import { dirname, resolve } from "node:path";
import { fileURLToPath } from "node:url";
const frontendDir = dirname(fileURLToPath(import.meta.url));
const repositoryRoot = resolve(frontendDir, "../..");
function configuredPort(name: string, fallback: number): string {
  const raw = process.env[name];
  if (!raw) return String(fallback);
  if (!/^[0-9]{1,5}$/.test(raw) || Number(raw) < 1 || Number(raw) > 65535) {
    throw new Error(`${name} must be a TCP port from 1 to 65535`);
  }
  return raw;
}
const backendPort = configuredPort("STUDIO_BACKEND_PORT", 8000);
const frontendPort = configuredPort("STUDIO_FRONTEND_PORT", 5173);
export default defineConfig({
  testDir: "./e2e",
  workers: 1,
  use: {
    baseURL: `http://127.0.0.1:${frontendPort}`,
    launchOptions: { executablePath: process.env.CHROMIUM_PATH },
  },
  webServer: [
    {
      command: `uv run --frozen uvicorn server:app --host 127.0.0.1 --port ${backendPort}`,
      env: {
        STUDIO_DB: resolve(repositoryRoot, "build/browser-logs.sqlite3"),
        STUDIO_FRONTEND_PORT: frontendPort,
        UV_CACHE_DIR:
          process.env.UV_CACHE_DIR ??
          resolve(repositoryRoot, "build/studio-uv-cache"),
      },
      cwd:
        process.env.STUDIO_TEST_BACKEND || resolve(frontendDir, "../backend"),
      url: `http://127.0.0.1:${backendPort}/api/state`,
    },
    {
      command: `npm run dev -- --host 127.0.0.1 --port ${frontendPort}`,
      url: `http://127.0.0.1:${frontendPort}`,
    },
  ],
});
