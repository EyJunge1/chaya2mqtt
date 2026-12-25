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
  class={cn("form-control max-w-40 pr-8", className)}
  onchange={(event) => {
    value = event.currentTarget.value;
    onchange?.(event);
  }}
  {...rest}
>
  {@render children()}
</select>
