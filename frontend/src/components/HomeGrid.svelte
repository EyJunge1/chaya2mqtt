<script lang="ts">
  import {
    ChartColumn,
    ChartLine,
    Hash,
    Check,
    GripVertical,
    LayoutDashboard,
    Minus,
    Plus,
    RotateCcw,
    MoveDiagonal2,
  } from "@lucide/svelte";
  import { i18n } from "../i18n/i18n.svelte.ts";
  import type { HeartStats as Stats } from "../api/types.ts";
  import HeartStats from "./HeartStats.svelte";

  let { stats }: { stats: Stats } = $props();
  const tiles = ["total", "streak", "week", "last"] as const;
  type Tile = (typeof tiles)[number];
  type Widget = { id: number; tile: Tile; wide: boolean; chart: boolean };
  const key = "home.stats.v2";
  function widget(tile: Tile, id: number): Widget {
    return { id, tile, wide: tile === "week", chart: true };
  }
  function defaults(): Widget[] {
    return tiles.filter((tile) => tile !== "last").map(widget);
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
            typeof item.chart === "boolean",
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
  function toggle(item: Widget, field: "wide" | "chart") {
    save(
      layout.map((entry) => (entry.id === item.id ? { ...entry, [field]: !entry[field] } : entry)),
    );
  }
  function move(from: number, to: number) {
    const order = [...layout];
    if (from === to || to < 0 || to >= order.length) return;
    order.splice(to, 0, ...order.splice(from, 1));
    save(order);
  }
  let start: { item: Widget; x: number; y: number } | null = null;
  let preview = $state<number | null>(null);
  let dragged = false;
  function sizeAt(event: PointerEvent) {
    if (!start) return;
    const dx = event.clientX - start.x;
    const dy = event.clientY - start.y;
    const delta = Math.abs(dx) >= Math.abs(dy) ? dx : dy;
    if (Math.abs(delta) > 6) dragged = true;
    preview = (start.item.wide ? delta < -20 : delta > 20) ? start.item.id : null;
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

<div class="mx-auto max-w-lg space-y-3 text-sm">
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
    <div class="flex flex-wrap gap-2">
      {#each tiles as tile (tile)}
        <button
          type="button"
          class={[action, "border border-dashed border-border px-2 text-accent"]}
          aria-label={`${i18n.t("home.add")}: ${label(tile)}`}
          onclick={() => add(tile)}
        >
          <Plus size={16} />{label(tile)}
        </button>
      {/each}
    </div>
  {/if}
  <div class="grid grid-cols-2 gap-3">
    {#each layout as item, index (item.id)}
      <div
        data-home-tile={item.tile}
        data-index={index}
        class={[
          "relative min-w-0 rounded-xl",
          item.wide !== (preview === item.id) && "col-span-2",
          editing && "bg-tab-track pb-8 ring-1 ring-border",
          target === index && "ring-2 ring-accent",
          dragging === index && "opacity-60",
        ]}
      >
        {#if editing}
          <div class="flex flex-wrap items-center justify-between text-muted">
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
            {#if item.tile !== "last"}
              <button
                type="button"
                class={action}
                aria-label={`${label(item.tile)}: ${i18n.t(item.chart ? "stats.numbers" : "stats.chart")}`}
                title={i18n.t(item.chart ? "stats.numbers" : "stats.chart")}
                onclick={() => toggle(item, "chart")}
              >
                {#if item.chart}<Hash size={17} />{:else if item.tile === "week"}<ChartLine
                    size={17}
                  />{:else}<ChartColumn size={17} />{/if}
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
          chart={item.chart}
          compact={item.tile === "week" && item.wide === (preview === item.id)}
        />
        {#if editing}
          <button
            type="button"
            class="focus-ring absolute right-0 bottom-0 grid h-8 w-10 touch-none cursor-nwse-resize place-items-center rounded-lg text-accent select-none hover:bg-accent/10"
            aria-label={`${i18n.t(item.wide ? "home.small" : "home.wide")}: ${label(item.tile)}`}
            title={i18n.t(item.wide ? "home.small" : "home.wide")}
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
              if (preview === item.id) toggle(item, "wide");
              stopResize();
            }}
            onpointercancel={stopResize}
            onlostpointercapture={stopResize}
            onclick={(event) => {
              if (!dragged || event.detail === 0) toggle(item, "wide");
            }}
          >
            <MoveDiagonal2 size={18} aria-hidden="true" />
          </button>
        {/if}
      </div>
    {/each}
  </div>
</div>
