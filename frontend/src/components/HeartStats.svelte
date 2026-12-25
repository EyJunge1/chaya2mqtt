<script lang="ts">
  import type { HeartStats } from "../api/types.ts";
  import { i18n } from "../i18n/i18n.svelte.ts";
  import { ChevronLeft, ChevronRight } from "@lucide/svelte";
  import Panel from "./Panel.svelte";

  let {
    stats,
    tile,
    chart = true,
  }: {
    stats: HeartStats;
    tile?: Card | "last";
    chart?: boolean;
  } = $props();
  type Card = "monthly" | "total" | "streak" | "week";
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
      weekday: "short",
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
      return {
        weekday: stats.day ? weekday.format(timestamp) : "—",
        detail: stats.day ? `${date.format(timestamp)} · ${activity}` : i18n.t("stats.unsynced"),
        counts: stats.day ? counts : null,
      };
    }),
  );

  let activeTotalPoint = $state<number | null>(null);
  const recordedDays = $derived(week.filter((day) => day.counts !== null).length);
  const weeklySent = $derived(week.reduce((sum, day) => sum + (day.counts?.[1] ?? 0), 0));

  const activity = $derived(tile === "monthly");
  const archive = $derived(stats.months ?? []);
  const monthFormat = $derived(
    new Intl.DateTimeFormat(i18n.language, { month: "long", year: "numeric", timeZone: "UTC" }),
  );
  let offset = $state(0);
  const end = $derived(archive.length - Math.min(offset, Math.max(0, archive.length - 6)));
  const displayedCount = $derived(
    activity ? archive[chart ? end - 1 : archive.length - 1]?.[1] : stats.total,
  );
  const first = $derived(Math.max(0, end - 6));
  function browse(step: number) {
    activeTotalPoint = null;
    offset = Math.max(0, Math.min(archive.length - 6, offset + step));
  }
  const months = $derived(
    archive.slice(first, end).map((entry, index) => {
      const id = (stats.firstMonth ?? 0) + first + index;
      const timestamp = Date.UTC(1970, id, 1);
      const count = entry?.[activity ? 1 : 0] ?? null;
      const amount =
        count === null
          ? i18n.t("stats.unknown")
          : i18n.t(count === 1 ? "stats.oneHeart" : "stats.hearts", {
              count: count.toLocaleString(i18n.language),
            });
      return {
        id,
        count,
        label: `${String((id % 12) + 1).padStart(2, "0")}/${String(1970 + Math.floor(id / 12)).slice(-2)}`,
        name: monthFormat.format(timestamp),
        summary: `${monthFormat.format(timestamp)} · ${amount}`,
      };
    }),
  );
  const monthDetail = $derived(
    activeTotalPoint === null ? null : months[activeTotalPoint]?.summary,
  );
  const totalMax = $derived(Math.max(1, ...months.map((month) => month.count ?? 0)));
  const monthLine = $derived(
    months
      .map(({ count }, index) =>
        count === null
          ? ""
          : `${months[index - 1]?.count == null ? "M" : "L"}${2 * index + 1} ${pointY(count, totalMax)}`,
      )
      .join(" "),
  );
  const directionMax = $derived(Math.max(1, ...week.flatMap((day) => day.counts ?? [])));

  function pointY(count: number, max = directionMax) {
    return 92 - (84 * count) / max;
  }
  function line(direction: 0 | 1) {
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

<div
  class={[
    "text-center tabular-nums",
    tile ? "stat-cell" : "mx-auto grid max-w-lg grid-cols-2 gap-3",
  ]}
>
  {#snippet metric(card: "total" | "streak", label: string, value: string, detail: string)}
    <Panel>
      <div class={["metric-header", card === "total" && chart && months.length && "graph-header"]}>
        <h2 class="text-xs font-medium text-muted sm:text-sm">{label}</h2>
        {#if card === "total" && chart && months.length}
          <p class="stat-value with-chart">{value}</p>
        {/if}
      </div>
      <div class="flex min-h-0 w-full flex-1 flex-col items-center justify-center">
        {#if chart && card === "streak"}
          <div class="relative grid aspect-square h-full max-h-36 max-w-full place-items-center">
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
            <span
              class="ring-label absolute max-w-[75%] font-semibold text-text-bright wrap-anywhere"
            >
              {value}
            </span>
          </div>
        {:else}
          {#if !chart || !months.length}
            <p class={["stat-value", value.length > 8 && "long-value"]}>{value}</p>
          {/if}
          {#if chart && months.length}
            <div
              class="relative grid min-h-0 w-full flex-1"
              style:grid-template-columns={`repeat(${months.length},minmax(0,1fr))`}
              role="group"
              aria-label={i18n.t(activity ? "stats.monthly" : "stats.cumulative")}
            >
              <svg
                class="pointer-events-none absolute top-0 h-[calc(100%-1rem)] w-full"
                viewBox={`0 0 ${months.length * 2} 100`}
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
                  d={monthLine}
                  vector-effect="non-scaling-stroke"
                  stroke-width="2.5"
                  stroke-linejoin="round"
                />
              </svg>
              {#each months as month, index (month.id)}
                <button
                  type="button"
                  class={[
                    "focus-ring flex min-w-0 cursor-pointer flex-col rounded-md text-xs leading-4",
                    activeTotalPoint === index ? "bg-accent/10 text-accent" : "text-muted",
                  ]}
                  aria-label={`${label}: ${month.summary}`}
                  onmouseenter={() => (activeTotalPoint = index)}
                  onmouseleave={() => (activeTotalPoint = null)}
                  onfocus={() => (activeTotalPoint = index)}
                  onblur={() => (activeTotalPoint = null)}
                  onclick={() => (activeTotalPoint = index)}
                  onkeydown={(event) => {
                    if (event.key === "Escape") activeTotalPoint = null;
                  }}
                >
                  <span class="relative block w-full flex-1" aria-hidden="true">
                    {#if month.count === null}
                      <span class="absolute inset-x-0 bottom-0">—</span>
                    {:else}
                      <span
                        class={[
                          "absolute left-1/2 size-2.5 -translate-x-1/2 -translate-y-1/2 rounded-full border-2 border-accent",
                          activeTotalPoint === index ||
                          (activeTotalPoint === null && index === months.length - 1)
                            ? "scale-125 bg-accent"
                            : "bg-surface",
                        ]}
                        style:top={`${pointY(month.count, totalMax)}%`}
                      ></span>
                      {#if month.count < 100000}
                        <span
                          class="point-label absolute left-1/2 -translate-x-1/2 rounded bg-surface px-0.5 font-medium text-text-bright"
                          style:top={`calc(${pointY(month.count, totalMax)}% - 1.5rem)`}
                        >
                          {month.count.toLocaleString(i18n.language)}
                        </span>
                      {/if}
                    {/if}
                  </span>
                  <span class="w-full text-center">{month.label}</span>
                </button>
              {/each}
            </div>
          {/if}
        {/if}
      </div>
      {#if card === "streak" || chart}
        <div class="stat-footer flex items-center justify-center gap-2 text-xs text-muted">
          {#if card === "total" && archive.length > 6}<button
              class="focus-ring rounded-md px-2 enabled:hover:bg-accent/10 disabled:opacity-30"
              disabled={first === 0}
              aria-label={i18n.t("stats.older")}
              onclick={() => browse(6)}
            >
              <ChevronLeft size={16} />
            </button>{/if}
          {#if card === "total" && monthDetail}
            <span role="tooltip" class="font-medium text-text-bright">{monthDetail}</span>
          {:else}
            <p>{card === "total" && !months.length ? i18n.t("stats.noMonths") : detail}</p>
          {/if}
          {#if card === "total" && archive.length > 6}<button
              class="focus-ring rounded-md px-2 enabled:hover:bg-accent/10 disabled:opacity-30"
              disabled={end === archive.length}
              aria-label={i18n.t("stats.newer")}
              onclick={() => browse(-6)}
            >
              <ChevronRight size={16} />
            </button>{/if}
        </div>
      {/if}
    </Panel>
  {/snippet}
  {#if !tile || tile === "total" || activity}
    {@render metric(
      "total",
      i18n.t(activity ? "stats.monthly" : "stats.total"),
      displayedCount?.toLocaleString(i18n.language) ?? "—",
      activity
        ? (months.at(-1)?.name ?? "—")
        : today
          ? i18n.t("stats.gain", { count: today[0] + today[1] })
          : `${i18n.t("stats.today")}: —`,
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
          <h2 class="text-xs font-medium text-muted sm:text-sm">{i18n.t("stats.week")}</h2>
        </div>
        {#if !chart}
          <p
            class={[
              "stat-value grid min-h-0 flex-1 place-content-center",
              weeklySent > 999999 && "long-value",
            ]}
          >
            {recordedDays ? weeklySent.toLocaleString(i18n.language) : "—"}
          </p>
          <p class="text-xs text-muted">
            {recordedDays < 7
              ? `${i18n.t("dashboard.tx")} · ${recordedDays}/7 ${i18n.t("stats.days")}`
              : i18n.t("dashboard.tx")}
          </p>
        {:else}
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
          <div class="relative grid min-h-0 flex-1 grid-cols-7">
            {#if stats.day}
              <svg
                class="pointer-events-none absolute top-0 h-[calc(100%-1rem)] w-full"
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
                  "flex min-w-0 flex-col items-center rounded-lg text-xs leading-4 focus-ring enabled:cursor-pointer enabled:hover:bg-accent/10 ",
                  {
                    "font-semibold": index === 6,
                    "bg-accent/10 text-accent": index === (preview ?? selected) && !!stats.day,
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
                  class="relative flex w-full flex-1 items-end justify-center"
                  aria-hidden="true"
                >
                  {#if day.counts}
                    {#each day.counts as count, direction (direction)}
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
                    {/each}
                  {:else}
                    <span class="text-muted">—</span>
                  {/if}
                </span>
                {day.weekday}
              </button>
              {#if activePoint === index && day.counts}
                <div
                  role="tooltip"
                  class="pointer-events-none absolute z-10 w-36 max-w-full -translate-x-1/2 -translate-y-full rounded-md border border-border bg-surface px-2 py-1 text-xs font-medium shadow-md"
                  style:left={`clamp(min(50%, 4.5rem), ${((index + 0.5) * 100) / 7}%, max(50%, 100% - 4.5rem))`}
                  style:top={`calc((100% - 1rem) * ${pointY(Math.max(...day.counts)) / 100})`}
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
          <p class="stat-footer text-xs text-muted">{week[preview ?? selected].detail}</p>
        {/if}
      </Panel>
    </div>
  {/if}
  {#if !tile || tile === "last"}
    <Panel>
      <h2 class="text-xs font-medium text-muted sm:text-sm">{i18n.t("stats.last")}</h2>
      <p class="receipt font-semibold text-text-bright wrap-anywhere">{lastReceived}</p>
    </Panel>
  {/if}
</div>

<style>
  .stat-cell {
    flex: 1;
    min-height: 0;
    container-type: size;
  }
  .stat-cell > div {
    height: 100%;
  }
  .stat-cell :global(section) {
    display: flex;
    height: 100%;
    flex-direction: column;
    justify-content: center;
    padding: clamp(4px, 5cqh, 16px);
    gap: clamp(0px, 2cqh, 8px);
  }
  .stat-cell h2 {
    font-weight: 600;
    font-size: clamp(0.78rem, 6.5cqh, 1rem);
    line-height: 1.25;
  }
  .point-label {
    display: none;
  }
  @container (height < 180px) {
    .graph-header {
      display: flex;
      align-items: center;
      justify-content: center;
      gap: 0.6rem;
    }
  }
  .stat-value {
    font-size: clamp(1.5rem, min(18cqh, 19cqw), 2.75rem);
    font-weight: 650;
    letter-spacing: -0.035em;
    line-height: 1.15;
    color: var(--color-text-bright);
    overflow-wrap: anywhere;
  }
  .stat-value.with-chart {
    font-size: clamp(1.125rem, 13cqh, 2.25rem);
  }
  .stat-value.long-value {
    font-size: min(10cqw, 1.75rem);
  }
  .ring-label {
    font-size: clamp(0.75rem, 8cqh, 1.125rem);
  }
  .receipt {
    font-size: clamp(1rem, min(11cqw, 12cqh), 1.6rem);
    line-height: 1.2;
  }
  .stat-footer {
    min-height: 1rem;
  }
  @container (height >= 260px) {
    .point-label {
      display: block;
      font-size: clamp(10px, 3cqw, 12px);
    }
    .graph-header {
      margin-bottom: 0.6rem;
    }
    .stat-cell :global(section) {
      padding: 1.25rem;
      gap: 0.75rem;
    }
    .stat-cell .stat-footer {
      font-size: 0.875rem;
    }
  }
  @container (height < 145px) {
    .stat-cell :global(section) {
      padding: 5px 7px;
      gap: 0;
    }
    .stat-cell :is(p, div).text-xs {
      font-size: 11px;
      line-height: 14px;
    }
  }
</style>
