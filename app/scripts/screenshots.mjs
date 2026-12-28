// Capture screenshots of the built app with headless Chrome.
// Usage: npm run build && npx vite preview --port 4178 &  then  npm run screenshots
import { chromium } from "playwright-core";
import { mkdirSync } from "node:fs";

const base = process.env.APP_URL ?? "http://localhost:4178/";
const out = new URL("../screenshots/", import.meta.url).pathname;
mkdirSync(out, { recursive: true });

const shots = [
  { name: "desktop-light-daily", theme: "light", view: "daily", w: 1440, h: 960 },
  { name: "desktop-dark-daily", theme: "dark", view: "daily", w: 1440, h: 960 },
  { name: "desktop-light-fitting", theme: "light", view: "fitting", w: 1440, h: 1100 },
  { name: "desktop-dark-wdrc", theme: "dark", view: "wdrc", w: 1440, h: 1000 },
  { name: "desktop-light-device", theme: "light", view: "device", w: 1440, h: 1000 },
  { name: "mobile-dark-daily", theme: "dark", view: "daily", w: 390, h: 844, mobile: true },
  { name: "mobile-light-fitting", theme: "light", view: "fitting", w: 390, h: 844, mobile: true },
  { name: "first-launch-safety-notice", theme: "light", view: "daily", w: 1440, h: 900, consent: false },
];

const browser = await chromium.launch({ executablePath: process.env.CHROME ?? "/usr/bin/google-chrome", args: ["--no-sandbox"] });
for (const s of shots) {
  const ctx = await browser.newContext({
    viewport: { width: s.w, height: s.h },
    deviceScaleFactor: s.mobile ? 2 : 1,
    isMobile: !!s.mobile,
    hasTouch: !!s.mobile,
    colorScheme: s.theme,
  });
  const page = await ctx.newPage();
  const errors = [];
  page.on("pageerror", (e) => errors.push(String(e)));
  page.on("console", (m) => m.type() === "error" && errors.push(m.text()));
  const consent = s.consent === false ? "0" : "1";
  await page.goto(base + "?theme=" + s.theme + "&view=" + s.view + "&consent=" + consent, { waitUntil: "networkidle" });
  await page.evaluate(() => document.fonts.ready);
  await page.waitForTimeout(900);
  await page.screenshot({ path: out + s.name + ".png", fullPage: !s.mobile });
  console.log(s.name, errors.length ? "ERRORS: " + errors.join(" | ") : "ok");
  await ctx.close();
}
await browser.close();
