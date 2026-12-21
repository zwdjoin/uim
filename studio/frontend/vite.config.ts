import { defineConfig } from "vite";
const backendPort = process.env.STUDIO_BACKEND_PORT ?? "8000";
export default defineConfig({
  server: {
    host: "127.0.0.1",
    strictPort: true,
    proxy: { "/api": { target: `http://127.0.0.1:${backendPort}`, ws: true } },
  },
});
