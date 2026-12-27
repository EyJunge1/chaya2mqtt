import { api } from "../api/client.ts";
import type {
  BootstrapPayload,
  ChayaStatus,
  DeviceInfo,
  MqttStatus,
  OtaStatus,
  WifiStatus,
} from "../api/types.ts";
import { pushToast } from "../components/toastStack.ts";
import type { ShowToast, ToastItem, ToastVariant } from "../components/toastStack.ts";
import { applyDeviceUiPrefs } from "../prefs/uiPrefs.ts";

export type LiveState = "connecting" | "live" | "reconnecting";

/** Retry briefly before showing unreachable on a flaky network. */
export const BOOT_ATTEMPTS = 3;
export const BOOT_RETRY_MS = 1000;

const emptyChaya = (): ChayaStatus => ({
  rx: 0,
  tx: 0,
  connected: false,
  configured: false,
  paired: false,
});
const emptyWifi = (): WifiStatus => ({ connected: false });
const emptyMqtt = (): MqttStatus => ({ connected: false });

function sleep(ms: number): Promise<void> {
  return new Promise((resolve) => setTimeout(resolve, ms));
}

export class DeviceStore {
  device = $state<DeviceInfo | null>(null);
  chaya = $state<ChayaStatus>(emptyChaya());
  wifi = $state<WifiStatus>(emptyWifi());
  mqtt = $state<MqttStatus>(emptyMqtt());
  ota = $state<OtaStatus | null>(null);
  live = $state<LiveState>("connecting");
  toasts = $state<ToastItem[]>([]);
  bootError = $state(false);
  booting = $state(true);
  refreshSeq = $state(0);
  private refreshGeneration = 0;

  readonly sseKey = $derived(this.device ? `${this.device.deviceId}:${this.device.mode}` : "");

  showToast: ShowToast = (text, variant: ToastVariant = "success") => {
    this.toasts = pushToast(this.toasts, text, variant);
  };

  dismissToast = (id: string) => {
    this.toasts = this.toasts.filter((item) => item.id !== id);
  };

  reset = () => {
    this.refreshGeneration += 1;
    this.device = null;
    this.chaya = emptyChaya();
    this.wifi = emptyWifi();
    this.mqtt = emptyMqtt();
    this.ota = null;
    this.live = "connecting";
    this.toasts = [];
    this.bootError = false;
    this.booting = true;
    this.refreshSeq = 0;
  };

  private applyBootstrap(boot: BootstrapPayload): void {
    const keepSse =
      (this.live === "live" || this.live === "reconnecting") &&
      this.device?.mode === boot.device.mode;
    if (keepSse && this.device) {
      this.device = {
        ...this.device,
        deviceId: boot.device.deviceId,
        mode: boot.device.mode,
        version: boot.device.version,
        commit: boot.device.commit,
        commitDate: boot.device.commitDate,
        hostname: boot.device.hostname,
      };
    } else {
      this.device = boot.device;
      this.wifi = boot.wifi;
      this.chaya = boot.chaya ?? emptyChaya();
      this.mqtt = boot.mqtt ?? emptyMqtt();
      this.ota = boot.update;
    }
    if (!keepSse && boot.settings && !boot.settings.applyPending) {
      applyDeviceUiPrefs(boot.settings.lang, boot.settings.theme);
    }
    this.bootError = false;
    this.refreshSeq += 1;
  }

  private async pullBootstrap(gen: number): Promise<void> {
    const boot = await api.getBootstrap();
    if (gen !== this.refreshGeneration) return;
    this.applyBootstrap(boot);
  }

  refreshDevice = async () => {
    const gen = ++this.refreshGeneration;
    try {
      await this.pullBootstrap(gen);
    } catch {
      // Keep the last known UI on a single transient GET failure.
      if (gen === this.refreshGeneration && !this.device) {
        this.bootError = true;
      }
    }
  };

  boot = async () => {
    this.booting = true;
    this.bootError = false;
    this.live = "connecting";
    const gen = ++this.refreshGeneration;
    try {
      for (let attempt = 0; attempt < BOOT_ATTEMPTS; attempt++) {
        if (gen !== this.refreshGeneration) return;
        try {
          await this.pullBootstrap(gen);
          return;
        } catch {
          if (gen !== this.refreshGeneration) return;
          if (attempt + 1 >= BOOT_ATTEMPTS) {
            this.bootError = true;
            this.device = null;
            return;
          }
          await sleep(BOOT_RETRY_MS);
        }
      }
    } finally {
      if (gen === this.refreshGeneration) {
        this.booting = false;
      }
    }
  };

  reload = async () => {
    if (this.bootError || !this.device) {
      await this.boot();
      return;
    }
    await this.refreshDevice();
  };
}

export const device = new DeviceStore();
