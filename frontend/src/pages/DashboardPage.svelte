<script lang="ts">
  import {
    BatteryFull,
    BatteryLow,
    BatteryMedium,
    BatteryWarning,
    Heart,
    Radio,
    RadioOff,
  } from "@lucide/svelte";
  import { api } from "../api/client.ts";
  import { otaHasPendingUpdate } from "../api/ota.ts";
  import type { ChayaStatus, DeviceInfo, OtaStatus, WifiStatus } from "../api/types.ts";
  import Alert from "../components/Alert.svelte";
  import Badge from "../components/Badge.svelte";
  import HomeGrid from "../components/HomeGrid.svelte";
  import LinkButton from "../components/LinkButton.svelte";

  import Link from "../components/Link.svelte";
  import PrimaryButton from "../components/PrimaryButton.svelte";
  import type { IconComponent } from "../nav/settingsNav.ts";
  import type { ShowToast } from "../components/toastStack.ts";
  import WifiSetup from "../components/WifiSetup.svelte";
  import { i18n } from "../i18n/i18n.svelte.ts";
  import { pulseCounter } from "../ui/motion.ts";
  import { wifiSignalIcon } from "../ui/wifiSignal.ts";

  let {
    device,
    chaya,
    wifi,
    ota = null,
    onToast,
  }: {
    device: DeviceInfo;
    chaya: ChayaStatus;
    wifi: WifiStatus;
    ota?: OtaStatus | null;
    onToast: ShowToast;
  } = $props();

  let disposed = false;
  let busy = $state(false);
  let sendCooldownTimer: ReturnType<typeof setTimeout> | undefined;
  let awaitingHeartAck = $state(false);
  let queuedFromTx = $state(0);
  let receivedCounter = $state<HTMLElement>();
  let sentCounter = $state<HTMLElement>();
  let showHearts = $state(false);
  const hearts = [
    { x: 38, y: -106, size: 30, tilt: 18 },
    { x: -12, y: -82, size: 22, tilt: -16 },
    { x: 52, y: -64, size: 24, tilt: 24 },
    { x: 14, y: -118, size: 20, tilt: -12 },
    { x: -4, y: -56, size: 27, tilt: -18 },
    { x: 31, y: -87, size: 23, tilt: 12 },
  ];
  let previousRx: number | undefined;

  /** LED preamble (~400 ms) + PUBACK (5 s) + post-LED (~900 ms) + SSE slack. */
  const kHeartSendCooldownMs = 7000;

  const WifiIcon = $derived(wifiSignalIcon(wifi));
  const MqttIcon = $derived(chaya.configured ? Radio : RadioOff);
  const batteryPct = $derived(Math.max(0, Math.min(100, device.batteryPct)));
  const BatteryIcon = $derived(
    batteryPct >= 80
      ? BatteryFull
      : batteryPct >= 40
        ? BatteryMedium
        : batteryPct >= 15
          ? BatteryLow
          : BatteryWarning,
  );
  // Green → orange → red (skip pure yellow).
  const batteryColor = $derived.by(() => {
    if (batteryPct >= 50) {
      const t = (100 - batteryPct) * 2; // 0% @ full → 100% @ half
      return `color-mix(in oklch, #f59e0b ${t}%, #22c55e)`;
    }
    const t = (50 - batteryPct) * 2; // 0% @ half → 100% @ empty
    return `color-mix(in oklch, #e53935 ${t}%, #f59e0b)`;
  });

  async function sendHeart() {
    if (busy || awaitingHeartAck) {
      return;
    }
    busy = true;
    const txBefore = chaya.tx;
    try {
      const res = await api.sendChaya();
      if (disposed) return;
      if (!res.ok) {
        if (res.error === "busy") {
          onToast(i18n.t("toast.heart-busy"), "error");
        } else if (res.error === "unavailable") {
          onToast(i18n.t("toast.heart-offline"), "error");
        } else {
          onToast(i18n.t("toast.heart-failed"), "error");
        }
        return;
      }
      queuedFromTx = txBefore;
      awaitingHeartAck = true;
      onToast(i18n.t("toast.heart-queued"), "info");
      // Keep the button disabled while the device finishes the TX sequence.
      await new Promise<void>((resolve) => {
        sendCooldownTimer = setTimeout(resolve, kHeartSendCooldownMs);
      });
      if (!disposed && awaitingHeartAck) {
        onToast(i18n.t("toast.heart-failed"), "error");
        // RC-FE-06: do not upgrade a fail toast from a later foreign tx++.
        awaitingHeartAck = false;
      }
    } catch {
      if (!disposed) onToast(i18n.t("toast.heart-failed"), "error");
    } finally {
      sendCooldownTimer = undefined;
      busy = false;
    }
  }

  $effect(() => {
    if (awaitingHeartAck && chaya.tx === queuedFromTx + 1) {
      awaitingHeartAck = false;
      pulseCounter(sentCounter);
      showHearts = !window.matchMedia?.("(prefers-reduced-motion: reduce)").matches;
      onToast(i18n.t("toast.heart-sent"), "success");
    }
  });

  $effect(() => {
    const received = chaya.rx;
    if (previousRx !== undefined && received > previousRx) pulseCounter(receivedCounter);
    previousRx = received;
  });

  $effect(() => {
    return () => {
      disposed = true;
      if (sendCooldownTimer !== undefined) {
        clearTimeout(sendCooldownTimer);
      }
    };
  });
