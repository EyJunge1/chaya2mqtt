import { expect, test } from "@playwright/test";
import { fieldInput, resetMock, waitForAppReady } from "./helpers";

test.beforeEach(async ({ page, request }) => {
  await page.addInitScript(() => {
    window.localStorage.setItem("chaya2mqtt.lang", "en");
    window.localStorage.setItem("chaya2mqtt.theme", "light");
  });
  await resetMock(request, "sta-connected");
});

test("app boots and navigates @smoke", async ({ page }) => {
  await waitForAppReady(page);
  await expect(page.getByTestId("dashboard-hearts")).toBeVisible();
  await page.getByRole("link", { name: "MQTT" }).first().click();
  await expect(page).toHaveURL(/\/mqtt$/);
  await expect(page.getByText("a1b2c3").first()).toBeVisible();
  await page.getByRole("group", { name: "Settings" }).getByRole("link", { name: "Device" }).click();
  await expect(page).toHaveURL(/\/settings\/device$/);
  await expect(page.getByRole("combobox", { name: "Language" })).toBeVisible();
});

test("statistics grid uses square units at all sizes", async ({ page }) => {
  await waitForAppReady(page);
  await page.getByRole("button", { name: "Close simulator" }).click();
  const cells = page.locator("[data-home-tile]");
  await expect(cells).toHaveCount(3);
  for (const width of [320, 390, 1280]) {
    await page.setViewportSize({ width, height: 800 });
    for (const editing of [false, true]) {
      if (editing) await page.getByRole("button", { name: "Customize statistics" }).click();
      const [total, streak, week] = await cells.evaluateAll((nodes) =>
        nodes.map((node) => {
          const box = node.getBoundingClientRect();
          const panel = node.querySelector("section")!;
          return {
            width: box.width,
            height: box.height,
            overflow: panel.scrollHeight - panel.clientHeight,
            bottom: box.bottom - panel.getBoundingClientRect().bottom,
          };
        }),
      );
      expect(total.width).toBeCloseTo(total.height, 0);
      expect(streak.height).toBe(total.height);
      expect(week.height).toBe(total.height);
      for (const cell of [total, streak, week]) {
        expect(cell.overflow).toBeLessThanOrEqual(1);
        expect(cell.bottom).toBeCloseTo(0, 0);
      }
      if (editing) {
        const resize = page.getByRole("button", { name: "2×2: Last 7 Days" });
        await resize.evaluate((el) => el.scrollIntoView({ block: "center" }));
        await resize.click();
        const large = await cells.last().boundingBox();
        expect(large!.height).toBeCloseTo(week.width, 0);
        await page.getByRole("button", { name: "Reset layout" }).click();
        await page.getByRole("button", { name: "Done" }).click();
      }
    }
  }
});

test("all statistics sizes fit on narrow screens and survive reload", async ({ page }) => {
  await page.setViewportSize({ width: 320, height: 740 });
  await waitForAppReady(page);
  await page.getByRole("button", { name: "Close simulator" }).click();
  await page.getByRole("button", { name: "Customize statistics" }).click();
  for (const name of ["Monthly activity", "Last heart received"]) {
    await page.getByRole("button", { name: `Add: ${name}` }).click();
  }
  const cells = page.locator("[data-home-tile]");
  await expect(cells).toHaveCount(5);
  for (const cell of await cells.all()) {
    const kind = await cell.getAttribute("data-home-tile");
    const sizes = kind === "last" || kind === "streak" ? 2 : 3;
    for (let i = 0; i < sizes; i++) {
      const handle = cell.locator(":scope > button");
      await handle.evaluate((el) => el.scrollIntoView({ block: "center" }));
      await handle.click();
      const metrics = await cell.evaluate((el) => {
        const panel = el.querySelector("section")!;
        return [panel.scrollHeight - panel.clientHeight, panel.scrollWidth - panel.clientWidth];
      });
      expect(Math.max(...metrics), `${kind} at size ${i}`).toBeLessThanOrEqual(1);
    }
  }
  await page.getByRole("button", { name: "Done" }).click();
  await page.reload();
  await expect(cells).toHaveCount(5);
  await expect(page.getByRole("group", { name: "Monthly activity" })).toBeVisible();
});

