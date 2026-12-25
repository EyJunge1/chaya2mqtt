<script lang="ts">
  import {
    ChartColumn,
    Hash,
    Check,
    GripVertical,
    LayoutDashboard,
    Minus,
    Plus,
    RotateCcw,
  } from "@lucide/svelte";
  import { i18n } from "../i18n/i18n.svelte.ts";
  import type { HeartStats as Stats } from "../api/types.ts";
  import HeartStats from "./HeartStats.svelte";

  let { stats }: { stats: Stats } = $props();
  const tiles = ["total", "streak", "week", "last", "monthly"] as const;
  type Tile = (typeof tiles)[number];
  type Widget = { id: number; tile: Tile; wide: boolean; tall?: boolean; chart: boolean };
  const key = "home.stats.v2";
  function widget(tile: Tile, id: number): Widget {
    return { id, tile, wide: tile === "week" || tile === "monthly", chart: true };
  }
  function defaults(): Widget[] {
    return tiles.filter((tile) => tile !== "last" && tile !== "monthly").map(widget);
  }
  function load(): Widget[] {
    try {
      const saved = JSON.parse(localStorage.getItem(key) ?? "null");
      if (
        Array.isArray(saved) &&
        saved.every(
          (item) =>
            Number.isSafeInteger(item?.id) &&
            tiles.includes(item.tile) &&
            typeof item.wide === "boolean" &&
            typeof item.chart === "boolean" &&
            (item.tall === undefined || typeof item.tall === "boolean"),
        ) &&
        new Set(saved.map((item) => item.id)).size === saved.length
      )
        return saved;
      const previous = JSON.parse(localStorage.getItem("home.stats.v1") ?? "null");
      const old = JSON.parse(localStorage.getItem("home.layout.v1") ?? "null");
      const order: Tile[] =
        previous?.order ??
        (Array.isArray(old) && old.length ? old : defaults().map((item) => item.tile));
      return order
        .filter((tile) => tiles.includes(tile))
        .map((tile, id) => ({
          id,
          tile,
          wide:
            tile === "week" ? !previous?.compactWeek : (previous?.wide?.includes(tile) ?? false),
          chart: localStorage.getItem(`heart-stats.${tile}`) !== "numbers",
        }));
    } catch {
      return defaults();
    }
  }
  let layout = $state(load());
  let editing = $state(false);
  function save(next: Widget[]) {
    layout = next;
    try {
      localStorage.setItem(key, JSON.stringify(next));
    } catch {
      /* Session only. */
    }
  }
  function add(tile: Tile) {
    let id = layout.length;
    while (layout.some((item) => item.id === id)) id++;
    save([...layout, widget(tile, id)]);
  }
  function toggleChart(item: Widget) {
    save(layout.map((entry) => (entry.id === item.id ? { ...entry, chart: !entry.chart } : entry)));
  }
  function move(from: number, to: number) {
    const order = [...layout];
    if (from === to || to < 0 || to >= order.length) return;
    order.splice(to, 0, ...order.splice(from, 1));
    save(order);
  }
  type Size = 1 | 2 | 4;
  let start: { item: Widget; x: number; y: number } | null = null;
  let preview = $state<{ id: number; size: Size } | null>(null);
  let dragged = false;
  function hasGraphSizes(item: Widget) {
    return item.tile === "total" || item.tile === "monthly" || item.tile === "week";
  }
  function size(item: Widget): Size {
    if (!item.wide) return 1;
    return hasGraphSizes(item) && item.tall ? 4 : 2;
  }
  function displaySize(item: Widget) {
    return preview?.id === item.id ? preview.size : size(item);
  }
  function nextSize(item: Widget): Size {
    if (!item.wide) return 2;
    return hasGraphSizes(item) && !item.tall ? 4 : 1;
  }
  function resizeLabel(item: Widget) {
    if (!hasGraphSizes(item)) return i18n.t(item.wide ? "home.small" : "home.wide");
    return { 1: "1×1", 2: "2×1", 4: "2×2" }[nextSize(item)];
  }
  function resize(item: Widget, targetSize: Size) {
    save(
      layout.map((entry) =>
        entry.id === item.id ? { ...entry, wide: targetSize !== 1, tall: targetSize === 4 } : entry,
      ),
    );
  }
  function sizeAt(event: PointerEvent) {
    if (!start) return;
    const { item } = start;
    const dx = event.clientX - start.x;
    const dy = event.clientY - start.y;
    const delta = Math.abs(dx) >= Math.abs(dy) ? dx : dy;
    if (Math.abs(delta) > 6) dragged = true;
    let next = size(item);
    if (hasGraphSizes(item)) {
      if (dx < -20) next = 1;
      else if (dy > 20) next = 4;
      else if ((item.tall && dy < -20) || (!item.wide && dx > 20)) next = 2;
    } else if (item.wide ? delta < -20 : delta > 20) next = nextSize(item);
    preview = { id: item.id, size: next };
  }
  function stopResize() {
    start = preview = null;
  }
  let dragging = $state<number | null>(null);
  let target = $state<number | null>(null);
  function locate(event: PointerEvent) {
    const row = document
      .elementFromPoint(event.clientX, event.clientY)
      ?.closest<HTMLElement>("[data-home-tile]");
    target = row ? Number(row.dataset.index) : null;
  }
  function cancel() {
    dragging = target = null;
  }
  const action =
    "focus-ring inline-flex min-h-8 min-w-8 items-center justify-center gap-1 rounded-lg enabled:cursor-pointer enabled:hover:bg-accent/10 disabled:opacity-30";
  function label(tile: Tile) {
    return i18n.t(`stats.${tile}`);
  }
</script>

