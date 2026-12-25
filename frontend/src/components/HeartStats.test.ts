import { cleanup, fireEvent, render, screen } from "@testing-library/svelte";
import { afterEach, expect, it, vi } from "vitest";
import type { HeartStats as Stats } from "../api/types.ts";
import { setLanguage } from "../i18n/store.ts";
import HeartStats from "./HeartStats.svelte";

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
  vi.useRealTimers();
  setLanguage("en");
});

it("previews UTC history and keeps the selected day after hover", async () => {
  setLanguage("en");
  render(HeartStats, { stats });
  const days = screen.getAllByRole("button");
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

it("does not invent dates or counts before synchronization", () => {
  setLanguage("de");
  render(HeartStats, { stats: { ...stats, day: 0 } });
  expect(screen.getByText("Heute: —")).toBeTruthy();
  expect(screen.getByText("Warten auf Zeitsynchronisation")).toBeTruthy();
  expect(screen.getByText("Unbekannt")).toBeTruthy();
});

it("updates the last receipt without a status refresh", async () => {
  vi.useFakeTimers();
  setLanguage("de");
  render(HeartStats, { stats: { ...stats, lastRx: Math.floor(Date.now() / 1000) - 50 } });
  expect(screen.getByText("gerade eben")).toBeTruthy();
  await vi.advanceTimersByTimeAsync(15000);
  expect(screen.getByText("vor 1 Minute")).toBeTruthy();
});
