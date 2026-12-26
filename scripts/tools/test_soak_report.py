"""Check log coverage and separation of memory samples across disruptions."""

import unittest
from datetime import UTC, datetime

from soak_report import summarize


def row(offset: int, event: str, **fields: object) -> dict:
    """Produce UTC timestamps like soak.py."""
    return {"utc": datetime.fromtimestamp(offset, UTC).isoformat(), "event": event, **fields}


class ReportTests(unittest.TestCase):
    """Synthetic runs independent of the USB device."""

    def setUp(self) -> None:
        """Start a twenty-minute session."""
        self.rows = [row(0, "start", seconds=1200)]

    def test_windows(self) -> None:
        """Only compare disjoint windows for each region."""
        for i in range(20):
            self.rows.append(row(i * 60, "api", ms=10, wifi=True, mqtt=True))
            self.rows.append(
                row(i * 60 + 1, "internal", free=100 if i < 10 else 90, largest=50, minimum=42)
            )
        self.rows.append(row(1200, "finished"))
        report = summarize(self.rows)
        self.assertTrue(report["finished"])
        stats = report["online_segments"][0]["internal"]
        self.assertEqual(stats["free_median_delta_bytes"], -10)
        self.assertEqual(stats["largest_median_delta_bytes"], 0)

    def test_interruptions(self) -> None:
        """Heap measurements before reconnect must not mask a restart or gap."""
        for second in (1, 60, 300):
            self.rows.append(row(second, "api", wifi=True, mqtt=True, ms=50))
            self.rows.append(row(second + 1, "psram", free=50, largest=42, minimum=5))
            if second == 1:
                self.rows.append(row(3, "diagnostic", kind="rst:0x15"))
                self.rows.append(row(4, "psram", free=100, largest=80, minimum=10))
        self.rows.append(row(302, "usb_disconnected"))
        report = summarize(self.rows)
        self.assertFalse(report["finished"])
        self.assertEqual(report["max_gap_seconds"]["api"], 240)
        self.assertEqual([s["psram"]["samples"] for s in report["online_segments"]], [1, 1, 1])

    def test_early_finish(self) -> None:
        """A truncated duration cannot pass solely because a finish marker exists."""
        report = summarize([*self.rows, row(30, "finished")])
        self.assertFalse(report["finished"])
        self.assertIsNone(report["api_p95_ms"])


if __name__ == "__main__":
    unittest.main()
