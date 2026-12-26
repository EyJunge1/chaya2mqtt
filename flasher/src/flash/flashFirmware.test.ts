import { afterEach, beforeEach, describe, expect, it, vi } from "vitest";
import { firmwareFetchInit } from "./flashFetch";
import { emitAfterFlashCleanup, flashFirmware } from "./flashFirmware";

const serial = vi.hoisted(() => ({
  main: vi.fn(),
  setRTS: vi.fn(),
  disconnect: vi.fn(),
  writeFlash: vi.fn(),
}));

vi.mock("esptool-js", () => ({
  Transport: class {
    setRTS = serial.setRTS;
    disconnect = serial.disconnect;
  },
  ESPLoader: class {
    chip = { CHIP_NAME: "ESP32-S3" };
    main = serial.main;
    flashId = vi.fn();
    writeFlash = serial.writeFlash;
    after = vi.fn();
  },
}));

describe("flashFirmware session", () => {
  const fetchMock = vi.fn();
  const onProgress = vi.fn();
  const close = vi.fn();
  const run = () =>
    flashFirmware({
      port: { getInfo: () => ({}), readable: {}, close } as unknown as SerialPort,
      manifestPath: "manifest.json",
      eraseFirst: false,
      onProgress,
    });

  beforeEach(() => {
    vi.stubGlobal("window", { location: { href: "https://example.org/" } });
    vi.stubGlobal("fetch", fetchMock);
  });

  afterEach(() => {
    vi.unstubAllGlobals();
    vi.resetAllMocks();
  });

  it.each([
    new Response(null, { status: 404 }),
    new Response("{"),
    Response.json({ name: "test", version: "1", builds: [{ chipFamily: "ESP32-S3", parts: [] }] }),
  ])("reports a manifest error before connecting (%#)", async (response) => {
    fetchMock.mockResolvedValueOnce(response);
    await run();
    expect(serial.main).not.toHaveBeenCalled();
    expect(onProgress).toHaveBeenCalledExactlyOnceWith({
      phase: "error",
      message: "download_failed",
      percentage: null,
    });
  });

  it.each(["setRTS", "disconnect"] as const)("settles after a failed %s", async (method) => {
    const data = new Uint8Array([1, 2, 3]);
    const sha512 = Buffer.from(await crypto.subtle.digest("SHA-512", data)).toString("hex");
    const parts = [{ path: "factory.bin", offset: 0, sha512 }];
    fetchMock
      .mockResolvedValueOnce(
        Response.json({ name: "test", version: "1", builds: [{ chipFamily: "ESP32-S3", parts }] }),
      )
      .mockResolvedValueOnce(new Response(data));
    serial[method].mockRejectedValueOnce(new Error(method));
    await run();
    expect(serial.writeFlash).toHaveBeenCalledOnce();
    expect(serial.disconnect).toHaveBeenCalledOnce();
    expect(close).toHaveBeenCalledOnce();
    expect(onProgress).toHaveBeenLastCalledWith(
      expect.objectContaining({ phase: "error", message: "cleanup_failed" }),
    );
    expect(onProgress).not.toHaveBeenCalledWith(expect.objectContaining({ phase: "finished" }));
  });
});

describe("flashFirmware fetch cache", () => {
  it("requests firmware parts without HTTP cache (RC-FE-04)", () => {
    expect(firmwareFetchInit()).toEqual({ cache: "no-store" });
  });
});

describe("flashFirmware cleanup (BUG-FE-05)", () => {
  it("emits terminal error only after disconnect settles", async () => {
    const order: string[] = [];
    await emitAfterFlashCleanup(
      async () => {
        order.push("disconnect");
      },
      () => {
        order.push("error");
      },
    );
    expect(order).toEqual(["disconnect", "error"]);
  });

  it("still emits after cleanup throws so the UI can settle the job", async () => {
    const order: string[] = [];
    await emitAfterFlashCleanup(
      async () => {
        order.push("disconnect");
        throw new Error("already closed");
      },
      () => {
        order.push("error");
      },
    );
    expect(order).toEqual(["disconnect", "error"]);
  });
});
