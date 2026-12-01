"""Prints the release tag for the version in CMakeLists.txt, e.g. v0.5.0-alpha.

The version lives in project(Bibirble VERSION x.y.z) and
set(BIBIRBLE_VERSION_LABEL "alpha"). release.yml uses this to know which tag
a build is, and agents use it to check they bumped the version.
Run from anywhere: python tools/version_tag.py
"""
import pathlib
import re
import sys

text = (pathlib.Path(__file__).resolve().parent.parent / "CMakeLists.txt").read_text(encoding="utf-8")
version = re.search(r"project\(\s*Bibirble\s+VERSION\s+(\d+\.\d+\.\d+)\s*\)", text)
label = re.search(r'set\(\s*BIBIRBLE_VERSION_LABEL\s+"([^"]*)"\s*\)', text)
if not version or not label:
    sys.exit("CMakeLists.txt has no project(Bibirble VERSION x.y.z) or BIBIRBLE_VERSION_LABEL")
tag = "v" + version.group(1)
if label.group(1):
    tag += "-" + label.group(1)
print(tag)
