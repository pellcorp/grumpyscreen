"""Bypass protocol checks for the simulated AFC and Happy Hare printers."""
import unittest
from unittest.mock import patch

from moonsim import klipper, mmu
from moonsim.state import GcodeError


class BypassTest(unittest.IsolatedAsyncioTestCase):
    async def test_afc_virtual_sensor_sets_explicit_mode(self):
        state = {
            "AFC": {"current_load": None, "bypass_state": False},
            "filament_switch_sensor virtual_bypass": {"enabled": False, "filament_detected": False},
        }
        with patch.object(mmu, "STATE", state):
            self.assertIn("filament_switch_sensor virtual_bypass", mmu.objects())
            for enabled in (1, 1, 0):
                self.assertTrue(await mmu.handle_afc(klipper.Cmd(
                    "SET_FILAMENT_SENSOR SENSOR=virtual_bypass ENABLE=%d" % enabled)))
                self.assertEqual(state["AFC"]["bypass_state"], bool(enabled))
                self.assertEqual(state["filament_switch_sensor virtual_bypass"],
                                 dict(enabled=bool(enabled), filament_detected=bool(enabled)))
            state["AFC"]["current_load"] = "lane1"
            with self.assertRaises(GcodeError):
                await mmu.handle_afc(klipper.Cmd("SET_FILAMENT_SENSOR SENSOR=virtual_bypass ENABLE=1"))
            self.assertFalse(state["AFC"]["bypass_state"])

    async def test_hh_selects_bypass_and_returns_without_loading(self):
        state = {"mmu": {"tool": 1, "gate": 2, "filament": "Unloaded", "has_bypass": True,
                         "num_gates": 3, "ttg_map": [0, 2, 1]}}
        with patch.object(mmu, "STATE", state):
            await mmu.handle_hh(klipper.Cmd("MMU_SELECT BYPASS=1"))
            self.assertEqual((state["mmu"]["tool"], state["mmu"]["gate"]), (-2, -2))
            await mmu.handle_hh(klipper.Cmd("MMU_SELECT GATE=2"))
            self.assertEqual((state["mmu"]["tool"], state["mmu"]["gate"]), (1, 2))
            self.assertEqual(state["mmu"]["filament"], "Unloaded")
            state["mmu"]["filament"] = "Loaded"
            with self.assertRaises(GcodeError):
                await mmu.handle_hh(klipper.Cmd("MMU_SELECT BYPASS=1"))
            self.assertEqual(state["mmu"]["gate"], 2)


if __name__ == "__main__":
    unittest.main()
