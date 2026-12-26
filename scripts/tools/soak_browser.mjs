import { writeSync } from "node:fs";
import { createRequire } from "node:module";
import { isIPv4 } from "node:net";

const [host, mode, ...extra] = process.argv.slice(2);
const mobile = mode === "mobile";
const paths = ["/", "/mqtt", "/wifi", "/settings/device", "/update"];
const errors = new Set();
let current = "/";
let visited = 0;
let blocked = 0;
let sse = false;
let browser;
let closing = false;

function finish() {
  const ok = visited === paths.length && sse && errors.size === 0;
  writeSync(
    1,
    JSON.stringify({ ok, mobile, visited, sse, blocked, errors: [...errors] }) +
      "\n",
  );
  process.exit(ok ? 0 : 1);
}

function fail() {
  errors.add(current);
}

// Reserve time for Chromium shutdown, even if a Playwright operation hangs.
setTimeout(() => {
  fail();
  finish();
}, 58_000);
const deadline = setTimeout(() => {
  fail();
  void close();
}, 50_000);
async function close() {
  if (closing) return;
  closing = true;
  clearTimeout(deadline);
  try {
    await browser?.close();
  } catch {
    fail();
  }
  finish();
}

async function walk() {
  if (!isIPv4(host ?? "") || (mode !== undefined && !mobile) || extra.length)
    finish();
  const origin = `http://${host}`;
  const require = createRequire(
    new URL("../../frontend/package.json", import.meta.url),
  );
  const { chromium } = require("@playwright/test");
  browser = await chromium.launch({ headless: true, timeout: 10_000 });
  const context = await browser.newContext({
    viewport: mobile
      ? { width: 390, height: 844 }
      : { width: 1366, height: 900 },
    isMobile: mobile,
    hasTouch: mobile,
    serviceWorkers: "block",
  });
  context.setDefaultTimeout(7_000);
  await context.routeWebSocket("**/*", (socket) => socket.close());
  const page = await context.newPage();
  page.on("pageerror", fail);
  const cdp = await context.newCDPSession(page);
  await cdp.send("Network.enable");

  // Fetch pauses every hop, including redirects that Playwright routing can skip.
  const requests = new Map();
  function permit(method, address) {
    const url = new URL(address);
    const board = url.protocol === "http:" && url.origin === origin;
    if (board && method === "GET") return true;
    blocked++;
    // Wi-Fi hydration may try to start a scan when its cache is empty.
    if (!(board && url.pathname === "/api/wifi/scan" && method === "POST"))
      fail();
    return false;
  }
  cdp.on("Fetch.requestPaused", ({ requestId, networkId, request }) => {
    const allowed = permit(request.method, request.url);
    if (allowed && networkId) {
      requests.set(networkId, current);
    }
    const action = allowed
      ? cdp.send("Fetch.continueRequest", { requestId })
      : cdp.send("Fetch.failRequest", {
          requestId,
          errorReason: "BlockedByClient",
        });
    action.catch(() => {
      if (!closing) fail();
    });
  });
  await cdp.send("Fetch.enable", {
    patterns: [{ urlPattern: "*", requestStage: "Request" }],
  });
  // Cover other targets (e.g. popups or workers) before navigating.
  await context.route("**/*", (route) => {
    const request = route.request();
    if (permit(request.method(), request.url())) return route.continue();
    return route.abort("blockedbyclient");
  });

  let stream;
  cdp.on("Network.responseReceived", ({ requestId, response }) => {
    if (response.status >= 400) errors.add(requests.get(requestId) ?? current);
    if (
      response.url === `${origin}/events` &&
      response.status === 200 &&
      response.mimeType === "text/event-stream"
    ) {
      stream = requestId;
    }
  });
  cdp.on("Network.eventSourceMessageReceived", ({ requestId }) => {
    if (requestId === stream) sse = true;
  });
  function complete({ requestId }) {
    requests.delete(requestId);
    if (!closing && requestId === stream) {
      sse = false;
      fail();
    }
  }
  cdp.on("Network.loadingFinished", complete);
  cdp.on("Network.loadingFailed", (event) => {
    if (!closing && requests.has(event.requestId))
      errors.add(requests.get(event.requestId));
    complete(event);
  });

  await page.goto(`${origin}/`, {
    waitUntil: "domcontentloaded",
    timeout: 12_000,
  });
  const sidebar = mobile ? "mobile-sidebar" : "desktop-sidebar";
  const toggle = `button[aria-controls="${sidebar}"]`;
  for (const path of paths) {
    current = path;
    const link = `#${sidebar} nav a[href="${path}"]`;
    if (path !== "/") {
      if (mobile) await page.locator(toggle).click();
      await page.locator(link).click();
    }
    await page.waitForURL(`${origin}${path}`, {
      waitUntil: "domcontentloaded",
    });
    await page
      .locator(`${link}[aria-current="page"]`)
      .waitFor({ state: "attached" });
    await page.locator("main").filter({ hasText: /\S/ }).waitFor();
    if (mobile) {
      await page.locator("#mobile-sidebar").waitFor({ state: "hidden" });
    } else if (path === "/") {
      for (const expanded of [false, true]) {
        await page.locator(toggle).click();
        await page.locator(`${toggle}[aria-expanded="${expanded}"]`).waitFor();
      }
    }
    // Give automatic reads time to settle without waiting for the SSE stream to end.
    await page.waitForTimeout(1000);
    visited++;
  }
  if (!sse) fail();
}

try {
  await walk();
} catch {
  fail();
} finally {
  await close();
}
