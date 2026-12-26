<script lang="ts">
  import { AlertTriangle, CheckCircle2, LoaderCircle, Usb } from "@lucide/svelte";
  import { onDestroy } from "svelte";
  import { closeSerialPort, flashFirmware } from "./flash/flashFirmware";
  import type { FlashProgress } from "./flash/types";

  type Step = "confirm" | "running" | "done" | "error";

  let {
    open,
    manifestUrl,
    versionLabel,
    eraseDefault = true,
    port = null,
    onClose,
    onRetryPort,
    onJobActiveChange,
  }: {
    open: boolean;
    manifestUrl: string;
    versionLabel: string;
    eraseDefault?: boolean;
    port?: SerialPort | null;
    onClose: () => void;
    onRetryPort: () => void;
    onJobActiveChange?: (active: boolean) => void;
  } = $props();

  let dialogEl: HTMLDialogElement | undefined = $state();
  let step = $state<Step>("confirm");
  let eraseFirst = $state(true);
  let progress = $state<FlashProgress | null>(null);
  let activePort: SerialPort | null = $state(null);
  let busy = $state(false);

  function progressLabel(current: FlashProgress | null): string {
    if (!current) return "Please wait";
    switch (current.message) {
      case "initializing":
        return "Initializing connection…";
      case "initialized":
        return `Connected (${current.chipFamily ?? "?"})`;
      case "preparing":
        return "Downloading firmware…";
      case "prepared":
        return "Firmware ready";
      case "erasing":
        return "Erasing flash…";
      case "erased":
        return "Flash erased";
      case "writing":
        return current.percentage != null
          ? `Writing firmware… ${current.percentage}%`
          : "Writing firmware…";
      case "written":
        return "Write complete";
      case "finished":
        return "Done";
      case "init_failed":
        return "Could not enter download mode. Hold BOOT, click Install again, then release BOOT.";
      case "unsupported_chip":
        return `Unsupported chip: ${current.chipFamily ?? "?"}`;
      case "cleanup_failed":
        return "Firmware written, but USB reset or disconnect failed. Reconnect USB before continuing.";
      case "download_failed":
        return "Firmware download failed. Check your network and try again.";
      case "hash_mismatch":
        return "Firmware integrity check failed (SHA-512 mismatch). Do not flash — refresh the page and try again.";
      case "hash_missing":
        return "Firmware checksum is missing or invalid. Do not flash — refresh the page and try again.";
      case "erase_failed":
        return "Erase failed. Reconnect USB and try again.";
      case "write_failed":
        return "Write failed. Reconnect USB and try again.";
      default:
        return current.message;
    }
  }

  $effect(() => {
    if (!open) return;
    step = "confirm";
    progress = null;
    busy = false;
    activePort = port;
    eraseFirst = eraseDefault;
  });

  $effect(() => {
    const el = dialogEl;
    if (!el) return;
    if (open && !el.open) {
      if (typeof el.showModal === "function") el.showModal();
      else el.setAttribute("open", "");
    }
    if (!open && el.open) {
      if (typeof el.close === "function") el.close();
      else el.removeAttribute("open");
    }
  });

  async function releasePort() {
    const current = activePort;
    activePort = null;
    await closeSerialPort(current);
  }

  async function handleClose() {
    if (busy) return;
    await releasePort();
    onClose();
  }

  async function startInstall() {
    if (!activePort || busy) return;
    busy = true;
    step = "running";
    progress = { phase: "initializing", message: "initializing", percentage: null };

    onJobActiveChange?.(true);
    try {
      await flashFirmware({
        port: activePort,
        manifestPath: manifestUrl,
        eraseFirst,
        onProgress: (next) => {
          progress = next;
          if (next.phase === "finished") {
            step = "done";
          } else if (next.phase === "error") {
            step = "error";
          }
        },
      });
    } catch (err) {
      console.error(err);
      await releasePort();
      step = "error";
      progress = { phase: "error", message: "write_failed", percentage: null };
    } finally {
      // BUG-FE-05: release the port only after flashFirmware settled (disconnect done).
      busy = false;
      activePort = null;
      onJobActiveChange?.(false);
    }

    // Safety if the engine returned without a terminal progress event.
    if (step === "running") {
      step = "error";
      progress = {
        phase: "error",
        message: "write_failed",
        percentage: null,
      };
    }
  }

  async function retryFromError() {
    if (busy) return;
    await releasePort();
    onClose();
    onRetryPort();
  }

  onDestroy(() => {
    if (busy) {
      return;
    }
    void releasePort();
    onClose();
  });
</script>

<dialog
  bind:this={dialogEl}
  aria-labelledby="flash-title"
  oncancel={(e) => {
    e.preventDefault();
    void handleClose();
  }}
  class="m-auto max-h-[calc(100dvh-2rem)] w-[min(92vw,24rem)] overflow-hidden rounded-[0.875rem] border border-outline bg-surface p-0 text-text shadow-dialog backdrop:bg-black/55 open:flex open:flex-col"
