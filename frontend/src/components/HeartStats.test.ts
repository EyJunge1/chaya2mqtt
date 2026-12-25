import { cleanup, fireEvent, render, screen } from "@testing-library/svelte";
import { afterEach, expect, it, vi } from "vitest";
import type { HeartStats as Stats } from "../api/types.ts";
import { setLanguage } from "../i18n/store.ts";
import HeartStats from "./HeartStats.svelte";
import HomeGrid from "./HomeGrid.svelte";

const stats: Stats = {
  total: 45,
  streak: 1,
  best: 3,
  lastRx: 0,
  day: Date.UTC(2026, 0, 1) / 86400000,
  days: [null, [0, 0], [1, 0], [0, 2], null, [4, 5], [2, 3]],
};

afterEach(() => {
  cleanup();
  localStorage.clear();
  vi.useRealTimers();
  setLanguage("en");
});

it("breaks both weekly lines at missing days but plots zero counts", () => {
  const { container } = render(HeartStats, { stats, tile: "week" });
  const lines = container.querySelectorAll("svg path[stroke-linejoin]");
  expect(lines).toHaveLength(2);
  for (const line of lines) {
    expect(line.getAttribute("d")?.trim()).toMatch(/^M3 92 L5 .* L7 .* M11 .* L13 /);
  }
});

it("previews UTC history and keeps the selected day after hover", async () => {
  setLanguage("en");
  render(HeartStats, { stats });
  const days = screen.getAllByRole("button", { name: /^(Dec|Jan).*202[56]/ });
  expect(days).toHaveLength(7);
  expect(screen.getByText("+5 today")).toBeTruthy();
  expect(screen.getByText("Jan 1, 2026 · Received: 2 · Sent: 3")).toBeTruthy();
  await fireEvent.click(days[1]);
  await fireEvent.mouseEnter(days[0]);
  expect(screen.getByText("Dec 26, 2025 · Unknown")).toBeTruthy();
  await fireEvent.mouseLeave(days[0]);
  expect(screen.getByText("Dec 27, 2025 · Received: 0 · Sent: 0")).toBeTruthy();
  await fireEvent.focus(days[3]);
  expect(screen.getByText("Dec 29, 2025 · Received: 0 · Sent: 2")).toBeTruthy();
});

it("shows both weekly point values on hover, focus and tap, including overlapping zeros", async () => {
  setLanguage("en");
  render(HeartStats, { stats, tile: "week" });
  const days = screen.getAllByRole("button");
  await fireEvent.mouseEnter(days[5]);
  expect(screen.getByRole("tooltip")).toHaveTextContent(/Received:\s*4\s*Sent:\s*5/);
  await fireEvent.mouseLeave(days[5]);
  expect(screen.queryByRole("tooltip")).toBeNull();
  await fireEvent.focus(days[1]);
  expect(screen.getByRole("tooltip")).toHaveTextContent(/Received:\s*0\s*Sent:\s*0/);
  await fireEvent.blur(days[1]);
  expect(screen.queryByRole("tooltip")).toBeNull();
  await fireEvent.click(days[6]);
  expect(screen.getByRole("tooltip")).toHaveTextContent(/Received:\s*2\s*Sent:\s*3/);
  await fireEvent.keyDown(days[6], { key: "Escape" });
  expect(screen.queryByRole("tooltip")).toBeNull();
  await fireEvent.mouseEnter(days[0]);
  expect(screen.queryByRole("tooltip")).toBeNull();
});

it("shows daily totals on hover, focus and tap", async () => {
  setLanguage("en");
  render(HeartStats, { stats, tile: "total" });
  const bars = screen.getAllByRole("button", { name: /^Total Hearts: .*202[56]/ });
  await fireEvent.mouseEnter(bars[5]);
  expect(screen.getByRole("tooltip")).toHaveTextContent("Dec 31, 2025 · 9 hearts");
  await fireEvent.mouseLeave(bars[5]);
  expect(screen.queryByRole("tooltip")).toBeNull();
  await fireEvent.focus(bars[2]);
  expect(screen.getByRole("tooltip")).toHaveTextContent("1 heart");
  await fireEvent.click(bars[1]);
  expect(screen.getByRole("tooltip")).toHaveTextContent("0 hearts");
  await fireEvent.mouseEnter(bars[0]);
  expect(screen.getByRole("tooltip")).toHaveTextContent("Unknown");
  await fireEvent.keyDown(bars[0], { key: "Escape" });
  expect(screen.queryByRole("tooltip")).toBeNull();
});

it("remembers independent display modes and distinguishes zero from missing data", async () => {
  setLanguage("en");
  const view = render(HomeGrid, { stats });
  const button = (name: string) => screen.getByRole("button", { name });
  expect(screen.getByRole("group", { name: "Hearts per day · last 7 days" })).toBeTruthy();
  expect(screen.queryByRole("button", { name: "Total Hearts: Numbers" })).toBeNull();
  await fireEvent.click(button("Customize statistics"));
  await fireEvent.click(button("Total Hearts: Numbers"));
  expect(screen.queryByRole("group")).toBeNull();
  await fireEvent.click(button("Last 7 Days: Numbers"));
  expect(button("Dec 27, 2025 · Received: 0 · Sent: 0").textContent).toContain("0");
  expect(button("Dec 26, 2025 · Unknown").textContent).toContain("—");
  await fireEvent.click(button("Add: Total Hearts"));
  await fireEvent.click(button("Done"));
  expect(screen.getAllByRole("heading", { name: "Total Hearts" })).toHaveLength(2);
  expect(screen.getByRole("group")).toBeTruthy();
  view.unmount();
  render(HomeGrid, { stats });
  await fireEvent.click(button("Customize statistics"));
  expect(button("Total Hearts: Numbers")).toBeTruthy();
  expect(button("Total Hearts: Chart")).toBeTruthy();
  expect(button("Last 7 Days: Chart")).toBeTruthy();
  await fireEvent.click(button("Heart Streak: Numbers"));
  expect(button("Heart Streak: Chart")).toBeTruthy();
  await fireEvent.click(button("Total Hearts: Chart"));
  expect(screen.getAllByRole("group")).toHaveLength(2);
  await fireEvent.click(screen.getAllByRole("button", { name: "Hide: Total Hearts" })[0]);
  expect(screen.getByRole("group")).toBeTruthy();
});

it("does not invent dates or counts before synchronization", () => {
  setLanguage("de");
  render(HeartStats, { stats: { ...stats, day: 0 } });
  expect(screen.getByText("Heute: —")).toBeTruthy();
  expect(screen.getByText("Warten auf Zeitsynchronisation")).toBeTruthy();
  expect(screen.getByText("Unbekannt")).toBeTruthy();
});

it("keeps last receipt out of the weekly chart", () => {
  setLanguage("en");
  render(HeartStats, { stats, tile: "week" });
  expect(screen.queryByText(/Last heart received/)).toBeNull();
});

it("updates the last receipt without a status refresh", async () => {
  vi.useFakeTimers();
  setLanguage("de");
  render(HeartStats, {
    tile: "last",
    stats: { ...stats, lastRx: Math.floor(Date.now() / 1000) - 50 },
  });
  expect(screen.getByText("gerade eben")).toBeTruthy();
  await vi.advanceTimersByTimeAsync(15000);
  expect(screen.getByText("vor 1 Minute")).toBeTruthy();
});
