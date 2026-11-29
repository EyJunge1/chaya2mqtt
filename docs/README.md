# Docs

Hub for Chaya2MQTT documentation. Prefer these file links (they open the page on GitHub).

## Develop

| Doc | Topic |
| --- | --- |
| [develop/MAKE.md](develop/MAKE.md) | Make targets, check tools, flash / monitor |
| [develop/STRUCTURE.md](develop/STRUCTURE.md) | Repo layout, logs |
| [develop/FLASH.md](develop/FLASH.md) | USB / erase / OTA decision tree |
| [develop/DIAG.md](develop/DIAG.md) | TWDT, stack monitor, serial |

## App

| Doc | Topic |
| --- | --- |
| [app/README.md](app/README.md) | Runtime tasks, queues, wiring (Mermaid) |
| [app/SETUP.md](app/SETUP.md) | SoftAP, pairing overview |
| [app/WIFI.md](app/WIFI.md) | STA / SoftAP / recovery / captive |
| [app/MQTT.md](app/MQTT.md) | Session, TLS reconnect, backoff |
| [app/HEARTS.md](app/HEARTS.md) | Send / receive, topics, counters |
| [app/IDENTITY.md](app/IDENTITY.md) | Device vs pairing ID, multi-board |
| [app/DISPLAY.md](app/DISPLAY.md) | E-Ink views and content gate |
| [app/POWER.md](app/POWER.md) | Battery latch, soft-off |
| [app/UX.md](app/UX.md) | BOOT, LED, audio |
| [app/OTA.md](app/OTA.md) | Daily check, install, health window |
| [app/NVS.md](app/NVS.md) | Namespaces and keys |
| [app/TLS.md](app/TLS.md) | Embedded CA bundle |
| [app/FACTORY_RESET.md](app/FACTORY_RESET.md) | Wipe flow vs flash erase |
| [app/SECURITY.md](app/SECURITY.md) | Host allowlist, credentials |

## Hardware

| Doc | Topic |
| --- | --- |
| [hardware/README.md](hardware/README.md) | Board, pins, battery, button, display, audio |

## Web UI

| Doc | Topic |
| --- | --- |
| [webui/README.md](webui/README.md) | SPA routes, embed, API contracts |
| [webui/SIM.md](webui/SIM.md) | `npm run dev:sim` scenarios |
| [webui/COLORS.md](webui/COLORS.md) | UI color tokens (light / dark) |

## GitHub

| Doc | Topic |
| --- | --- |
| [github/ISSUES.md](github/ISSUES.md) | Bug report & feature request templates |
| [github/PR.md](github/PR.md) | Pull requests, CI, `make check` |
| [github/RELEASE.md](github/RELEASE.md) | SemVer tags, firmware artifacts, flasher |

## API

| Doc | Topic |
| --- | --- |
| [api/README.md](api/README.md) | REST + SSE contracts overview |
| [api/SSE.md](api/SSE.md) | `/events` dirty bits and limits |
| [api/openapi.yaml](api/openapi.yaml) | REST contract |
| [api/asyncapi.yaml](api/asyncapi.yaml) | SSE `/events` contract |

## Meta

| Doc | Topic |
| --- | --- |
| [../AGENTS.md](../AGENTS.md) | Agent / contributor rules |
| [../README.md](../README.md) | Product overview |
| [../frontend/README.md](../frontend/README.md) | Admin SPA local dev |
| [../flasher/README.md](../flasher/README.md) | Browser installer |
| [../LICENSE](../LICENSE) | GPL-3.0-only |
