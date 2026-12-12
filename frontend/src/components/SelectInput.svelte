<script lang="ts">
  import type { HTMLSelectAttributes } from "svelte/elements";
  import { cn } from "../ui/cn.ts";

  let {
    value = $bindable(""),
    class: className = "",
    children,
    onchange,
    ...rest
  }: HTMLSelectAttributes & { children: import("svelte").Snippet } = $props();
</script>

<select
  {value}
  class={cn(
    "w-full min-h-11 rounded-lg border border-border bg-bg px-2.5 py-1.5 text-base text-text md:min-h-9 md:text-sm outline-none transition focus:border-accent",
    className,
  )}
  onchange={(event) => {
    value = event.currentTarget.value;
    onchange?.(event);
  }}
  {...rest}
>
  {@render children()}
</select>
