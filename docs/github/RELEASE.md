# Release

[← GitHub](README.md) · [Docs hub](../README.md)

Ship from `main` only. Bump [`src/config/version.hpp`](../../src/config/version.hpp) (`kAppVersion`) to match the tag **without** the leading `v`, commit, then tag.

Workflow: [`.github/workflows/build-release.yml`](../../.github/workflows/build-release.yml) (runs `make check`, then publishes artifacts). Pages flasher: [`.github/workflows/deploy-pages.yml`](../../.github/workflows/deploy-pages.yml).

## Tag format (SemVer)

| Kind | Pattern | Example |
| --- | --- | --- |
| Stable | `vMAJOR.MINOR.PATCH` | `v1.2.3` |
| Release candidate | `vMAJOR.MINOR.PATCH-rc.N` | `v1.2.3-rc.1` |

No leading zeros. The tagged commit must be an ancestor of `origin/main`.

```bash
git checkout main
git pull
# edit kAppVersion, commit
git tag v1.2.3-rc.1
git push origin v1.2.3-rc.1
```

## Artifacts

| File | Purpose |
| --- | --- |
| `firmware.bin` + `firmware.sha512` | OTA app image |
| `firmware.factory.bin` + `firmware.factory.sha512` | USB / web flasher (full chip image) |

The workflow also attaches `build-<12-char-sha>-<YYYY-MM-DD>.txt` with the full Git SHA and commit date. OTA reads the filename to show the available build alongside the installed build without another request. Older releases without this file remain installable.

- Stable tags: published release, `make_latest`.
- `-rc.` tags: prerelease (draft until assets attached, then published).

Browser install: [web flasher](https://eyjunge1.github.io/chaya2mqtt/). Runtime OTA behaviour: [../app/OTA.md](../app/OTA.md).

## Related

- PR / CI: [PR.md](PR.md)
- Make: [../develop/MAKE.md](../develop/MAKE.md)
