"""The NES spike (nes/): GBDK's NES build can redraw tiles live, read two controllers, and keep a battery
save that survives a power cycle, run headless in jsnes (web/vendor/jsnes). Skipped without Node."""
import json
import shutil
import subprocess
import unittest

from game import ROOT

NODE = shutil.which("node")


@unittest.skipUnless(NODE, "Node.js isn't installed")
class NesSpike(unittest.TestCase):
    def test_spike(self):
        subprocess.run(["make", "-C", "nes", "-s"], check=True, cwd=ROOT, capture_output=True)
        rom = ROOT / "build" / "nes" / "spike.nes"
        header = rom.read_bytes()[:16]
        self.assertEqual(header[:4], b"NES\x1a")
        self.assertEqual((header[6] >> 4) | (header[7] & 0xF0), 2, "mapper 2 (UNROM)")
        self.assertTrue(header[6] & 0x02, "battery-backed RAM")
        out = json.loads(subprocess.run([NODE, str(ROOT / "nes" / "spike" / "run_spike.mjs"), str(rom)],
                                        capture_output=True, text=True, check=True, cwd=ROOT).stdout)
        self.assertNotIn("error", out)
        self.assertEqual(bytes(out["save"][:4]), b"TDPF")      # written to battery RAM at $6000
        self.assertEqual(out["save"][4], 1)                    # first power-on
        self.assertEqual(out["save"][5] & 0x01, 0x01)          # player 1 holding Right (GBDK's J_RIGHT)
        self.assertEqual(out["save"][6] & 0x80, 0x80)          # player 2 holding A (J_A)
        self.assertEqual(out["saveAfterReboot"][4], 2)         # the save came back after a power cycle
        self.assertEqual(out["tiles"], [1, 2, 5])              # A, the boot count (2: B), the live tile


if __name__ == "__main__":
    unittest.main()
