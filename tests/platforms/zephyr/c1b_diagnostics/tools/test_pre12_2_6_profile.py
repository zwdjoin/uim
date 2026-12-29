import tempfile
import unittest
from pathlib import Path

from pre12_2_6_multinode import validate_profile


class ProfileValidationTests(unittest.TestCase):
    def test_event_retry_profile_must_match_build(self):
        with tempfile.TemporaryDirectory() as directory:
            config = Path(directory) / ".config"
            config.write_text("CONFIG_NET_L2_IEEE802154_COMBINED_CCA=y\n"
                              "CONFIG_NET_L2_IEEE802154_CCA_EVENT_RETRY=y\n"
                              "CONFIG_NET_L2_IEEE802154_RADIO_CSMA_CA_MIN_BE=6\n")
            validate_profile("event-direct-6-fixed", config)
            with self.assertRaises(ValueError):
                validate_profile("event-direct-7-fixed", config)
            for profile in ("event-direct-6-paced", "event-direct-6-trace",
                            "event-direct-6-priority", "event-direct-verified"):
                with self.assertRaises(ValueError):
                    validate_profile(profile, config)


if __name__ == "__main__":
    unittest.main()
