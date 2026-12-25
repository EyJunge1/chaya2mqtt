<script lang="ts">
  import { AlertTriangle, CheckCircle2, ExternalLink, Heart, Upload, Usb } from "@lucide/svelte";
  import { onMount } from "svelte";
  import FlashDialog from "./FlashDialog.svelte";
  import GithubIcon from "./GithubIcon.svelte";
  import NoPortPickedDialog from "./NoPortPickedDialog.svelte";
  import {
    isChannelSwitchLocked,
    isFlashJobLocked,
    nextChannelSelection,
    shouldMountFlashDialog,
  } from "./flash/flashSession";
  import {
    isSecureWebSerialContext,
    isWebSerialSupported,
    requestSerialPort,
  } from "./flash/webSerial";

  type Channel = "stable" | "beta";

  type ChannelInfo = {
    channel: Channel;
    tag: string;
    version: string;
    manifest: string;
    factory: string;
  };

  type VersionsResponse = {
    channels: Partial<Record<Channel, ChannelInfo>>;
  };

  const repositoryUrl = "https://github.com/EyJunge1/chaya2mqtt";
  const serialSupported = isWebSerialSupported();
  const serialAllowed = isSecureWebSerialContext();

  let channels: Partial<Record<Channel, ChannelInfo>> = $state({});
  let selected: Channel = $state("stable");
  let loading = $state(true);
  let error = $state("");
  let scrolled = $state(false);
  let scrollEl: HTMLElement | undefined = $state();
  let connecting = $state(false);
  let noPortOpen = $state(false);
  let flashOpen = $state(false);
  let flashJobActive = $state(false);
  let flashPort: SerialPort | null = $state(null);
  let portError = $state(false);

  const selectedInfo = $derived(channels[selected] ?? null);
  const stable = $derived(channels.stable ?? null);
  const beta = $derived(channels.beta ?? null);
  const channelLocked = $derived(isChannelSwitchLocked(flashOpen, connecting, flashJobActive));
  const flashLocked = $derived(isFlashJobLocked(flashOpen, connecting, flashJobActive));
  const manifestUrl = $derived(
    selectedInfo ? new URL(selectedInfo.manifest, window.location.href).href : "",
  );

  function selectChannel(channel: Channel) {
    selected = nextChannelSelection(selected, channel, channelLocked);
  }

  function closeNoPortDialog() {
    noPortOpen = false;
  }

  function closeFlashDialog() {
    flashOpen = false;
    flashPort = null;
  }

  async function connectAndFlash() {
    if (!selectedInfo || flashLocked) return;
    connecting = true;
    portError = false;
    try {
      const result = await requestSerialPort();
      if (result === "cancelled") {
        noPortOpen = true;
        return;
      }
      if (result === "error") {
        portError = true;
        return;
      }
      flashPort = result;
      flashOpen = true;
    } finally {
      connecting = false;
    }
  }

  async function loadVersions() {
    loading = true;
    error = "";
    try {
      const response = await fetch(new URL("./versions.json", window.location.href), {
        cache: "no-store",
      });
      if (!response.ok) {
        throw new Error(`HTTP ${response.status}`);
      }

      const payload = (await response.json()) as VersionsResponse;
      channels = payload.channels;
      if (!payload.channels.stable && payload.channels.beta) {
        selected = "beta";
      }
    } catch (cause) {
      error = cause instanceof Error ? cause.message : "Unknown error";
    } finally {
      loading = false;
    }
  }

  $effect(() => {
    const el = scrollEl;
    if (!el) return;
    const updateScrollState = () => {
      scrolled = el.scrollTop > 8;
    };
    updateScrollState();
    el.addEventListener("scroll", updateScrollState, { passive: true });
    return () => el.removeEventListener("scroll", updateScrollState);
  });

  onMount(() => {
    void loadVersions();
  });
</script>

