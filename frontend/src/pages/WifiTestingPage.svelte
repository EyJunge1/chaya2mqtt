<script lang="ts">
  import { api } from "../api/client.ts";
  import type { WifiConnectStatus } from "../api/types.ts";
  import Panel from "../components/Panel.svelte";
  import PrimaryButton from "../components/PrimaryButton.svelte";
  import Spinner from "../components/Spinner.svelte";
  import type { ShowToast } from "../components/toastStack.ts";
  import { i18n } from "../i18n/i18n.svelte.ts";
  import { router } from "../nav/router.svelte.ts";

  let { onToast }: { onToast: ShowToast } = $props();

  let status = $state<WifiConnectStatus>({ state: "testing", ssid: "" });
  let busy = $state(false);
  let alive = false;
  let timer: number | undefined;
  let redirectTimerId: number | undefined;
  const pollMs = 700;

  const IPV4_HOST = /^(?:(?:25[0-5]|2[0-4]\d|[01]?\d{1,2})\.){3}(?:25[0-5]|2[0-4]\d|[01]?\d{1,2})$/;

  /** Private + link-local IPv4 only (RFC1918 / 169.254.0.0/16). */
  function isPrivateOrLinkLocalIpv4(host: string): boolean {
    const m = IPV4_HOST.exec(host);
    if (!m) return false;
    const parts = host.split(".").map((p) => Number(p));
    const [a, b] = parts;
    if (a === 10) return true;
    if (a === 172 && b >= 16 && b <= 31) return true;
    if (a === 192 && b === 168) return true;
    if (a === 169 && b === 254) return true;
    return false;
  }

  function isAllowedRedirectNext(next: string): boolean {
    if (next.startsWith("/") && !next.startsWith("//")) return true;
    try {
      const url = new URL(next);
      if (url.protocol !== "http:") return false;
      return isPrivateOrLinkLocalIpv4(url.hostname);
    } catch {
      return false;
    }
  }

  function schedulePoll(delay = pollMs) {
    timer = window.setTimeout(() => void tick(delay), delay);
  }

  async function tick(delay = pollMs) {
    let next: WifiConnectStatus;
    try {
      next = await api.getWifiConnectStatus();
    } catch {
      if (alive) schedulePoll(Math.min(delay * 2, 10_000));
      return;
    }
    if (!alive) return;
    status = next;
    if (next.state === "fail") {
      onToast(i18n.t("toast.wifi-connect-failed"), "error");
    } else if (next.state === "ok") {
      onToast(i18n.t("toast.wifi-connect-ok"), "success");
    } else if (next.state === "testing") {
      schedulePoll();
    }
  }

  $effect(() => {
    alive = true;
    void tick();
    return () => {
      alive = false;
      window.clearTimeout(timer);
      if (redirectTimerId !== undefined) {
        window.clearTimeout(redirectTimerId);
        redirectTimerId = undefined;
      }
      // Abort only when leaving the testing route. Transient remounts (e.g. simulator
      // boot/refresh) keep pathname `/wifi-testing` and must not wipe connect state.
      if (router.pathname !== "/wifi-testing") {
        void api.abortWifiConnect().catch(() => {});
      }
    };
  });

  async function commit() {
    if (busy) return;
    busy = true;
    try {
      const res = await api.commitWifiConnect();
      if (!alive) return;
      if (!res.ok) {
        onToast(i18n.t("toast.wifi-commit-failed"), "error");
        return;
      }
      onToast(i18n.t("toast.wifi-committed"), "success");
      const target =
        typeof res.next === "string" && isAllowedRedirectNext(res.next) ? res.next : "/";
      if (redirectTimerId !== undefined) window.clearTimeout(redirectTimerId);
      redirectTimerId = window.setTimeout(() => window.location.replace(target), 2000);
    } catch {
      if (alive) onToast(i18n.t("toast.wifi-commit-failed"), "error");
    } finally {
      if (alive && redirectTimerId === undefined) busy = false;
    }
  }

  async function retry() {
    if (busy) return;
    busy = true;
    try {
      const res = await api.retryWifiConnect();
      if (!alive) return;
      if (!res.ok && res.error !== "not_fail") {
        onToast(i18n.t("toast.wifi-retry-failed"), "error");
        return;
      }
    } catch {
      // The board may have accepted the retry even if the response was lost.
      // Reconcile with GET instead of repeating a state-changing POST.
    } finally {
      if (alive) busy = false;
    }
    if (!alive) return;
    status = { state: "testing", ssid: status.ssid };
    schedulePoll();
  }

  const statusText = $derived(
    status.state === "testing"
      ? i18n.t("wifi-test.testing")
      : status.state === "ok"
        ? i18n.t("wifi-test.ok")
        : status.state === "fail"
          ? i18n.t("wifi-test.fail")
          : i18n.t("wifi-test.idle"),
  );
</script>

<div class="space-y-4">
  <Panel title={i18n.t("wifi-test.title")}>
    <p class="mb-2 text-sm text-muted">
      {i18n.t("wifi-test.ssid")} <span class="text-text-bright">{status.ssid || "…"}</span>
    </p>
    <p
      role="status"
      aria-busy={status.state === "testing" || undefined}
      class="min-h-6 text-sm text-text-bright"
    >
      {#key status.state}
        <span class="ui-reveal inline-flex items-center gap-2">
          {#if status.state === "testing"}
            <Spinner size={16} />
          {/if}
          {statusText}
        </span>
      {/key}
    </p>
  </Panel>
  <div class="min-h-9">
    {#if status.state === "fail"}
      <PrimaryButton class="ui-reveal" loading={busy} onclick={() => void retry()}>
        {i18n.t("common.retry")}
      </PrimaryButton>
    {:else if status.state === "ok"}
      <PrimaryButton class="ui-reveal" loading={busy} onclick={() => void commit()}>
        {i18n.t("wifi-test.commit")}
      </PrimaryButton>
    {/if}
  </div>
</div>