test("desktop sidebar keeps icons aligned and collapses the settings gap", async ({ page }) => {
  await waitForAppReady(page);
  const sidebar = page.locator("#desktop-sidebar");
  await expect(sidebar).toBeVisible();
  const positions = () =>
    sidebar.locator("a svg").evaluateAll((icons) =>
      icons.map((icon) => {
        const { x, y } = icon.getBoundingClientRect();
        return [x, y];
      }),
    );
  const initial = await positions();
  expect(initial.length).toBeGreaterThan(1);
  for (const width of [64, 268]) {
    await page.getByTestId("sidebar-collapse-toggle").click();
    await sidebar.evaluate((el) => {
      for (const animation of el.getAnimations({ subtree: true })) {
        animation.pause();
        animation.currentTime = 80;
      }
    });
    const midway = await positions();
    expect(midway.slice(0, 2)).toEqual(initial.slice(0, 2));
    expect(midway.map(([x]) => x)).toEqual(initial.map(([x]) => x));
    await sidebar.evaluate((el) => el.getAnimations({ subtree: true }).forEach((a) => a.finish()));
    await expect(sidebar).toHaveCSS("width", `${width}px`);
    if (width === 64) {
      const link = sidebar.getByRole("link", { name: "MQTT" });
      await expect(link).toHaveCSS("width", "40px");
      await expect(link).toHaveCSS("height", "40px");
      const box = await link.locator("svg").boundingBox();
      expect(box!.x + box!.width / 2).toBe(width / 2);
    }
    const final = await positions();
    if (width === 64) {
      const links = final.slice(1);
      for (let i = 1; i < links.length; i++) {
        expect(links[i][1] - links[i - 1][1]).toBe(42);
      }
    } else {
      expect(final).toEqual(initial);
    }
  }
});

test("mobile sidebar opens from the header and closes after navigation", async ({ page }) => {
  await page.setViewportSize({ width: 390, height: 844 });
  await waitForAppReady(page);
  await page.getByRole("button", { name: "Close simulator" }).click();
  const toggle = page.getByRole("button", { name: "Expand sidebar" });
  const drawer = page.getByRole("dialog", { name: "Main navigation" });
  await expect(page.getByRole("navigation")).toHaveCount(0);
  await toggle.click();
  await expect(drawer).toBeVisible();
  await page.keyboard.press("Escape");
  await expect(drawer).not.toBeVisible();
  await expect(toggle).toBeFocused();
  await toggle.click();
  await drawer.getByRole("link", { name: "Device" }).click();
  await expect(page).toHaveURL(/\/settings\/device$/);
  await expect(drawer).not.toBeVisible();
  await expect(page.getByRole("combobox", { name: "Language" })).toBeVisible();
  await page.goto("/settings");
  await expect(page).toHaveURL(/\/settings\/device$/);
});

test("desktop workspace is framed, mobile and AP setup stay flush", async ({ page, request }) => {
  await page.setViewportSize({ width: 1280, height: 900 });
  await waitForAppReady(page);
  const workspace = page.getByTestId("workspace");
  await expect(workspace).toHaveCSS("border-top-width", "1px");
  await expect(workspace).toHaveCSS("margin-right", "8px");
  await expect(workspace).toHaveCSS("margin-top", "8px");
  await expect(page.getByRole("complementary")).toHaveCSS("width", "268px");
  const scroller = page.getByTestId("content-scroll");
  // Headless Firefox on macOS can compute even an explicit `thin` as `none`.
  const thin = await scroller.evaluate((el) => {
    const probe = document.createElement("div");
    probe.style.cssText = "overflow:auto;scrollbar-width:thin";
    el.append(probe);
    const width = getComputedStyle(probe).scrollbarWidth;
    probe.remove();
    return width;
  });
  await expect(scroller).toHaveCSS("scrollbar-width", thin);
  await expect(scroller).toHaveCSS("overflow-y", "auto");
  await page.setViewportSize({ width: 1280, height: 360 });
  await scroller.evaluate((el) => el.scrollTo(0, 100));
  await expect.poll(() => scroller.evaluate((el) => el.scrollTop)).toBeGreaterThan(0);
  await scroller.evaluate((el) => el.scrollTo(0, 0));
  await page.setViewportSize({ width: 1280, height: 900 });
  await expect(scroller).toHaveCSS("scrollbar-gutter", "stable");
  const main = page.getByRole("main");
  await expect(main.getByRole("link", { name: /Wi.Fi connected/i })).toHaveAttribute(
    "href",
    "/wifi",
  );
  await main.getByRole("link", { name: /MQTT connected/i }).click();
  await expect(page).toHaveURL(/\/mqtt$/);
  await expect(workspace).toHaveCSS("border-top-width", "1px");

  await page.setViewportSize({ width: 390, height: 844 });
  await expect(workspace).toHaveCSS("border-top-width", "0px");
  await page.setViewportSize({ width: 1280, height: 900 });
  await resetMock(request, "ap-setup");
  await waitForAppReady(page);
  await expect(workspace).toHaveCSS("border-top-width", "0px");
});

