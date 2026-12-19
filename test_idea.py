import os
import pty
import select
import subprocess
import tempfile
import unittest
from pathlib import Path
from urllib.parse import parse_qs, urlsplit


class IdeaTests(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root = Path(tmp.name).resolve() / "Projects 🚀 & C++"

    def invoke(self, answers, *args):
        return subprocess.run(
            [".build/idea-test", "--root", self.root, *args],
            input=answers, capture_output=True, text=True, check=True, timeout=10
        ).stdout

    def test_git_and_url(self):
        concept = "Papers 📚 & C++ #1\n100% ?path=/tmp&prompt=x"
        output = self.invoke("\n", "--name", "pdf-sort", concept)
        target = self.root / "pdf-sort"
        actual = subprocess.check_output(
            ["git", "-C", target, "rev-parse", "--show-toplevel"], text=True
        ).strip()
        self.assertEqual(actual, str(target))
        url = urlsplit(output.splitlines()[-1])
        self.assertEqual((url.scheme, url.netloc), ("codex", "new"))
        self.assertEqual(parse_qs(url.query), {"path": [actual], "prompt": [concept]})

    def test_terminal_editing(self):
        master, slave = pty.openpty()
        self.addCleanup(os.close, master)
        self.addCleanup(os.close, slave)
        proc = subprocess.Popen(
            [".build/idea-test", "--root", self.root, "--name", "tool"],
            stdin=slave, stdout=slave, stderr=slave,
            env=dict(os.environ, TERM="xterm-256color", LC_ALL="en_US.UTF-8"),
        )
        self.addCleanup(proc.wait)
        self.addCleanup(proc.kill)

        def expect(marker):
            output = bytearray()
            while marker not in output:
                self.assertTrue(select.select([master], [], [], 5)[0], output)
                output.extend(os.read(master, 4096))
            return bytes(output)

        expect(b"build? ")
        # Move around a Unicode character, insert a line break and edit both lines.
        os.write(master, "A📚C\x1b[D\x1b[D\x1b[CB\x05\x1b\rxyz\x1b[A!\x1b[B?\r".encode())
        expect(b"Cancel ")
        os.write(master, b"\x1b[A\x1b[A\x1b[B\r")
        expect(b"blank to cancel): ")
        # Recall the proposed name and edit both ends.
        os.write(master, b"\x1b[A\x01my-\x05s\x1b[Hnew-\x1b[F-2\r")
        expect(b"Cancel ")
        os.write(master, b"\r")
        output = expect(b"&prompt=")
        self.assertEqual(proc.wait(timeout=5), 0)
        while not output.endswith(b"\n"):
            output += expect(b"\n")
        url = urlsplit(output.decode().splitlines()[-1])
        self.assertEqual(parse_qs(url.query)["prompt"], ["A📚B!C\nxyz?"])
        self.assertTrue((self.root / "new-my-tools-2/.git").is_dir())

    def test_default(self):
        env = os.environ.copy()
        env.pop("IDEA_ROOT", None)
        output = subprocess.check_output(
            [".build/idea", "--name", "idea-path-test", "test"],
            input="q\n", text=True, env=env
        )
        self.assertIn(str(Path.home() / "Projects/idea-path-test"), output)

    def test_environment_and_override(self):
        env = dict(os.environ, IDEA_ROOT=str(self.root))
        for args, parent in [([], self.root), (["--root", self.root / "other"], self.root / "other")]:
            output = subprocess.check_output(
                [".build/idea", *args, "--name", "demo", "--no-open", "test"],
                input="y\n", text=True, env=env
            )
            self.assertIn("Created repository: " + str(parent / "demo"), output)
            self.assertTrue((parent / "demo/.git").is_dir())

    def test_english_prompts(self):
        output = self.invoke("Sort papers\nq\n", "--name", "paper-sort")
        for text in ("What would you like to build?", "Repository path:", "[Y] Create", "Canceled."):
            self.assertIn(text, output)

    def test_edit(self):
        output = self.invoke("Concept\ne\nnew-name\ny\n", "--name", "old", "--no-open")
        self.assertTrue((self.root / "new-name/.git").is_dir())
        self.assertFalse((self.root / "old").exists())
        self.assertNotIn("codex://", output)

    def test_cancel(self):
        for answer in ("q\n", "", "wrong\nq\n"):
            self.invoke(answer, "--name", "cancel", "test")
            self.assertFalse(self.root.exists())

    def test_collision(self):
        taken = self.root / "taken"
        taken.mkdir(parents=True)
        self.invoke("free\ny\n", "--name", "taken", "test")
        self.assertEqual(list(taken.iterdir()), [])
        self.assertTrue((self.root / "free/.git").is_dir())

    def test_invalid(self):
        for name in ("../escape", ".git", "bad--name", "-bad", "a" * 81):
            output = self.invoke("\n", "--name", name, "test")
            self.assertIn("up to 80", output)
            self.assertFalse(self.root.exists())
