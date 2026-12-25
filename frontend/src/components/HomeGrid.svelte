<script lang="ts">
  import {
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
  type Layout = { order: Tile[]; wide: Tile[]; compactWeek?: boolean };
  const key = "home.stats.v1";
  function defaults(): Layout {
    return { order: ["total", "streak", "week"], wide: [] };
  }
  function valid(ids: unknown): ids is Tile[] {
    return (
      Array.isArray(ids) &&
      ids.every((id) => tiles.includes(id)) &&
      new Set(ids).size === ids.length
    );
  }
  function load(): Layout {
    try {
      const saved = JSON.parse(localStorage.getItem(key) ?? "null");
      if (valid(saved?.order) && valid(saved?.wide)) return saved;
      const old = JSON.parse(localStorage.getItem("home.layout.v1") ?? "null");
      if (Array.isArray(old) && old.length)
        return {
          order: [...new Set(old.filter((id): id is Tile => tiles.includes(id)))],
          wide: [],
        };
    } catch {
      /* Invalid preferences must not block Home. */
    }
    return defaults();
  }
  let layout = $state(load());
  let editing = $state(false);
  function save(next: Layout) {
    layout = next;
    try {
      localStorage.setItem(key, JSON.stringify(next));
    } catch {
      /* Session only. */
    }
  }
  function toggle(ids: Tile[], tile: Tile) {
    return ids.includes(tile) ? ids.filter((id) => id !== tile) : [...ids, tile];
  }
  function move(from: number, to: number) {
    const order = [...layout.order];
    if (from === to || to < 0 || to >= order.length) return;
    order.splice(to, 0, ...order.splice(from, 1));
    save({ ...layout, order });
  }
  function wide(tile: Tile) {
    return tile === "week" ? !layout.compactWeek : layout.wide.includes(tile);
  }
  function resize(tile: Tile) {
    save(
      tile === "week"
        ? { ...layout, compactWeek: !layout.compactWeek }
        : { ...layout, wide: toggle(layout.wide, tile) },
    );
  }
  let start: { tile: Tile; x: number; y: number } | null = null;
  let preview = $state<Tile | null>(null);
  let dragged = false;
  function sizeAt(event: PointerEvent) {
    if (!start) return;
    const dx = event.clientX - start.x;
    const dy = event.clientY - start.y;
    const delta = Math.abs(dx) >= Math.abs(dy) ? dx : dy;
    if (Math.abs(delta) > 6) dragged = true;
    preview = (wide(start.tile) ? delta < -20 : delta > 20) ? start.tile : null;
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
  {#if editing && layout.order.length < tiles.length}
    <div class="flex flex-wrap gap-2">
      {#each tiles as tile (tile)}
        {#if !layout.order.includes(tile)}
          <button
            type="button"
            class={[action, "border border-dashed border-border px-2 text-accent"]}
            aria-label={`${i18n.t("home.add")}: ${label(tile)}`}
            onclick={() => save({ ...layout, order: toggle(layout.order, tile) })}
          >
            <Plus size={16} />{label(tile)}
          </button>
        {/if}
      {/each}
    </div>
  {/if}
  <div class="grid grid-cols-2 gap-3">
    {#each layout.order as tile, index (tile)}
      <div
        data-home-tile={tile}
        data-index={index}
        class={[
          "relative min-w-0 rounded-xl",
          wide(tile) !== (preview === tile) && "col-span-2",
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
              aria-label={`${i18n.t("home.move")}: ${label(tile)}`}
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
            <button
              type="button"
              class={[action, "text-danger"]}
              aria-label={`${i18n.t("home.hide")}: ${label(tile)}`}
              onclick={() => save({ ...layout, order: toggle(layout.order, tile) })}
            >
              <Minus size={16} />
            </button>
          </div>
        {/if}
        <HeartStats {stats} {tile} compact={tile === "week" && wide(tile) === (preview === tile)} />
        {#if editing}
          <button
            type="button"
            class="focus-ring absolute right-0 bottom-0 grid h-8 w-10 touch-none cursor-nwse-resize place-items-center rounded-lg text-accent select-none hover:bg-accent/10"
            aria-label={`${i18n.t(wide(tile) ? "home.small" : "home.wide")}: ${label(tile)}`}
            title={i18n.t(wide(tile) ? "home.small" : "home.wide")}
            onpointerdown={(event) => {
              if (!event.isPrimary || event.button !== 0) return;
              event.currentTarget.setPointerCapture(event.pointerId);
              dragged = false;
              start = { tile, x: event.clientX, y: event.clientY };
            }}
            onpointermove={(event) => {
              if (start?.tile === tile) sizeAt(event);
            }}
            onpointerup={(event) => {
              if (start?.tile !== tile) return;
              sizeAt(event);
              if (preview === tile) resize(tile);
              stopResize();
            }}
            onpointercancel={stopResize}
            onlostpointercapture={stopResize}
            onclick={(event) => {
              if (!dragged || event.detail === 0) resize(tile);
            }}
          >
            <MoveDiagonal2 size={18} aria-hidden="true" />
          </button>
        {/if}
      </div>
    {/each}
  </div>
</div>
