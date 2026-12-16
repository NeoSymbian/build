#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""exes.txt caps= parsing: python3 emitter/selftest_build_rust_exe.py (no ARM tools)."""
import build_rust_exe as R

assert R.parse_caps("") == 0
assert R.parse_caps("NetworkServices") == 1 << 13
assert R.parse_caps("networkservices,ReadUserData") == (1 << 13) | (1 << 15)
assert R.CAPABILITIES[0] == "TCB" and R.CAPABILITIES[19] == "UserEnvironment"
try:
    R.parse_caps("Bogus")
    raise SystemExit("unknown capability accepted")
except ValueError:
    pass
print("selftest ok: caps=")

# npk=: exes.txt lines -> ROM stubs, npk-pack arguments and --data lines (python3.11+: tomllib)
import hashlib
import os
import sys
import tempfile


def read(path: str, mode: str = "r"):
    with open(path, mode) as fh:
        return fh.read()


with tempfile.TemporaryDirectory() as t:
    for lib in ("libclock.a", "libdtsrv.a"):
        open(os.path.join(t, lib), "w").close()
    R.RUST_DIR = t
    exes_txt = os.path.join(t, "exes.txt")
    with open(exes_txt, "w") as fh:
        fh.write("NEOCLOCK.EXE 0xE0008001 libclock.a caps=ReadUserData,WriteUserData npk=clock\n")
        fh.write("DTSRV.EXE 0xE0008003 libdtsrv.a caps=ReadUserData npk=dtsrv\n")
        fh.write("NEOKIT.EXE 0xE0002006 libclock.a npk=kit\n")
    exes = R.parse_manifest(exes_txt)
    assert [e[9] for e in exes] == ["clock", "dtsrv", "kit"]
    meta = os.path.join(t, "npk.toml")
    with open(meta, "w") as fh:
        fh.write('[clock]\nversion = "0.2.412"\ncode = 2612161530\nname = "Clock"\nresident = true\n')
        fh.write('licence = "Apache-2.0"\nsource = "https://github.com/NeoSymbian/datetime/tree/' + "a" * 40 + '"\n')
        fh.write('requires = ["dtsrv"]\n\n[dtsrv]\nversion = "0.2.412"\ncode = 2612161530\nname = "Clock service"\n')
        fh.write("hidden = true\n")
    for n in ("neoclock.exe", "dtsrv.exe"):
        with open(os.path.join(t, n), "wb") as fh:
            fh.write(n.encode())
    os.makedirs(os.path.join(t, "icons"))
    with open(os.path.join(t, "icons", "clock.png"), "wb") as fh:
        fh.write(b"png")
    out = os.path.join(t, "npk")
    lines = R.packages(exes, meta, out, image=lambda n: os.path.join(t, n.lower()))
    assert lines == ["--data\nPrivate\\e0009002\\rom\\e0008001.toml=out/npk/e0008001.toml\n",
                     "--data\nPrivate\\e0009002\\rom\\e0008003.toml=out/npk/e0008003.toml\n"], lines
    stub = read(os.path.join(out, "e0008001.toml"))
    assert stub == (
        'format = 1\nkey = "clock"\nuid = 0xE0008001\nversion = "0.2.412"\ncode = 2612161530\n'
        'caps = ["ReadUserData", "WriteUserData"]\n\n[[file]]\ntarget = "Z:\\\\sys\\\\bin\\\\NEOCLOCK.EXE"\n'
        f'sha256 = "{hashlib.sha256(b"neoclock.exe").hexdigest()}"\n'
    ), stub
    args = read(os.path.join(out, "clock.args")).split("\n")
    assert args[:10] == ["--key", "clock", "--uid", "0xE0008001", "--version", "0.2.412", "--code",
                         "2612161530", "--name", "Clock"], args
    assert "--resident" in args and args[args.index("--app") + 1] == "NEOCLOCK.EXE"
    assert args[args.index("--requires") + 1] == "0xE0008003:2612161530"
    assert args[args.index("--exe") + 1] == "NEOCLOCK.EXE=neoclock.exe"
    assert read(os.path.join(out, "neoclock.exe"), "rb") == b"neoclock.exe"
    # the listing's icon and its licence and source (neo publish's headers); dtsrv has none of them
    assert args[args.index("--icon") + 1] == "clock.icon.png" and read(os.path.join(out, "clock.icon.png"), "rb") == b"png"
    assert read(os.path.join(out, "clock.publish")) == (
        "licence=Apache-2.0\nsource=https://github.com/NeoSymbian/datetime/tree/" + "a" * 40 + "\n")
    assert "--icon" not in read(os.path.join(out, "dtsrv.args")) and read(os.path.join(out, "dtsrv.publish")) == ""
    assert "--app" not in read(os.path.join(out, "dtsrv.args"))  # hidden: a service, no launcher
    assert not os.path.exists(os.path.join(out, "kit.args"))  # not in npk.toml: a plain ROM app
    # a package EXE must say its capabilities (a ROM EXE without any gets them all)
    with open(meta, "a") as fh:
        fh.write('\n[kit]\nversion = "1"\ncode = 1\nname = "Kit"\n')
    try:
        R.packages(exes, meta, out, image=lambda n: os.path.join(t, n.lower()))
        raise AssertionError("npk= without caps= accepted")
    except SystemExit as e:
        assert "needs caps=" in str(e), e
