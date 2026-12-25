<script lang="ts">
  import { i18n } from "../i18n/i18n.svelte.ts";
  import type { IconComponent } from "../nav/settingsNav.ts";
  import { cn } from "../ui/cn.ts";
  import { BADGE } from "../ui/styles.ts";
  import Badge from "./Badge.svelte";
  import Link from "./Link.svelte";

  let {
    ok,
    label,
    detailOk,
    detailBad,
    href,
    icon: Icon,
    neutral = false,
  }: {
    ok: boolean;
    label: string;
    detailOk?: string;
    detailBad?: string;
    href?: string;
    icon?: IconComponent;
    neutral?: boolean;
  } = $props();

  const detail = $derived(
    ok ? (detailOk ?? i18n.t("status.connected")) : (detailBad ?? i18n.t("status.disconnected")),
  );
  const ariaLabel = $derived(`${label}: ${detail}`);
  const iconClass = $derived(neutral ? "text-muted" : ok ? "text-status-ok" : "text-danger");
</script>

{#if href}
  <Link
    {href}
    aria-label={ariaLabel}
    title={detail}
    class={cn(BADGE, "text-text-bright hover:bg-black/10 dark:hover:bg-white/20 focus-ring")}
  >
    {#if Icon}
      <Icon size={16} class={iconClass} aria-hidden="true" />
    {:else}
      <span class={cn("size-2 rounded-full", ok ? "bg-status-ok" : "bg-danger")} aria-hidden="true"
      ></span>
    {/if}
    {label}
  </Link>
{:else}
  <Badge tone="neutral" aria-label={ariaLabel} title={detail}>
    {#if Icon}
      <Icon size={16} class={iconClass} aria-hidden="true" />
    {:else}
      <span class={cn("size-2 rounded-full", ok ? "bg-status-ok" : "bg-danger")} aria-hidden="true"
      ></span>
    {/if}
    {label}
  </Badge>
{/if}
