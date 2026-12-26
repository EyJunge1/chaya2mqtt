"""Summarize one or more soak.py JSONL runs, optionally following a live run."""

import argparse
import itertools
import json
import time
from collections import Counter
from datetime import datetime
from math import ceil
from pathlib import Path
from statistics import median


def timestamp(row: dict) -> int:
    """Use the recorded UTC clock rather than assuming uniform sampling."""
    return int(datetime.fromisoformat(row["utc"]).timestamp())


def summarize(rows: list[dict]) -> dict:
    """Report coverage separately from faults and never compare across reboots."""
    first, last = rows[0], rows[-1]
    start, end = timestamp(first), timestamp(last)
    duration = first["seconds"]
    api = [r for r in rows if r["event"] == "api"]
    latency = sorted(r["ms"] for r in api)
    faults = Counter(
        r.get("kind", r["event"])
        for r in rows
        if r["event"] in {"diagnostic", "api_error", "http_error", "usb_disconnected"}
    )
    gaps = {}
    for key in ("api", "internal", "psram"):
        times = [start, *(timestamp(r) for r in rows if r["event"] == key), end]
        gaps[key] = max(b - a for a, b in itertools.pairwise(times))

    segments = []
    online = False
    last_api = start
    for row in rows:
        event = row["event"]
        now = timestamp(row)
        if event == "api":
            if row["wifi"] and row["mqtt"]:
                if not online or now - last_api > 90:
                    segments.append({"start": row["utc"], "internal": [], "psram": []})
                online = True
            else:
                online = False
            last_api = now
        elif event in ("api_error", "http_error", "usb_disconnected", "diagnostic"):
            online = False
        elif event in ("internal", "psram") and online and now - last_api <= 90:
            samples = segments[-1][event]
            if samples and now - timestamp(samples[-1]) > 150:
                segments.append({"start": row["utc"], "internal": [], "psram": []})
            segments[-1][event].append(row)
    for segment in segments:
        for key in ("internal", "psram"):
            values = segment[key]
            stats = {"samples": len(values)}
            if values:
                stats["low_water_bytes"] = min(r["minimum"] for r in values)
                for field in ("free", "largest"):
                    stats[field + "_last_bytes"] = values[-1][field]
                    if len(values) >= 20:
                        stats[field + "_median_delta_bytes"] = median(
                            r[field] for r in values[-10:]
                        ) - median(r[field] for r in values[:10])
            segment[key] = stats
    return {
        "start": first["utc"],
        "last": last["utc"],
        "planned_seconds": duration,
        "elapsed_seconds": end - start,
        "finished": last["event"] == "finished" and end - start >= duration,
        "max_gap_seconds": gaps,
        "events": dict(faults),
        "api_responses": len(api),
        "offline_responses": sum(not (r["wifi"] and r["mqtt"]) for r in api),
        "api_p95_ms": latency[ceil(0.95 * len(latency)) - 1] if latency else None,
        "online_segments": segments,
    }


def read_run(path: Path) -> list[dict]:
    """Ignore an unfinished last line while the monitor is writing."""
    with path.open(encoding="utf-8") as stream:
        return [json.loads(line) for line in stream if line.endswith("\n")]


def main() -> None:
    """Print summaries or periodically replace an adjacent report for a bounded run."""
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("logs", nargs="+", type=Path)
    parser.add_argument(
        "--follow",
        action="store_true",
        help="Write LOG.report.json until completion or planned end + 2 min",
    )
    args = parser.parse_args()
    if args.follow and len(args.logs) != 1:
        parser.error("--follow requires a single log")
    for path in args.logs:
        while True:
            rows = read_run(path)
            if not rows or rows[0]["event"] != "start":
                parser.error("Expected a soak.py start record")
            text = json.dumps(summarize(rows), indent=2) + "\n"
            if not args.follow:
                print(text, end="")
                break
            report = path.with_suffix(".report.json")
            temp = report.with_suffix(".tmp")
            temp.write_text(text, encoding="utf-8")
            temp.replace(report)
            if (
                rows[-1]["event"] in ("finished", "usb_disconnected")
                or time.time() >= timestamp(rows[0]) + rows[0]["seconds"] + 120
            ):
                break
            time.sleep(60)


if __name__ == "__main__":
    main()
