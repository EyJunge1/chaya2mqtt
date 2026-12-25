<script lang="ts">
  import { i18n } from "../i18n/i18n.svelte.ts";
  import type { ToastItem } from "./toastStack.ts";
  import ToastCard from "./ToastCard.svelte";

  const STACK_PEEK = 12;
  const STACK_SCALE = 0.05;
  const FRONT_HEIGHT_REM = 3.75;

  let {
    toasts,
    onDismiss,
  }: {
    toasts: ToastItem[];
    onDismiss: (id: string) => void;
  } = $props();

  let expanded = $state(false);
  // Newest first: collapsed front + expanded top must both show the latest toast.
  const newestFirst = $derived([...toasts].reverse());
  const visibleBehind = $derived(Math.min(Math.max(newestFirst.length - 1, 0), 2));
</script>

{#if toasts.length > 0}
  <div
    role="region"
    aria-label={i18n.t("toast.region")}
    class="pointer-events-none fixed right-4 bottom-[max(4.75rem,calc(env(safe-area-inset-bottom)+3.75rem))] left-4 z-50 sm:bottom-[max(1rem,env(safe-area-inset-bottom))] sm:left-auto sm:w-88"
    onmouseenter={() => (expanded = true)}
    onmouseleave={() => (expanded = false)}
    aria-relevant="additions"
  >
    <div
      class={`pointer-events-auto relative w-full transition-[height] duration-300 ease-out ${
        expanded ? "flex flex-col gap-2" : ""
      }`}
      style={expanded
        ? undefined
        : `height: calc(${FRONT_HEIGHT_REM}rem + ${visibleBehind * STACK_PEEK}px)`}
    >
      {#each newestFirst as item, index (item.id)}
        {#if expanded}
          <div class="w-full transition-[transform,opacity] duration-300 ease-out">
            <ToastCard {item} {onDismiss} />
          </div>
        {:else}
          <div
            aria-hidden={index > 0}
            class={`absolute right-0 bottom-0 left-0 origin-bottom transition-[transform,opacity] duration-300 ease-out ${
              index === 0 ? "animate-[toast-in_180ms_ease-out]" : ""
            } ${index > 2 ? "pointer-events-none opacity-0" : ""}`}
            style="z-index: {newestFirst.length - index}; transform: translateY(-{Math.min(
              index,
              2,
            ) * STACK_PEEK}px) scale({1 - Math.min(index, 2) * STACK_SCALE})"
          >
            <ToastCard {item} {onDismiss} dimmed={index > 0} />
          </div>
        {/if}
      {/each}
    </div>
  </div>
{/if}
