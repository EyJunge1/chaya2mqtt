# Pull requests & CI

[← GitHub](README.md) · [Docs hub](../README.md)

Merge only via pull request. PR template: [`.github/PULL_REQUEST_TEMPLATE.md`](../../.github/PULL_REQUEST_TEMPLATE.md).
Bugs and feature ideas: open an **Issue** with a template — see [ISSUES.md](ISSUES.md).

## CI

Workflow: [`.github/workflows/quality.yml`](../../.github/workflows/quality.yml).

| Trigger | Behaviour |
| --- | --- |
| Pull request | Path-filtered jobs (`frontend` / `flasher` / `firmware_tests` / `firmware_build`) |
| Push to `main` | Full quality gate |

Docs-only / license / issue-template changes do not force firmware jobs. API YAML under `docs/api/` still triggers frontend checks.

## Local checks

Before every commit and before marking a PR ready: `make check`.
Details: [MAKE.md](../develop/MAKE.md). Fix **all** warnings and errors — see [AGENTS.md](../../AGENTS.md).

## Related

- Issues: [ISSUES.md](ISSUES.md)
- Release after merge: [RELEASE.md](RELEASE.md)
