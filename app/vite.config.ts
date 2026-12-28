import { defineConfig, type Plugin } from "vitest/config";
import react from "@vitejs/plugin-react";

/** Writes dist/precache.json listing every built file so sw.js can precache the app shell. */
function precacheManifest(): Plugin {
  return {
    name: "solisona-precache-manifest",
    apply: "build",
    generateBundle(_options, bundle) {
      const files = Object.keys(bundle)
        .filter((f) => !f.endsWith(".map"))
        .map((f) => "./" + f);
      files.push("./manifest.webmanifest", "./brand/solisona-mark-light.svg", "./brand/solisona-mark-dark.svg", "./brand/solisona-favicon.svg");
      files.push("./icons/solisona-favicon-16.png", "./icons/solisona-favicon-32.png", "./icons/solisona-apple-touch-180.png", "./icons/solisona-icon-512.png");
      this.emitFile({ type: "asset", fileName: "precache.json", source: JSON.stringify([...new Set(files)], null, 2) + "\n" });
    },
  };
}

export default defineConfig({
  plugins: [react(), precacheManifest()],
  base: "./",
  build: {
    target: "es2022",
    sourcemap: false,
  },
  test: {
    environment: "node",
    include: ["tests/**/*.test.ts"],
  },
});
