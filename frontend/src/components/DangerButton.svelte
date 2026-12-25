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
    "action-button w-full border border-transparent bg-outage-bg text-outage enabled:hover:brightness-95 focus-ring",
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
