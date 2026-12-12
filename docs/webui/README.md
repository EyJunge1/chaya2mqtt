# Web UI

[← Docs hub](../README.md)

Svelte SPA embedded in firmware (gzip `/assets/*`). Server: `ESPAsyncWebServer` on port **80**.

SoftAP: captive portal / `http://chaya2mqtt.local` / `http://4.3.2.1`.  
STA: `http://chaya2mqtt-<deviceId>.local`.

Source: [`frontend/`](../../frontend/) — local sim: [SIM.md](SIM.md) · [frontend/README.md](../../frontend/README.md).  
Colors: [COLORS.md](COLORS.md).

## SPA routes

| Path | Role |
| --- | --- |
| `/` | Dashboard |
| `/wifi` | Wi‑Fi settings |
| `/wifi-testing` | STA test while SoftAP |
| `/mqtt` | Broker + pairing |
| `/settings` | Legacy redirect to `/settings/device` |
| `/settings/device` | Device / factory reset |
| `/update` | OTA check / install |

## Contracts

Overview: [../api/README.md](../api/README.md).

| Spec | Role |
| --- | --- |
| [../api/openapi.yaml](../api/openapi.yaml) | REST `/api/*` |
| [../api/asyncapi.yaml](../api/asyncapi.yaml) | SSE `/events` (`chaya`, `wifi`, `mqtt`, `ota`, `device`) |

Heavy net work is queued to the **network** task; SSE ticks from the **app** task — see [../app/README.md](../app/README.md).

## Embed

`npm run build` in `frontend/` → `python3 scripts/web/embed_web_assets.py` writes [`src/web/assets/`](../../src/web/assets/) (also PlatformIO pre-script). Details: [frontend/README.md](../../frontend/README.md).

## Related

- Setup flows: [../app/SETUP.md](../app/SETUP.md)
- OTA UI: [../app/OTA.md](../app/OTA.md)
- Browser flasher: [../../flasher/README.md](../../flasher/README.md)
