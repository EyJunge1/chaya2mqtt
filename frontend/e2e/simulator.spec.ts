import { expect, test } from "@playwright/test";
import { resetMock, waitForAppReady } from "./helpers";

test("simulator opens the selected page across device mode changes", async ({ page, request }) => {
  await resetMock(request);
  await waitForAppReady(page);
  await expect(page.getByTestId("dashboard-hearts")).toBeVisible();

  await page.getByRole("button", { name: "AP setup", exact: true }).click();
  await page.getByRole("button", { name: "Test success", exact: true }).click();
  await expect(page).toHaveURL(/\/wifi-testing$/);
  await expect(page.getByRole("button", { name: "Save & reboot" })).toBeEnabled();

  await page.getByRole("button", { name: "Update", exact: true }).click();
  await page.getByRole("button", { name: "Update ready", exact: true }).click();
  await expect(page).toHaveURL(/\/update$/);
  await expect(page.getByTestId("update-status-phase")).toBeVisible();
});

test("simulator reports a failed scenario change and permits retry on mobile", async ({
  page,
  request,
}) => {
  await page.setViewportSize({ width: 375, height: 700 });
  await resetMock(request);
  await waitForAppReady(page);
  await page.route("**/api/_mock/scenario", (route) => route.abort(), { times: 1 });

  await page.getByRole("button", { name: "Connection", exact: true }).click();
  const scenario = page.getByRole("button", { name: "STA online", exact: true });
  await scenario.click();
  const error = page.getByRole("alert").filter({ hasText: "Could not switch simulator scenario." });
  await expect(error).toBeVisible();
  await expect(scenario).toBeEnabled();
  await scenario.click();
  await expect(error).not.toBeVisible();
  await expect(page.getByTestId("dashboard-hearts")).toBeVisible();
});