>
  <div class="shrink-0 space-y-2 px-4 pt-4 pb-3">
    <div class="flex items-start gap-3">
      <span
        class="mt-0.5 inline-flex size-10 shrink-0 items-center justify-center rounded-lg bg-accent/15 text-accent"
      >
        {#if step === "done"}
          <CheckCircle2 size={18} aria-hidden="true" />
        {:else if step === "error"}
          <AlertTriangle size={18} aria-hidden="true" />
        {:else if step === "running"}
          <LoaderCircle size={18} class="animate-spin" aria-hidden="true" />
        {:else}
          <Usb size={18} aria-hidden="true" />
        {/if}
      </span>
      <div class="min-w-0 flex-1">
        <h2 id="flash-title" class="text-base font-semibold text-text-bright">
          {#if step === "done"}
            Install complete
          {:else if step === "error"}
            Install failed
          {:else if step === "running"}
            Installing…
          {:else}
            Install firmware
          {/if}
        </h2>
        <p class="mt-1 text-sm text-muted">
          {#if step === "confirm"}
            Flash Chaya2MQTT {versionLabel} to the connected device.
          {:else if step === "running"}
            {progressLabel(progress)}
          {:else if step === "done"}
            The device reboots automatically. Finish setup over Wi‑Fi:
          {:else}
            {progressLabel(progress)}
          {/if}
        </p>
      </div>
    </div>
  </div>

  <div class="min-h-0 space-y-4 overflow-y-auto border-t border-outline px-4 py-3">
    {#if step === "confirm"}
      <label
        class="flex cursor-pointer items-start gap-3 rounded-lg border border-border bg-border/30 p-3 transition hover:bg-border/50"
      >
        <input
          type="checkbox"
          bind:checked={eraseFirst}
          class="focus-ring mt-1 size-4 accent-(--ui-accent)"
        />
        <span>
          <span class="block text-sm font-semibold text-text-bright">
            Erase flash before install
          </span>
          <span class="mt-1 block text-xs leading-5 text-muted">
            On by default. Uncheck only for a normal update if you want to keep Wi‑Fi and MQTT
            settings — erase wipes firmware and all NVS data.
          </span>
        </span>
      </label>
    {:else if step === "running"}
      <div class="space-y-2">
        <div
          class="h-2 overflow-hidden rounded-full bg-border"
          role="progressbar"
          aria-label="Please wait"
          aria-valuemin="0"
          aria-valuemax="100"
          aria-valuenow={progress?.percentage ?? (progress?.phase === "writing" ? 0 : 12)}
        >
          <div
            class="h-full rounded-full bg-accent transition-[width] duration-300"
            style:width={`${progress?.percentage ?? (progress?.phase === "writing" ? 0 : 12)}%`}
          ></div>
        </div>
        <p class="text-xs text-muted">
          {progress?.chipFamily ? `Detected: ${progress.chipFamily}` : "Please wait"}
        </p>
      </div>
    {:else if step === "done"}
      <ol class="list-decimal space-y-2 pl-5 text-sm leading-6 text-text">
        <li>You can unplug USB if you want — Wi‑Fi setup works on battery too.</li>
        <li>
          Join the SoftAP
          <code class="font-mono text-text-bright">Chaya2MQTT</code>.
        </li>
        <li>
          Open
          <a href="http://4.3.2.1/" class="focus-ring rounded text-accent underline">4.3.2.1</a> in the
          browser and configure Wi‑Fi / MQTT.
        </li>
      </ol>
    {/if}
  </div>

  <div class="flex shrink-0 flex-col gap-2 border-t border-outline px-4 py-3 sm:flex-row-reverse">
    {#if step === "confirm"}
      <button
        type="button"
        onclick={() => void startInstall()}
        class="primary-button sm:w-auto sm:min-w-32 sm:px-5"
      >
        Install
      </button>
      <button
        type="button"
        onclick={() => void handleClose()}
        class="secondary-button sm:w-auto sm:min-w-32 sm:px-5"
      >
        Cancel
      </button>
    {:else if step === "running"}
      <button type="button" disabled class="secondary-button sm:w-auto sm:min-w-32 sm:px-5">
        Please wait
      </button>
    {:else if step === "done"}
      <button
        type="button"
        onclick={() => void handleClose()}
        class="primary-button sm:w-auto sm:min-w-32 sm:px-5"
      >
        Close
      </button>
    {:else}
      <button
        type="button"
        disabled={busy}
        onclick={() => void retryFromError()}
        class="primary-button sm:w-auto sm:min-w-32 sm:px-5"
      >
        Try again
      </button>
      <button
        type="button"
        onclick={() => void handleClose()}
        class="secondary-button sm:w-auto sm:min-w-32 sm:px-5"
      >
        Close
      </button>
    {/if}
  </div>
</dialog>
