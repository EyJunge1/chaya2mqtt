# TLS / CA bundle

[← App](README.md) · [Docs hub](../README.md)

All outbound HTTPS/MQTT TLS uses one **embedded public CA bundle**
([`src/tls/`](../../src/tls/)). Installed once via `esp_crt_bundle_set` (mutex).

| Consumer | File |
| --- | --- |
| MQTT | [`mqtt_client.cpp`](../../src/mqtt/mqtt_client.cpp) (`esp_crt_bundle_attach`) |
| OTA flash | [`ota/flash.cpp`](../../src/ota/flash.cpp) |
| GitHub API | [`ota/github.cpp`](../../src/ota/github.cpp) |

## Limits

- Broker / GitHub must present a cert from a **public** CA (Let's Encrypt, …).
- **No** self-signed / private PKI / user-uploaded CA.
- Device admin HTTP stays **plain** port 80 (LAN / SoftAP only) — [SECURITY.md](SECURITY.md).

## Related

- MQTT session: [MQTT.md](MQTT.md)
- OTA download: [OTA.md](OTA.md)
