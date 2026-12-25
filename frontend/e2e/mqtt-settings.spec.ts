import { expect, test } from "@playwright/test";
import { fieldInput, resetMock } from "./helpers";

test.beforeEach(async ({ page, request }) => {
  await page.addInitScript(() => {
    localStorage.setItem("chaya2mqtt.lang", "en");
    localStorage.setItem("chaya2mqtt.theme", "light");
  });
  await resetMock(request);
});

test("MQTT values fit beside the sidebar and the broker input stacks on mobile", async ({
  page,
}) => {
  await page.setViewportSize({ width: 768, height: 900 });
  await page.goto("/mqtt");
  const broker = page.getByText("mqtts://mqtt.example.com:8883", { exact: true });
  await expect(broker).toBeVisible();
  await expect.poll(() => broker.evaluate((el) => el.scrollWidth - el.clientWidth)).toBe(0);
  await page.setViewportSize({ width: 320, height: 700 });
  const protocol = page.getByTestId("mqtt-proto-mqtt");
  const input = fieldInput(page, "Broker");
  await expect
    .poll(async () => (await input.boundingBox())!.y)
    .toBeGreaterThan((await protocol.boundingBox())!.y);
});

test("MQTT status reflects the active broker, not unsaved edits", async ({ page }) => {
  await page.goto("/mqtt");
  const activeBroker = page.getByText("mqtts://mqtt.example.com:8883", { exact: true });
  await expect(activeBroker).toBeVisible();
  await fieldInput(page, "Broker").fill("draft.example.com");
  await page.getByTestId("mqtt-proto-mqtt").click();
  await expect(activeBroker).toBeVisible();
  await page.getByRole("main").getByRole("button", { name: "Save", exact: true }).click();
  await expect(page.getByText("mqtt://draft.example.com:1883", { exact: true })).toBeVisible();
});

test("Unpair does not save unrelated MQTT edits", async ({ page, request }) => {
  const before = await (await request.get("/api/mqtt")).json();
  await page.goto("/mqtt");
  await fieldInput(page, "Broker").fill("draft.example.com");
  await page.getByTestId("mqtt-pairing-id").fill("123456");
  await page.getByRole("button", { name: "Unpair", exact: true }).click();
  await expect.poll(async () => (await (await request.get("/api/mqtt")).json()).partnerId).toBe("");
  expect(await (await request.get("/api/mqtt")).json()).toMatchObject({
    server: before.server,
    pairingId: before.pairingId,
    username: before.username,
    topicPub: before.topicPub,
  });
});

test("Settings requires a reset period instead of silently ignoring a blank value", async ({
  page,
}) => {
  await page.goto("/settings/device");
  const reset = fieldInput(page, "Reset period");
  await reset.fill("");
  await expect(reset).toHaveJSProperty("required", true);
  expect(await reset.evaluate((input: HTMLInputElement) => input.validity.valueMissing)).toBe(true);
});

test("Settings locks numeric and time inputs during a save", async ({ page }) => {
  let releasePost!: () => void;
  const postGate = new Promise<void>((resolve) => (releasePost = resolve));
  await page.route("**/api/settings", async (route) => {
    if (route.request().method() === "POST") await postGate;
    await route.continue();
  });
  await page.goto("/settings/device");
  await page.getByRole("switch", { name: "Sound on send" }).click();
  await page.getByRole("switch", { name: "Quiet hours" }).click();
  const reset = fieldInput(page, "Reset period");
  const volume = fieldInput(page, "Volume");
  const start = page.getByLabel("From", { exact: true });
  const save = page.getByRole("main").getByRole("button", { name: "Save", exact: true });
  await reset.fill("7");
  await start.fill("22:00");
  try {
    await save.click();
    await expect(reset).toBeDisabled({ timeout: 1_000 });
    await expect(volume).toBeDisabled();
    await expect(start).toBeDisabled();
  } finally {
    releasePost();
  }
  await expect(save).toBeEnabled();
  await expect(reset).toHaveValue("7");
  await expect(start).toHaveValue("22:00");
});
