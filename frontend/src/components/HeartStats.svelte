<script lang="ts">
  import { Flame, Heart } from "@lucide/svelte";
  import type { HeartStats } from "../api/types.ts";
  import { i18n } from "../i18n/i18n.svelte.ts";
  import Panel from "./Panel.svelte";

  let { stats }: { stats: HeartStats } = $props();
  let selected = $state(6);
  let preview = $state<number | null>(null);
  let now = $state(Date.now());

  $effect(() => {
    if (!stats.lastRx) return;
    now = Date.now();
    const timer = setInterval(() => (now = Date.now()), 15000);
    return () => clearInterval(timer);
  });

  const lastReceived = $derived.by(() => {
    if (!stats.lastRx) return i18n.t("stats.unknown");
    const seconds = now / 1000 - stats.lastRx;
    if (seconds < 60) return i18n.t("stats.now");
    const relative = new Intl.RelativeTimeFormat(i18n.language);
    if (seconds < 3600) return relative.format(-Math.floor(seconds / 60), "minute");
    if (seconds < 86400) return relative.format(-Math.floor(seconds / 3600), "hour");
    return relative.format(-Math.floor(seconds / 86400), "day");
  });

  const weekday = $derived(
    new Intl.DateTimeFormat(i18n.language, { weekday: "short", timeZone: "UTC" }),
  );
  const date = $derived(
    new Intl.DateTimeFormat(i18n.language, { dateStyle: "medium", timeZone: "UTC" }),
  );
  const today = $derived(stats.day ? stats.days[6] : null);
  const week = $derived(
    stats.days.map((counts, index) => {
      const timestamp = (stats.day + index - 6) * 86400000;
      const activity = counts
        ? `${i18n.t("dashboard.rx")}: ${counts[0]} · ${i18n.t("dashboard.tx")}: ${counts[1]}`
        : i18n.t("stats.unknown");
      return {
        weekday: stats.day ? weekday.format(timestamp) : "—",
        detail: stats.day ? `${date.format(timestamp)} · ${activity}` : i18n.t("stats.unsynced"),
        directions: stats.day && counts ? Number(counts[0] > 0) + Number(counts[1] > 0) : null,
      };
    }),
  );

  function duration(count: number) {
    return `${count} ${i18n.t(count === 1 ? "stats.day" : "stats.days")}`;
  }
</script>

<div class="mx-auto grid max-w-lg grid-cols-2 gap-3 text-center tabular-nums">
  {#snippet metric(Icon: typeof Heart, label: string, value: string, detail: string)}
    <Panel>
      <Icon class="mx-auto mb-1 text-accent" size={22} fill="currentColor" aria-hidden="true" />
      <h2 class="text-xs font-medium text-muted sm:text-sm">{label}</h2>
      <p class="my-0.5 text-xl font-semibold text-text-bright wrap-anywhere sm:text-2xl">{value}</p>
      <p class="text-xs text-muted">{detail}</p>
    </Panel>
  {/snippet}
  {@render metric(
    Heart,
    i18n.t("stats.total"),
    stats.total.toLocaleString(i18n.language),
    today ? i18n.t("stats.gain", { count: today[0] + today[1] }) : `${i18n.t("stats.today")}: —`,
  )}
  {@render metric(
    Flame,
    i18n.t("stats.streak"),
    duration(stats.streak),
    i18n.t("stats.record", { duration: duration(stats.best) }),
  )}
  <div class="col-span-2">
    <Panel>
      <h2 class="text-sm font-semibold text-text-bright">{i18n.t("stats.week")}</h2>
      <div class="mt-2 grid grid-cols-7">
        {#each week as day, index (index)}
          <button
            type="button"
            class={[
              "flex flex-col items-center gap-1 rounded-lg py-2 text-xs focus-ring enabled:cursor-pointer enabled:hover:bg-accent/10 aria-[current=date]:bg-accent/15",
              {
                "font-semibold": index === 6,
                underline: index === (preview ?? selected) && !!stats.day,
              },
            ]}
            disabled={!stats.day}
            aria-current={stats.day && index === 6 ? "date" : undefined}
            aria-label={day.detail}
            onmouseenter={() => (preview = index)}
            onmouseleave={() => (preview = null)}
            onfocus={() => {
              selected = index;
              preview = null;
            }}
            onclick={() => (selected = index)}
          >
            <span class="relative" aria-hidden="true">
              <Heart
                size={21}
                class={day.directions === null ? "text-muted" : "text-accent"}
                stroke-dasharray={day.directions === null ? "3 3" : undefined}
                fill={day.directions === 2 ? "currentColor" : "none"}
              />
              {#if day.directions === 1}
                <Heart
                  size={21}
                  class="absolute inset-0 text-accent"
                  fill="currentColor"
                  style="clip-path: inset(0 50% 0 0)"
                />
              {/if}
            </span>
            {day.weekday}
          </button>
        {/each}
      </div>
      <p class="mt-2 text-xs">{week[preview ?? selected].detail}</p>
      <p class="mt-3 border-t border-border pt-3 text-xs text-muted">
        {i18n.t("stats.last")}: <span class="font-medium text-text-bright">{lastReceived}</span>
      </p>
    </Panel>
  </div>
</div>
