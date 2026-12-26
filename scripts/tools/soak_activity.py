"""Exercise an initially unpaired test board during an existing USB soak.

--hearts changes real counters. Only use on a dedicated test device and broker.
The two generated test IDs are saved for recovery before changing the board.
"""

import argparse
import contextlib
import http.client
import json
import os
import secrets
import shutil
import signal
import subprocess
import sys
import threading
import time
from datetime import UTC, datetime
from ipaddress import IPv4Address
from pathlib import Path

import simulator

STOP = threading.Event()
NETWORK_ERRORS = (OSError, http.client.HTTPException, ValueError, KeyError, RuntimeError)


def log(event: str, **fields: object) -> None:
    """Emit activity separately from USB measurements and Paho output."""
    stamp = datetime.now(UTC).isoformat(timespec="seconds")
    print(json.dumps({"utc": stamp, "event": event, **fields}), file=sys.__stdout__, flush=True)


def require(condition: bool, message: str) -> None:
    """Fail closed even with Python optimizations enabled."""
    if not condition:
        raise RuntimeError(message)


def owns_pair(config: dict, identity: str, own: str, partner: str) -> bool:
    """Never overwrite a different board or another user's pairing."""
    return (
        config["deviceId"] == identity
        and config["pairingId"] == own
        and config["partnerId"] == partner
        and not config["applyPending"]
    )


def check_initial(cfg: dict, hearts: dict) -> None:
    """Refuse nonempty devices because a pairing change clears pair history."""
    require(owns_pair(cfg, cfg["deviceId"], "", "") and cfg["nvsOk"], "not unpaired")
    require(
        not hearts["paired"] and hearts["connected"] and not hearts["stats"]["total"],
        "history or offline",
    )
    require(
        cfg["tls"]
        and cfg["server"] == simulator.MQTT_HOST
        and cfg["username"] == simulator.MQTT_USER
        and cfg["port"] == simulator.MQTT_PORT,
        "broker mismatch",
    )


class Board:
    """Limit HTTP interactions to a single board; never follow redirects."""

    def __init__(self, host: str) -> None:
        """Store the validated IPv4 address."""
        self.host = host

    def api(self, path: str, body: dict | None = None) -> dict:
        """Issue one request, with no automatic POST retries."""
        conn = http.client.HTTPConnection(self.host, timeout=5)
        try:
            conn.request(
                "GET" if body is None else "POST",
                "/api/" + path,
                None if body is None else json.dumps(body),
                {"Content-Type": "application/json", "Origin": "http://" + self.host},
            )
            response = conn.getresponse()
            require(
                response.status == (202 if path == "chaya/send" else 200), f"HTTP {response.status}"
            )
            data = json.loads(response.read(65536))
            require(
                isinstance(data, dict) and (body is None or data.get("ok") is True), "bad response"
            )
            return data
        finally:
            conn.close()

    def wait_pair(self, identity: str, own: str, partner: str) -> None:
        """Check deferred storage completion and MQTT reconnection."""
        deadline = time.monotonic() + 90
        while time.monotonic() < deadline:
            time.sleep(2)
            try:
                cfg = self.api("mqtt")
                if owns_pair(cfg, identity, own, partner) and cfg["nvsOk"]:
                    hearts = self.api("bootstrap")["chaya"]
                    if hearts["paired"] == bool(partner) and hearts["connected"]:
                        return
            except NETWORK_ERRORS:
                continue
        raise TimeoutError


def retained(client, topics: tuple[str, str]) -> dict[str, bytes]:
    """Re-subscribe and require both SUBACKs before inspecting retained test values."""
    seen = {}
    ack = threading.Event()
    previous = client.on_subscribe

    def record(_client, _userdata, msg):
        seen[msg.topic] = msg.payload

    def subscribed(_client, _userdata, _mid, codes, _props):
        # Only this probe subscribes to two topics in a single request.
        if len(codes) == 2 and all(not code.is_failure for code in codes):
            ack.set()

    for topic in topics:
        client.message_callback_add(topic, record)
    client.on_subscribe = subscribed
    try:
        request = client.subscribe([(t, 1) for t in topics])
        require(request[0] == 0 and ack.wait(8), "subscription rejected")
        time.sleep(3)
        return seen.copy()
    finally:
        client.on_subscribe = previous
        for topic in topics:
            client.message_callback_remove(topic)


def send(client, topic: str, value: bytes) -> None:
    """Wait for PUBACK, including for retained cleanup."""
    info = client.publish(topic, value, qos=1, retain=True)
    info.wait_for_publish(timeout=6)
    require(info.is_published(), "no PUBACK")


def exchange(board, client, state, topics, published, rx: int) -> None:
    """Validate the inbound API delta and outbound live MQTT counter separately."""
    before = board.api("bootstrap")["chaya"]
    require(before["connected"] and before["paired"] and client.is_connected(), "offline")
    send(client, topics[1], str(rx).encode())
    published[topics[1]] = str(rx).encode()
    for _ in range(12):
        time.sleep(1)
        current = board.api("bootstrap")["chaya"]
        if current["rx"] == before["rx"] + 1:
            break
    else:
        message = "RX mismatch"
        raise RuntimeError(message)
    log("received", rx=current["rx"])
    if STOP.wait(25):
        return
    cfg = board.api("mqtt")
    require(
        cfg["topicPub"] == topics[0] and cfg["topicSub"] == topics[1] and not cfg["applyPending"],
        "pair changed",
    )
    state.arm_counter_check()
    board.api("chaya/send", {})
    for _ in range(20):
        time.sleep(1)
        if state.advanced():
            published[topics[0]] = str(state.hearts()).encode()
            after = board.api("bootstrap")["chaya"]
            if after["tx"] == before["tx"] + 1:
                log("roundtrip", rx=after["rx"], tx=after["tx"])
                return
    message = "TX mismatch"
    raise RuntimeError(message)


