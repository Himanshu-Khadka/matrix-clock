#!/usr/bin/env python3
"""Numbers a version, then packs the files the clocks download.

  release.py number --build 12 --repo owner/name   writes MatrixClock/version.h
  release.py pack                                  build/ -> release/
  release.py tag                                   prints the tag, like v1.1.12
"""
import argparse
import hashlib
import json
import re
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
VERSION = ROOT / "MatrixClock" / "version.h"
CONFIG = ROOT / "MatrixClock" / "config.h"


def find(path, pattern):
    found = re.search(pattern, path.read_text(), re.M)
    if not found:
        raise SystemExit(f"{path.name}: nothing matches {pattern}")
    return found.group(1)


def build_number():
    return int(find(VERSION, r"^#define FW_BUILD\s+(\d+)"))


def tag():
    return f'v{find(CONFIG, r"^#define FW_VERSION\s+\"([\d.]+)\"")}.{build_number()}'


def number(build, repo):
    if not re.fullmatch(r"[\w.-]+/[\w.-]+", repo):
        raise SystemExit(f"not a repo name: {repo}")
    text = VERSION.read_text()
    text = re.sub(r"^(#define FW_BUILD\s+)\d+", rf"\g<1>{build}", text, flags=re.M)
    text = re.sub(r'^(#define FW_REPO\s+)".*"', rf'\g<1>"{repo}"', text, flags=re.M)
    VERSION.write_text(text)
    print(tag(), repo)


def pack():
    build, out = ROOT / "build", ROOT / "release"
    out.mkdir(exist_ok=True)
    app = (build / "MatrixClock.ino.bin").read_bytes()
    limit = int(find(CONFIG, r"^#define MAX_FIRMWARE\s+(0x[0-9A-Fa-f]+)"), 16)
    if app[0] != 0xE9 or len(app) > limit:
        raise SystemExit(f"this isn't firmware the clock can take ({len(app)} bytes)")
    (out / "MatrixClock.bin").write_bytes(app)
    # The whole flash chip, for a first install by USB. The empty end is left off.
    (out / "MatrixClock-factory.bin").write_bytes((build / "MatrixClock.ino.merged.bin").read_bytes().rstrip(b"\xff") + b"\xff" * 16)
    # Clocks with version 1.2 or older read this file. Newer ones ask GitHub itself.
    info = {"build": build_number(), "tag": tag(), "size": len(app), "md5": hashlib.md5(app).hexdigest()}
    (out / "version.json").write_text(json.dumps(info) + "\n")
    print(info)


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("step", choices=["number", "pack", "tag"])
    p.add_argument("--build", type=int)
    p.add_argument("--repo")
    a = p.parse_args()
    if a.step == "number":
        if not a.build or not a.repo:
            p.error("number needs --build and --repo")
        number(a.build, a.repo)
    elif a.step == "pack":
        pack()
    else:
        print(tag())
