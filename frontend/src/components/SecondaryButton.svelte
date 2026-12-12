<script lang="ts">
  import type { HTMLButtonAttributes } from "svelte/elements";
  import { cn } from "../ui/cn.ts";
  import Spinner from "./Spinner.svelte";

  let {
    children,
    loading = false,
    disabled = false,
    class: className = "",
    ...rest
  }: {
    children: import("svelte").Snippet;
    loading?: boolean;
    class?: string;
  } & HTMLButtonAttributes = $props();
</script>

<button
  disabled={disabled || loading}
  aria-busy={loading || undefined}
  class={cn(
    "w-full min-h-11 rounded-lg border border-outline bg-surface px-3 py-2 text-sm font-medium md:min-h-9 text-text-bright transition enabled:hover:bg-surface-hover disabled:opacity-50 focus-ring",
    className,
  )}
  {...rest}
>
  <span class="inline-flex items-center justify-center gap-2">
    {#if loading}
      <Spinner size={16} class="text-current" />
    {/if}
    {@render children()}
  </span>
</button>
