import tempfile
import unittest
from pathlib import Path

from pre12_2_6_multinode import rx_status, validate_profile


class ProfileValidationTests(unittest.TestCase):
    def test_rx_status_rejects_errors_and_wrong_mode(self):
        text = "C1B_MULTI_RX_MODE thread\nC1B_MULTI_RX_ERRORS count=0\nC1B_MULTI_DONE role=1"
        self.assertTrue(rx_status(text, True)["valid"])
        self.assertFalse(rx_status(text, False)["valid"])
        self.assertFalse(rx_status(text.replace("count=0", "count=2"), True)["valid"])
        self.assertFalse(rx_status(text.replace("C1B_MULTI_DONE", ""), True)["valid"])
        self.assertFalse(rx_status("", True)["valid"])
        self.assertTrue(rx_status("historical trace", False)["valid"])

    def test_event_retry_profile_must_match_build(self):
        with tempfile.TemporaryDirectory() as directory:
            config = Path(directory) / ".config"
            config.write_text("CONFIG_NET_L2_IEEE802154_COMBINED_CCA=y\n"
                              "CONFIG_NET_L2_IEEE802154_CCA_EVENT_RETRY=y\n"
                              "CONFIG_NET_L2_IEEE802154_RADIO_CSMA_CA_MIN_BE=6\n"
                              "CONFIG_NET_L2_IEEE802154_RADIO_CSMA_CA_MAX_BE=8\n")
            validate_profile("event-direct-6-fixed", config)
            with self.assertRaises(ValueError):
                validate_profile("event-direct-7-fixed", config)
            for profile in ("event-direct-6-paced", "event-direct-6-trace",
                            "event-direct-6-priority", "event-direct-verified"):
                with self.assertRaises(ValueError):
                    validate_profile(profile, config)


if __name__ == "__main__":
    unittest.main()
