<script lang="ts">
  let {
    open,
    onRetry,
    onClose,
  }: {
    open: boolean;
    onRetry?: () => void;
    onClose: () => void;
  } = $props();

  let dialogEl: HTMLDialogElement | undefined = $state();
  const isLinux = $derived(/linux/i.test(navigator.userAgent));

  $effect(() => {
    const el = dialogEl;
    if (!el) return;
    if (open && !el.open) {
      if (typeof el.showModal === "function") el.showModal();
      else el.setAttribute("open", "");
    }
    if (!open && el.open) {
      if (typeof el.close === "function") el.close();
      else el.removeAttribute("open");
    }
  });
</script>

<dialog
  bind:this={dialogEl}
  aria-labelledby="no-port-title"
  aria-describedby="no-port-desc"
  oncancel={(e) => {
    e.preventDefault();
    onClose();
  }}
  class="m-auto max-h-[calc(100dvh-2rem)] w-[min(92vw,24rem)] overflow-hidden rounded-[0.875rem] border border-outline bg-surface p-0 text-text shadow-dialog backdrop:bg-black/55 open:flex open:flex-col"
>
  <div class="shrink-0 space-y-2 px-4 pt-4 pb-3">
    <h2 id="no-port-title" class="text-base font-semibold text-text-bright">No port selected</h2>
    <p id="no-port-desc" class="text-sm text-muted">
      If you cancelled the port picker or your device was missing, try these steps:
    </p>
  </div>

  <div
    class="max-h-[min(55vh,24rem)] overflow-y-auto border-t border-outline px-4 py-3 text-sm leading-6 text-text"
  >
    <ol class="list-decimal space-y-3 pl-5">
      <li>Make sure the device is connected to this computer (the one running this browser).</li>
      <li>Most devices have a tiny power LED — if yours has one, confirm it is on.</li>
      <li>Use a USB data cable, not a charge-only cable.</li>
      {#if isLinux}
        <li>
          On Linux, your user must be in the dialout group to access the serial device:
          <code
            class="mt-2 block rounded-lg border border-border bg-bg px-3 py-2 font-mono text-xs text-text-bright"
          >
            sudo usermod -a -G dialout $USER
          </code>
          <span class="mt-2 block text-xs text-muted">
            Log out and back in (or reboot) after changing groups.
          </span>
        </li>
      {/if}
      <li>
        Install drivers for the USB-UART chip on your board:
        <ul class="mt-2 list-disc space-y-2 pl-5 text-muted">
          <li>
            CP2102:
            <a
              class="focus-ring rounded text-accent underline"
              href="https://www.silabs.com/developers/usb-to-uart-bridge-vcp-drivers"
              target="_blank"
              rel="noopener noreferrer"
            >
              Windows & Mac
            </a>
          </li>
          <li>
            CH342 / CH343 / CH9102:
            <a
              class="focus-ring rounded text-accent underline"
              href="https://www.wch.cn/downloads/CH343SER_ZIP.html"
              target="_blank"
              rel="noopener noreferrer"
            >
              Windows
            </a>,
            <a
              class="focus-ring rounded text-accent underline"
              href="https://www.wch.cn/downloads/CH34XSER_MAC_ZIP.html"
              target="_blank"
              rel="noopener noreferrer"
            >
              Mac
            </a>
          </li>
          <li>
            CH340 / CH341:
            <a
              class="focus-ring rounded text-accent underline"
              href="https://www.wch.cn/downloads/CH341SER_ZIP.html"
              target="_blank"
              rel="noopener noreferrer"
            >
              Windows
            </a>,
            <a
              class="focus-ring rounded text-accent underline"
              href="https://www.wch.cn/downloads/CH341SER_MAC_ZIP.html"
              target="_blank"
              rel="noopener noreferrer"
            >
              Mac
            </a>
          </li>
        </ul>
      </li>
    </ol>
  </div>

  <div class="flex shrink-0 flex-col gap-2 border-t border-outline px-4 py-3 sm:flex-row-reverse">
    {#if onRetry}
      <button type="button" onclick={onRetry} class="primary-button sm:w-auto sm:min-w-32 sm:px-5">
        Try again
      </button>
    {/if}
    <button type="button" onclick={onClose} class="secondary-button sm:w-auto sm:min-w-32 sm:px-5">
      Close
    </button>
  </div>
</dialog>
