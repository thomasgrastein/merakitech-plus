#!/usr/bin/env python3
"""check_bins.py — the bin/ drift check: the committed bin/ must equal fresh builds.

Run after ./build.sh and the Linux SIM cross-build:

    zig cc -target x86_64-linux-musl -DMERAKIPLUS_SIM -O2 -static -s src/merakiplus.c -lm \
        -o build/merakiplus_sim-linux-x86_64

These targets are bit-reproducible with the OFFICIAL zig 0.17.1 release (ziglang.org tarball,
the one CI installs), independent of the build machine and directory (see bin/README.md). A
mismatch means bin/ was not rebuilt after a source change — or it was built with a distribution
zig (e.g. Homebrew's), whose clang/LLD write their own name into the ELF .comment section, so
every byte of code matches but the md5 does not. Rebuild with the official toolchain (and its
own cache dir), then run tools/pin_bins.py (copies them into bin/ and updates every checksum; CONTRIBUTING.md).

Two modes:
  (default)   STRICT: every reproducible target must match; exit 1 on drift. release.yml runs it before every
              draft, and CI runs it for a change that touches bin/ or bumps VERSION (the release PR).
  --report    between releases bin/ holds the last release's builds and lags the source on purpose (feature and
              fix PRs do not rebuild it). Prints what is current and what is stale; exits 0 unless a fresh
              build is missing (= the build itself failed). CI runs this for every other change.

Both modes also look at the launcher (docs/ota-plan.md §5.6): a build that no signed release shipped needs a new
LAUNCHER_VERSION (else exit 1) and prints a warning with the question whether releases really need it.

grab_shim.so is included: ./build.sh trims the fresh build deterministically (only the loaded
segments, section-header fields cleared), which reproduces the on-device-verified bin/grab_shim.so
byte for byte (bin/README.md).

Excluded on purpose:
  * merakiplus_sim-macos-arm64 — Mach-O builds are not bit-reproducible; the committed
    build (made on macOS) is shipped as-is. tests/hygiene.py still md5-gates it.
"""
import hashlib
import pathlib
import sys

ROOT = pathlib.Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / "tools"))
import sign_release  # noqa: E402
REPRODUCIBLE = (
    "merakiplus",
    "merakiplus_sim_arm",
    "switcher",
    "tinj_hold",
    "keyinj",
    "merakiplus_snd",
    "merakiplus_boot",
    "merakiplus_upd",
    "merakiplus_nfc",
    "merakiplus_sim-linux-x86_64",
    "grab_shim.so",
)


def md5(p):
    return hashlib.md5(p.read_bytes()).hexdigest()


def check(report=False):
    fails, stale = [], []
    for name in REPRODUCIBLE:
        fresh, committed = ROOT / "build" / name, ROOT / "bin" / name
        if not fresh.is_file():
            fails.append(f"build/{name} missing — run ./build.sh and the Linux SIM cross-build first")
            continue
        if not committed.is_file():
            fails.append(f"bin/{name} missing")
            continue
        a, b = md5(fresh), md5(committed)
        if a == b:
            print(f"  [OK]    {name}  {a}")
        elif report:
            stale.append(name)
            print(f"  [STALE] {name}  committed {b} != fresh build {a} (rebuilt in the release PR)")
        else:
            fails.append(f"bin/{name} drifted: committed {b} != fresh build {a} — "
                         "rebuild with the official zig 0.17.1, then run tools/pin_bins.py")
    boot = ROOT / "build" / "merakiplus_boot"
    problem, note = (boot.is_file() and sign_release.launcher_changed(boot.read_bytes())) or (None, "")
    if problem:
        fails.append(problem)
    elif note:                                                # a GitHub annotation in CI, never an error
        print(f"::warning file=src/merakiplus_boot.c::{note}")
    for f in fails:
        print("  [FAIL]  " + f)
    if fails:
        print(f"BIN DRIFT: {len(fails)} problem(s)")
    elif stale:
        print(f"BIN DRIFT: REPORT — {len(stale)} file(s) lag the source; bin/ is rebuilt in the release PR")
    else:
        print("BIN DRIFT: OK")
    return 1 if fails else 0


if __name__ == "__main__":
    sys.exit(check(report="--report" in sys.argv[1:]))
