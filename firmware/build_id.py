Import("env")
import os
import re
import subprocess

build_id = os.environ.get("BREATHE_BUILD_ID")
if not build_id:
    result = subprocess.run(["git", "rev-parse", "--short=12", "HEAD"], capture_output=True, text=True)
    build_id = result.stdout.strip()
if not re.fullmatch(r"[0-9a-f]{7,40}", build_id):
    build_id = "development"
env.Append(CPPDEFINES=[("BS_BUILD_ID", env.StringifyMacro(build_id))])
