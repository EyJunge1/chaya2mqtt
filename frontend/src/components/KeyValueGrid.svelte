<script lang="ts">
  import type { Snippet } from "svelte";
  import { cn } from "../ui/cn.ts";

  export type KeyValueItem = {
    label: string;
    value: string | Snippet;
    className?: string;
    valueClass?: string;
    span?: 1 | 2;
    testId?: string;
  };

  let {
    items,
    inline = false,
    class: className = "",
  }: { items: KeyValueItem[]; inline?: boolean; class?: string } = $props();
</script>

<dl class={cn("grid gap-3 text-sm sm:grid-cols-2", className)}>
  {#each items as item (item.label)}
    <div
      class={cn(item.span === 2 ? "sm:col-span-2" : undefined, item.className)}
      data-testid={item.testId}
    >
      <dt class={inline ? "inline font-semibold text-text-bright" : "text-muted"}>
        {item.label}{inline ? ":" : ""}
      </dt>
      <dd
        class={cn(
          "wrap-anywhere",
          inline ? "ml-1 inline text-muted" : "font-semibold text-text-bright",
          item.valueClass,
        )}
      >
        {#if typeof item.value === "function"}
          {@render item.value()}
        {:else}
          {item.value}
        {/if}
      </dd>
    </div>
  {/each}
</dl>
