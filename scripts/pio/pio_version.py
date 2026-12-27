"""Generate Git metadata without changing tracked files or global compiler flags."""

import subprocess
from pathlib import Path

Import("env")  # type: ignore[name-defined]  # noqa: F821

root = Path(env.subst("$PROJECT_DIR"))  # type: ignore[name-defined]  # noqa: F821
build = Path(env.subst("$BUILD_DIR"))  # type: ignore[name-defined]  # noqa: F821
commit = date = "unknown"
if (root / ".git").exists():
    try:
        sha, date = subprocess.check_output(
            ["git", "log", "-1", "--format=%H %cs"], cwd=root, text=True
        ).split()
        commit = sha[:12]
    except (OSError, subprocess.CalledProcessError, ValueError):
        print("Git metadata unavailable; using unknown commit and date")

header = build / "chaya_git_version.hpp"
content = f'#define CHAYA_COMMIT "{commit}"\n#define CHAYA_COMMIT_DATE "{date}"\n'
if not header.exists() or header.read_text() != content:
    build.mkdir(parents=True, exist_ok=True)
    header.write_text(content)
env.AppendUnique(CPPPATH=[str(build)])  # type: ignore[name-defined]  # noqa: F821
