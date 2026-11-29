# Issues

[← GitHub](README.md) · [Docs hub](../README.md)

Bugs **and** feature ideas go through **GitHub Issues**. Blank issues are
disabled — pick a template when you click *New issue*.

| Template | Use for | File |
| --- | --- | --- |
| **Bug report** | Something broken or unexpected | [bug_report.yml](../../.github/ISSUE_TEMPLATE/bug_report.yml) |
| **Feature request** | Enhancement or new capability | [feature_request.yml](../../.github/ISSUE_TEMPLATE/feature_request.yml) |

Config: [`.github/ISSUE_TEMPLATE/config.yml`](../../.github/ISSUE_TEMPLATE/config.yml)
(`blank_issues_enabled: false`).

Do not include passwords, tokens, private MQTT topics, or other credentials.
Redact serial logs before pasting (debug builds only — see [STRUCTURE.md](../develop/STRUCTURE.md)#logs).

## How to open

1. Open the repo on GitHub → **Issues** → **New issue**.
2. Choose **Bug report** or **Feature request**.
3. Fill the form (required fields are marked).

Labels `bug` / `enhancement` are applied by the template.

## Related

- Pull requests & CI: [PR.md](PR.md)
- Runtime context for bugs: [../app/README.md](../app/README.md)
