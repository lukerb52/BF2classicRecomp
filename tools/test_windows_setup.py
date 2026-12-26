"""Regression checks for Windows disc setup, hardware auto-tune, and INI I/O."""

import hashlib
from pathlib import Path
import tempfile
import unittest
from unittest.mock import patch

from tools import windows_setup


class WindowsSetupTests(unittest.TestCase):
    def setUp(self):
        scratch = tempfile.TemporaryDirectory()
        self.addCleanup(scratch.cleanup)
        root = Path(scratch.name)
        self.source = root / "disc"
        self.install = root / "install"
        self.source.mkdir()
        self.install.mkdir()
        for name in ("Data", "media"):
            directory = self.source / name
            directory.mkdir()
            (directory / "sample.dat").write_bytes(b"disc content")
        image = b"synthetic executable"
        (self.source / "default.xbe").write_bytes(image)
        digest = patch.object(windows_setup, "XBE_SHA256", hashlib.sha256(image).hexdigest())
        digest.start()
        self.addCleanup(digest.stop)

    def test_folder_import_preserves_existing_install_on_repeat(self):
        (self.source / "settings.txt").write_text("outside the disc layout")
        progress = []
        windows_setup.import_disc(self.source, self.install, progress.append)
        imported = self.install / "game_files"
        self.assertTrue(windows_setup.has_game_files(imported))
        self.assertFalse((imported / "settings.txt").exists())
        self.assertEqual(progress[-1], 1.0)
        (imported / "keep.txt").touch()
        windows_setup.import_disc(self.source, self.install)
        self.assertTrue((imported / "keep.txt").exists())

    def test_failed_copy_leaves_no_partial_install(self):
        with patch.object(windows_setup.shutil, "copyfile", side_effect=OSError("copy failed")):
            with self.assertRaisesRegex(OSError, "copy failed"):
                windows_setup.import_disc(self.source, self.install)
        self.assertEqual(list(self.install.iterdir()), [])

    def test_wrong_build_leaves_no_partial_install(self):
        (self.source / "default.xbe").write_bytes(b"another build")
        with self.assertRaisesRegex(windows_setup.SetupError, "different Xbox executable"):
            windows_setup.import_disc(self.source, self.install)
        self.assertEqual(list(self.install.iterdir()), [])

    def test_unsafe_path_components_are_rejected(self):
        for component in ("..", "..\\outside", "AUX", "script:stream", "name."):
            with self.subTest(component=component), self.assertRaises(windows_setup.SetupError):
                windows_setup.checked_path(("Data", component))

    def test_detect_hardware_schema(self):
        hw = windows_setup.detect_hardware()
        for key in ("cpu_name", "cpu_cores", "cpu_threads", "primary_gpu",
                    "primary_vram_mb", "primary_is_discrete", "has_hybrid_gpu",
                    "ram_gb", "screen_w", "screen_h", "refresh_hz"):
            self.assertIn(key, hw)
        self.assertGreaterEqual(hw["cpu_cores"], 1)
        self.assertGreaterEqual(hw["cpu_threads"], hw["cpu_cores"])
        self.assertGreater(hw["screen_w"], 0)
        self.assertGreater(hw["screen_h"], 0)

    def test_recommend_settings_tiers(self):
        # i5-6200U + GeForce 940M -> PERFORMANCE HD (2x exact, 16x AF)
        rec_940m = windows_setup.recommend_settings({
            "cpu_cores": 2, "cpu_threads": 4,
            "primary_gpu": "NVIDIA GeForce 940M", "primary_vram_mb": 2010,
            "primary_is_discrete": True, "screen_w": 1920, "screen_h": 1080,
        })
        self.assertEqual(rec_940m["tier"], "PERFORMANCE")
        self.assertEqual(rec_940m["settings"]["res_scale"], 2)
        self.assertEqual(rec_940m["settings"]["occlusion_mode"], "exact")
        self.assertEqual(rec_940m["settings"]["anisotropy"], 16)
        self.assertEqual(rec_940m["settings"]["fps_limit"], 60)
        self.assertEqual(rec_940m["settings"]["audio_buffer_count"], 12)

        # Integrated Intel UHD 620 -> PERFORMANCE (1x exact)
        rec_igpu = windows_setup.recommend_settings({
            "cpu_cores": 4, "cpu_threads": 8,
            "primary_gpu": "Intel(R) UHD Graphics 620", "primary_vram_mb": 128,
            "primary_is_discrete": False, "screen_w": 1366, "screen_h": 768,
        })
        self.assertEqual(rec_igpu["tier"], "PERFORMANCE")
        self.assertEqual(rec_igpu["settings"]["res_scale"], 1)
        self.assertEqual(rec_igpu["settings"]["occlusion_mode"], "exact")

        # GTX 1650 4 GB -> BALANCED
        rec_bal = windows_setup.recommend_settings({
            "cpu_cores": 6, "cpu_threads": 12,
            "primary_gpu": "NVIDIA GeForce GTX 1650", "primary_vram_mb": 4096,
            "primary_is_discrete": True, "screen_w": 1920, "screen_h": 1080,
        })
        self.assertEqual(rec_bal["tier"], "BALANCED")
        self.assertEqual(rec_bal["settings"]["res_scale"], 2)
        self.assertEqual(rec_bal["settings"]["occlusion_mode"], "exact")

        # RX 6650 XT 8 GB -> HIGH
        rec_high = windows_setup.recommend_settings({
            "cpu_cores": 8, "cpu_threads": 16,
            "primary_gpu": "AMD Radeon RX 6650 XT", "primary_vram_mb": 8192,
            "primary_is_discrete": True, "screen_w": 2560, "screen_h": 1440,
        })
        self.assertEqual(rec_high["tier"], "HIGH")
        self.assertEqual(rec_high["settings"]["res_scale"], 3)

        # RTX 4080 16 GB -> ULTRA
        rec_ultra = windows_setup.recommend_settings({
            "cpu_cores": 8, "cpu_threads": 16,
            "primary_gpu": "NVIDIA GeForce RTX 4080", "primary_vram_mb": 16384,
            "primary_is_discrete": True, "screen_w": 3840, "screen_h": 2160,
        })
        self.assertEqual(rec_ultra["tier"], "ULTRA")
        self.assertEqual(rec_ultra["settings"]["res_scale"], 4)

    def test_ini_roundtrip_preserves_comments_and_sections(self):
        ini = self.install / "bf2_recomp.ini"
        ini.write_text(
            "; User header comment\n"
            "[Graphics]\n"
            "res_scale=2\n"
            "\n"
            "[Controls]\n"
            "mouse_sens=1.75\n"
            "\n"
            "[Audio]\n"
            "volume=85\n"
            "\n"
            "[Network]\n"
            "player_name=Rex\n",
            encoding="utf-8",
        )
        windows_setup.save_ini_settings(ini, {
            "res_scale": 1,
            "fullscreen": 1,
            "window_width": 1600,
            "window_height": 900,
            "occlusion_mode": "conservative",
            "fps_limit": 60,
            "audio_buffer_count": 12,
            "audio_hrtf": 0,
        })
        text = ini.read_text(encoding="utf-8")
        self.assertIn("; User header comment", text)
        self.assertIn("mouse_sens=1.75", text)
        self.assertIn("player_name=Rex", text)
        self.assertIn("volume=85", text)

        loaded = windows_setup.load_ini_settings(ini)
        self.assertEqual(loaded["res_scale"], 1)
        self.assertEqual(loaded["fullscreen"], 1)
        self.assertEqual(loaded["window_width"], 1600)
        self.assertEqual(loaded["window_height"], 900)
        self.assertEqual(loaded["occlusion_mode"], "conservative")
        self.assertEqual(loaded["fps_limit"], 60)
        self.assertEqual(loaded["audio_buffer_count"], 12)
        self.assertEqual(loaded["audio_hrtf"], 0)
