"""Offline regression tests for the MQTT counterpart (requires paho-mqtt 2.x)."""

import unittest
from types import SimpleNamespace
from unittest.mock import Mock, patch

import simulator


class SimulatorTests(unittest.TestCase):
    """Exercise the callbacks without connecting to a broker."""

    def setUp(self) -> None:
        """Use distinct pairing and device IDs."""
        self.state = simulator.SimulatorState()
        self.topic = "chaya2mqtt/123456"
        self.lwt = "chaya2mqtt/abcdef/lwt"
        with patch.object(simulator.mqtt, "Client", return_value=Mock()):
            self.client = simulator.make_client("", "", self.topic, self.state, topic_lwt=self.lwt)

    def deliver(self, payload: bytes, *, retained: bool = False) -> None:
        """Simulate a counter message."""
        msg = SimpleNamespace(topic=self.topic, payload=payload, retain=retained)
        self.client.on_message(self.client, None, msg)

    def test_device_presence(self) -> None:
        """Presence uses the physical ID, not the shared counter topic."""
        self.client.on_connect(self.client, None, None, 0, None)
        self.client.subscribe.assert_any_call(self.lwt, qos=1)
        self.client.subscribe.assert_any_call(self.topic, qos=1)
        msg = SimpleNamespace(topic=self.lwt, payload=b"online", retain=True)
        self.client.on_message(self.client, None, msg)
        self.assertEqual(self.state.remote_status(), (True, False))

    def test_first_live_send(self) -> None:
        """A new device has no retained TX baseline."""
        self.state.arm_counter_check()
        self.assertFalse(self.state.advanced())
        self.deliver(b"1")
        self.assertTrue(self.state.advanced())

    def test_replay_is_not_a_send(self) -> None:
        """A late replay or duplicate cannot acknowledge a new send."""
        self.deliver(b"3")
        self.state.arm_counter_check()
        self.assertFalse(self.state.advanced())
        self.deliver(b"7", retained=True)
        self.assertFalse(self.state.advanced())
        self.deliver(b"7")
        self.assertFalse(self.state.advanced())
        self.deliver(b"8")
        self.assertTrue(self.state.advanced())

    def test_failed_ack_cleanup(self) -> None:
        """A missed PUBACK must not consume a counter or leak the network loop."""
        self.state.set_lwt(b"online")
        receipt = self.client.publish.return_value
        receipt.rc = simulator.mqtt.MQTT_ERR_SUCCESS
        receipt.is_published.return_value = False
        with (
            patch.object(simulator, "make_client", return_value=self.client),
            patch.object(simulator, "SimulatorState", return_value=self.state),
        ):
            result = simulator.run_smoke("localhost", 8883, "", "", "test/out", self.topic, 1)
        self.assertEqual(result, 1)
        self.assertEqual(self.state.sent_hearts, 0)
        self.assertTrue(self.state.quit_event.is_set())
        self.client.disconnect.assert_called_once()
        self.client.loop_stop.assert_called_once()

    def test_disconnect_error_still_stops_loop(self) -> None:
        """Always join the MQTT worker even after a socket error."""
        self.client.disconnect.side_effect = OSError
        self.client.loop_start.side_effect = RuntimeError
        with (
            patch.object(simulator, "make_client", return_value=self.client),
            self.assertRaises(RuntimeError),
        ):
            simulator.run_smoke("localhost", 8883, "", "", "test/out", self.topic, 1)
        self.client.loop_stop.assert_called_once()

    def test_counter_limits(self) -> None:
        """Match the ESP decimal payload grammar and signed 32-bit upper bound."""
        for payload in (b"", b"+1", b"-1", b"1\n", b" 2", b"1_0", b"2147483648", b"00000000001"):
            self.deliver(payload)
            self.assertFalse(self.state.got_counter)
        self.deliver(b"2147483647")
        self.assertEqual(self.state.hearts(), 2147483647)


if __name__ == "__main__":
    unittest.main()
