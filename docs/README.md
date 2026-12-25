# Docs

← [Project README](../README.md)

[![Web flasher](https://img.shields.io/badge/web%20flasher-install-e85a9b?style=flat-square&logo=googlechrome&logoColor=white)](https://eyjunge1.github.io/chaya2mqtt/) [![PlatformIO](https://img.shields.io/badge/PlatformIO-ESP32--S3-orange?style=flat-square&logo=platformio&logoColor=white)](./develop/MAKE.md) [![MQTT](https://img.shields.io/badge/MQTT-runtime-blueviolet?style=flat-square&logo=mqtt&logoColor=white)](./app/MQTT.md)

Short guides to install, use, and develop Chaya2MQTT.

## Learning path

- **Send your first heart:** [Getting started](./getting-started.md) → [Setup & pairing](./app/SETUP.md) → [Hearts](./app/HEARTS.md)
- **Develop without hardware:** [Simulator](./webui/SIM.md) → [Repository layout](./develop/STRUCTURE.md) → [Make targets](./develop/MAKE.md)

## Contents

| Guide | Topic |
| --- | --- |
| [Getting started](./getting-started.md) | Flash, connect, pair |
| [Hardware](./hardware/README.md) · [3D-printable case](./hardware/README.md#3d-printable-case) · [Gallery](./hardware/gallery.md) | Board, pins, enclosure, and display previews |
| [App runtime](./app/README.md) | Tasks, queues, and device behavior |
| [Web UI](./webui/README.md) · [Simulator](./webui/SIM.md) · [Colors](./webui/COLORS.md) | SPA, local development, and design tokens |
| [API reference](./api/README.md) · [REST](./api/openapi.yaml) · [SSE](./api/SSE.md) · [AsyncAPI](./api/asyncapi.yaml) | HTTP and live-event contracts |
| [Development](./develop/MAKE.md) · [Repository layout](./develop/STRUCTURE.md) · [Diagnostics](./develop/DIAG.md) | Build, check, and debug |
| [Issues](./github/ISSUES.md) · [Pull requests](./github/PR.md) · [Releases](./github/RELEASE.md) | Contribute and publish firmware |

## Runtime reference

| Area | Guides |
| --- | --- |
| Connectivity | [Wi-Fi](./app/WIFI.md) · [MQTT](./app/MQTT.md) · [MQTT commands](./app/MQTT_COMMANDS.md) · [TLS](./app/TLS.md) |
| Pairing and messages | [Identity](./app/IDENTITY.md) · [Hearts](./app/HEARTS.md) |
| Device behavior | [Display](./app/DISPLAY.md) · [Power](./app/POWER.md) · [Button, LED, and audio](./app/UX.md) |
| Maintenance | [OTA](./app/OTA.md) · [Storage](./app/NVS.md) · [Factory reset](./app/FACTORY_RESET.md) · [Security](./app/SECURITY.md) |

## Quick picks

> [!TIP]
> **No device at hand?** Run `npm run sim` from the repository root after installing the frontend dependencies. See [Simulator](./webui/SIM.md).

> [!WARNING]
> **Before resetting or erasing:** [Factory reset](./app/FACTORY_RESET.md) and [USB erase](./develop/FLASH.md) are different operations.

[Contributor rules](../AGENTS.md) · [Frontend](../frontend/README.md) · [Web flasher](../flasher/README.md) · [License](../LICENSE)
