<script lang="ts">
  import { untrack } from "svelte";
  import { api } from "../api/client.ts";
  import { normalizeOtaVersion, otaHasPendingUpdate, otaStatusIsStale } from "../api/ota.ts";
  import type { DeviceInfo, OtaChannel, OtaPhase, OtaStatus } from "../api/types.ts";
  import ActionRow from "../components/ActionRow.svelte";
  import Alert from "../components/Alert.svelte";
  import ConfirmDialog from "../components/ConfirmDialog.svelte";
  import ErrorBlock from "../components/ErrorBlock.svelte";
  import Field from "../components/Field.svelte";
  import KeyValueGrid from "../components/KeyValueGrid.svelte";
  import LoadingBlock from "../components/LoadingBlock.svelte";
  import Panel from "../components/Panel.svelte";
  import PrimaryButton from "../components/PrimaryButton.svelte";
  import ProgressBar from "../components/ProgressBar.svelte";
  import SecondaryButton from "../components/SecondaryButton.svelte";
  import SelectInput from "../components/SelectInput.svelte";
  import type { ShowToast } from "../components/toastStack.ts";
  import { i18n } from "../i18n/i18n.svelte.ts";

  const emptyStatus = (): OtaStatus => ({
    phase: "idle",
    channel: "stable",
    localVersion: "",
    availableVersion: "",
    bytesDone: 0,
    bytesTotal: 0,
    error: "",
    generation: 0,
  });

  function phaseLabelKey(phase: OtaPhase): `update.phase.${OtaPhase}` {
    return `update.phase.${phase}`;
  }

  let {
    onToast,
    otaStatus = null,
    device = null,
  }: {
    device?: Pick<DeviceInfo, "version" | "commit" | "commitDate"> | null;
    onToast: ShowToast;
    otaStatus?: OtaStatus | null;
  } = $props();

  let status = $state<OtaStatus | null>(null);
  const installed = $derived(device?.version === status?.localVersion ? device : null);
  let channel = $state<OtaChannel>("stable");
  let channelDirty = $state(false);
  let loadError = $state(false);
  let busy = $state(false);
  let confirmedRelease = $state<string | null>(null);
  let toastedError = $state("");
  /** Bumps on each load / unmount so late GET results are ignored. */
  let loadSeq = 0;

  function applyStatus(next: OtaStatus) {
    // Ignore stale or same-generation snapshots (late GET after fresher SSE).
    if (otaStatusIsStale(status, next)) return;
    status = next;
    if (!channelDirty) {
      channel = next.channel;
    }
    if (next.phase === "error" && next.error) {
      if (next.error !== toastedError) {
        toastedError = next.error;
        onToast(i18n.t("update.error-title"), "error");
      }
    } else if (toastedError !== "") {
      toastedError = "";
    }
  }

  async function load() {
    const seq = ++loadSeq;
    loadError = false;
    try {
      const next = await api.getUpdateStatus();
      if (seq !== loadSeq) return;
      applyStatus(next);
    } catch {
      if (seq !== loadSeq) return;
      loadError = true;
    }
  }

  $effect(() => {
    untrack(() => {
      void load();
    });
    return () => {
      loadSeq += 1;
    };
  });

  // Only track the prop; apply via untrack so writing local status cannot loop (FE-04).
  $effect(() => {
    const snap = otaStatus;
    if (!snap) return;
    untrack(() => applyStatus(snap));
  });

  const installing = $derived(
    status?.phase === "downloading" ||
      status?.phase === "verifying" ||
      status?.phase === "rebooting",
  );
  const checking = $derived(status?.phase === "checking");
  const pendingUpdate = $derived(otaHasPendingUpdate(status));
  const release = $derived(
    status &&
      status.channel === channel &&
      (pendingUpdate ||
        (status.phase === "error" &&
          !!status.availableVersion &&
          normalizeOtaVersion(status.availableVersion) !==
            normalizeOtaVersion(status.localVersion)))
      ? `${status.channel}:${status.availableVersion}`
      : null,
  );
  const canInstall = $derived(release !== null);

  $effect(() => {
    if (!busy && confirmedRelease !== release) confirmedRelease = null;
  });

  $effect(() => {
    if (!checking && !installing) return;
    let active = true;
    let timer: number;
    const poll = async () => {
      try {
        const next = await api.getUpdateStatus();
        if (active) applyStatus(next);
      } catch {
        // The firmware may be briefly unreachable while rebooting.
      } finally {
        if (active) timer = window.setTimeout(() => void poll(), 700);
      }
    };
    timer = window.setTimeout(() => void poll(), 700);
    return () => {
      active = false;
      window.clearTimeout(timer);
    };
  });
  const progressPct = $derived(
    !status || status.bytesTotal <= 0
      ? null
      : Math.min(100, Math.round((status.bytesDone / status.bytesTotal) * 100)),
  );

  async function check() {
    if (busy || checking || installing) return;
    busy = true;
    const previousStatus = status;
    status = {
      ...(status ?? emptyStatus()),
      phase: "checking",
      channel,
      error: "",
    };
    try {
      const res = await api.checkUpdate(channel);
      onToast(
        res.ok ? i18n.t("toast.update-checking") : i18n.t("toast.update-failed"),
        res.ok ? "info" : "error",
      );
      if (!res.ok && (status?.generation ?? 0) <= (previousStatus?.generation ?? 0)) {
        status = previousStatus;
      }
    } catch {
      if ((status?.generation ?? 0) <= (previousStatus?.generation ?? 0)) {
        status = previousStatus;
      }
      onToast(i18n.t("toast.update-failed"), "error");
    } finally {
      busy = false;
    }
  }

  async function install() {
    if (busy || !release || confirmedRelease !== release) return;
    busy = true;
    const previousStatus = status;
    try {
      const res = await api.installUpdate();
      if (!res.ok) {
        onToast(i18n.t("toast.update-install-failed"), "error");
        return;
      }
      onToast(i18n.t("toast.update-installing"), "info");
      if (status === previousStatus) {
        status = {
          ...(status ?? emptyStatus()),
          phase: "downloading",
          error: "",
        };
      }
    } catch {
      onToast(i18n.t("toast.update-install-failed"), "error");
    } finally {
      confirmedRelease = null;
      busy = false;
    }
  }
