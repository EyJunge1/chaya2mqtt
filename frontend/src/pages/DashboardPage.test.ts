import { cleanup, fireEvent, render, screen, waitFor } from "@testing-library/svelte";
import { afterEach, describe, expect, it, vi } from "vitest";
import type { ChayaStatus, DeviceInfo, WifiStatus } from "../api/types.ts";
import { setLanguage } from "../i18n/store.ts";
import DashboardPage from "./DashboardPage.svelte";

const sendChaya = vi.fn();
const startWifiScan = vi.fn();
const scanWifi = vi.fn();
const getWifiConfig = vi.fn();

vi.mock("../api/client", () => ({
  api: {
    sendChaya: () => sendChaya(),
    startWifiScan: () => startWifiScan(),
    scanWifi: () => scanWifi(),
    getWifiConfig: () => getWifiConfig(),
  },
}));

const device: DeviceInfo = {
  mode: "sta",
  deviceId: "a1b2c3",
  version: "1.0.0",
  hostname: "chaya2mqtt-a1b2c3",
  batteryMv: 3900,
  batteryPct: 55,
};

const wifi: WifiStatus = {
  connected: true,
  ssid: "Home",
  ip: "192.168.1.2",
  gateway: "192.168.1.1",
  netmask: "255.255.255.0",
  dns1: "1.1.1.1",
  dns2: "",
  rssi: -40,
};

const chaya: ChayaStatus = { connected: true, configured: true, paired: true, rx: 3, tx: 1 };

afterEach(() => {
  cleanup();
  vi.clearAllMocks();
  vi.useRealTimers();
});

