/* Solisona Companion service worker.
 * Offline-first app shell: precache the built assets listed in ./precache.json
 * (generated at build time), then serve cached files first and fall back to the
 * network, caching same-origin GET responses as they are used.
 * Vercel Web Analytics requests go directly to the network.
 */
const VERSION = "solisona-companion-v4";

self.addEventListener("install", (event) => {
  event.waitUntil(
    (async () => {
      const cache = await caches.open(VERSION);
      let list = ["./"];
      try {
        const res = await fetch("./precache.json", { cache: "no-store" });
        if (res.ok) list = list.concat(await res.json());
      } catch (e) {}
      await Promise.all(list.map((url) => cache.add(url).catch(() => undefined)));
      await self.skipWaiting();
    })(),
  );
});

self.addEventListener("activate", (event) => {
  event.waitUntil(
    (async () => {
      const keys = await caches.keys();
      await Promise.all(keys.filter((k) => k !== VERSION).map((k) => caches.delete(k)));
      await self.clients.claim();
    })(),
  );
});

self.addEventListener("fetch", (event) => {
  const req = event.request;
  if (req.method !== "GET") return;
  const url = new URL(req.url);
  if (url.origin !== self.location.origin) return;
  if (url.pathname.startsWith("/_vercel/insights/")) return;

  event.respondWith(
    (async () => {
      const cache = await caches.open(VERSION);
      if (req.mode === "navigate") {
        const cached = (await cache.match("./index.html")) || (await cache.match("./"));
        try {
          const fresh = await fetch(req);
          if (fresh.ok) cache.put("./index.html", fresh.clone());
          return fresh;
        } catch (e) {
          if (cached) return cached;
          throw e;
        }
      }
      const cached = await cache.match(req);
      if (cached) return cached;
      const fresh = await fetch(req);
      if (fresh.ok) cache.put(req, fresh.clone());
      return fresh;
    })(),
  );
});
