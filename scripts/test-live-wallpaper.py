"""Offline regression tests for Pers wallpaper animation and native backends."""
import importlib.util
import json
from pathlib import Path
import tempfile
import sys
import unittest
from unittest.mock import patch
import xml.etree.ElementTree as ET

from PIL import Image, ImageDraw

sys.dont_write_bytecode = True
ROOT = Path(__file__).resolve().parents[1]
spec = importlib.util.spec_from_file_location("motion", ROOT / "overlay/usr/share/pers/live-wallpaper.py")
motion = importlib.util.module_from_spec(spec)
spec.loader.exec_module(motion)


class MotionTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.tmp = tempfile.TemporaryDirectory()
        cls.base = Path(cls.tmp.name)
        motion.WALLPAPERS = cls.base / "wallpapers"
        motion.BACKGROUNDS = cls.base / "backgrounds"
        motion.CACHE = cls.base / "cache"
        motion.CONFIG = cls.base / "config"
        motion.BACKGROUNDS.mkdir()
        image = Image.new("RGB", (1920, 1080), "#10152d")
        draw = ImageDraw.Draw(image)
        draw.ellipse((300, 240, 1500, 740), fill="#6c699b")
        draw.rectangle((125, 160, 650, 400), fill="#d3cdfa")
        for name in motion.NAMES:
            image.save(motion.BACKGROUNDS / (name + ".png"))
        cls.original = motion.source("PersMilkyWay")
        cls.original_bytes = cls.original.read_bytes()
        cls.directory = motion.frames("PersMilkyWay")

    @classmethod
    def tearDownClass(cls):
        cls.tmp.cleanup()

    def test_collection(self):
        for name in motion.NAMES:
            self.assertEqual(motion.name_for(motion.source(name).as_uri()), name)
        self.assertIsNone(motion.name_for(str(self.base / "custom.png")))
        self.assertIsNone(motion.name_for(str(motion.WALLPAPERS / "PersFake" / "a.jpg")))
        self.assertIsNone(motion.name_for(str(motion.CACHE / "Pers" / ".." / "custom")))

    def test_loop(self):
        self.assertEqual(len(list(self.directory.glob("*.jpg"))), motion.FRAME_COUNT)
        self.assertNotEqual((self.directory / "00.jpg").read_bytes(),
                            (self.directory / "12.jpg").read_bytes())
        self.assertEqual(self.original.read_bytes(), self.original_bytes)
        loop = ET.parse(self.directory / "loop.xml")
        transitions = loop.findall("transition")
        self.assertEqual(len(transitions), motion.FRAME_COUNT)
        self.assertEqual(transitions[-1].findtext("to"), str(self.directory / "00.jpg"))
        self.assertEqual(motion.frames("PersMilkyWay"), self.directory)

    def test_pause_resume_and_custom(self):
        frame = motion.desired(str(self.original), True, "cosmic", 9)
        self.assertEqual(frame, self.directory / "09.jpg")
        self.assertEqual(motion.desired(str(frame), False, "cosmic", 9), self.original)
        self.assertEqual(motion.desired(frame.as_uri(), False, "gnome", 9), self.original)
        self.assertIsNone(motion.desired(str(self.original), False, "xfce", 1))
        self.assertIsNone(motion.desired("/home/user/my-wallpaper.jpg", True, "xfce", 0))

    def test_gnome(self):
        values = {"picture-uri": self.original.as_uri(), "picture-uri-dark": "file:///custom.jpg"}
        def command(*args):
            if args[1] == "get":
                return repr(values[args[3]])
            values[args[3]] = args[4]
        with patch.object(motion, "command", side_effect=command):
            motion.gnome(True, 0)
            self.assertEqual(values["picture-uri"], (self.directory / "loop.xml").as_uri())
            self.assertEqual(values["picture-uri-dark"], "file:///custom.jpg")
            motion.gnome(False, 0)
            self.assertEqual(values["picture-uri"], self.original.as_uri())

    def test_xfce(self):
        values = {"/backdrop/screen0/monitor0/workspace0/last-image": str(self.original),
                  "/backdrop/screen0/monitor1/workspace0/last-image": "/custom.jpg"}
        def command(*args):
            if "-l" in args:
                return "\n".join(values)
            if "-s" in args:
                values[args[4]] = args[6]
            else:
                return values[args[4]]
        with patch.object(motion, "command", side_effect=command):
            motion.xfce(True, 5)
            self.assertEqual(list(values.values()), [str(self.directory / "05.jpg"), "/custom.jpg"])
            motion.xfce(False, 5)
            self.assertEqual(list(values.values()), [str(self.original), "/custom.jpg"])

    def test_cosmic(self):
        directory = motion.CONFIG / "cosmic/com.system76.CosmicBackground/v1"
        directory.mkdir(parents=True)
        other = ', filter_by_theme: false, scaling_mode: Zoom)'
        config = directory / "all"
        config.write_text('(output: "all", source: Path(' + json.dumps(str(self.original)) + ')' + other)
        custom = directory / "DP-1"
        custom.write_text('(source: Path("/custom.jpg"))')
        motion.cosmic(True, 2)
        self.assertIn(str(self.directory / "02.jpg"), config.read_text())
        self.assertTrue(config.read_text().endswith(other))
        self.assertEqual(custom.read_text(), '(source: Path("/custom.jpg"))')
        motion.cosmic(False, 2)
        self.assertIn(str(self.original), config.read_text())

    def test_gamemode_and_plasma(self):
        with patch.object(motion, "command", return_value="i 2"):
            self.assertTrue(motion.gaming())
        with patch.object(motion, "command", return_value="i 0"):
            self.assertFalse(motion.gaming())
        with patch.object(motion, "command") as cmd:
            motion.plasma(True, 0)
            script = cmd.call_args.args[-1]
            self.assertIn('const enabled = true', script)
            self.assertIn('ir.perslinux.motion', script)
            motion.plasma(False, 0)
            self.assertIn('const enabled = false', cmd.call_args.args[-1])


if __name__ == "__main__":
    unittest.main()