# a package of two EXEs takes the one npk.toml names (exe =) as its UID and launcher, not the first exes.txt line
with tempfile.TemporaryDirectory() as t:
    for n in ("libget.a", "libstore.a", "storeget.exe", "neostore.exe"):
        with open(os.path.join(t, n), "wb") as fh:
            fh.write(n.encode())
    R.RUST_DIR = t
    exes_txt = os.path.join(t, "exes.txt")
    with open(exes_txt, "w") as fh:
        fh.write("STOREGET.EXE 0xE0009004 libget.a caps=AllFiles npk=store\n")
        fh.write("NEOSTORE.EXE 0xE0009001 libstore.a caps=AllFiles npk=store\n")
    meta = os.path.join(t, "npk.toml")
    with open(meta, "w") as fh:
        fh.write('[store]\nversion = "0.1.5"\ncode = 1\nname = "NeoStore"\nexe = "NEOSTORE.EXE"\n')
    out = os.path.join(t, "npk")
    R.packages(R.parse_manifest(exes_txt), meta, out, image=lambda n: os.path.join(t, n.lower()))
    args = read(os.path.join(out, "store.args")).split("\n")
    assert args[args.index("--uid") + 1] == "0xE0009001" and args[args.index("--app") + 1] == "NEOSTORE.EXE", args
    assert os.path.exists(os.path.join(out, "e0009001.toml"))
print("selftest ok: npk=")

# tools/npk_stamp.py: the repo's code and build number into each package
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "tools"))
import npk_stamp  # noqa: E402

text = npk_stamp.stamp({"clock": {"version": "0.2", "name": "Clock", "resident": True, "requires": ["dtsrv"]}}, 2612161530, 412)
assert text == '[clock]\nversion = "0.2.412"\nname = "Clock"\nresident = true\nrequires = ["dtsrv"]\ncode = 2612161530\n', text
text = npk_stamp.stamp({"clock": {"version": "0.2", "name": "Clock"}}, 1, 2, "GPL-3.0-only", "https://github.com/NeoSymbian/x/tree/b")
assert text.endswith('code = 1\nlicence = "GPL-3.0-only"\nsource = "https://github.com/NeoSymbian/x/tree/b"\n'), text
# a package's own licence beats the file's SPDX line (Clock links Slint: GPL, though datetime's npk.toml is Apache)
text = npk_stamp.stamp({"clock": {"version": "0.2", "name": "Clock", "licence": "GPL-3.0-only"}}, 1, 2, "Apache-2.0", None)
assert 'licence = "GPL-3.0-only"' in text and "Apache" not in text, text
for bad in ({"clock": {"version": "0.2.1", "name": "Clock"}}, {"clock": {"version": "0.2"}}):
    try:
        npk_stamp.stamp(bad, 1, 1)
        raise AssertionError(f"{bad} accepted")
    except SystemExit:
        pass
print("selftest ok: npk_stamp")
