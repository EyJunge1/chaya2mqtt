<script lang="ts" module>
  export type SegmentOption<V extends string> = {
    value: V;
    label: string;
    testId?: string;
  };
</script>

<script lang="ts" generics="T extends string">
  import { tick } from "svelte";
  import { cn } from "../ui/cn.ts";

  let {
    value,
    onChange,
    options,
    label,
    class: className = "",
    compact = false,
  }: {
    value: T;
    onChange: (value: T) => void;
    options: SegmentOption<T>[];
    label: string;
    class?: string;
    /** Narrow control for placing beside another input. */
    compact?: boolean;
  } = $props();

  let groupEl: HTMLDivElement | undefined;

  function radioAt(index: number): HTMLButtonElement | undefined {
    return groupEl?.querySelectorAll<HTMLButtonElement>(':scope > [role="radio"]')[index];
  }

  /** APG radiogroup: after the Svelte flush, move DOM focus onto the checked radio. */
  async function selectIndex(index: number) {
    const option = options[index];
    if (!option) return;
    onChange(option.value);
    await tick();
    radioAt(index)?.focus({ focusVisible: true });
  }

  function move(delta: number) {
    if (options.length === 0) return;
    const idx = Math.max(
      0,
      options.findIndex((o) => o.value === value),
    );
    void selectIndex((idx + delta + options.length) % options.length);
  }

  function onKeydown(e: KeyboardEvent) {
    switch (e.key) {
      case "ArrowRight":
      case "ArrowDown":
        e.preventDefault();
        move(1);
        break;
      case "ArrowLeft":
      case "ArrowUp":
        e.preventDefault();
        move(-1);
        break;
      case "Home":
        e.preventDefault();
        void selectIndex(0);
        break;
      case "End":
        e.preventDefault();
        void selectIndex(options.length - 1);
        break;
      default:
        break;
    }
  }
</script>

<!-- Focus stays on the checked radio (APG roving tabindex), not the group. -->
<!-- svelte-ignore a11y_interactive_supports_focus -->
<div
  bind:this={groupEl}
  role="radiogroup"
  aria-label={label}
  class={cn(
    "grid grid-cols-2 min-h-9 items-stretch rounded-lg border border-border bg-tab-track p-0.5",
    compact && "shrink-0",
    className,
  )}
  onkeydown={onKeydown}
>
  {#each options as option (option.value)}
    <button
      type="button"
      role="radio"
      aria-checked={value === option.value}
      tabindex={value === option.value ? 0 : -1}
      data-testid={option.testId}
      onclick={() => onChange(option.value)}
      class={cn(
        "rounded-md py-2 leading-none font-normal transition-colors focus-ring",
        compact ? "px-1.5 text-xs" : "px-3 text-sm",
        value === option.value
          ? "bg-tab-active text-text-bright"
          : "text-muted hover:text-text-bright",
      )}
    >
      {option.label}
    </button>
  {/each}
</div>
