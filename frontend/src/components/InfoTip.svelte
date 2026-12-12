<script lang="ts">
  import { Info } from "@lucide/svelte";
  import { i18n } from "../i18n/i18n.svelte.ts";
  import { cn } from "../ui/cn.ts";
  import { ACTIVE_ACCENT } from "../ui/styles.ts";

  const HOVER_QUERY = "(hover: hover) and (pointer: fine)";

  let {
    text,
    placement = "top",
    class: className = "",
  }: { text: string; placement?: "top" | "bottom"; class?: string } = $props();

  const tipId = $props.id();
  let open = $state(false);
  let rootEl: HTMLSpanElement | undefined = $state();
  let canHover = $state(true);
  let tipEl = $state<HTMLSpanElement>();

  $effect(() => {
    const tip = tipEl;
    if (!tip || !open || !rootEl) return;
    const trigger = rootEl;
    const preferredSide = placement;
    const nativePopover = typeof tip.showPopover === "function";
    if (nativePopover) {
      tip.setAttribute("popover", "manual");
      tip.showPopover();
    }

    function position() {
      const anchor = trigger.getBoundingClientRect();
      const viewport = window.visualViewport;
      const x = viewport?.offsetLeft ?? 0;
      const y = viewport?.offsetTop ?? 0;
      const right = x + (viewport?.width ?? window.innerWidth);
      const bottom = y + (viewport?.height ?? window.innerHeight);
      const gap = 8;
      tip!.style.maxWidth = `${Math.max(1, Math.min(256, right - x - gap * 2))}px`;
      const { width, height } = tip!.getBoundingClientRect();
      const above = anchor.top - gap - height;
      const below = anchor.bottom + gap;
      const top =
        preferredSide === "bottom"
          ? below + height <= bottom - gap || above < y + gap
            ? below
            : above
          : above >= y + gap || below + height > bottom - gap
            ? above
            : below;
      const left = anchor.left + (anchor.width - width) / 2;
      tip!.style.left = `${Math.max(x + gap, Math.min(right - gap - width, left))}px`;
      tip!.style.top = `${Math.max(y + gap, Math.min(bottom - gap - height, top))}px`;
    }

    position();
    const cancel = (event: KeyboardEvent) => {
      if (event.key === "Escape") {
        open = false;
        event.stopPropagation();
      }
    };
    document.addEventListener("keydown", cancel, true);
    window.addEventListener("scroll", position, true);
    window.addEventListener("resize", position);
    window.visualViewport?.addEventListener("resize", position);
    window.visualViewport?.addEventListener("scroll", position);
    return () => {
      if (nativePopover) {
        tip.hidePopover();
        tip.removeAttribute("popover");
      }
      document.removeEventListener("keydown", cancel, true);
      window.removeEventListener("scroll", position, true);
      window.removeEventListener("resize", position);
      window.visualViewport?.removeEventListener("resize", position);
      window.visualViewport?.removeEventListener("scroll", position);
    };
  });

  function readHoverCapability() {
    if (typeof window.matchMedia !== "function") return true;
    return window.matchMedia(HOVER_QUERY).matches;
  }

  $effect(() => {
    canHover = readHoverCapability();
    if (typeof window.matchMedia !== "function") return;
    const mql = window.matchMedia(HOVER_QUERY);
    const onChange = () => {
      canHover = readHoverCapability();
    };
    mql.addEventListener("change", onChange);
    return () => mql.removeEventListener("change", onChange);
  });

  $effect(() => {
    if (canHover) open = false;
  });

  $effect(() => {
    if (canHover || !open) return;
    const onPointerDown = (event: PointerEvent) => {
      if (rootEl && !rootEl.contains(event.target as Node)) {
        open = false;
      }
    };
    document.addEventListener("pointerdown", onPointerDown);
    return () => document.removeEventListener("pointerdown", onPointerDown);
  });
</script>

<span bind:this={rootEl} class={cn("relative inline-flex w-fit shrink-0", className)}>
  <button
    type="button"
    tabindex={0}
    aria-label={i18n.t("common.info")}
    aria-describedby={tipId}
    aria-expanded={canHover ? undefined : open}
    class={cn(
      "inline-flex size-5 items-center justify-center rounded-full text-muted transition focus-ring",
      canHover ? "cursor-not-allowed" : "cursor-pointer",
      open && ACTIVE_ACCENT,
    )}
    onmouseenter={() => {
      if (canHover) open = true;
    }}
    onmouseleave={() => {
      if (canHover) open = false;
    }}
    onfocus={(event) => {
      if (canHover && event.currentTarget.matches(":focus-visible")) {
        open = true;
      }
    }}
    onblur={() => {
      if (canHover) open = false;
    }}
    onclick={(e) => {
      e.preventDefault();
      e.stopPropagation();
      if (!canHover) open = !open;
    }}
  >
    <Info size={14} strokeWidth={2.25} class="pointer-events-none" aria-hidden="true" />
  </button>
  <span
    bind:this={tipEl}
    id={tipId}
    role="tooltip"
    class={cn(
      "pointer-events-none fixed inset-auto z-20 m-0 w-max max-w-[min(16rem,calc(100vw-1rem))] rounded-lg border border-border bg-surface px-2.5 py-1.5 text-left text-xs font-normal text-text-bright shadow-elevated",
      open ? "ui-reveal visible opacity-100" : "sr-only invisible opacity-0",
    )}
  >
    {text}
  </span>
</span>
