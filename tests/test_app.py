"""The app window's server: who may ask, and the requests that need no engine. Run: python -m unittest discover tests"""
import http.client
import json
import os
import sys
import tempfile
import threading
import time
import unittest
import zipfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
HOME = tempfile.TemporaryDirectory()
os.environ["EE2N_HOME"] = HOME.name
sys.path.insert(0, str(ROOT))

from ee2native import bundle, jobs  # noqa: E402
from ee2native.project import Project  # noqa: E402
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

    def finish(self):
        for _ in range(100):
            job = self.api("job")
            if job["state"] != "running":
                return job
            time.sleep(0.1)
        self.fail("The job does not end.")

    def test_a_project_from_the_website(self):
        """It arrives with the program alone. The disc that is added later has to be the right one."""
        disc, file = ROOT / "tests" / "loader" / "disc", Path(HOME.name) / "loader.zip"
        job = jobs.Job("test")
        Project.whole_disc = False
        try:
            first = Project.create(job, disc, "Loader")
        finally:
            Project.whole_disc = True
        self.assertEqual(sorted(p.name for p in (first.dir / "disc").iterdir()),
                         ["LOADER.ELF", "SECOND.ELF", "SYSTEM.CNF", "THIRD.ELF"])
        first.data.update(names={"00100000": "start_here"}, candidates=["disc/SECOND.ELF"])
        first.rename(0x100200, "another")
        bundle.save(first, file)
        first.delete()

        self.api("start", what="new", source=str(file), make=False)
        self.assertEqual(self.finish()["state"], "done")
        project = self.api("project", slug="loader")
        self.assertEqual((project["name"], project["partial"], project["program"]), ("Loader", True, "LOADER.ELF"))
        self.assertEqual(Project("loader").data["names"], {"00100000": "start_here", "00100200": "another"})
        self.api("start", what="disc", slug="loader", source=str(ROOT / "demo"))
        self.assertIn("another disc", self.finish()["error"])
        self.api("start", what="disc", slug="loader", source=str(disc))
        self.assertEqual(self.finish()["state"], "done")
        self.assertEqual({p.name for p in (Project("loader").dir / "disc").iterdir()}, {p.name for p in disc.iterdir()})
        self.assertFalse(self.api("project", slug="loader")["partial"])
        self.api("delete", slug="loader")

    def test_a_damaged_project_file(self):
        good = {"name": "x", "program": "disc/P.ELF"}
        for name, data, extra in (("outside", good, "disc/../../out.txt"), ("program", {**good, "program": "../../x"}, None),
                                  ("fix", {**good, "fixes": [{"kind": "ret0", "addr": "0", "handler": "", "note": ""}]}, None),
                                  ("name", {**good, "names": {"00100000": "a;b"}}, None), ("text", [1], None)):
            file = Path(HOME.name) / f"{name}.zip"
            with zipfile.ZipFile(file, "w") as out:
                out.writestr("project.json", json.dumps(data))
                out.writestr("disc/P.ELF", (ROOT / "demo" / "demo.elf").read_bytes())
                if extra:
                    out.writestr(extra, "x")
            self.api("start", what="new", source=str(file), make=False)
            self.assertIn("damaged", self.finish()["error"], name)
        self.assertEqual(self.api("state")["projects"], [])

    def test_a_project(self):
        self.api("start", what="new", source=str(ROOT / "demo" / "demo.elf"), name="Test <b>", make=False)
        job = self.finish()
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
