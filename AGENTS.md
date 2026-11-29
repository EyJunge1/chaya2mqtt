# AGENTS.md — chaya2mqtt

ESP32-S3 firmware (PlatformIO) with embedded Svelte admin UI under
[`frontend/`](frontend/) → [`src/web/assets/`](src/web/assets/) (gzip embed).
Browser installer: [`flasher/`](flasher/).

## Verification (mandatory)

- Always run `make check` when finishing work and **before any commit**.
- Fix **all** warnings and errors from `make check`. Do not ignore, silence,
  skip, or defer them — always remediate.
- Useful targets: see [docs/develop/MAKE.md](docs/develop/MAKE.md)
  (`make upload`, `make monitor`, `make dev`, …).

## GitHub Actions / PR flow

- Issues (bug / feature templates): [docs/github/ISSUES.md](docs/github/ISSUES.md).
- See [docs/github/PR.md](docs/github/PR.md) (path-filtered CI on PRs).
- Release: see [docs/github/RELEASE.md](docs/github/RELEASE.md)
  (SemVer tag on `main`; bump `kAppVersion` first).

## Scope

- This repo: firmware (`src/`), admin SPA (`frontend/`), web flasher (`flasher/`),
  [`docs/`](docs/README.md).
- Do not commit secrets, credentials, or generated embed blobs that belong only
  in build output unless the tree already tracks them by design.

## Start here

- [README.md](README.md) — product overview
- [docs/README.md](docs/README.md) — docs hub
- [docs/develop/MAKE.md](docs/develop/MAKE.md) — Make targets and flash
- [docs/develop/STRUCTURE.md](docs/develop/STRUCTURE.md) — layout and logs
- [docs/app/README.md](docs/app/README.md) — runtime flows (tasks, Wi‑Fi, MQTT, hearts, …)
- [docs/hardware/README.md](docs/hardware/README.md) — board and pins
- [docs/develop/FLASH.md](docs/develop/FLASH.md) — USB vs OTA
- [docs/github/PR.md](docs/github/PR.md) — pull requests and CI
- [docs/github/RELEASE.md](docs/github/RELEASE.md) — SemVer release and artifacts
