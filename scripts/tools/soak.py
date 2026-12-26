"""Bounded ESP32 debug soak. Write only allowlisted telemetry as JSON lines."""

import argparse
import http.client
import json
import re
import time
from datetime import UTC, datetime
from ipaddress import IPv4Address

import serial

HEAP = re.compile(rb"\b(internal|psram) free=(\d+) min=(\d+) largest=(\d+)")
FAULT = re.compile(
    rb"rst:0x[0-9a-fA-F]+|Guru Meditation Error|Task watchdog got triggered|"
    rb"Brownout detector was triggered|stack high-water low|STA_DISCONNECTED|MQTT disconnected"
)


def emit(event: str, **fields: object) -> None:
    """Flush every sample so interrupted runs remain usable."""
    stamp = datetime.now(UTC).isoformat(timespec="seconds")
    print(json.dumps({"utc": stamp, "event": event, **fields}), flush=True)


def sample(host: str) -> None:
    """Probe the device without saving IDs, network names or settings."""
    start = time.monotonic()
    conn = http.client.HTTPConnection(host, timeout=4)
    try:
        conn.request("GET", "/api/bootstrap")
        response = conn.getresponse()
        if response.status != 200:
            emit("http_error", status=response.status)
            return
        data = json.loads(response.read(65536))
        wifi = data["wifi"]
        emit(
            "api",
            ms=round(1000 * (time.monotonic() - start)),
            wifi=wifi["connected"] is True,
            mqtt=(data["mqtt"] or {}).get("connected") is True,
            rssi=wifi.get("rssi"),
            mv=data["device"]["batteryMv"],
        )
    except (
        OSError,
        http.client.HTTPException,
        ValueError,
        KeyError,
        TypeError,
        AttributeError,
    ) as exc:
        emit("api_error", kind=type(exc).__name__)
    finally:
        conn.close()


def main() -> None:
    """Keep one USB session open; reopening can reset the board."""
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("host", type=IPv4Address)
    parser.add_argument("port")
    parser.add_argument("--seconds", type=int, default=86400)
    args = parser.parse_args()
    if args.seconds <= 0:
        parser.error("--seconds must be positive")
    usb = serial.Serial(port=None, baudrate=115200, timeout=0.5, exclusive=True)
    usb.dtr = usb.rts = False
    usb.port = args.port
    usb.open()
    with usb:
        emit("start", seconds=args.seconds)
        deadline = time.monotonic() + args.seconds
        next_sample = time.monotonic() + 10
        try:
            while time.monotonic() < deadline:
                if time.monotonic() >= next_sample:
                    sample(str(args.host))
                    next_sample = time.monotonic() + 30
                line = usb.read_until(size=2048)
                if match := HEAP.search(line):
                    region, free, minimum, largest = match.groups()
                    emit(
                        region.decode(), free=int(free), minimum=int(minimum), largest=int(largest)
                    )
                elif fault := FAULT.search(line):
                    emit("diagnostic", kind=fault[0].decode())
        except serial.SerialException:
            emit("usb_disconnected")
            raise
        emit("finished")


if __name__ == "__main__":
    main()
