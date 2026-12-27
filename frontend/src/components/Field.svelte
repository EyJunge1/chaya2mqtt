<script lang="ts">
  import InfoTip from "./InfoTip.svelte";

  let {
    label,
    inline = false,
    hint,
    children,
  }: {
    label: string;
    inline?: boolean;
    hint?: string;
    children: import("svelte").Snippet;
  } = $props();
</script>

<label class={inline ? "grid grid-cols-[auto_1fr] items-center gap-2" : "block"}>
  <span
    class={["flex items-center gap-1.5 text-sm font-medium text-text-bright", !inline && "mb-1"]}
  >
    {label}{inline ? ":" : ""}
    {#if hint}
      <InfoTip text={hint} />
    {/if}
  </span>
  {@render children()}
</label>
