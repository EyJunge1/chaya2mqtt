<script lang="ts">
  import { Languages, Moon, Sun } from "@lucide/svelte";
  import { flushSync } from "svelte";
  import { cycleLanguage } from "../i18n/store.ts";
  import { i18n } from "../i18n/i18n.svelte.ts";
  import { persistUiPrefsDebounced } from "../prefs/uiPrefs.ts";
  import { settingsUiBusy } from "../prefs/settingsBusy.svelte.ts";
  import { themeView } from "../theme/theme.svelte.ts";
  import { toggleTheme, type ThemePreference } from "../theme/store.ts";
  import { cn } from "../ui/cn.ts";
  import { HOVER_SURFACE } from "../ui/styles.ts";
  import { GITHUB_REPO_URL } from "./github.ts";
  import GithubIcon from "./GithubIcon.svelte";

  let { class: className = "", showLanguage = false }: { class?: string; showLanguage?: boolean } =
    $props();

  const CYCLE: ThemePreference[] = ["system", "light", "dark"];

  const isDark = $derived(themeView.theme === "dark");
  const nextPreference = $derived(CYCLE[(CYCLE.indexOf(themeView.preference) + 1) % CYCLE.length]!);
  const themeLabel = $derived(
    nextPreference === "system"
      ? i18n.t("settings.theme-system")
      : nextPreference === "light"
        ? i18n.t("settings.theme-light")
        : i18n.t("settings.theme-dark"),
  );
  const langLabel = $derived(i18n.language.toUpperCase());

  const btn = cn(
    "focus-ring inline-flex shrink-0 items-center justify-center rounded-lg text-muted transition",
    HOVER_SURFACE,
  );

  function onCycleLanguage() {
    if (settingsUiBusy.value) return;
    cycleLanguage();
    persistUiPrefsDebounced();
  }

  function onToggleTheme(event: MouseEvent) {
    const root = document.documentElement;
    if (settingsUiBusy.value || root.classList.contains("theme-reveal")) return;

    const apply = () => {
      flushSync(toggleTheme);
      persistUiPrefsDebounced();
    };
    const nextIsDark =
      nextPreference === "dark" ||
      (nextPreference === "system" &&
        window.matchMedia?.("(prefers-color-scheme: dark)").matches === true);
    if (
      !document.startViewTransition ||
      window.matchMedia?.("(prefers-reduced-motion: reduce)").matches ||
      nextIsDark === isDark
    ) {
      apply();
      return;
    }

    const button = (event.currentTarget as HTMLButtonElement).getBoundingClientRect();
    const x = button.left + button.width / 2;
    const y = button.top + button.height / 2;
    const radius = Math.hypot(Math.max(x, innerWidth - x), Math.max(y, innerHeight - y));
    root.style.setProperty("--theme-reveal-origin", `${x}px ${y}px`);
    root.style.setProperty("--theme-reveal-radius", `${radius}px`);
    root.classList.add("theme-reveal");
    const cleanup = () => {
      root.classList.remove("theme-reveal");
      root.style.removeProperty("--theme-reveal-origin");
      root.style.removeProperty("--theme-reveal-radius");
    };
    try {
      void document.startViewTransition(apply).finished.then(cleanup, cleanup);
    } catch {
      cleanup();
      apply();
    }
  }
</script>

<div class={cn("flex items-center gap-1", className)}>
  {#if showLanguage}
    <button
      type="button"
      onclick={onCycleLanguage}
      disabled={settingsUiBusy.value}
      class={cn(btn, "h-10 w-17 gap-1.5")}
      aria-label={i18n.t("nav.language")}
      title={`${i18n.t("nav.language")}: ${langLabel}`}
    >
      <Languages size={17} class="shrink-0" aria-hidden="true" />
      <span class="w-5 text-center text-xs font-bold tabular-nums">{langLabel}</span>
    </button>
  {/if}
  <button
    type="button"
    onclick={onToggleTheme}
    disabled={settingsUiBusy.value}
    class={cn(btn, "size-10 md:size-9")}
    aria-label={themeLabel}
    title={themeLabel}
  >
    {#if isDark}
      <Moon size={16} aria-hidden="true" />
    {:else}
      <Sun size={16} aria-hidden="true" />
    {/if}
  </button>
  <a
    href={GITHUB_REPO_URL}
    target="_blank"
    rel="noopener noreferrer"
    class={cn(btn, "size-10 md:size-9")}
    title={i18n.t("nav.github")}
    aria-label={i18n.t("nav.github")}
  >
    <GithubIcon size={16} />
  </a>
</div>
