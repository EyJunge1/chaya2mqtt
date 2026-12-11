# Frontend simulator

[← Web UI](README.md) · [Docs hub](../README.md)

Run the admin SPA without hardware, from the repository root:

```bash
npm --prefix frontend ci
npm run sim
```

Open `http://127.0.0.1:5173/`. Mock API + SSE live in [`frontend/sim/`](../../frontend/sim/).
Toolbar (upper right) switches scenarios and fault injections.

## What it covers

| Area | Examples |
| --- | --- |
| Connection | STA online/offline, MQTT states, unpaired |
| SoftAP | Setup, `/wifi-testing` success/fail |
| Settings | Load/save/NVS/reboot faults |
| OTA | Check / install lifecycle |

Contract tests pin OpenAPI/AsyncAPI + SPA routes:
[`frontend/src/api/contract.test.ts`](../../frontend/src/api/contract.test.ts).

Plain `npm run dev` = Vite only (no device mock).

## Related

- SPA routes: [README.md](README.md)
- Full frontend notes: [../../frontend/README.md](../../frontend/README.md)
- API: [../api/README.md](../api/README.md)
