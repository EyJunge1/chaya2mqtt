import { describe, expect, it } from "vitest";
import { parseChayaStatus, parseOtaStatus, parseWifiScanSnapshot } from "./validate";

describe("parseOtaStatus", () => {
  it("accepts a valid payload", () => {
    expect(
      parseOtaStatus({
        phase: "available",
        channel: "beta",
        localVersion: "1",
        availableVersion: "2",
        bytesDone: 1,
        bytesTotal: 2,
        error: "",
        generation: 3,
      }),
    ).toEqual({
      phase: "available",
      channel: "beta",
      localVersion: "1",
      availableVersion: "2",
      bytesDone: 1,
      bytesTotal: 2,
      error: "",
      generation: 3,
    });
  });

  it("rejects unknown phases", () => {
    expect(() => parseOtaStatus({ phase: "flying", channel: "stable" })).toThrow(/phase/);
  });
});

describe("parseWifiScanSnapshot", () => {
  it("accepts idle pending and failed", () => {
    expect(parseWifiScanSnapshot({ status: "idle" })).toEqual({ status: "idle" });
    expect(parseWifiScanSnapshot({ status: "pending" })).toEqual({ status: "pending" });
    expect(parseWifiScanSnapshot({ status: "failed" })).toEqual({ status: "failed" });
  });

  it("accepts ready with aps", () => {
    expect(
      parseWifiScanSnapshot({
        status: "ready",
        aps: [{ ssid: "Home", rssi: -40, open: false }],
      }),
    ).toEqual({ status: "ready", aps: [{ ssid: "Home", rssi: -40, open: false }] });
  });

  it("rejects ready without aps and unknown status", () => {
    expect(() => parseWifiScanSnapshot({ status: "ready" })).toThrow(/aps/);
    expect(() => parseWifiScanSnapshot({ status: "scanning" })).toThrow(/status/);
  });
});

it("preserves valid heart history and ignores invalid or legacy history", () => {
  const stats = {
    total: 17,
    day: 21000,
    lastRx: 0,
    streak: 2,
    best: 3,
    days: [null, null, null, null, null, [2, 3], [1, 1]],
  };
  expect(parseChayaStatus({ stats }).stats).toEqual(stats);
  const archive = { ...stats, firstMonth: 670, months: [[12, 3], null, [17, 0]] };
  expect(parseChayaStatus({ stats: archive }).stats).toEqual(archive);
  expect(parseChayaStatus({ stats: { ...archive, months: [[1, -1]] } }).stats).toBeUndefined();
  expect(parseChayaStatus({ rx: 4 }).stats).toBeUndefined();
  expect(parseChayaStatus({ stats: { ...stats, days: [] } }).stats).toBeUndefined();
  expect(
    parseChayaStatus({ stats: { ...stats, days: Array(7).fill([-1, 0]) } }).stats,
  ).toBeUndefined();
});