test("mqtt save and unpair @smoke", async ({ page, request }) => {
  await resetMock(request, "sta-mqtt-unpaired");
  await waitForAppReady(page);
  await page.goto("/mqtt");
  await expect(fieldInput(page, "Broker")).toHaveValue(/.+/);

  await page.getByTestId("mqtt-partner-id").fill("abcdef");
  await page.getByRole("main").getByRole("button", { name: "Save", exact: true }).first().click();
  const saved = page.getByText(/Saved\. MQTT is reconnecting/i);
  await expect(saved).toBeVisible();
  await page.getByRole("button", { name: "Close", exact: true }).click();
  await expect(saved).toHaveCount(0);

  await page.getByRole("main").getByRole("button", { name: "Unpair", exact: true }).click();
  await expect(saved).toBeVisible();
  await expect(page.getByTestId("mqtt-partner-id")).toHaveValue("");
});

test("wifi test then commit in AP mode", async ({ page, request }) => {
  await resetMock(request, "ap-setup");
  await waitForAppReady(page);
  await expect(fieldInput(page, "SSID")).toBeVisible();
  await fieldInput(page, "SSID").fill("TestNet");
  await fieldInput(page, "Password").fill("secret123");
  await page.getByRole("button", { name: "Test & connect" }).click();
  await expect(page).toHaveURL(/\/wifi-testing$/);
  await expect(page.getByRole("button", { name: "Save & reboot" })).toBeEnabled({
    timeout: 15_000,
  });
  const commit = page.waitForResponse(
    (r) => r.url().includes("/api/wifi/connect-commit") && r.request().method() === "POST",
  );
  await page.getByRole("button", { name: "Save & reboot" }).click();
  expect((await commit).status()).toBe(200);
  await expect(page.getByText(/rebooting|Neustart/i)).toBeVisible();
});

test("diagnostics live via SSE counters @smoke", async ({ page }) => {
  await waitForAppReady(page);
  await expect(page.getByTestId("dashboard-hearts")).toBeVisible();
  await expect(page.getByTestId("dashboard-rx-count")).toBeVisible();
  await expect(page.getByTestId("dashboard-tx-count")).toBeVisible();
});

test("ota check success and error paths", async ({ page, request }) => {
  await resetMock(request, "update-available");
  await waitForAppReady(page);
  await page.goto("/update");
  await expect(page.getByTestId("update-status-phase")).toBeVisible();
  await page.getByRole("button", { name: /Check for updates/i }).click();
  await expect(page.getByTestId("update-status-phase")).toBeVisible();

  await resetMock(request, "update-error");
  await page.reload();
  await waitForAppReady(page);
  await page.goto("/update");
  await expect(
    page.getByRole("alert").filter({ hasText: /Update failed|Update fehlgeschlagen/i }),
  ).toBeVisible();
});

test("device load fault recovers via simulator reset @smoke", async ({ page, request }) => {
  await resetMock(request, "device-unreachable");
  await page.goto("/");
  // Boot retries a few times before the unreachable UI (BOOT_ATTEMPTS * BOOT_RETRY_MS).
  await expect(page.getByText(/Could not connect to the device/i)).toBeVisible({
    timeout: 10_000,
  });
  await expect(page.getByText("Simulator", { exact: true })).toBeVisible();

  await resetMock(request, "sta-connected");
  await page.getByRole("button", { name: /Try again|Erneut/i }).click();
  await expect(page.getByRole("navigation", { name: /main navigation/i })).toBeVisible();
});

test("mqtt page load fault shows retry block @smoke", async ({ page, request }) => {
  await resetMock(request, "mqtt-load-fail");
  await waitForAppReady(page);
  await page.goto("/mqtt");
  await expect(page.getByText("Could not load the broker configuration.")).toBeVisible();
  await expect(page.getByRole("main").getByRole("button", { name: "Try again" })).toBeVisible();
});

test("sse disconnect shows reconnecting banner @smoke", async ({ page, request }) => {
  await resetMock(request, "sse-disconnected");
  await waitForAppReady(page);
  await expect(page.getByText(/Live connection interrupted/i)).toBeVisible();
});

test("wifi scan empty state in AP setup @smoke", async ({ page, request }) => {
  await resetMock(request, "wifi-scan-empty");
  await waitForAppReady(page);
  await expect(page.getByText("No networks found")).toBeVisible({ timeout: 10_000 });
});

test("settings save fault shows toast @smoke", async ({ page, request }) => {
  await resetMock(request, "settings-save-fail");
  await waitForAppReady(page);
  await page.goto("/settings/device");
  await page.getByRole("main").getByRole("button", { name: "Save", exact: true }).first().click();
  await expect(page.getByText("Save failed")).toBeVisible();
});

