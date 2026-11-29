# Security notes

[← App](README.md) · [Docs hub](../README.md)

Device admin is a **LAN / SoftAP** surface — no HTTPS on port 80.

## Host allowlist

Every HTTP/SSE request: Host must match allowlist or **403**
`{ok:false, error:"host"}` ([`host_validate.hpp`](../../src/web/host_validate.hpp)).

| Mode | Typical allowed hosts |
| --- | --- |
| SoftAP | `4.3.2.1`, `chaya2mqtt.local` |
| STA | `chaya2mqtt-<deviceId>.local` (+ IP forms as implemented) |

OpenAPI marks operations with `x-protection`: `Host`, `Host + STA`, `AP + Host`.

## Credentials

- Wi‑Fi / MQTT passwords live in NVS — never log them ([STRUCTURE.md](../develop/STRUCTURE.md)#logs).
- MQTT TLS to broker: public CA only ([TLS.md](TLS.md)).
- Bug reports: redact serial logs and topics ([../github/ISSUES.md](../github/ISSUES.md)).

## Related

- API overview: [../api/README.md](../api/README.md)
- SoftAP captive: [WIFI.md](WIFI.md)
