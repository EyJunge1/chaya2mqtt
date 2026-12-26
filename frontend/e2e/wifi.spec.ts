import { expect, test } from "@playwright/test";
import { resetMock } from "./helpers";

test.beforeEach(async ({ page }) => {
  await page.addInitScript(() => window.localStorage.setItem("chaya2mqtt.lang", "en"));
});

test("AP header fits on mobile and keeps preferences local", async ({ page, request }) => {
  await resetMock(request, "ap-setup");
  await page.setViewportSize({ width: 320, height: 700 });
  await page.addInitScript(() => localStorage.setItem("chaya2mqtt.theme", "light"));
  await page.clock.install();
  const settings: string[] = [];
  page.on("request", (req) => {
    if (new URL(req.url()).pathname === "/api/settings") settings.push(req.method());
  });
  await page.goto("/");
  await page.getByRole("button", { name: "Close simulator" }).click();
  const title = page.locator("header h1");
  await expect(title).toBeVisible();
  expect(await title.evaluate((el) => el.scrollWidth <= el.clientWidth)).toBe(true);
  await page.getByRole("banner").getByRole("button", { name: "Language" }).click();
  await expect(page.locator("html")).toHaveAttribute("lang", "de");
  await page.getByRole("banner").getByRole("button", { name: "Dunkel" }).click();
  await expect(page.locator("html")).toHaveAttribute("data-theme", "dark");
  // Allow the normal 400 ms preference debounce to elapse before checking for requests.
  await page.clock.fastForward(1000);
  expect(settings).toEqual([]);
});

test("long SSIDs and NTP chips fit on narrow screens", async ({ page, request }) => {
  await resetMock(request);
  await page.setViewportSize({ width: 320, height: 700 });
  const ssid = "W".repeat(32);
  await page.route("**/api/wifi/scan", (route) =>
    route.request().method() === "GET"
      ? route.fulfill({ json: { status: "ready", aps: [{ ssid, rssi: -48, open: false }] } })
      : route.continue(),
  );
  await page.goto("/wifi");
  const network = page.getByRole("button", { name: new RegExp(ssid) });
  await network.click();
  await expect(page.getByTestId("wifi-ssid")).toHaveValue(ssid);
  expect(await network.evaluate((el) => el.scrollWidth <= el.clientWidth)).toBe(true);
  const host = "w".repeat(48) + ".test";
  await page.getByTestId("wifi-ntp-add").click();
  await page.getByTestId("wifi-ntp-input").fill(host);
  await page.getByTestId("wifi-ntp-confirm").click();
  const chip = page.getByTestId("wifi-ntp-chip").filter({ hasText: host });
  await expect(chip).toBeVisible();
  expect(await chip.evaluate((el) => el.scrollWidth <= el.parentElement!.clientWidth)).toBe(true);
});

test("wifi scan selection does not carry a password over to a different network", async ({
  page,
  request,
}) => {
  await resetMock(request, "ap-setup");
  await page.goto("/");
  const first = page.getByRole("button", { name: /MockNet.*dBm/ });
  const second = page.getByRole("button", { name: /IoT-Lab.*dBm/ });
  await expect(first).toHaveAttribute("aria-pressed", "false");
  await first.click();
  await expect(first).toHaveAttribute("aria-pressed", "true");
  const password = page.locator('input[type="password"]');
  await password.fill("first-network-password");
  await first.click();
  await expect(password).toHaveValue("first-network-password");
  await second.click();
  await expect(password).toHaveValue("");
  await expect(first).toHaveAttribute("aria-pressed", "false");
  await expect(second).toHaveAttribute("aria-pressed", "true");
  await page.getByTestId("wifi-ssid").fill("OtherNetwork");
  await expect(second).toHaveAttribute("aria-pressed", "false");
});

test("wifi config arriving late hydrates untouched settings without replacing the edited SSID", async ({
  page,
  request,
}) => {
  await resetMock(request, "wifi-static");
  let releaseConfig!: () => void;
  const configGate = new Promise<void>((resolve) => (releaseConfig = resolve));
  await page.route("**/api/wifi/config", async (route) => {
    const response = await route.fetch();
    await configGate;
    await route.fulfill({ response });
  });
  const config = await (await request.get("/api/wifi/config")).json();
  expect(config.mode).toBe("static");
  await page.goto("/wifi");
  const ssid = page.getByTestId("wifi-ssid");
  try {
    await ssid.fill("EditedNet");
  } finally {
    releaseConfig();
  }
  await expect(page.getByTestId("wifi-ip")).toHaveValue(config.ip);
  await expect(page.getByTestId("wifi-gateway")).toHaveValue(config.gateway);
  await expect(ssid).toHaveValue("EditedNet");
});

test("wifi renders duplicate DNS slots and removes only the chosen slot", async ({
  page,
  request,
}) => {
  await resetMock(request, "sta-connected");
  await page.route("**/api/wifi/config", async (route) => {
    const response = await route.fetch();
    const config = await response.json();
    await route.fulfill({ response, json: { ...config, dns1: "1.1.1.1", dns2: "1.1.1.1" } });
  });
  await page.goto("/wifi");
  const chips = page.getByTestId("wifi-dns-chip");
  await expect(chips).toHaveCount(2);
  await page.getByTestId("wifi-dns-remove").first().click();
  await expect(chips).toHaveCount(1);
  await page.getByTestId("wifi-dns-add").click();
  await page.getByTestId("wifi-dns-input").fill("1.1.1.1");
  await expect(page.getByTestId("wifi-dns-confirm")).toBeDisabled();
});

test("wifi testing accepts status responses slower than the polling interval", async ({
  page,
  request,
}) => {
  await resetMock(request, "ap-test-ok");
  await page.route("**/api/wifi/connect-status", async (route) => {
    const response = await route.fetch();
    await new Promise((resolve) => setTimeout(resolve, 900));
    await route.fulfill({ response });
  });
  await page.goto("/wifi-testing");
  await expect(page.getByRole("button", { name: "Save & reboot" })).toBeVisible();
});

test("wifi retry recovers when the board starts testing but the POST response is lost", async ({
  page,
  request,
}) => {
  await resetMock(request, "ap-test-ok");
  let retries = 0;
  await page.route("**/api/wifi/connect-status", (route) =>
    route.fulfill({ json: { state: retries ? "ok" : "fail", ssid: "HomeNet" } }),
  );
  await page.route("**/api/wifi/connect-retry", (route) => {
    retries++;
    return route.abort("failed");
  });
  await page.goto("/wifi-testing");
  await page.getByRole("button", { name: "Try again" }).click();
  await expect(page.getByRole("button", { name: "Save & reboot" })).toBeEnabled();
  expect(retries).toBe(1);
});

test("wifi testing cannot commit twice while waiting to redirect", async ({ page, request }) => {
  await resetMock(request, "ap-test-ok");
  await page.route("**/api/wifi/connect-commit", (route) =>
    route.fulfill({ json: { ok: true, message: "committed", next: "/" } }),
  );
  await page.goto("/wifi-testing");
  const commit = page.getByRole("button", { name: "Save & reboot" });
  await commit.click();
  await expect(page.getByText(/Wi.Fi saved — rebooting/)).toBeVisible();
  await expect(commit).toBeDisabled({ timeout: 1_000 });
  await expect(page).toHaveURL(/\/$/);
});