<div class="relative flex h-dvh flex-col overflow-hidden bg-bg">
  <header
    class={[
      "z-50 shrink-0 border-b border-outline bg-bg motion-safe:transition-colors duration-200",
      scrolled && "supports-backdrop-filter:bg-bg/75 backdrop-blur-md",
    ]}
  >
    <div class="mx-auto flex h-16 max-w-6xl items-center justify-between px-4 sm:px-6">
      <a href="./" class="focus-ring flex items-center gap-3 rounded-lg" aria-label="Chaya2MQTT">
        <span
          class="inline-flex size-10 shrink-0 items-center justify-center rounded-xl bg-accent/15 text-accent md:size-8 md:rounded-lg"
          aria-hidden="true"
        >
          <Heart size={16} class="md:size-4.5" fill="currentColor" />
        </span>
        <span>
          <span class="block text-base font-bold leading-none text-text-bright">Chaya2MQTT</span>
          <span
            class="mt-1 block text-[0.68rem] font-semibold tracking-widest text-muted uppercase"
          >
            Web Flasher
          </span>
        </span>
      </a>

      <a
        href={repositoryUrl}
        target="_blank"
        rel="noopener noreferrer"
        class="focus-ring inline-flex size-9 shrink-0 items-center justify-center rounded-lg bg-transparent text-muted transition-colors hover:bg-text/10 hover:text-text"
        aria-label="GitHub Repository"
        title="GitHub Repository"
      >
        <GithubIcon size={18} />
      </a>
    </div>
  </header>

  <div bind:this={scrollEl} class="relative min-h-0 flex-1 overflow-y-auto overscroll-y-none">
    <div class="flex min-h-full flex-col">
      <main class="relative mx-auto w-full max-w-6xl flex-1 px-4 py-10 sm:px-6 sm:py-16">
        <div class="grid items-stretch gap-6 lg:grid-cols-[minmax(0,1.25fr)_minmax(19rem,0.75fr)]">
          <section class="overflow-hidden rounded-[0.875rem] border border-outline bg-surface">
            <div class="border-b border-outline p-5 sm:p-6">
              <div class="flex items-center gap-4">
                <span
                  class="inline-flex size-11 shrink-0 items-center justify-center rounded-lg bg-accent/15 text-accent"
                >
                  <Usb size={21} aria-hidden="true" />
                </span>
                <h1 class="text-lg font-semibold leading-none text-text-bright">
                  Install firmware
                </h1>
              </div>
            </div>

            <div class="space-y-6 p-5 sm:p-6">
              <fieldset role="radiogroup" aria-label="Release channel">
                <legend class="mb-3 text-xs font-bold tracking-wider text-muted uppercase">
                  Release channel
                </legend>
                <div class="grid gap-3 sm:grid-cols-2">
                  <button
                    type="button"
                    role="radio"
                    aria-checked={selected === "stable"}
                    disabled={channelLocked}
                    onclick={() => selectChannel("stable")}
                    class={[
                      "min-w-0 px-3 py-2.5 text-left text-sm disabled:cursor-not-allowed disabled:opacity-50",
                      selected === "stable"
                        ? "rounded-lg border border-accent bg-accent/15 shadow-xs transition control-focus"
                        : "outline-control",
                    ]}
                  >
                    <span class="flex items-center justify-between gap-3">
                      <span class="font-semibold text-text-bright">Stable</span>
                      {#if selected === "stable"}
                        <CheckCircle2 size={17} class="text-accent" aria-hidden="true" />
                      {/if}
                    </span>
                    <span class="mt-1 block font-mono text-xs text-muted wrap-anywhere">
                      {stable?.tag ?? (loading ? "Loading…" : "Unavailable")}
                    </span>
                  </button>

                  <button
                    type="button"
                    role="radio"
                    aria-checked={selected === "beta"}
                    disabled={channelLocked}
                    onclick={() => selectChannel("beta")}
                    class={[
                      "min-w-0 px-3 py-2.5 text-left text-sm disabled:cursor-not-allowed disabled:opacity-50",
                      selected === "beta"
                        ? "rounded-lg border border-accent bg-accent/15 shadow-xs transition control-focus"
                        : "outline-control",
                    ]}
                  >
                    <span class="flex items-center justify-between gap-3">
                      <span class="font-semibold text-text-bright">Beta</span>
                      {#if selected === "beta"}
                        <CheckCircle2 size={17} class="text-accent" aria-hidden="true" />
                      {/if}
                    </span>
                    <span class="mt-1 block font-mono text-xs text-muted wrap-anywhere">
                      {beta?.tag ?? (loading ? "Loading…" : "No beta published")}
                    </span>
                  </button>
                </div>
              </fieldset>

              {#if selected === "beta"}
                <div
                  class="flex gap-3 rounded-lg border border-warning/30 bg-warning/10 p-4 text-sm text-warning"
                  role="status"
                >
                  <AlertTriangle size={19} class="mt-0.5 shrink-0" aria-hidden="true" />
                  <div>
                    <p class="font-semibold">Beta channel</p>
                    <p class="mt-1 opacity-90">
                      Beta is under active development and not yet as stable as Stable — features
                      and behavior may still change.
                    </p>
                  </div>
                </div>
              {/if}

              {#if error}
                <div
                  class="flex gap-3 rounded-lg border border-danger/30 bg-danger/10 p-4 text-sm text-danger"
                  role="alert"
                >
                  <AlertTriangle size={19} class="mt-0.5 shrink-0" aria-hidden="true" />
                  <div>
                    <p class="font-semibold">Firmware unavailable</p>
                    <p class="mt-1 opacity-90">Firmware versions could not be loaded ({error}).</p>
                    <button
                      type="button"
                      onclick={loadVersions}
                      class="secondary-button mt-3 sm:w-auto"
                    >
                      Try again
                    </button>
                  </div>
                </div>
              {:else if loading}
                <div
                  class="h-9 animate-pulse rounded-lg bg-surface-hover"
                  aria-label="Loading"
                ></div>
              {:else if !serialSupported}
                <div
                  class="rounded-lg border border-warning/30 bg-warning/10 p-4 text-sm text-warning"
                >
                  Your browser does not support Web Serial. Use Chrome, Edge, or another Chromium
                  browser on a desktop system.
                </div>
              {:else if !serialAllowed}
                <div
                  class="rounded-lg border border-warning/30 bg-warning/10 p-4 text-sm text-warning"
                >
                  Web Serial requires HTTPS or localhost. Open the GitHub Pages address.
                </div>
              {:else if selectedInfo}
                {#if portError}
                  <div
                    class="flex gap-3 rounded-lg border border-danger/30 bg-danger/10 p-4 text-sm text-danger"
                    role="alert"
                  >
                    <AlertTriangle size={19} class="mt-0.5 shrink-0" aria-hidden="true" />
                    <p>
                      Could not open the serial port. Unplug the device, plug it back in, and try
                      again.
                    </p>
                  </div>
                {/if}
                <button
                  type="button"
                  disabled={flashLocked}
                  onclick={() => void connectAndFlash()}
                  class="primary-button"
                >
                  <Upload size={19} aria-hidden="true" />
                  Flash
                </button>
              {:else}
                <div
                  class="flex gap-3 rounded-lg border border-warning/30 bg-warning/10 p-4 text-sm text-warning"
                  role="status"
                >
                  <AlertTriangle size={19} class="mt-0.5 shrink-0" aria-hidden="true" />
                  <div>
                    <p class="font-semibold">
                      {selected === "beta"
                        ? "No Beta release published"
                        : "No Stable release published"}
                    </p>
                    <p class="mt-1 opacity-90">
                      Select an available channel or publish a matching GitHub Release first.
                    </p>
                  </div>
                </div>
              {/if}
            </div>
          </section>

          <aside class="h-full">
            <section class="h-full rounded-[0.875rem] border border-outline bg-surface p-5 sm:p-6">
              <h2 class="text-base font-semibold text-text-bright">How it works</h2>
              <ol class="mt-5 space-y-5">
                <li class="flex gap-3">
                  <span
                    class="inline-flex size-7 shrink-0 items-center justify-center rounded-lg bg-accent/15 text-xs font-bold text-accent"
                  >
                    1
                  </span>
                  <div>
                    <p class="text-sm font-semibold text-text-bright">Connect USB-C</p>
                    <p class="mt-1 text-xs leading-5 text-muted">
                      Use a data cable. Hold BOOT only if no serial port appears.
                    </p>
                  </div>
                </li>
                <li class="flex gap-3">
                  <span
                    class="inline-flex size-7 shrink-0 items-center justify-center rounded-lg bg-accent/15 text-xs font-bold text-accent"
                  >
                    2
                  </span>
                  <div>
                    <p class="text-sm font-semibold text-text-bright">Allow USB serial port</p>
                    <p class="mt-1 text-xs leading-5 text-muted">
                      The browser asks for access to serial ports — choose the ESP32 on the USB
                      cable, not a Bluetooth device.
                    </p>
                  </div>
                </li>
                <li class="flex gap-3">
                  <span
                    class="inline-flex size-7 shrink-0 items-center justify-center rounded-lg bg-accent/15 text-xs font-bold text-accent"
                  >
                    3
                  </span>
                  <div>
                    <p class="text-sm font-semibold text-text-bright">Configure</p>
                    <p class="mt-1 text-xs leading-5 text-muted">
                      Then connect to
                      <code class="font-mono text-text">Chaya2MQTT</code>
                      and open
                      <a href="http://4.3.2.1/" class="focus-ring rounded text-accent underline">
                        4.3.2.1
                      </a>.
                    </p>
                  </div>
                </li>
              </ol>
            </section>
          </aside>
        </div>
      </main>

      <footer class="relative mt-auto border-t border-outline bg-bg">
        <div class="mx-auto flex max-w-6xl justify-end px-4 py-6 text-xs text-muted sm:px-6">
          <div class="flex flex-wrap gap-x-4 gap-y-2">
            <a
              href={`${repositoryUrl}/blob/main/docs/README.md`}
              target="_blank"
              rel="noopener noreferrer"
              class="focus-ring inline-flex items-center gap-1 rounded transition hover:text-accent"
            >
              Documentation
              <ExternalLink size={12} aria-hidden="true" />
            </a>
          </div>
        </div>
      </footer>
    </div>
  </div>

  <NoPortPickedDialog
    open={noPortOpen}
    onRetry={() => {
      closeNoPortDialog();
      void connectAndFlash();
    }}
    onClose={closeNoPortDialog}
  />

  {#if shouldMountFlashDialog(selectedInfo != null, flashOpen)}
    <FlashDialog
      open={flashOpen}
      {manifestUrl}
      versionLabel={selectedInfo?.tag ?? ""}
      eraseDefault={true}
      port={flashPort}
      onClose={closeFlashDialog}
      onRetryPort={() => void connectAndFlash()}
      onJobActiveChange={(active) => {
        flashJobActive = active;
      }}
    />
  {/if}
</div>
