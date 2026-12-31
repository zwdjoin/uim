import unittest
from pre12_2_4_air_analyze import parse_air


class AirTests(unittest.TestCase):
    def test_short_address_fragment_and_ack(self):
        log = ("b/radio: UIM_AIR_RX 0078619801feca02000100c4680005aa\n"
               "a/radio: UIM_AIR_RX 00050200010000\n")
        data = parse_air(log)
        self.assertEqual(data["groups"][0]["fragments"], [{"dsn": 1, "offset": 0}])
        self.assertEqual(data["events"][1]["type"], "ack")

    def test_malformed_is_ignored(self):
        self.assertEqual(parse_air("a/radio: UIM_AIR_RX 00")["events"], [])
