<script lang="ts">
  import { ArrowLeft, Heart, PanelLeftClose, PanelLeftOpen, X } from "@lucide/svelte";
  import type { Snippet } from "svelte";
  import type { DeviceMode } from "../api/types.ts";
  import { i18n } from "../i18n/i18n.svelte.ts";
  import type { TranslationKey } from "../i18n/translations.ts";
  import type { IconComponent } from "../nav/settingsNav.ts";
  import { settingsNavItems } from "../nav/settingsNav.ts";
  import { router } from "../nav/router.svelte.ts";
  import type { LiveState } from "../state/device.svelte.ts";
  import { cn } from "../ui/cn.ts";
  import { ACTIVE_ACCENT, ICON_WELL } from "../ui/styles.ts";
  import Alert from "./Alert.svelte";
  import IconButton from "./IconButton.svelte";
  import Link from "./Link.svelte";
  import ShellUtilityButtons from "./ShellUtilityButtons.svelte";

  const SIDEBAR_COLLAPSED_KEY = "chaya2mqtt-sidebar-collapsed";
  const CONTENT_SHELL = "mx-auto w-full max-w-[calc(760px+3rem)] px-4 md:px-6";

  type NavItem = {
    to: string;
    labelKey: TranslationKey;
    icon: IconComponent;
  };

  const homeItem: NavItem = { to: "/", labelKey: "nav.dashboard", icon: Heart };
  const settingsChildren: NavItem[] = settingsNavItems.map(({ to, labelKey, icon }) => ({
    to,
    labelKey,
    icon,
  }));

  const titleKeys: Record<string, TranslationKey> = {
    "/": "nav.dashboard",
    "/wifi": "nav.wifi",
    "/wifi-testing": "nav.wifi-testing",
    "/mqtt": "nav.mqtt",
    "/settings/device": "nav.device",
    "/update": "nav.update",
  };

  function followSidebarLinks(list: HTMLElement) {
    const highlight = list.firstElementChild as HTMLElement;
    const controller = new AbortController();
    const { signal } = controller;
    let pointerLink: HTMLAnchorElement | null = null;
    let focusLink: HTMLAnchorElement | null = null;

    function linkFrom(target: EventTarget | null) {
      const link = target instanceof Element ? target.closest<HTMLAnchorElement>("a[href]") : null;
      return link && list.contains(link) ? link : null;
    }

    function paint() {
      const link = pointerLink ?? focusLink;
      if (!link || link.getAttribute("aria-current") === "page") {
        highlight.dataset.visible = "false";
        return;
      }
      const origin = list.getBoundingClientRect();
      const rect = link.getBoundingClientRect();
      highlight.style.translate = `${rect.left - origin.left}px ${rect.top - origin.top}px`;
      highlight.style.height = `${rect.height}px`;
      highlight.dataset.visible = "true";
    }

    list.addEventListener(
      "pointerover",
      (event) => {
        if (event.pointerType !== "mouse") return;
        pointerLink = linkFrom(event.target);
        paint();
      },
      { signal },
    );
    list.addEventListener(
      "pointerleave",
      () => {
        pointerLink = null;
        paint();
      },
      { signal },
    );
    list.addEventListener(
      "focusin",
      (event) => {
        const link = linkFrom(event.target);
        focusLink = link?.matches(":focus-visible") ? link : null;
        paint();
      },
      { signal },
    );
    list.addEventListener(
      "focusout",
      () => {
        focusLink = null;
        paint();
      },
      { signal },
    );
    list.addEventListener(
      "click",
      () => {
        highlight.dataset.visible = "false";
      },
      { signal },
    );
    const observer = typeof ResizeObserver === "function" ? new ResizeObserver(paint) : null;
    observer?.observe(list);
    return () => {
      controller.abort();
      observer?.disconnect();
    };
  }

  function readCollapsed(): boolean {
    try {
      return localStorage.getItem(SIDEBAR_COLLAPSED_KEY) === "1";
    } catch {
      return false;
    }
  }

  function navClass(active: boolean): string {
    return cn(
      "relative z-10 flex items-center rounded-[0.5rem] text-sm font-medium transition-colors focus-ring",
      "px-2.5 py-2 md:h-10 md:overflow-hidden md:px-3",
      active ? ACTIVE_ACCENT : "text-text hover:text-text-bright",
    );
  }

  let {
    children,
    mode = "sta",
    live = "live",
    updateAvailable = false,
  }: {
    children: Snippet;
    mode?: DeviceMode;
    live?: LiveState;
    updateAvailable?: boolean;
  } = $props();

  const hideChrome = $derived(router.pathname === "/wifi-testing");
  const hideSidebar = $derived(hideChrome || mode === "ap");
  const title = $derived(
    mode === "ap" && (router.pathname === "/" || router.pathname === "/wifi")
      ? i18n.t("app.title")
      : i18n.t(titleKeys[router.pathname] ?? "nav.dashboard"),
  );

  const tabTitle = $derived(
    !hideSidebar && settingsChildren.some((item) => item.to === router.pathname)
      ? `${i18n.t("app.title")} · ${title}`
      : i18n.t("app.title"),
  );

  let collapsed = $state(readCollapsed());
  let headerScrolled = $state(false);

  let mobileSidebar: HTMLDialogElement | undefined = $state();
  let mobileOpen = $state(false);

  function closeMobileSidebar() {
    if (mobileSidebar?.open) mobileSidebar.close();
    mobileOpen = false;
  }

  function openMobileSidebar(event: MouseEvent & { currentTarget: HTMLButtonElement }) {
    // WebKit does not focus a clicked button. Give the native dialog a return target.
    event.currentTarget.focus({ preventScroll: true });
    mobileSidebar?.showModal();
    mobileOpen = mobileSidebar?.open ?? false;
  }

  $effect(() => {
    const desktop = window.matchMedia?.("(min-width: 48rem)");
    const onResize = () => {
      if (desktop?.matches) closeMobileSidebar();
    };
    desktop?.addEventListener("change", onResize);
    return () => desktop?.removeEventListener("change", onResize);
  });

  $effect(() => {
    try {
      localStorage.setItem(SIDEBAR_COLLAPSED_KEY, collapsed ? "1" : "0");
    } catch {
      /* ignore */
    }
  });

  $effect(() => {
    void router.pathname;

    closeMobileSidebar();
  });