describe("DashboardPage", () => {
  it.each([
    [100, "battery-full"],
    [80, "battery-full"],
    [79, "battery-medium"],
    [40, "battery-medium"],
    [39, "battery-low"],
    [15, "battery-low"],
    [14, "battery-warning"],
    [0, "battery-warning"],
  ])("shows the correct battery icon at %i%%", (batteryPct, iconName) => {
    setLanguage("en");
    const { container } = render(DashboardPage, {
      props: { device: { ...device, batteryPct }, chaya, wifi, onToast: vi.fn() },
    });

    expect(container.querySelector(`.lucide-${iconName}`)).toBeInTheDocument();
  });

  it("distinguishes an unavailable measurement from an empty battery", () => {
    setLanguage("en");
    const { container } = render(DashboardPage, {
      props: { device: { ...device, batteryMv: 0, batteryPct: 0 }, chaya, wifi, onToast: vi.fn() },
    });
    expect(container).toHaveTextContent("Battery level unavailable");
    expect(container).not.toHaveTextContent("Battery critically low");
  });

  it("shows RadioOff when MQTT is not configured", () => {
    setLanguage("en");
    const { container } = render(DashboardPage, {
      props: {
        device,
        chaya: { connected: false, configured: false, paired: false, rx: 0, tx: 0 },
        wifi,
        onToast: vi.fn(),
      },
    });

    expect(container.querySelector(".lucide-radio-off")).toBeInTheDocument();
  });

  it("shows Wi-Fi setup in AP mode without the display-scan card", async () => {
    setLanguage("en");
    startWifiScan.mockResolvedValue({ ok: true });
    scanWifi.mockResolvedValue({ status: "ready", aps: [] });
    getWifiConfig.mockResolvedValue({
      ssid: "",
      mode: "dhcp",
      ip: "",
      gateway: "",
      netmask: "",
      dns1: "",
      dns2: "",
      ntp1: "",
      ntp2: "",
    });
    const apDevice: DeviceInfo = {
      ...device,
      mode: "ap",
      hostname: "chaya2mqtt",
      apSsid: "Chaya2MQTT",
      apIp: "4.3.2.1",
    };
    const wifiDown: WifiStatus = { connected: false };

    render(DashboardPage, {
      props: {
        device: apDevice,
        chaya: { connected: false, configured: false, paired: false, rx: 0, tx: 0 },
        wifi: wifiDown,
        onToast: vi.fn(),
      },
    });

    expect(await screen.findByText("Networks")).toBeInTheDocument();
    expect(screen.getByRole("button", { name: "Test & connect" })).toBeInTheDocument();
    expect(screen.queryByText(/Scan the display to join/i)).not.toBeInTheDocument();
    expect(screen.queryByText(/QR code on the device/i)).not.toBeInTheDocument();
  });

  it("renders heart counters and sends a heart", async () => {
    setLanguage("en");
    sendChaya.mockResolvedValue({ ok: true, queued: true });
    const onToast = vi.fn();

    render(DashboardPage, {
      props: { device, chaya, wifi, onToast },
    });

    expect(screen.getByText("3")).toBeInTheDocument();
    expect(screen.getByText("1")).toBeInTheDocument();
    expect(screen.getByLabelText(/Battery: 55%/i)).toBeInTheDocument();
    expect(screen.getByText(/55%/)).toBeInTheDocument();
    expect(screen.queryByText(/chaya2mqtt-a1b2c3\.local/)).not.toBeInTheDocument();
    expect(screen.queryByText("a1b2c3")).not.toBeInTheDocument();
    expect(screen.getByRole("button", { name: /Send heart/i })).toBeInTheDocument();

    fireEvent.click(screen.getByRole("button", { name: /Send heart/i }));
    await waitFor(() => {
      expect(onToast).toHaveBeenCalledWith("Heart queued", "info");
    });
    expect(onToast).not.toHaveBeenCalledWith("Heart sent", "success");
  });

  it("toasts error if a queued heart never gets a tx bump", async () => {
    setLanguage("en");
    vi.useFakeTimers();
    try {
      sendChaya.mockResolvedValue({ ok: true, queued: true });
      const onToast = vi.fn();

      render(DashboardPage, {
        props: { device, chaya, wifi, onToast },
      });

      fireEvent.click(screen.getByRole("button", { name: /Send heart/i }));
      await Promise.resolve();
      await Promise.resolve();
      expect(onToast).toHaveBeenCalledWith("Heart queued", "info");

      await vi.advanceTimersByTimeAsync(5500);
      expect(onToast).not.toHaveBeenCalledWith("Send failed", "error");

      await vi.advanceTimersByTimeAsync(1499);
      expect(onToast).not.toHaveBeenCalledWith("Send failed", "error");

      await vi.advanceTimersByTimeAsync(1);
      expect(onToast).toHaveBeenCalledWith("Send failed", "error");
      expect(onToast).not.toHaveBeenCalledWith("Heart sent", "success");
    } finally {
      vi.useRealTimers();
    }
  });

  it("shows success when tx arrives after 5s but before the 7s timeout", async () => {
    setLanguage("en");
    vi.useFakeTimers();
    try {
      sendChaya.mockResolvedValue({ ok: true, queued: true });
      const onToast = vi.fn();

      const { rerender } = render(DashboardPage, {
        props: { device, chaya, wifi, onToast },
      });

      fireEvent.click(screen.getByRole("button", { name: /Send heart/i }));
      await Promise.resolve();
      await Promise.resolve();
      expect(onToast).toHaveBeenCalledWith("Heart queued", "info");

      await vi.advanceTimersByTimeAsync(5000);
      expect(onToast).not.toHaveBeenCalledWith("Send failed", "error");

      await rerender({ device, chaya: { ...chaya, tx: chaya.tx + 1 }, wifi, onToast });
      expect(onToast).toHaveBeenCalledWith("Heart sent", "success");
      expect(onToast).not.toHaveBeenCalledWith("Send failed", "error");
    } finally {
      vi.useRealTimers();
    }
  });

  it("does not upgrade a fail toast when a later tx++ arrives (RC-FE-06)", async () => {
    setLanguage("en");
    vi.useFakeTimers();
    try {
      sendChaya.mockResolvedValue({ ok: true, queued: true });
      const onToast = vi.fn();

      const { rerender } = render(DashboardPage, {
        props: { device, chaya, wifi, onToast },
      });

      fireEvent.click(screen.getByRole("button", { name: /Send heart/i }));
      await Promise.resolve();
      await Promise.resolve();
      expect(onToast).toHaveBeenCalledWith("Heart queued", "info");

      await vi.advanceTimersByTimeAsync(7000);
      expect(onToast).toHaveBeenCalledWith("Send failed", "error");

      await rerender({ device, chaya: { ...chaya, tx: chaya.tx + 1 }, wifi, onToast });
      expect(onToast).not.toHaveBeenCalledWith("Heart sent", "success");
    } finally {
      vi.useRealTimers();
    }
  });

  it("shows success when SSE tx increases after a queued send", async () => {
    setLanguage("en");
    sendChaya.mockResolvedValue({ ok: true, queued: true });
    const onToast = vi.fn();

    const { rerender } = render(DashboardPage, {
      props: { device, chaya, wifi, onToast },
    });

    fireEvent.click(screen.getByRole("button", { name: /Send heart/i }));
    await waitFor(() => {
      expect(onToast).toHaveBeenCalledWith("Heart queued", "info");
    });

    await rerender({ device, chaya: { ...chaya, tx: chaya.tx + 1 }, wifi, onToast });
    await waitFor(() => {
      expect(onToast).toHaveBeenCalledWith("Heart sent", "success");
    });
  });

  it("re-enables send after a fail toast so the user can retry (RC-FE-06)", async () => {
    setLanguage("en");
    vi.useFakeTimers();
    try {
      sendChaya.mockResolvedValue({ ok: true, queued: true });
      const onToast = vi.fn();

      render(DashboardPage, {
        props: { device, chaya, wifi, onToast },
      });

      fireEvent.click(screen.getByRole("button", { name: /Send heart/i }));
      await Promise.resolve();
      await Promise.resolve();
      await vi.advanceTimersByTimeAsync(7000);
      expect(onToast).toHaveBeenCalledWith("Send failed", "error");
      const afterTimeout = screen.getByRole("button", { name: /Send heart/i });
      expect(afterTimeout).toBeEnabled();
    } finally {
      vi.useRealTimers();
    }
  });

  it("does not toast late success after a fail toast", async () => {
    setLanguage("en");
    vi.useFakeTimers();
    try {
      sendChaya.mockResolvedValue({ ok: true, queued: true });
      const onToast = vi.fn();

      const { rerender } = render(DashboardPage, {
        props: { device, chaya, wifi, onToast },
      });

      fireEvent.click(screen.getByRole("button", { name: /Send heart/i }));
      await Promise.resolve();
      await Promise.resolve();
      await vi.advanceTimersByTimeAsync(7000);
      expect(onToast).toHaveBeenCalledWith("Send failed", "error");

      const afterFail = screen.getByRole("button", { name: /Send heart/i });
      expect(afterFail).toBeEnabled();

      await rerender({ device, chaya: { ...chaya, tx: chaya.tx + 1 }, wifi, onToast });
      expect(onToast).not.toHaveBeenCalledWith("Heart sent", "success");
    } finally {
      vi.useRealTimers();
    }
  });

  it("disables send when unpaired", async () => {
    setLanguage("en");
    const onToast = vi.fn();

    render(DashboardPage, {
      props: {
        device,
        chaya: { ...chaya, paired: false },
        wifi,
        onToast,
      },
    });

    expect(screen.getByRole("button", { name: /Send heart/i })).toBeDisabled();
  });

  it("shows a busy toast when the device rejects a second send", async () => {
    setLanguage("en");
    sendChaya.mockResolvedValue({ ok: false, error: "busy" });
    const onToast = vi.fn();

    render(DashboardPage, {
      props: { device, chaya, wifi, onToast },
    });

    fireEvent.click(screen.getByRole("button", { name: /Send heart/i }));
    await waitFor(() => {
      expect(onToast).toHaveBeenCalledWith("Heart still sending — please wait", "error");
    });
    expect(onToast).not.toHaveBeenCalledWith("Send failed (MQTT offline?)", "error");
  });
});
