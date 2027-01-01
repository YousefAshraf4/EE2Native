"""The app window's server: who may ask, and the requests that need no engine. Run: python -m unittest discover tests"""
import http.client
import json
import os
import sys
import tempfile
import threading
import time
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
HOME = tempfile.TemporaryDirectory()
os.environ["EE2N_HOME"] = HOME.name
sys.path.insert(0, str(ROOT))

from ee2native.server import Server  # noqa: E402


class AppWindow(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.server = Server(0)
        cls.port = cls.server.server_address[1]
        threading.Thread(target=cls.server.serve_forever, daemon=True).start()

    @classmethod
    def tearDownClass(cls):
        cls.server.shutdown()
        cls.server.server_close()
        HOME.cleanup()

    def ask(self, path, body=None, **headers):
        connection = http.client.HTTPConnection("127.0.0.1", self.port, timeout=30)
        connection.request("GET" if body is None else "POST", path, body, headers)
        answer = connection.getresponse()
        data = answer.read()
        connection.close()
        return answer.status, data

    def api(self, request, expect=200, **options):
        status, data = self.ask("/api/" + request, json.dumps(options), **{"X-EE2Native-Key": self.server.key})
        data = json.loads(data)
        self.assertEqual(status, expect, data)
        return data.get("result", data.get("error"))

    def test_only_the_page_may_ask(self):
        key = self.server.key
        self.assertEqual(self.ask("/")[0], 403)
        self.assertEqual(self.ask("/?key=wrong")[0], 403)
        self.assertEqual(self.ask(f"/?key={key}")[0], 200)
        self.assertEqual(self.ask(f"/?key={key}", Host="evil.example")[0], 403)
        self.assertEqual(self.ask("/api/state", "{}")[0], 403)
        self.assertEqual(self.ask("/api/state", "{}", **{"X-EE2Native-Key": key, "Host": "evil.example"})[0], 403)
        self.assertEqual(self.ask("/api/__init__", "{}", **{"X-EE2Native-Key": key})[0], 404)
        self.assertEqual(self.ask(f"/../project.py?key={key}")[0], 404)

    def test_files_of_the_page(self):
        for name in ("app.js", "style.css"):
            self.assertEqual(self.ask("/" + name)[0], 200)

    def test_choosing_a_file(self):
        found = self.api("browse", path=str(ROOT / "demo"))
        self.assertIn("demo.elf", [f["name"] for f in found["files"]])
        self.assertTrue(found["parent"])
        self.api("browse", 400, path=str(ROOT / "no such folder"))

    def test_a_project(self):
        self.api("start", what="new", source=str(ROOT / "demo" / "demo.elf"), name="Test <b>", make=False)
        for _ in range(100):
            job = self.api("job")
            if job["state"] != "running":
                break
            time.sleep(0.1)
        self.assertEqual((job["state"], job["project"]), ("done", "test-b"), job)
        self.assertEqual([p["name"] for p in self.api("state")["projects"]], ["Test <b>"])
        self.assertEqual(self.api("project", slug="test-b")["steps"]["analyzed"], False)
        self.api("functions", 400, slug="test-b")
        self.api("read_source", 400, slug="test-b", path="../../../project.json")
        self.api("project", 400, slug="../test-b")
        self.api("add_patch", 400, slug="test-b", addr="not a number", value="0")
        self.api("delete", slug="test-b")
        self.assertEqual(self.api("state")["projects"], [])


if __name__ == "__main__":
    unittest.main()
