<script lang="ts">
  import { cn } from "../ui/cn.ts";
  import Link from "./Link.svelte";

  let {
    href,
    class: className = "",
    children,
  }: {
    href: string;
    class?: string;
    children: import("svelte").Snippet;
  } = $props();
</script>

<Link {href} class={cn("action-button outline-control", className)}>
  {@render children()}
</Link>
