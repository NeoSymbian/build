#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""npk_stamp -- an app repo's system packages for build's rust/npk.toml (docs apps/store-system-apps.md, NS18).

    python3 tools/npk_stamp.py ../phone/symbian/npk.toml >> rust/npk.toml

Reads the app repo's npk.toml (one table per package key: version = "MAJOR.MINOR", name, [caption, group, vendor,
protocol, hidden, resident, requires, licence, exe]) and prints it with each package's `code` (the repo's HEAD commit time in UTC,
YYMMDDHHMM: it only grows along main, and a ROM and an .npk built from one commit get the same code) and its version
completed with the repo's commit count as the build number (the store takes major.minor.build, build at most 32767),
plus the package's `licence` (its own `licence =`, else the npk.toml's SPDX line) and `source` (the repo on GitHub at HEAD) for its listing (ST16).
emitter/build_rust_exe.py reads the result for the exes.txt lines with npk=KEY.
"""

from __future__ import annotations

import datetime
import json
import os
import re
import subprocess
import sys
import tomllib


def git(repo: str, *args: str) -> str:
    return subprocess.run(
        ["git", "-C", repo, *args], check=True, capture_output=True, text=True
    ).stdout.strip()


def value(v: object) -> str:
    if isinstance(v, bool):
        return "true" if v else "false"
    if isinstance(v, int):
        return str(v)
    if isinstance(v, str):
        return json.dumps(v, ensure_ascii=False)
    if isinstance(v, list) and all(isinstance(x, str) for x in v):
        return "[" + ", ".join(json.dumps(x, ensure_ascii=False) for x in v) + "]"
    raise SystemExit(f"npk_stamp: unsupported value {v!r}")


def stamp(meta: dict, code: int, build: int, licence: str | None = None, source: str | None = None) -> str:
    out = []
    for key, pkg in meta.items():
        if not isinstance(pkg, dict) or "name" not in pkg or len(str(pkg.get("version", "")).split(".")) != 2:
            raise SystemExit(f'npk_stamp: [{key}] wants name and version = "MAJOR.MINOR"')
        if build > 32767:
            raise SystemExit(f"npk_stamp: {build} commits: past the store's build numbers, raise MINOR and count from a tag")
        pkg = dict(pkg, version=f"{pkg['version']}.{build}", code=code)
        if licence:
            pkg.setdefault("licence", licence)  # a package's own licence wins: the file's SPDX line is the file's
        if source:
            pkg["source"] = source
        out.append(
            f"[{key}]\n" + "".join(f"{k} = {value(v)}\n" for k, v in pkg.items())
        )
    return "\n".join(out)


def main() -> int:
    if len(sys.argv) != 2:
        raise SystemExit(__doc__)
    path = sys.argv[1]
    repo = os.path.dirname(os.path.abspath(path))
    with open(path, "rb") as fh:
        meta = tomllib.load(fh)
    with open(path, encoding="utf-8") as fh:
        spdx = re.match(r"#\s*SPDX-License-Identifier:\s*(\S+)", fh.readline())
    name = re.search(r"[/:]NeoSymbian/([A-Za-z0-9_.-]+?)(?:\.git)?/?$", git(repo, "remote", "get-url", "origin"))
    source = f"https://github.com/NeoSymbian/{name.group(1)}/tree/{git(repo, 'rev-parse', 'HEAD')}" if name else None
    when = datetime.datetime.fromtimestamp(
        int(git(repo, "log", "-1", "--format=%ct")), datetime.UTC
    )
    if git(repo, "status", "--porcelain", "--untracked-files=no"):
        print(f"npk_stamp: {repo} has changes: its packages say HEAD's code and version", file=sys.stderr)
    if not spdx or not source:
        print(f"npk_stamp: {path}: no SPDX line or no NeoSymbian origin: the listing gets no licence/source", file=sys.stderr)
    code, build = int(when.strftime("%y%m%d%H%M")), int(git(repo, "rev-list", "--count", "HEAD"))
    print(stamp(meta, code, build, spdx.group(1) if spdx else None, source))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