</script>

{#if device.mode === "ap"}
  <WifiSetup {device} {wifi} {onToast} showStatus={false} />
{:else}
  <div class="space-y-4">
    {#if otaHasPendingUpdate(ota) && ota}
      <Alert variant="warning" title={i18n.t("dashboard.update-available-title")}>
        <div class="space-y-2">
          <p>{i18n.t("dashboard.update-available-text", { version: ota.availableVersion })}</p>
          <LinkButton href="/update">
            {i18n.t("dashboard.update-available-action")}
          </LinkButton>
        </div>
      </Alert>
    {/if}

    {#snippet statusPill(
      href: string,
      label: string,
      detail: string,
      Icon: IconComponent,
      tone: string,
    )}
      <Link
        {href}
        title={detail}
        aria-label={`${label}: ${detail}`}
        class="rounded-full hover:opacity-80 focus-ring"
      >
        <Badge>
          <Icon size={18} class={tone} aria-hidden="true" />
          {label}
        </Badge>
      </Link>
    {/snippet}

    <section class="space-y-4 pb-3" aria-label={i18n.t("dashboard.hearts")}>
      <div class="flex justify-center">
        <div class="flex flex-wrap items-center justify-center gap-2">
          {@render statusPill(
            "/wifi",
            i18n.t("status.wifi"),
            i18n.t(wifi.connected ? "status.wifi-ok" : "status.wifi-bad"),
            WifiIcon,
            wifi.connected ? "text-status-ok" : "text-warning",
          )}
          {@render statusPill(
            "/mqtt",
            i18n.t("status.mqtt"),
            i18n.t(
              !chaya.configured
                ? "status.mqtt-unconfigured"
                : !chaya.connected
                  ? "status.mqtt-bad"
                  : !chaya.paired
                    ? "status.mqtt-unpaired"
                    : "status.mqtt-ok",
            ),
            MqttIcon,
            !chaya.configured
              ? "text-muted"
              : chaya.connected && chaya.paired
                ? "text-status-ok"
                : "text-warning",
          )}
          {#if device.batteryMv > 0}
            <Badge aria-label={`${i18n.t("dashboard.battery")}: ${batteryPct}%`}>
              <span style:color={batteryColor} class="inline-flex">
                <BatteryIcon size={18} aria-hidden="true" />
              </span>
              {batteryPct}%
            </Badge>
          {:else}
            <Badge>{i18n.t("dashboard.battery-unavailable")}</Badge>
          {/if}
        </div>
      </div>
      {#if device.batteryMv > 0 && batteryPct < 15}
        <Alert variant="warning">{i18n.t("dashboard.battery-critical")}</Alert>
      {/if}

      <dl
        class="mx-auto grid max-w-sm grid-cols-2 divide-x divide-border text-center"
        data-testid="dashboard-hearts"
      >
        <div data-testid="dashboard-rx">
          <dt class="text-sm text-muted">{i18n.t("dashboard.rx")}</dt>
          <dd
            class="text-2xl font-semibold text-text-bright tabular-nums"
            bind:this={receivedCounter}
            data-testid="dashboard-rx-count"
          >
            {chaya.rx}
          </dd>
        </div>
        <div data-testid="dashboard-tx">
          <dt class="text-sm text-muted">{i18n.t("dashboard.tx")}</dt>
          <dd
            class="text-2xl font-semibold text-text-bright tabular-nums"
            bind:this={sentCounter}
            data-testid="dashboard-tx-count"
          >
            {chaya.tx}
          </dd>
        </div>
      </dl>

      <div class="relative mx-auto w-full max-w-sm">
        {#if showHearts}
          <div
            class="pointer-events-none absolute right-16 top-0 text-accent"
            aria-hidden="true"
            data-testid="sent-hearts"
          >
            {#each hearts as heart, index (index)}
              <span
                class="flying-heart absolute bottom-0"
                style:--flight="translate({heart.x}px, {heart.y}px) rotate({heart.tilt}deg)"
                style:animation-delay="{index * 70}ms"
                onanimationend={() => {
                  if (index === hearts.length - 1) showHearts = false;
                }}
              >
                <Heart size={heart.size} fill="currentColor" />
              </span>
            {/each}
          </div>
        {/if}
        <PrimaryButton
          class="border border-black/15"
          data-send-heart=""
          onclick={sendHeart}
          loading={busy}
          disabled={!chaya.connected || !chaya.paired || awaitingHeartAck}
        >
          <Heart size={18} fill="currentColor" aria-hidden="true" />
          {i18n.t("dashboard.send-heart")}
        </PrimaryButton>
      </div>
    </section>
    {#if chaya.stats}
      <HomeGrid stats={chaya.stats} />
    {/if}
  </div>
{/if}

<style>
  .flying-heart {
    animation: float-heart 1050ms ease-out both;
  }

  @keyframes float-heart {
    from {
      opacity: 0;
      transform: scale(0.45);
    }
    15%,
    55% {
      opacity: 1;
    }
    to {
      opacity: 0;
      transform: var(--flight);
    }
  }

  @media (prefers-reduced-motion: reduce) {
    .flying-heart {
      animation-duration: 1ms;
      visibility: hidden;
    }
  }
</style>
