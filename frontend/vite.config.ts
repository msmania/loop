import { fileURLToPath, URL } from "node:url";
import { defineConfig } from "vite";
import react from "@vitejs/plugin-react";
import tailwindcss from "@tailwindcss/vite";

// Dev server proxies API + WebSocket traffic to the FastAPI app on :8000,
// so the browser talks to a single origin (Vite on :5173).
const API_TARGET = process.env.VITE_API_TARGET ?? "http://localhost:8000";
const apiPaths = [
  "/auth",
  "/genomes",
  "/genome",
  "/entities",
  "/spawn-pools",
  "/world",
  "/lineage",
  "/leaderboard",
  "/health",
];

export default defineConfig({
  plugins: [react(), tailwindcss()],
  resolve: {
    alias: {
      "@": fileURLToPath(new URL("./src", import.meta.url)),
    },
  },
  server: {
    port: 5173,
    proxy: {
      ...Object.fromEntries(
        apiPaths.map((p) => [p, { target: API_TARGET, changeOrigin: true }]),
      ),
      "/ws": { target: API_TARGET, ws: true, changeOrigin: true },
    },
  },
});