def sessions(board, end, node, cycle=None) -> None:
    """Space sessions out; never replay missed heart sends after a host sleep."""
    browser = Path(__file__).with_name("soak_browser.mjs")
    tick = 0
    while not STOP.is_set() and time.time() < end - 180:
        started = time.time()
        try:
            for path in ("bootstrap", "wifi/config", "mqtt", "settings", "update/status"):
                start = time.monotonic()
                board.api(path)
                log("get", path=path, ms=round(1000 * (time.monotonic() - start)))
                if STOP.wait(1):
                    return
            if tick % 3 == 0:
                command = [node, str(browser), board.host]
                if tick % 2:
                    command.append("mobile")
                result = subprocess.run(command, capture_output=True, timeout=65, check=False)  # noqa: S603 - fixed script, IPv4 only
                log("browser", **json.loads(result.stdout))
        except (*NETWORK_ERRORS, subprocess.TimeoutExpired) as exc:
            log("session_error", kind=type(exc).__name__)
        if cycle and tick % 12 == 0 and not STOP.is_set() and time.time() < end - 180:
            cycle()
        tick += 1
        STOP.wait(max(0, min(started + 300, end - 180) - time.time()))


def run_pair(board: Board, end: float, node: str, folder: Path) -> None:
    """Pair temporarily, then conditionally restore and clear only our own values."""
    orig = board.api("mqtt")
    hearts = board.api("bootstrap")["chaya"]
    check_initial(orig, hearts)
    identity = orig["deviceId"]
    own, partner = secrets.token_hex(3), secrets.token_hex(3)
    require(len({own, partner, identity}) == 3, "ID collision")
    topics = ("chaya2mqtt/" + own, "chaya2mqtt/" + partner)
    state = simulator.SimulatorState()
    client = simulator.make_client(
        simulator.MQTT_USER,
        simulator.MQTT_PASS,
        topics[0],
        state,
        topic_lwt="chaya2mqtt/" + identity + "/lwt",
    )
    published = {}
    recovery = folder / "activity-pair.json"
    changed = False
    try:
        client.connect(simulator.MQTT_HOST, simulator.MQTT_PORT, keepalive=60)
        client.loop_start()
        for _ in range(50):
            if state.remote_status()[0]:
                break
            time.sleep(0.2)
        require(state.remote_status()[0] and not state.got_counter, "missing presence or occupied")
        require(not retained(client, topics), "occupied topics")
        require(orig == board.api("mqtt") and not STOP.is_set(), "config changed")
        with recovery.open("x", encoding="utf-8") as file:
            json.dump({"own": own, "partner": partner}, file)
        changed = True
        board.api("mqtt", {"pairing_id": own, "partner_id": partner})
        board.wait_pair(identity, own, partner)
        log("paired")
        rx = hearts["rx"]

        def cycle():
            nonlocal rx
            require(owns_pair(board.api("mqtt"), identity, own, partner), "ownership changed")
            rx += 1
            exchange(board, client, state, topics, published, rx)

        sessions(board, end, node, cycle)
    finally:
        try:
            if changed:
                restore(board, identity, own, partner)
                saved = retained(client, topics)
                require(saved == published, "unexpected retained data; leaving untouched")
                for topic in saved:
                    send(client, topic, b"")
                require(not retained(client, topics), "cleanup failed")
                recovery.unlink()
                log("restored")
        finally:
            state.quit_event.set()
            try:
                client.disconnect()
            finally:
                client.loop_stop()


def restore(board: Board, identity: str, own: str, partner: str) -> None:
    """Recover from transient HTTP errors, never replacing an unrelated pairing."""
    for _ in range(12):
        try:
            cfg = board.api("mqtt")
            if owns_pair(cfg, identity, "", "") and cfg["nvsOk"]:
                return
            if owns_pair(cfg, identity, own, partner):
                board.api("mqtt", {"pairing_id": "", "partner_id": ""})
                break
        except NETWORK_ERRORS:
            pass
        time.sleep(5)
    board.wait_pair(identity, "", "")


def main() -> None:
    """Follow an active soak only, reserving the last three minutes for cleanup."""
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("host", type=IPv4Address)
    parser.add_argument("log", type=Path)
    parser.add_argument("--hearts", action="store_true")
    args = parser.parse_args()
    node = shutil.which("node")
    if not node:
        parser.error("node required")
    with args.log.open(encoding="utf-8") as stream:
        first = json.loads(stream.readline())
    end = datetime.fromisoformat(first["utc"]).timestamp() + first["seconds"]
    require(first["event"] == "start" and 300 < end - time.time() <= 86400, "not active")
    signal.signal(signal.SIGTERM, lambda *_: STOP.set())
    signal.signal(signal.SIGINT, lambda *_: STOP.set())
    board = Board(str(args.host))
    log("start", hearts=args.hearts)
    if args.hearts:
        # Keep simulator console messages (topics and broker payloads) out of JSONL.
        with open(os.devnull, "w", encoding="utf-8") as sink, contextlib.redirect_stdout(sink):
            run_pair(board, end, node, args.log.parent)
    else:
        sessions(board, end, node)
    log("finished")


if __name__ == "__main__":
    main()
