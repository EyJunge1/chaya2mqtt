# Flash vs OTA

[← Develop](README.md) · [Docs hub](../README.md)

Which tool and which binary.

```mermaid
flowchart TD
  need{what_do_you_need}
  need -->|first_install_or_brick| usb[USB_web_flasher_or_make_upload]
  need -->|keep_NVS_dev_iterate| upload[make_upload_debug]
  need -->|wipe_everything| erase[make_upload_erase_or_flasher_erase]
  need -->|update_in_field_STA| ota[OTA_firmware_bin]
  usb --> factory[firmware_factory_bin]
  upload --> appimg[debug_PIO_image]
  erase --> factory
  ota --> bin[firmware_bin_plus_sha512]
```

| Path | Artifact | NVS |
| --- | --- | --- |
| Web flasher / USB | `firmware.factory.bin` | Erase optional (flasher default on) |
| `make upload` | Debug env image | Kept |
| `make upload-erase` | Erase + debug image | Wiped |
| OTA (admin `/update`) | `firmware.bin` + SHA-512 | Kept |
| Factory reset (UI) | — | Namespaces wiped, SoftAP |

OTA health window ~30 s STA after reboot: [../app/OTA.md](../app/OTA.md).
Release tags: [../github/RELEASE.md](../github/RELEASE.md).
Flasher dev: [../../flasher/README.md](../../flasher/README.md).

## Related

- Make targets: [MAKE.md](MAKE.md)
- Factory reset: [../app/FACTORY_RESET.md](../app/FACTORY_RESET.md)
