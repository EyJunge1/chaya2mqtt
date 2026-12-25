<script lang="ts">
  import type { HeartStats } from "../api/types.ts";
  import { i18n } from "../i18n/i18n.svelte.ts";
  import Panel from "./Panel.svelte";

  let {
    stats,
    tile,
    compact = false,
    chart = true,
  }: { stats: HeartStats; tile?: Card | "last"; compact?: boolean; chart?: boolean } = $props();
  type Card = "total" | "streak" | "week";
  let selected = $state(6);
  let preview = $state<number | null>(null);
  let activePoint = $state<number | null>(null);
  let now = $state(Date.now());

  $effect(() => {
    if ((tile && tile !== "last") || !stats.lastRx) return;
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
    new Intl.DateTimeFormat(i18n.language, {
      weekday: compact ? "narrow" : "short",
      timeZone: "UTC",
    }),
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
      const total = stats.day && counts ? counts[0] + counts[1] : null;
      return {
        summary: `${date.format(timestamp)} · ${total === null ? i18n.t("stats.unknown") : i18n.t(total === 1 ? "stats.oneHeart" : "stats.hearts", { count: total.toLocaleString(i18n.language) })}`,
        weekday: stats.day ? weekday.format(timestamp) : "—",
        detail: stats.day ? `${date.format(timestamp)} · ${activity}` : i18n.t("stats.unsynced"),
        counts: stats.day ? counts : null,
        total,
      };
    }),
  );

  let activeBar = $state<number | null>(null);
  const totalMax = $derived(Math.max(1, ...week.map((day) => day.total ?? 0)));
  const directionMax = $derived(Math.max(1, ...week.flatMap((day) => day.counts ?? [])));

  function pointY(count: number) {
    return 92 - (84 * count) / directionMax;
  }
  function line(direction: number) {
    // Odd x coordinates align with the centers of the seven day buttons.
    return week
      .map(({ counts }, index) => {
        if (!counts) return "";
        const command = week[index - 1]?.counts ? "L" : "M";
        return `${command}${2 * index + 1} ${pointY(counts[direction])}`;
      })
      .join(" ");
  }

  function duration(count: number) {
    return `${count} ${i18n.t(count === 1 ? "stats.day" : "stats.days")}`;
  }
</script>

