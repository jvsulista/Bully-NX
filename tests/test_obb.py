import tempfile
import unittest
import zlib
from pathlib import Path
from tools.check_obb import check

class OBBTest(unittest.TestCase):
    def test_exact_crc_and_size(self):
        with tempfile.TemporaryDirectory() as root:
            p = Path(root) / "sample.obb"
            data = b"test asset"
            p.write_bytes(data)
            crc = zlib.crc32(data)
            self.assertTrue(check(p, len(data), crc)["matches_archive"])
            self.assertFalse(check(p, len(data), crc ^ 1)["matches_archive"])
            self.assertFalse(check(p, len(data)+1, crc)["matches_archive"])
