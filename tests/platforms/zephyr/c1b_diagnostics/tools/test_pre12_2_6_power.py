import unittest
from pre12_2_6_power import estimate
from pre12_2_6_collect import repeat_label


class PowerTest(unittest.TestCase):
    def test_scenario_units(self):
        data = {"repeat_test": {"0-fault0": [{"passed": True, "nodes": {"A": {
            "scheduler_active_s": 1, "scheduler_idle_s": 1, "received": 2}}}]}}
        self.assertEqual(repeat_label(56, False), "0-fault0")
        for size in (56, 512, 1080):
            label = repeat_label(size, True)
            sample = {"repeat_test": {label: data["repeat_test"]["0-fault0"]}}
            self.assertIn(label, estimate(sample)["repeat_test"])
        result = estimate(data)["repeat_test"]["0-fault0"]
        self.assertAlmostEqual(result["cpu_only_mj"]["mean"], 9.90948)
        self.assertAlmostEqual(result["continuous_rx_radio_component_mj"]["mean"], 39.18)


if __name__ == "__main__":
    unittest.main()