</script>

<svelte:head>
  <title>{tabTitle}</title>
</svelte:head>

<div class={cn("flex h-dvh overflow-hidden bg-bg", !hideSidebar && "md:bg-shell")}>
  {#if !hideSidebar}
    <aside
      id="desktop-sidebar"
      class={cn(
        "hidden h-full shrink-0 flex-col overflow-hidden transition-[width] duration-250 ease-[cubic-bezier(0.4,0,0.2,1)] motion-reduce:transition-none md:flex",
        collapsed ? "w-16" : "w-[268px]",
      )}
    >
      <Link
        href="/"
        class="my-2 flex h-13 shrink-0 items-center overflow-hidden ps-4 transition-opacity hover:opacity-90 focus-ring"
        aria-label={i18n.t("nav.dashboard")}
        title={i18n.t("app.title")}
      >
        <span class={cn(ICON_WELL, "size-8 shrink-0 rounded-lg")}>
          <Heart size={18} fill="currentColor" />
        </span>
        <span
          class={[
            "sidebar-label ms-4 shrink-0 whitespace-nowrap text-[0.9375rem] font-semibold text-text-bright",
            { "label-hidden": collapsed },
          ]}
          aria-hidden={collapsed}
        >
          {i18n.t("app.title")}
        </span>
      </Link>
      {@render navigation(collapsed)}
    </aside>
  {/if}

  {#if !hideSidebar}
    <dialog
      id="mobile-sidebar"
      bind:this={mobileSidebar}
      aria-label={i18n.t("nav.main")}
      onclose={() => (mobileOpen = false)}
      onpointerdown={(event) => {
        if (event.target === event.currentTarget) closeMobileSidebar();
      }}
      class="mobile-sidebar fixed inset-y-0 left-0 m-0 h-dvh max-h-none w-[min(18rem,88vw)] max-w-none border-r border-border bg-shell p-0 text-text backdrop:bg-black/50 open:flex open:flex-col md:hidden"
    >
      <div
        class="flex items-center justify-between gap-2 px-4 pt-[max(0.75rem,env(safe-area-inset-top))] pb-2"
      >
        <span class="font-semibold text-text-bright">{i18n.t("app.title")}</span>
        <IconButton onclick={closeMobileSidebar} aria-label={i18n.t("nav.collapse")}>
          <X size={20} aria-hidden="true" />
        </IconButton>
      </div>
      {@render navigation(false, closeMobileSidebar)}
    </dialog>
  {/if}

  <div
    data-testid="workspace"
    class={cn(
      "flex min-h-0 min-w-0 flex-1 flex-col overflow-hidden",
      !hideSidebar &&
        "workspace-frame md:my-2 md:me-2 md:rounded-[0.875rem] md:border md:bg-workspace md:shadow-sm",
    )}
  >
    <div
      data-testid="content-scroll"
      class="min-h-0 flex-1 overflow-y-auto overscroll-y-contain md:scrollbar-thin md:scrollbar-gutter-stable"
      onscroll={(event) => (headerScrolled = event.currentTarget.scrollTop > 4)}
    >
      <header
        data-testid="app-header"
        class={cn(
          "sticky top-0 z-30 shrink-0 border-b border-outline bg-bg pt-[max(0.5rem,env(safe-area-inset-top))] pb-2 motion-safe:transition-[background-color,backdrop-filter] motion-safe:duration-200 md:py-0",
          !hideSidebar && "md:bg-workspace",
          headerScrolled && "supports-backdrop-filter:bg-bg/75 backdrop-blur-md",
          headerScrolled && !hideSidebar && "md:supports-backdrop-filter:bg-workspace/75",
        )}
      >
        <div
          data-testid="header-bar"
          class={cn(
            "flex w-full items-center gap-2 md:min-h-13",
            hideSidebar && "max-[420px]:flex-wrap",
            hideSidebar ? CONTENT_SHELL : "px-3 md:ps-6 md:pe-4",
          )}
        >
          {#if !hideSidebar}
            <IconButton
              class="md:hidden"
              onclick={openMobileSidebar}
              aria-label={i18n.t("nav.expand")}
              aria-controls="mobile-sidebar"
              aria-expanded={mobileOpen}
            >
              <PanelLeftOpen size={18} aria-hidden="true" />
            </IconButton>
            <div class="hidden md:contents">
              <IconButton
                type="button"
                data-testid="sidebar-collapse-toggle"
                onclick={() => (collapsed = !collapsed)}
                aria-label={collapsed ? i18n.t("nav.expand") : i18n.t("nav.collapse")}
                title={collapsed ? i18n.t("nav.expand") : i18n.t("nav.collapse")}
                aria-expanded={!collapsed}
                aria-controls="desktop-sidebar"
              >
                {#if collapsed}
                  <PanelLeftOpen size={18} aria-hidden="true" />
                {:else}
                  <PanelLeftClose size={18} aria-hidden="true" />
                {/if}
              </IconButton>
            </div>
          {/if}
          {#if hideSidebar}
            <span
              data-testid="setup-brand-heart"
              class={cn(ICON_WELL, "size-10 shrink-0 rounded-xl")}
              aria-hidden="true"
            >
              <Heart size={16} fill="currentColor" />
            </span>
          {:else}
            <Link
              href="/"
              data-testid="mobile-brand-home"
              class={cn(ICON_WELL, "size-10 shrink-0 rounded-xl md:hidden")}
              aria-label={i18n.t("nav.dashboard")}
              title={i18n.t("app.title")}
            >
              <Heart size={16} fill="currentColor" aria-hidden="true" />
            </Link>
          {/if}
          {#if router.pathname === "/wifi-testing"}
            <Link
              href="/"
              data-testid="wifi-test-back"
              class="inline-flex size-9 shrink-0 items-center justify-center outline-control"
              aria-label={i18n.t("nav.back")}
              title={i18n.t("nav.back")}
            >
              <ArrowLeft size={18} aria-hidden="true" />
            </Link>
          {/if}
          <h1
            class={cn(
              "min-w-0 flex-1 truncate text-base font-semibold text-text-bright",
              hideSidebar && "max-[420px]:order-last max-[420px]:basis-full",
            )}
          >
            {title}
          </h1>
          <div class="ms-auto shrink-0">
            <ShellUtilityButtons apMode={mode === "ap"} />
          </div>
        </div>
        {#if live === "reconnecting"}
          <div class={cn("mt-2", hideSidebar ? CONTENT_SHELL : "mx-3 lg:mx-4")}>
            <Alert variant="warning" class="rounded-lg px-3 py-2">
              <span class="font-medium text-warning">{i18n.t("status.live-reconnecting")}</span>
            </Alert>
          </div>
        {/if}
      </header>

      <main
        class={cn(
          CONTENT_SHELL,
          "pt-4 md:pt-6",
          import.meta.env.MODE === "sim"
            ? "pb-[calc(4.5rem+env(safe-area-inset-bottom))]"
            : "pb-[max(1.5rem,env(safe-area-inset-bottom))] md:pb-8",
        )}
      >
        {@render children()}
      </main>
    </div>
  </div>
</div>

{#snippet navigation(iconOnly: boolean, onSelect?: () => void)}
  <nav
    class="sidebar-scroll min-h-0 flex-1 overflow-y-auto overscroll-contain px-3 pt-4 pb-[max(2rem,env(safe-area-inset-bottom))]"
    aria-label={i18n.t("nav.main")}
  >
    <div class="relative flex flex-col gap-0.5" {@attach followSidebarLinks}>
      <span class="sidebar-highlight" data-visible="false" aria-hidden="true"></span>
      {@render NavItemLink(homeItem, updateAvailable, iconOnly, onSelect)}
      <div role="group" aria-label={i18n.t("nav.settings")}>
        <div
          class={cn(
            "grid transition-[grid-template-rows] duration-250 ease-[cubic-bezier(0.4,0,0.2,1)] motion-reduce:transition-none",
            iconOnly ? "grid-rows-[0fr]" : "grid-rows-[1fr]",
          )}
          inert={iconOnly}
        >
          <div class="overflow-hidden">
            <h2
              class={cn(
                "sidebar-label whitespace-nowrap px-2.5 pt-5 pb-1.5 text-xs font-semibold text-muted md:px-3 md:pt-[1.375rem]",
                iconOnly && "label-hidden",
              )}
            >
              {i18n.t("nav.settings")}
            </h2>
          </div>
        </div>
        <div class="space-y-0.5">
          {#each settingsChildren as item (item.to)}
            {@render NavItemLink(item, updateAvailable, iconOnly, onSelect)}
          {/each}
        </div>
      </div>
    </div>
  </nav>
{/snippet}

{#snippet NavItemLink(
  item: NavItem,
  itemUpdateAvailable: boolean,
  iconOnly: boolean,
  onSelect?: () => void,
)}
  {@render link(i18n.t(item.labelKey), itemUpdateAvailable && item.to === "/update")}
  {#snippet link(label: string, showDot: boolean)}
    <Link
      href={item.to}
      end
      title={label}
      aria-label={showDot ? `${label} (${i18n.t("dashboard.update-available-title")})` : label}
      class={navClass(router.pathname === item.to)}
      onclick={onSelect}
    >
      <span class="relative inline-flex shrink-0">
        <item.icon size={16} aria-hidden="true" />
        {#if showDot && iconOnly}
          <span
            class="absolute -top-0.5 -right-0.5 size-2 rounded-full bg-warning"
            aria-hidden="true"
          ></span>
        {/if}
      </span>
      <span
        class={[
          "sidebar-label ms-3 flex shrink-0 items-center gap-2 whitespace-nowrap",
          { "label-hidden": iconOnly },
        ]}
        aria-hidden={iconOnly}
      >
        <span class="truncate">{label}</span>
        {#if showDot}
          <span class="size-2 shrink-0 rounded-full bg-warning" aria-hidden="true"></span>
        {/if}
      </span>
    </Link>
  {/snippet}
{/snippet}

<style>
  .workspace-frame {
    border-color: var(--ui-border-subtle);
  }

  .sidebar-label.label-hidden {
    opacity: 0;
    pointer-events: none;
  }

  .sidebar-scroll {
    scrollbar-width: thin;
    scrollbar-color: transparent transparent;
  }

  .sidebar-scroll:hover,
  .sidebar-scroll:focus-within {
    scrollbar-color: var(--ui-border) transparent;
  }

  @media (hover: none), (forced-colors: active) {
    .sidebar-scroll {
      scrollbar-color: auto;
    }
  }

  .sidebar-highlight {
    position: absolute;
    inset: 0 0 auto;
    border-radius: 0.5rem;
    background: var(--ui-surface-hover);
    pointer-events: none;
    opacity: 0;
  }

  .sidebar-highlight:global([data-visible="true"]) {
    opacity: 1;
  }

  @media (prefers-reduced-motion: no-preference) {
    .sidebar-label {
      transition: opacity 130ms ease-out 90ms;
    }

    .sidebar-label.label-hidden {
      transition: opacity 90ms ease-in;
    }

    .sidebar-highlight {
      transition: opacity 150ms ease;
    }

    .sidebar-highlight:global([data-visible="true"]) {
      transition:
        opacity 150ms ease,
        translate 200ms cubic-bezier(0.22, 1, 0.36, 1),
        height 200ms ease;
    }

    .mobile-sidebar::backdrop {
      opacity: 0;
      transition:
        opacity 180ms ease,
        overlay 220ms allow-discrete,
        display 220ms allow-discrete;
    }

    .mobile-sidebar[open]::backdrop {
      opacity: 1;
    }

    .mobile-sidebar {
      translate: -100% 0;
      transition:
        translate 220ms ease-out,
        display 220ms allow-discrete,
        overlay 220ms allow-discrete;
    }

    .mobile-sidebar[open] {
      translate: 0 0;
    }

    @starting-style {
      .mobile-sidebar[open]::backdrop {
        opacity: 0;
      }

      .mobile-sidebar[open] {
        translate: -100% 0;
      }
    }
  }
</style>
