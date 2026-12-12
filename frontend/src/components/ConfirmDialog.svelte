<script lang="ts">
  import DangerButton from "./DangerButton.svelte";
  import PrimaryButton from "./PrimaryButton.svelte";
  import SecondaryButton from "./SecondaryButton.svelte";

  let {
    open,
    title,
    description,
    confirmLabel,
    cancelLabel,
    confirming = false,
    confirmVariant = "danger",
    onConfirm,
    onCancel,
  }: {
    open: boolean;
    title: string;
    description: string;
    confirmLabel: string;
    cancelLabel: string;
    confirming?: boolean;
    confirmVariant?: "danger" | "primary";
    onConfirm: () => void;
    onCancel: () => void;
  } = $props();

  const ids = $props.id();
  const titleId = `${ids}-title`;
  const descriptionId = `${ids}-desc`;
  let dialogEl: HTMLDialogElement | undefined = $state();

  $effect(() => {
    const el = dialogEl;
    if (!el) return;
    if (open && !el.open) {
      if (typeof el.showModal === "function") el.showModal();
      else el.setAttribute("open", "");
      el.querySelector<HTMLButtonElement>("[data-dialog-cancel]")?.focus();
    }
    if (!open && el.open) {
      if (typeof el.close === "function") el.close();
      else el.removeAttribute("open");
    }
  });
</script>

<dialog
  bind:this={dialogEl}
  aria-labelledby={titleId}
  aria-describedby={descriptionId}
  oncancel={(e) => {
    e.preventDefault();
    if (!confirming) onCancel();
  }}
  class="confirm-dialog m-auto max-h-[calc(100dvh-2rem)] w-[min(92vw,24rem)] overflow-hidden rounded-[0.875rem] border border-outline bg-surface p-0 text-text shadow-dialog backdrop:bg-black/55 open:flex open:flex-col"
>
  <div class="min-h-0 space-y-2 overflow-y-auto px-4 pt-4 pb-3">
    <h2 id={titleId} class="text-base font-semibold text-text-bright">
      {title}
    </h2>
    <p id={descriptionId} class="text-sm text-muted">
      {description}
    </p>
  </div>
  <div class="flex shrink-0 flex-col gap-2 border-t border-outline px-4 py-3 sm:flex-row-reverse">
    {#if confirmVariant === "primary"}
      <PrimaryButton
        type="button"
        loading={confirming}
        onclick={onConfirm}
        class="sm:w-auto sm:min-w-32 sm:px-5"
      >
        {confirmLabel}
      </PrimaryButton>
    {:else}
      <DangerButton
        type="button"
        loading={confirming}
        onclick={onConfirm}
        class="sm:w-auto sm:min-w-32 sm:px-5"
      >
        {confirmLabel}
      </DangerButton>
    {/if}
    <SecondaryButton
      type="button"
      disabled={confirming}
      data-dialog-cancel
      onclick={onCancel}
      class="sm:w-auto sm:min-w-32 sm:px-5"
    >
      {cancelLabel}
    </SecondaryButton>
  </div>
</dialog>

<style>
  @media (prefers-reduced-motion: no-preference) {
    .confirm-dialog {
      opacity: 0;
      scale: 0.97;
      transition:
        opacity 160ms ease,
        scale 180ms ease-out,
        overlay 180ms allow-discrete,
        display 180ms allow-discrete;
    }

    .confirm-dialog[open] {
      opacity: 1;
      scale: 1;
    }

    .confirm-dialog::backdrop {
      opacity: 0;
      transition:
        opacity 160ms ease,
        overlay 180ms allow-discrete,
        display 180ms allow-discrete;
    }

    .confirm-dialog[open]::backdrop {
      opacity: 1;
    }

    @starting-style {
      .confirm-dialog[open] {
        opacity: 0;
        scale: 0.97;
      }

      .confirm-dialog[open]::backdrop {
        opacity: 0;
      }
    }
  }
</style>