test("settings save success shows toast @smoke", async ({ page }) => {
  await waitForAppReady(page);
  await page.goto("/settings/device");
  await page.getByRole("main").getByRole("button", { name: "Save", exact: true }).first().click();
  await expect(page.getByText("Saved", { exact: true })).toBeVisible();
});

test("confirmed send shows a temporary heart burst", async ({ page }) => {
  await waitForAppReady(page);
  await page.setViewportSize({ width: 1024, height: 768 });
  const burst = page.getByTestId("sent-hearts");
  await expect(burst).toHaveCount(0);
  await page.getByRole("button", { name: /Send heart/i }).click();
  await expect(page.getByText("Heart sent", { exact: true })).toBeVisible();
  await expect(burst.locator("svg")).toHaveCount(6);
  await expect(page.getByRole("button", { name: "Open simulator" })).toBeVisible();
  await expect(burst).toHaveCount(0);
});

test("failed send shows only the error toast", async ({ page, request }) => {
  await resetMock(request, "heart-send-fail");
  await waitForAppReady(page);
  await page.getByRole("button", { name: /Send heart/i }).click();
  await expect(page.getByText("Send failed", { exact: true })).toBeVisible();
  await expect(page.getByTestId("sent-hearts")).toHaveCount(0);
});

test("heart busy toast from simulator scenario @smoke", async ({ page, request }) => {
  await resetMock(request, "heart-busy");
  await waitForAppReady(page);
  await page.getByRole("button", { name: /Send heart/i }).click();
  await expect(page.getByText(/Heart still sending/i)).toBeVisible();
});

test("battery critical icon from simulator scenario @smoke", async ({ page, request }) => {
  await resetMock(request, "battery-critical");
  await waitForAppReady(page);
  await expect(page.getByLabel(/Battery: 8%/i)).toBeVisible();
  await expect(page.getByText("8%")).toBeVisible();
  await expect(
    page.getByRole("status").filter({ hasText: "Battery critically low" }),
  ).toBeVisible();
});

test("ota install confirm starts downloading", async ({ page, request }) => {
  await resetMock(request, "update-available");
  await waitForAppReady(page);
  await page.goto("/update");
  await page.getByRole("button", { name: /Check for updates/i }).click();
  await expect(
    page.getByRole("button", { name: /Install update|Update installieren/i }),
  ).toBeVisible({
    timeout: 10_000,
  });
  await page.getByRole("button", { name: /Install update|Update installieren/i }).click();
  await expect(page.getByRole("dialog")).toBeVisible();
  await page
    .getByRole("dialog")
    .getByRole("button", { name: /Install update|Update installieren/i })
    .click();
  await expect(page.getByText(/Downloading|Herunterladen/i).first()).toBeVisible({
    timeout: 10_000,
  });
});

test("factory reset confirm posts and enters AP setup", async ({ page, request }) => {
  await resetMock(request, "sta-connected");
  await waitForAppReady(page);
  await page.goto("/settings/device");
  const resetPromise = page.waitForResponse(
    (r) => r.url().includes("/api/factory-reset") && r.request().method() === "POST",
  );
  await page
    .getByRole("main")
    .getByRole("button", { name: /Delete everything|Alles löschen/i })
    .click();
  await expect(page.getByRole("dialog").getByRole("button", { name: "Cancel" })).toBeFocused();
  await page
    .getByRole("dialog")
    .getByRole("button", { name: /Delete everything|Alles löschen/i })
    .click();
  const res = await resetPromise;
  expect(res.status()).toBe(202);
  // Mock switches to ap-setup after reset (FE-14).
  await expect(page.getByRole("button", { name: /Test & connect/i })).toBeVisible({
    timeout: 15_000,
  });
});

test("settings nvsOk false shows save-failed toast", async ({ page, request }) => {
  await resetMock(request, "settings-nvs-fail");
  await waitForAppReady(page);
  await page.goto("/settings/device");
  await page.getByRole("main").getByRole("button", { name: "Save", exact: true }).first().click();
  await expect(page.getByText("Save failed")).toBeVisible();
});

test("wifi commit returns absolute next URL", async ({ request }) => {
  await resetMock(request, "ap-test-ok");
  const commit = await request.post("/api/wifi/connect-commit", {
    data: {},
  });
  const commitBody = (await commit.json()) as { ok: boolean; next?: string };
  expect(commitBody.ok).toBeTruthy();
  expect(commitBody.next).toMatch(/^http:\/\/\d+\.\d+\.\d+\.\d+\//);
});
