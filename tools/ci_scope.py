#!/usr/bin/env python3
"""Fail-open build scope for GitHub Actions. Only known repository-only docs skip builds."""
import os
import subprocess
import sys

ROOT_DOCS = {"README.md", "AGENTS.md", "CONTRIBUTING.md", "CLA.md",
             ".github/pull_request_template.md"}
PACKAGED_DOCS = {"docs/C1_HARDWARE.md", "LICENSE.md", "LICENSING.md",
                 "THIRD_PARTY_NOTICES.md", "NOTICE", "CITATION.cff"}

def docs_only(paths):
    return bool(paths) and all(
        p not in PACKAGED_DOCS and
        (p in ROOT_DOCS or (p.startswith("docs/") and p.endswith(".md")))
        for p in paths
    )

def git(*args):
    return subprocess.check_output(["git", *args])

def needs_build(event, base, head):
    if event not in {"pull_request", "push"} or not base or not head:
        return True
    try:
        if event == "pull_request":
            base = git("merge-base", base, head).decode().strip()
        raw = git("diff", "--no-renames", "--name-only", "-z", base, head, "--")
        paths = [os.fsdecode(p) for p in raw.split(b"\0") if p]
        return not docs_only(paths)
    except (OSError, subprocess.CalledProcessError, UnicodeError):
        return True

if __name__ == "__main__":
    build = needs_build(os.environ.get("GITHUB_EVENT_NAME", ""),
                        os.environ.get("DIFF_BASE", ""),
                        os.environ.get("DIFF_HEAD", ""))
    value = "true" if build else "false"
    print("Full build required:", value)
    with open(os.environ["GITHUB_OUTPUT"], "a", encoding="utf-8") as output:
        output.write("build=" + value + "\n")
