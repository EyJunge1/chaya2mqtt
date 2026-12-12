<script lang="ts">
  import { cn } from "../ui/cn.ts";

  let {
    checked,
    onChange,
    disabled = false,
    label,
  }: {
    checked: boolean;
    onChange: (checked: boolean) => void;
    disabled?: boolean;
    label: string;
  } = $props();
</script>

<button
  type="button"
  role="switch"
  aria-checked={checked}
  aria-label={label}
  {disabled}
  onclick={() => onChange(!checked)}
  class="inline-flex h-11 w-11 shrink-0 items-center justify-center rounded-lg enabled:hover:opacity-90 disabled:opacity-50 focus-ring md:h-8"
>
  <span
    aria-hidden="true"
    class={cn(
      "relative h-5 w-9 rounded-full border transition-colors motion-reduce:transition-none",
      checked ? "border-accent bg-accent" : "border-border bg-surface-hover",
    )}
  >
    <span
      class={cn(
        "absolute top-0.5 left-0.5 size-3.5 rounded-full shadow-sm transition-transform motion-reduce:transition-none",
        checked ? "translate-x-4 bg-accent-ink" : "bg-surface",
      )}
    ></span>
  </span>
</button>
