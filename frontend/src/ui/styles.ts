/** Shared Tailwind class fragments used across components. */

/** Selected / active accent surface (sidebar, InfoTip hover). */
export const ACTIVE_ACCENT = "bg-accent/15 text-accent";

/** Default hover for buttons, nav items, icon buttons. */
export const HOVER_SURFACE = "hover:bg-surface-hover hover:text-text-bright";

/** Hover for bordered interactive rows/cards. */
export const HOVER_ROW = "hover:border-border hover:bg-surface-hover";

export const ICON_WELL = `inline-flex items-center justify-center rounded-lg ${ACTIVE_ACCENT}`;

export const SURFACE_CARD = "rounded-[0.625rem] border border-outline bg-surface";

export const SECTION_TITLE = "text-lg font-semibold text-text-bright";

export const BADGE =
  "inline-flex max-w-full select-none items-center gap-1.5 rounded-xl border border-border wrap-anywhere bg-black/[0.04] px-2 py-0.5 text-xs font-normal transition dark:bg-white/12";

export const EMPTY_STATE = "text-sm text-muted";

/** Empty/missing status values render as a simple dash. */
export function dash(value: string | number | null | undefined): string {
  if (value == null) return "-";
  const text = String(value).trim();
  return text || "-";
}