<div class="mx-auto max-w-lg space-y-3 text-sm @container">
  <div class="flex flex-wrap items-center justify-end gap-2">
    {#if editing}
      <button
        type="button"
        class={[action, "mr-auto px-2 text-muted"]}
        onclick={() => save(defaults())}
      >
        <RotateCcw size={15} />{i18n.t("home.reset")}
      </button>
    {/if}
    <button
      type="button"
      class={[action, "px-2 text-accent"]}
      aria-expanded={editing}
      onclick={() => {
        cancel();
        editing = !editing;
      }}
    >
      {#if editing}<Check size={16} />{i18n.t("home.done")}
      {:else}<LayoutDashboard size={16} />{i18n.t("home.edit")}{/if}
    </button>
  </div>
  {#if editing}
    <div class="grid grid-cols-2 gap-1.5 sm:grid-cols-3">
      {#each tiles as tile (tile)}
        <button
          type="button"
          class={[
            action,
            "border border-border bg-surface px-1.5 py-1 text-xs font-medium text-text-bright enabled:hover:border-accent",
          ]}
          aria-label={`${i18n.t("home.add")}: ${label(tile)}`}
          onclick={() => add(tile)}
        >
          <Plus class="shrink-0 text-accent" size={15} />{label(tile)}
        </button>
      {/each}
    </div>
  {/if}
  <div class="grid grid-cols-2 gap-3" style:grid-auto-rows="calc((100cqw - 0.75rem) / 2)">
    {#each layout as item, index (item.id)}
      <div
        data-home-tile={item.tile}
        data-index={index}
        class={[
          "relative flex min-h-0 min-w-0 flex-col rounded-xl",
          displaySize(item) !== 1 && "col-span-2",
          displaySize(item) === 4 && "row-span-2",
          editing && "bg-surface ring-1 ring-border",
          target === index && "ring-2 ring-accent",
          dragging === index && "opacity-60",
        ]}
      >
        {#if editing}
          <div class="flex items-center justify-between rounded-t-xl bg-tab-track px-1 text-muted">
            <button
              type="button"
              data-grip=""
              aria-label={`${i18n.t("home.move")}: ${label(item.tile)}`}
              aria-keyshortcuts="ArrowUp ArrowDown ArrowLeft ArrowRight"
              onkeydown={(event) => {
                if (!["ArrowUp", "ArrowDown", "ArrowLeft", "ArrowRight"].includes(event.key))
                  return;
                event.preventDefault();
                move(
                  index,
                  index + (event.key === "ArrowUp" || event.key === "ArrowLeft" ? -1 : 1),
                );
              }}
              class="focus-ring grid size-8 touch-none cursor-grab place-items-center select-none active:cursor-grabbing"
              onpointerdown={(event) => {
                if (!event.isPrimary || event.button !== 0) return;
                event.currentTarget.setPointerCapture(event.pointerId);
                dragging = target = index;
              }}
              onpointermove={(event) => {
                if (event.currentTarget.hasPointerCapture(event.pointerId)) locate(event);
              }}
              onpointerup={(event) => {
                if (dragging !== index) return;
                locate(event);
                if (target !== null) move(index, target);
                cancel();
              }}
              onlostpointercapture={cancel}
              onpointercancel={cancel}
            >
              <GripVertical size={18} />
            </button>
            {#if item.tile === "streak"}
              <button
                type="button"
                class={action}
                aria-label={`${label(item.tile)}: ${i18n.t(item.chart ? "stats.numbers" : "stats.chart")}`}
                title={i18n.t(item.chart ? "stats.numbers" : "stats.chart")}
                onclick={() => toggleChart(item)}
              >
                {#if item.chart}<Hash size={17} />{:else}<ChartColumn size={17} />{/if}
              </button>
            {/if}
            <button
              type="button"
              class={[action, "text-danger"]}
              aria-label={`${i18n.t("home.hide")}: ${label(item.tile)}`}
              onclick={() => save(layout.filter((entry) => entry.id !== item.id))}
            >
              <Minus size={16} />
            </button>
          </div>
        {/if}
        <HeartStats
          {stats}
          tile={item.tile}
          chart={hasGraphSizes(item) ? displaySize(item) !== 1 : item.chart}
        />
        {#if editing}
          <button
            type="button"
            class="focus-ring absolute right-0 bottom-0 grid size-8 touch-none cursor-nwse-resize place-items-end rounded-lg p-1 text-muted select-none hover:text-accent active:text-accent"
            aria-label={`${resizeLabel(item)}: ${label(item.tile)}`}
            title={resizeLabel(item)}
            onpointerdown={(event) => {
              if (!event.isPrimary || event.button !== 0) return;
              event.currentTarget.setPointerCapture(event.pointerId);
              dragged = false;
              start = { item, x: event.clientX, y: event.clientY };
            }}
            onpointermove={(event) => {
              if (start?.item.id === item.id) sizeAt(event);
            }}
            onpointerup={(event) => {
              if (start?.item.id !== item.id) return;
              sizeAt(event);
              if (preview?.id === item.id && preview.size !== size(item))
                resize(item, preview.size);
              stopResize();
            }}
            onpointercancel={stopResize}
            onlostpointercapture={stopResize}
            onclick={(event) => {
              if (!dragged || event.detail === 0) resize(item, nextSize(item));
            }}
          >
            <svg width="12" height="12" viewBox="0 0 12 12" aria-hidden="true">
              <path
                d="M2 10 10 2 M7 10 10 7"
                stroke="currentColor"
                stroke-width="1.5"
                stroke-linecap="round"
              />
            </svg>
          </button>
        {/if}
      </div>
    {/each}
  </div>
</div>
