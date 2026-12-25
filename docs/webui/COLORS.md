# UI colors

← [Web UI](./README.md) · [Guide index](../README.md)

Chaya2MQTT uses a small semantic palette: neutrals, a pink accent, and status colors. The tokens are defined in [`frontend/src/index.css`](../../frontend/src/index.css) and [`flasher/src/index.css`](../../flasher/src/index.css).

The theme sets `data-theme="light"` or `data-theme="dark"` on `<html>`. Tailwind exposes the tokens through aliases such as `bg-bg`, `text-accent`, and `border-border`.

## Tokens

| Token | Light | Dark | Use |
| --- | --- | --- | --- |
| `--ui-bg` | `#f5f5f5` | `#0a0a0a` | Page background |
| `--ui-surface` | `#ffffff` | `#141414` | Cards, dialogs, badges |
| `--ui-surface-hover` | `#f5f5f5` | `#333333` | Hover surfaces |
| `--ui-accent-ink` | `#171717` | `#171717` | Text on filled pink buttons |
| `--ui-border-subtle` | `#e5e5e5` | `#1e1e1e` | Subtle workspace and card outlines |
| `--ui-border` | `#d4d4d4` | `#333333` | Borders and dividers |
| `--ui-text` | `#262626` | `#f5f5f5` | Body text |
| `--ui-text-bright` | `#262626` | `#f5f5f5` | Headings and emphasized values |
| `--ui-accent` | `#e85a9b` | `#ef7ab4` | Primary actions and active navigation |
| `--ui-danger` | `#ef4444` | `#e98a8a` | Errors and destructive actions |
| `--ui-warning` | `#c9a400` | `#e4d67f` | Warnings and reconnect notices |
| `--ui-status-ok` | `#00a156` | `#76d39e` | Healthy or online status |
| `--ui-muted` | `#525252` | `#b8b8b8` | Secondary text and inactive navigation |
| `--ui-ring` | `#a3a3a3` | `#666666` | Device keyboard focus (flasher uses pink) |
| `--ui-tab-track` | `#ebebeb` | `#141414` | Device segmented controls |
| `--ui-tab-active` | `#fafafa` | `#333333` | Selected segment |
| `--ui-outage` | `#b91c1c` | `#f0adad` | Destructive button text |
| `--ui-outage-bg` | `#fdefef` | `#4b1d1d` | Destructive button background |

`--shadow-elevated` and `--shadow-dialog` are defined in each stylesheet’s `@theme` block and do not switch with the theme.

## Device UI surfaces

On desktop, `--ui-shell` sets the sidebar background to white in light mode and charcoal in dark mode. `--ui-workspace` gives the main area and its header a light gray or near-black background. These roles do not change the cards, inputs, or web flasher.

## Typography and icons

The device UI bundles Inter (Latin subset, variable weights 400–700) with a system font fallback. Navigation uses weight 500; headings use 600. `--ui-icon-stroke` applies to Lucide icons with the default stroke width; intentionally different weights stay unchanged.

## Guidelines

1. Use semantic tokens or Tailwind aliases, not new hex values in components.
2. Keep shared tokens consistent across both stylesheets. The initial background in [`frontend/index.html`](../../frontend/index.html) must match `--ui-bg` to avoid a flash during boot.
3. Keep the e-paper display palette separate. The dashboard battery indicator currently uses `color-mix` with fixed colors (`#f59e0b`, `#22c55e`, `#e53935`).
