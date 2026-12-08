# CI policy

Every PR and main push still receives a lightweight C1 verification check, preserving the check name for branch protection. A shared, tested classifier skips expensive native/ESP32/WASM/browser builds only when every changed path is a known repository-only Markdown document. Unknown, mixed, packaged documentation (including the license and hardware runbook), workflow, build script, asset, code or test changes require a full build. Renames are classified as deletion plus addition. PRs use the merge base; pushes use the before/after commits. Missing history, empty diffs or manual dispatch require full verification.

Pages uses the same classification and does not redeploy for repository-only documentation. A manual workflow dispatch always runs full verification/deployment; use it to recover a failed deployment. A skipped full build is not a claim that firmware, browser or physical tests were rerun. If additional Markdown files are packaged or used as build inputs, add them to PACKAGED_DOCS before relying on the classifier.

Test classifier locally: `python3 -m unittest discover -s tests -p ci_scope_test.py`.
