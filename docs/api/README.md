# API

[← Docs hub](../README.md)

Machine-readable contracts for the device web admin. Source of truth for the
SPA client, firmware routes, and [`frontend/src/api/contract.test.ts`](../../frontend/src/api/contract.test.ts).

| Spec | Role |
| --- | --- |
| [SSE.md](SSE.md) | `/events` dirty bits, client limits |
| [openapi.yaml](openapi.yaml) | REST `/api/*` (OpenAPI 3.2) |
| [asyncapi.yaml](asyncapi.yaml) | SSE `/events` (AsyncAPI 3.1) |

## REST

Port **80**, JSON. Host allowlist on every call (`403` / `{ok:false, error:"host"}`).
Per-operation access is `x-protection` (`Host`, `Host + STA`, `AP + Host`).

Servers: STA `http://chaya2mqtt-{deviceId}.local`, SoftAP `http://4.3.2.1`.

Tags: `device`, `chaya`, `wifi`, `mqtt`, `settings`, `update`, `reset`.

## SSE

`GET /events` — named events `chaya`, `wifi`, `mqtt`, `ota`, `device`.
Pipeline and limits: [SSE.md](SSE.md). Host allowlist: [../app/SECURITY.md](../app/SECURITY.md).

## Related

- SPA routes & embed: [../webui/README.md](../webui/README.md)
- Runtime (who handles API / SSE): [../app/README.md](../app/README.md)
- Local sim: [../webui/SIM.md](../webui/SIM.md)
