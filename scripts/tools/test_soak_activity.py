"""Exercise the soak driver's pairing and send safety gates without a board."""

import unittest
from unittest.mock import Mock, call, patch

import soak_activity as activity


class ActivityTests(unittest.TestCase):
    """Check failure handling without writing real counters."""

    def setUp(self) -> None:
        """Create a temporary pairing snapshot."""
        self.cfg = {
            "deviceId": "123456",
            "pairingId": "abcdef",
            "partnerId": "000111",
            "applyPending": False,
            "nvsOk": True,
        }
        self.board = Mock()

    def test_foreign_pair(self) -> None:
        """Do not clear concurrent edits, a different device, or pending state."""
        for field in ("deviceId", "pairingId", "partnerId", "applyPending"):
            cfg = {**self.cfg, field: True}
            self.assertFalse(activity.owns_pair(cfg, "123456", "abcdef", "000111"))

    def test_restore(self) -> None:
        """Only reset the two fields owned by the test."""
        self.board.api.return_value = self.cfg
        activity.restore(self.board, "123456", "abcdef", "000111")
        self.assertEqual(
            self.board.api.call_args_list,
            [call("mqtt"), call("mqtt", {"pairing_id": "", "partner_id": ""})],
        )
        self.board.wait_pair.assert_called_once_with("123456", "", "")

    def test_history(self) -> None:
        """Refuse a nonempty history before attempting any connection."""
        cfg = {**self.cfg, "pairingId": "", "partnerId": ""}
        with self.assertRaisesRegex(RuntimeError, "history"):
            activity.check_initial(cfg, {"paired": False, "connected": True, "stats": {"total": 1}})

    def test_no_blind_retry(self) -> None:
        """An ambiguous TX timeout must not trigger a second POST."""
        before = {"chaya": {"rx": 1, "tx": 1, "connected": True, "paired": True}}
        self.board.api.side_effect = [
            before,
            {"chaya": {"rx": 2}},
            {"topicPub": "a", "topicSub": "b", "applyPending": False},
            TimeoutError,
        ]
        with (
            patch.object(activity.time, "sleep"),
            patch.object(activity.STOP, "wait", return_value=False),
            patch.object(activity, "log"),
            self.assertRaises(TimeoutError),
        ):
            activity.exchange(self.board, Mock(), Mock(), ("a", "b"), {}, 2)
        self.assertEqual(self.board.api.call_args_list.count(call("chaya/send", {})), 1)


if __name__ == "__main__":
    unittest.main()
