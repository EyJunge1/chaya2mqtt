# Getting started

← [Guide index](./README.md) · [Project README](../README.md)

You need two supported [ESP32-S3 e-paper boards](./hardware/README.md), Wi-Fi, and an MQTT broker reachable by both devices. For an optional enclosure, see the [3D-printable case](./hardware/README.md#3d-printable-case).

## 1. Install the firmware

Connect each board over USB-C and install the firmware using the [web flasher](https://eyjunge1.github.io/chaya2mqtt/) in Chrome or Edge. For manual installation, see [Flashing](./develop/FLASH.md).

## 2. Connect to Wi-Fi

Scan the Wi-Fi QR code on the display, or join `Chaya2MQTT` and open `http://4.3.2.1`. Enter your network details, test the connection, then save and reboot. After reboot, open `http://chaya2mqtt-<deviceId>.local` or use the device's LAN IP.

## 3. Pair the devices

Open **MQTT** on both devices, configure the same broker, and enter the other device's **Pairing ID** as your **Partner ID**. Once both are connected, send a heart using the device button or the dashboard.

> [!NOTE]
> Each person can use multiple boards. Extra boards reuse that person's pairing and partner IDs, but keep their own device ID. See [Identity](./app/IDENTITY.md).

[Setup & pairing details](./app/SETUP.md) · [MQTT and TLS](./app/MQTT.md) · [Display gallery](./hardware/gallery.md)
