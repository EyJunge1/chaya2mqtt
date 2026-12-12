<script lang="ts">
  let {
    value,
    label,
  }: {
    value: number | null;
    label?: string;
  } = $props();

  const pct = $derived(value == null ? null : Math.min(100, Math.max(0, value)));
</script>

<div
  role="progressbar"
  aria-valuemin={0}
  aria-valuemax={100}
  aria-valuenow={pct ?? undefined}
  aria-label={label}
  class="h-2 overflow-hidden rounded-full bg-border"
>
  {#if pct === null}
    <div class="progress-indeterminate h-full w-1/3 rounded-full bg-accent"></div>
  {:else}
    <div
      class="h-full rounded-full bg-accent motion-safe:transition-[width] motion-safe:duration-200 motion-safe:ease-out"
      style:width={`${pct}%`}
    ></div>
  {/if}
</div>

<style>
  .progress-indeterminate {
    transform: translateX(100%);
  }

  @media (prefers-reduced-motion: no-preference) {
    .progress-indeterminate {
      animation: progress-sweep 1.4s ease-in-out infinite;
    }
  }

  @keyframes progress-sweep {
    from {
      transform: translateX(-100%);
    }
    to {
      transform: translateX(300%);
    }
  }
</style>
