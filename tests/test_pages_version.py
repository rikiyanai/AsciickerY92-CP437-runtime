import importlib.util
import re
import sys
import tempfile
import unittest
from pathlib import Path
from unittest.mock import patch

ROOT = Path(__file__).resolve().parents[1]
spec = importlib.util.spec_from_file_location("solo_pages", ROOT / "scripts/solo_pages.py")
solo_pages = importlib.util.module_from_spec(spec)
spec.loader.exec_module(solo_pages)


class PagesVersionTest(unittest.TestCase):
    def test_server_only_update_changes_browser_and_worker_cache_identity(self):
        with tempfile.TemporaryDirectory() as temp:
            web = Path(temp)
            (web / "map-packs").mkdir()
            (web / "index.html").write_text('<head></head><script>window.__akBuildVersion = "0123456789abcdef";</script><script src="index.js?v=0123456789abcdef"></script>')
            for name in ("index.wasm", "index.data", "map-catalog.js", "map-packs/manifest.json",
                         "solo-server.js", "solo-server.wasm", "solo.js", "solo-worker.js"):
                (web / name).write_bytes(b"x")
            (web / "index.js").write_text('{"filename":"assets/a3d/map.a3d","start":0,"end":1}')
            def run():
                with patch.object(sys, "argv", ["solo_pages.py", str(web)]):
                    solo_pages.main()
                return (web / "index.html").read_text()
            first = run()
            self.assertEqual(first, run(), "unchanged finishing must be idempotent")
            (web / "solo-server.wasm").write_bytes(b"new authoritative server")
            second = run()
            self.assertNotEqual(first, second)
            version = re.search(r'window\.__akBuildVersion = "([0-9a-f]{16})"', second).group(1)
            self.assertIn("index.js?v=" + version, second)
            self.assertEqual(second.count('<script src="solo.js"></script>'), 1)


if __name__ == "__main__":
    unittest.main()