<div class={["text-center tabular-nums", !tile && "mx-auto grid max-w-lg grid-cols-2 gap-3"]}>
  {#snippet metric(card: "total" | "streak", label: string, value: string, detail: string)}
    <Panel>
      <h2 class="text-xs font-medium text-muted sm:text-sm">{label}</h2>
      <div class="my-1 grid min-h-20 place-content-center">
        {#if chart && card === "streak"}
          <div class="relative grid size-20 place-items-center">
            <svg
              viewBox="0 0 80 80"
              class="absolute inset-0 -rotate-90 text-accent"
              fill="none"
              stroke="currentColor"
              stroke-width="6"
              aria-hidden="true"
            >
              <circle cx="40" cy="40" r="36" opacity="0.15" />
              {#if stats.best && stats.streak}
                <circle
                  cx="40"
                  cy="40"
                  r="36"
                  pathLength="100"
                  stroke-linecap="round"
                  stroke-dasharray={`${(100 * stats.streak) / stats.best} 100`}
                />
              {/if}
            </svg>
            <span class="max-w-14 text-sm font-semibold text-text-bright wrap-anywhere">
              {value}
            </span>
          </div>
        {:else}
          <p class="text-xl font-semibold text-text-bright wrap-anywhere sm:text-2xl">{value}</p>
          {#if chart && stats.day}
            <div
              class="relative mx-auto mt-1 flex h-10 w-28 max-w-full"
              role="group"
              aria-label={i18n.t("stats.daily")}
            >
              {#each week as day, index (index)}
                <button
                  type="button"
                  class="focus-ring flex flex-1 cursor-pointer items-end justify-center rounded-sm"
                  aria-label={`${i18n.t("stats.total")}: ${day.summary}`}
                  onmouseenter={() => (activeBar = index)}
                  onmouseleave={() => (activeBar = null)}
                  onfocus={() => (activeBar = index)}
                  onblur={() => (activeBar = null)}
                  onclick={() => (activeBar = index)}
                  onkeydown={(event) => {
                    if (event.key === "Escape") activeBar = null;
                  }}
                >
                  {#if day.total === null}
                    <span class="w-2 border-b border-dashed border-muted"></span>
                  {:else}
                    <span
                      class={[
                        "w-2 rounded-t-sm",
                        activeBar === index || (activeBar === null && index === 6)
                          ? "bg-accent"
                          : "bg-accent/50",
                        day.total > 0 && "min-h-px",
                      ]}
                      style:height={`${(100 * day.total) / totalMax}%`}
                    ></span>
                  {/if}
                </button>
              {/each}
              {#if activeBar !== null}
                <span
                  role="tooltip"
                  class="pointer-events-none absolute bottom-full left-1/2 z-10 mb-1 w-max max-w-36 -translate-x-1/2 rounded-md border border-border bg-surface px-2 py-1 text-xs font-medium text-text-bright shadow-md"
                >
                  {week[activeBar].summary}
                </span>
              {/if}
            </div>
          {/if}
        {/if}
      </div>
      <p class="text-xs text-muted">{detail}</p>
    </Panel>
  {/snippet}
  {#if !tile || tile === "total"}
    {@render metric(
      "total",

      i18n.t("stats.total"),
      stats.total.toLocaleString(i18n.language),
      today ? i18n.t("stats.gain", { count: today[0] + today[1] }) : `${i18n.t("stats.today")}: —`,
    )}
  {/if}
  {#if !tile || tile === "streak"}
    {@render metric(
      "streak",

      i18n.t("stats.streak"),
      duration(stats.streak),
      i18n.t("stats.record", { duration: duration(stats.best) }),
    )}
  {/if}
  {#if !tile || tile === "week"}
    <div class="col-span-2">
      <Panel>
        <div class="flex items-center justify-center">
          <h2 class="text-sm font-semibold text-text-bright">{i18n.t("stats.week")}</h2>
        </div>
        <div class="flex flex-wrap justify-center gap-x-4 text-xs text-muted">
          <span>
            <span class="inline-block size-2 rounded-full bg-accent"></span>
            {i18n.t("dashboard.rx")}
          </span>
          <span>
            <span class="inline-block size-2 rounded-full bg-text"></span>
            {i18n.t("dashboard.tx")}
          </span>
        </div>
        <div class="relative mt-2 grid grid-cols-7">
          {#if chart && stats.day}
            <svg
              class="pointer-events-none absolute top-2 h-24 w-full"
              viewBox="0 0 14 100"
              preserveAspectRatio="none"
              aria-hidden="true"
              fill="none"
              stroke="currentColor"
            >
              <path
                class="text-border"
                d="M0 8H14 M0 50H14 M0 92H14"
                vector-effect="non-scaling-stroke"
                stroke-dasharray="3 4"
              />
              <path
                class="text-accent"
                d={line(0)}
                vector-effect="non-scaling-stroke"
                stroke-width="2.5"
                stroke-linejoin="round"
              />
              <path
                class="text-text"
                d={line(1)}
                vector-effect="non-scaling-stroke"
                stroke-width="2"
                stroke-linejoin="round"
                stroke-dasharray="5 3"
              />
            </svg>
          {/if}
          {#each week as day, index (index)}
            <button
              type="button"
              class={[
                "flex min-w-0 flex-col items-center gap-1 rounded-lg py-2 text-xs focus-ring enabled:cursor-pointer enabled:hover:bg-accent/10 aria-[current=date]:bg-accent/15",
                {
                  "font-semibold": index === 6,
                  underline: index === (preview ?? selected) && !!stats.day,
                },
              ]}
              disabled={!stats.day}
              aria-current={stats.day && index === 6 ? "date" : undefined}
              aria-label={day.detail}
              onmouseenter={() => {
                preview = index;
                activePoint = index;
              }}
              onmouseleave={() => {
                preview = null;
                activePoint = null;
              }}
              onfocus={() => {
                selected = index;
                preview = null;
                activePoint = index;
              }}
              onblur={() => (activePoint = null)}
              onclick={() => {
                selected = index;
                activePoint = index;
              }}
              onkeydown={(event) => {
                if (event.key === "Escape") activePoint = null;
              }}
            >
              <span
                class={[
                  "relative flex w-full justify-center gap-0.5 border-b border-border",
                  chart ? "h-24 items-end border-b-0" : "min-h-12 flex-col items-center pb-1",
                ]}
                aria-hidden="true"
              >
                {#if day.counts}
                  {#each day.counts as count, direction (direction)}
                    {#if chart}
                      <span
                        class={[
                          "absolute left-1/2 -translate-x-1/2 -translate-y-1/2 rounded-full",
                          direction
                            ? "size-1.5 bg-text"
                            : "size-2.5 border-2 border-accent bg-surface",
                          index === (preview ?? selected) && "scale-125",
                        ]}
                        style:top={`${pointY(count)}%`}
                      ></span>
                    {:else}
                      <span
                        class={[
                          "max-w-full wrap-anywhere",
                          direction ? "text-text" : "text-accent",
                        ]}
                      >
                        {count}
                      </span>
                    {/if}
                  {/each}
                {:else}
                  <span class="text-muted">—</span>
                {/if}
              </span>
              {day.weekday}
            </button>
            {#if chart && activePoint === index && day.counts}
              <div
                role="tooltip"
                class="pointer-events-none absolute z-10 w-36 max-w-full -translate-x-1/2 -translate-y-full rounded-md border border-border bg-surface px-2 py-1 text-xs font-medium shadow-md"
                style:left={`clamp(min(50%, 4.5rem), ${((index + 0.5) * 100) / 7}%, max(50%, 100% - 4.5rem))`}
                style:top={`${(pointY(Math.max(...day.counts)) * 6) / 100}rem`}
              >
                {#each day.counts as count, direction (direction)}
                  <div class="flex flex-wrap items-center justify-between gap-x-1">
                    <span class="flex items-center gap-1">
                      <span class={["size-2 rounded-full", direction ? "bg-text" : "bg-accent"]}
                      ></span>
                      {i18n.t(direction ? "dashboard.tx" : "dashboard.rx")}:
                    </span>
                    {count.toLocaleString(i18n.language)}
                  </div>
                {/each}
              </div>
            {/if}
          {/each}
        </div>
        <p class="mt-2 text-xs">{week[preview ?? selected].detail}</p>
      </Panel>
    </div>
  {/if}
  {#if !tile || tile === "last"}
    <Panel>
      <h2 class="text-xs font-medium text-muted sm:text-sm">{i18n.t("stats.last")}</h2>
      <p class="mt-2 text-lg font-semibold text-text-bright wrap-anywhere">{lastReceived}</p>
    </Panel>
  {/if}
</div>
