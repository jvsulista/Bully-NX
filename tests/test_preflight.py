import tempfile
import unittest
import zipfile
from pathlib import Path
from tools.preflight import elf32, inspect_apk, inspect_rars, inspect_obbs, OBBS

class Preflight(unittest.TestCase):
    def test_bad_elf(self):
        self.assertTrue(elf32(b"bad")["errors"])

    def test_zip_and_missing_volumes(self):
        with tempfile.TemporaryDirectory() as tmp:
            p = Path(tmp)
            apk = p / "fake.apk"
            with zipfile.ZipFile(apk, "w") as z:
                z.writestr("AndroidManifest.xml", b"test")
                z.writestr("classes.dex", b"test")
                z.writestr("lib/armeabi-v7a/libBully.so", b"test")
            r = inspect_apk(apk)
            self.assertTrue(r["crc_ok"])
            self.assertTrue(r["libraries"]["lib/armeabi-v7a/libBully.so"]["errors"])
            self.assertEqual(len(inspect_rars(p)["missing"]), 5)
            with zipfile.ZipFile(p / OBBS[0], "w") as z:
                z.writestr("asset", b"sample")
            obb = inspect_obbs(p)
            self.assertTrue(obb[OBBS[0]]["zip_crc_ok"])
            self.assertFalse(obb[OBBS[1]]["present"])

if __name__ == "__main__":
    unittest.main()
