import { expect, test } from "@playwright/test";
import { resetMock } from "./helpers.ts";

const installName = "Install update";

test("OTA can retry a failed install and finish the simulator lifecycle", async ({
  page,
  request,
}) => {
  await resetMock(request, "update-error");
  await page.goto("/update");
  const phase = page.getByTestId("update-status-phase").locator("dd");
  await expect(phase).toHaveText("Error");
  await page.getByRole("button", { name: installName }).click({ timeout: 3000 });
  await page.getByRole("dialog").getByRole("button", { name: installName }).click();
  await expect(phase).toHaveText("Downloading…");
  await expect(phase).toHaveText("Verifying…");
  await expect(phase).toHaveText("Rebooting…");
  await expect(phase).toHaveText("Idle");
  await expect(page.getByText("1.0.1", { exact: true })).toBeVisible();
  await expect(page.getByRole("button", { name: installName })).toBeDisabled();
});

test("OTA requires checking the selected channel and does not offer a downgrade", async ({
  page,
  request,
}) => {
  await resetMock(request, "update-available");
  await page.goto("/update");
  const phase = page.getByTestId("update-status-phase").locator("dd");
  const install = page.getByRole("button", { name: installName });
  const check = page.getByRole("button", { name: "Check for updates" });
  const channel = page.getByRole("combobox");
  await expect(install).toBeEnabled();
  const installed = page.locator("dd").filter({ hasText: "dev-sim" });
  await expect(installed).toContainText("a10c7e42d390");
  await expect(installed).toContainText("2026-12-10");
  await expect(page.locator("dd").filter({ hasText: "1.0.1" })).toContainText("b23c910acd65");
  await channel.selectOption("beta");
  await expect(install).toBeDisabled({ timeout: 3000 });
  await check.click();
  await expect(install).toBeEnabled();
  await install.click();
  const dialog = page.getByRole("dialog");
  await expect(dialog).toContainText("1.1.0-rc.1");
  await dialog.getByRole("button", { name: installName }).click();
  await expect(phase).toHaveText("Idle");
  await expect(page.getByText("1.1.0-rc.1", { exact: true })).toBeVisible();
  const updated = page.locator("dd").filter({ hasText: "1.1.0-rc.1" });
  await expect(updated).toContainText("c517ab09f124");
  await expect(updated).toContainText("2026-12-20");
  await expect(page.getByText("a10c7e42d390")).toHaveCount(0);

  await channel.selectOption("stable");
  await check.click();
  await expect(check).toBeEnabled();
  await expect(phase).toHaveText("Idle");
  await expect(install).toBeDisabled();
});

test("OTA invalidates an install confirmation when the release changes", async ({
  page,
  request,
}) => {
  await resetMock(request, "update-available");
  await page.goto("/update");
  await page.getByRole("button", { name: installName }).click();
  const dialog = page.getByRole("dialog");
  await expect(dialog).toContainText("1.0.1");
  const response = await request.post("/api/update/check", { data: { channel: "beta" } });
  expect(response.ok()).toBe(true);
  await expect(dialog).not.toBeVisible({ timeout: 3000 });
  await page.getByRole("button", { name: installName }).click();
  await expect(dialog).toContainText("1.1.0-rc.1");
});

test("OTA preserves completed live status when the install response arrives late", async ({
  page,
  request,
}) => {
  await resetMock(request, "update-available");
  let releaseResponse!: () => void;
  const holdResponse = new Promise<void>((resolve) => {
    releaseResponse = resolve;
  });
  await page.route("**/api/update/install", async (route) => {
    const response = await route.fetch();
    await holdResponse;
    await route.fulfill({ response });
  });
  await page.goto("/update");
  const phase = page.getByTestId("update-status-phase").locator("dd");
  await page.getByRole("button", { name: installName }).click();
  const dialog = page.getByRole("dialog");
  const response = page.waitForResponse("**/api/update/install");
  try {
    await dialog.getByRole("button", { name: installName }).click();
    await expect(phase).toHaveText("Idle");
    await expect(page.getByText("1.0.1", { exact: true })).toBeVisible();
  } finally {
    releaseResponse();
  }
  expect((await response).ok()).toBe(true);
  await expect(dialog).not.toBeVisible();
  await expect(phase).toHaveText("Idle");
  await expect(page.getByRole("button", { name: "Check for updates" })).toBeEnabled();
});

test("OTA finishes checking without live events", async ({ page, request }) => {
  await resetMock(request, "update-uptodate");
  await page.route("**/events", (route) => route.abort());
  await page.goto("/update");
  const phase = page.getByTestId("update-status-phase").locator("dd");
  await page.getByRole("button", { name: "Check for updates" }).click();
  await expect(phase).toHaveText("Update available", { timeout: 4000 });
  await expect(page.getByRole("button", { name: installName })).toBeEnabled();
});

test("OTA dismisses confirmation and leaves install retryable after a transport failure", async ({
  page,
  request,
}) => {
  await resetMock(request, "update-available");
  await page.route("**/api/update/install", (route) => route.abort(), { times: 1 });
  await page.goto("/update");
  const install = page.getByRole("button", { name: installName });
  await install.click();
  const dialog = page.getByRole("dialog");
  await dialog.getByRole("button", { name: installName }).click();
  await expect(dialog).not.toBeVisible({ timeout: 3000 });
  await expect(
    page.getByRole("alert").filter({ hasText: "Install could not be started" }),
  ).toBeVisible();
  await expect(install).toBeEnabled();
});
