import { defineConfig } from "@playwright/test";
export default defineConfig({
  testDir: "./e2e",
  workers: 1,
  use: {
    baseURL: "http://127.0.0.1:5173",
    launchOptions: { executablePath: process.env.CHROMIUM_PATH },
  },
  webServer: [
    {
      command:
        "uv run --frozen uvicorn server:app --host 127.0.0.1 --port 8000",
      env: { STUDIO_DB: process.cwd() + "/../../build/browser-logs.sqlite3" },
      cwd: process.env.STUDIO_TEST_BACKEND || "../backend",
      url: "http://127.0.0.1:8000/api/state",
    },
    { command: "npm run dev", url: "http://127.0.0.1:5173" },
  ],
});
