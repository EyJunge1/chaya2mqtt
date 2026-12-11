# UI-Farben (Chaya2MQTT)

[← Web UI](README.md) · [Docs hub](../README.md)

Kleine **semantische** Palette: Neutrals + Accent + Status (Light/Dark).  
Keine Extra-Hues pro Feature — Komponenten nutzen Tokens, nicht eigene Hex-Werte.

Single source of truth für die Web-UI: CSS-Variablen `--ui-*` in

- [`frontend/src/index.css`](../../frontend/src/index.css) (Admin)
- [`flasher/src/index.css`](../../flasher/src/index.css) (Web-Flasher — gleiche Palette)

Theme-Umschaltung: `data-theme="light"|"dark"` auf `<html>` (siehe `frontend/src/theme/`).

Tailwind nutzt die Aliase `--color-*` aus dem `@theme`-Block (`bg-bg`, `text-accent`, `border-border`, …).

## Tokens

| Token | Light | Dark | Verwendung |
|-------|-------|------|------------|
| `--ui-bg` | `#f5f5f5` | `#0a0a0a` | Seitenhintergrund, `body`, Inputs |
| `--ui-surface` | `#ffffff` | `#141414` | Karten, Sidebar, Dialoge, Badges |
| `--ui-surface-hover` | `#f5f5f5` | `#333333` | Hover auf Nav / Zeilen / Buttons |
| `--ui-border` | `#d4d4d4` | `#333333` | Rahmen, Trenner |
| `--ui-text` | `#262626` | `#f5f5f5` | Fließtext |
| `--ui-text-bright` | `#262626` | `#f5f5f5` | Überschriften, betonte Werte |
| `--ui-accent` | `#e85a9b` | `#ef7ab4` | Primärfarbe, aktive Nav, CTAs |
| `--ui-danger` | `#ef4444` | `#e98a8a` | Fehler, destruktive Aktionen |
| `--ui-warning` | `#c9a400` | `#e4d67f` | Warnungen, Reconnect-Hinweise |
| `--ui-status-ok` | `#00a156` | `#76d39e` | OK / online |
| `--ui-muted` | `#525252` | `#b8b8b8` | Sekundärtext, inaktive Nav |
| `--ui-ring` | `#e85a9b` | `#ef7ab4` | Focus-Ring (`focus-ring`) |

Shadows (kein Light/Dark-Split): `--shadow-elevated`, `--shadow-dialog` im jeweiligen `@theme`-Block.

## Regeln

1. **Keine neuen Hardcoded-Hex** in Komponenten — immer Token / Tailwind-Alias.
2. Farbwerte in den beiden `index.css`-Dateien synchron halten. Die erste Hintergrundfarbe in `frontend/index.html` muss zu `--ui-bg` passen, damit es beim Laden nicht flackert.
3. E-Ink-Display-Farben gehören **nicht** hierher (siehe Preview-Skript / Firmware).

## Typografie und Icons

Die Geräte-UI verwendet lokal eingebettetes Inter (lateinischer Zeichensatz, variable Gewichte 400–700) mit Systemschrift als Fallback. Navigation verwendet Gewicht 500, Überschriften 600. Lucide-Icons mit dem Standardgewicht verwenden zentral `--ui-icon-stroke`; bewusst abweichende Strichstärken bleiben erhalten.

## Bekannte Ausnahmen

- Batterie-Anzeigen auf dem Dashboard nutzen teils `color-mix` mit festen Hex-Werten (`#f59e0b`, `#22c55e`, `#e53935`) — langfristig an Status-Tokens anbinden.