</script>

{#if loadError && !status}
  <ErrorBlock
    title={i18n.t("update.load-error-title")}
    message={i18n.t("update.load-error")}
    retryLabel={i18n.t("common.retry")}
    onRetry={() => void load()}
  />
{:else if !status}
  <LoadingBlock label={i18n.t("app.connecting")} />
{:else}
  <Panel title={i18n.t("update.title")} hint={i18n.t("update.text")} hintPlacement="bottom">
    <div class="space-y-4">
      {#snippet buildInfo(version: string, commit?: string, date?: string)}
        <span>{version}</span>
        {#if commit && commit !== "unknown" && date && date !== "unknown"}
          <span class="mt-1 block">
            <span class="font-semibold text-text-bright">{i18n.t("update.commit")}:</span>
            <code>{commit}</code>
          </span>
          <span class="mt-1 block">
            <span class="font-semibold text-text-bright">{i18n.t("update.commit-date")}:</span>
            <time datetime={date}>{date}</time>
          </span>
        {/if}
      {/snippet}
      {#snippet localBuild()}
        {@render buildInfo(
          status?.localVersion?.trim() || "-",
          installed?.commit,
          installed?.commitDate,
        )}
      {/snippet}
      {#snippet availableBuild()}
        {#if status?.availableVersion}
          {@render buildInfo(
            status.availableVersion,
            status.availableCommit,
            status.availableCommitDate,
          )}
        {:else}
          {i18n.t("update.none")}
        {/if}
      {/snippet}
      <KeyValueGrid
        inline
        class="pb-2"
        items={[
          { label: i18n.t("update.installed"), value: localBuild },
          { label: i18n.t("update.available"), value: availableBuild },
        ]}
      />

      <Field inline label={i18n.t("update.channel")} hint={i18n.t("update.channel-hint")}>
        <SelectInput
          bind:value={channel}
          disabled={busy || checking || installing}
          onchange={() => {
            channelDirty = true;
          }}
        >
          <option value="stable">{i18n.t("update.channel.stable")}</option>
          <option value="beta">{i18n.t("update.channel.beta")}</option>
        </SelectInput>
      </Field>

      <KeyValueGrid
        inline
        items={[
          {
            label: i18n.t("update.status"),
            value:
              status.phase === "available" && !pendingUpdate
                ? i18n.t("update.phase.idle")
                : i18n.t(phaseLabelKey(status.phase)),
            span: 2,
            testId: "update-status-phase",
          },
        ]}
      />

      {#if channel === "beta"}
        <Alert variant="warning" title={i18n.t("update.beta-warning-title")}>
          <p>{i18n.t("update.beta-warning")}</p>
        </Alert>
      {/if}

      {#if status.phase === "downloading" || status.phase === "verifying"}
        <div class="space-y-2">
          <ProgressBar value={progressPct} label={i18n.t("update.status")} />
          <p class="text-sm text-muted">
            {progressPct != null
              ? i18n.t("update.progress", { pct: String(progressPct) })
              : i18n.t("update.progress-unknown")}
          </p>
        </div>
      {/if}

      {#if status.phase === "rebooting"}
        <p class="text-sm text-muted">{i18n.t("update.rebooting-hint")}</p>
      {/if}

      <ActionRow>
        <PrimaryButton
          loading={busy || checking}
          disabled={installing}
          onclick={() => void check()}
          class="sm:flex-1"
        >
          {i18n.t("update.check")}
        </PrimaryButton>
        <SecondaryButton
          disabled={!canInstall || busy}
          onclick={() => (confirmedRelease = release)}
          class="sm:flex-1"
        >
          {i18n.t("update.install")}
        </SecondaryButton>
      </ActionRow>
    </div>
  </Panel>

  <ConfirmDialog
    open={confirmedRelease !== null}
    title={i18n.t("update.confirm-title")}
    description={i18n.t("update.confirm-text", {
      version: confirmedRelease?.split(":")[1] || "?",
    })}
    confirmLabel={i18n.t("update.install")}
    cancelLabel={i18n.t("common.cancel")}
    confirming={busy}
    confirmVariant="primary"
    onConfirm={() => void install()}
    onCancel={() => (confirmedRelease = null)}
  />
{/if}
