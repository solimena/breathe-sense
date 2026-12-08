import importlib.util
from pathlib import Path
import unittest
from unittest.mock import patch
import subprocess

spec = importlib.util.spec_from_file_location(
    "ci_scope", Path(__file__).resolve().parents[1] / "tools/ci_scope.py")
scope = importlib.util.module_from_spec(spec)
spec.loader.exec_module(scope)

class ScopeTest(unittest.TestCase):
    def test_docs(self):
        self.assertTrue(scope.docs_only(["README.md", "docs/science/research.md"]))
    def test_packaged_and_unknown(self):
        for p in ["LICENSE", "LICENSE.md", "NOTICE", "LICENSING.md",
                  "THIRD_PARTY_NOTICES.md", "CITATION.cff", "docs/C1_HARDWARE.md",
                  "licenses/third-party/upstream.md", "docs/assets/example.svg",
                  "tools/build-web.sh", "web/app.mjs", "core/breathe.cpp",
                  ".github/workflows/c1.yml", "tests/browser.mjs"]:
            with self.subTest(path=p):
                self.assertFalse(scope.docs_only(["README.md", p]))
        self.assertFalse(scope.docs_only([]))
    def test_manual_and_failed_diff(self):
        self.assertTrue(scope.needs_build("workflow_dispatch", "a", "b"))
        self.assertTrue(scope.needs_build("push", "", "b"))
        with patch.object(scope, "git", side_effect=subprocess.CalledProcessError(1, "git")):
            self.assertTrue(scope.needs_build("push", "a", "b"))
    def test_pr_merge_base(self):
        with patch.object(scope, "git", side_effect=[b"ancestor\n", b"README.md\0"] ) as g:
            self.assertFalse(scope.needs_build("pull_request", "base", "head"))
            g.assert_any_call("diff", "--no-renames", "--name-only", "-z",
                              "ancestor", "head", "--")
    def test_push_mixed(self):
        with patch.object(scope, "git", return_value=b"README.md\0LICENSE.md\0"):
            self.assertTrue(scope.needs_build("push", "base", "head"))
