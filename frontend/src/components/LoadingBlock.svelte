<script lang="ts">
  import { cubicOut } from "svelte/easing";

  let { label }: { label: string } = $props();

  function finishLine(node: HTMLElement) {
    if (
      typeof node.animate !== "function" ||
      window.matchMedia?.("(prefers-reduced-motion: reduce)").matches
    ) {
      return { duration: 0 };
    }
    const bar = node.firstElementChild as HTMLElement;
    const width = node.getBoundingClientRect().width;
    const start = width > 0 ? bar.getBoundingClientRect().width / width : 0.18;
    bar.style.animation = "none";
    return {
      duration: 320,
      tick: (remaining: number) => {
        const elapsed = 1 - remaining;
        const fill = cubicOut(Math.min(1, elapsed / 0.6));
        bar.style.transform = `scaleX(${start + (1 - start) * fill})`;
        node.style.opacity = String(Math.min(1, remaining / 0.4));
      },
    };
  }
</script>

<div class="loading-line" data-testid="loading-line" aria-hidden="true" out:finishLine|global>
  <span></span>
</div>

<div role="status" class="sr-only">{label}</div>

<style>
  .loading-line {
    position: fixed;
    z-index: 70;
    inset: 0 0 auto;
    height: 4px;
    overflow: hidden;
    pointer-events: none;
    background: color-mix(in srgb, var(--ui-accent) 20%, transparent);
  }

  .loading-line span {
    display: block;
    width: 100%;
    height: 100%;
    background: var(--ui-accent);
    transform-origin: left;
    animation: advance-line 5s cubic-bezier(0.1, 0.65, 0.2, 1) both;
  }

  @media (min-width: 640px) {
    .loading-line {
      height: 2px;
    }
  }

  @keyframes advance-line {
    from {
      transform: scaleX(0.18);
    }
    to {
      transform: scaleX(0.92);
    }
  }

  @media (prefers-reduced-motion: reduce) {
    .loading-line span {
      animation: none;
      transform: scaleX(0.4);
    }
  }
</style>
