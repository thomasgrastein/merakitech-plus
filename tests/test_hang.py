#!/usr/bin/env python3
"""test_hang.py — the UI's hang watchdog (src/merakiplus.c, "hang watchdog") without hardware.

    python3 tests/test_hang.py [--bin build/merakiplus_sim]

The vendor watchdog only restarts a UI that is GONE, and the launcher only falls back after starts that ENDED without
becoming healthy (tests/launcher_watchdog.sh: "hang (never healthy, killed)"). This test covers the missing half: a
UI whose main loop stalls ends itself, and one that only pauses does not.

The SIM build arms the watchdog only when MERAKIPLUS_SIM_HANG_S is set (seconds; the grace period is the same number,
at most 5), and its ctrl command {"cmd":"hang"[,"ms":N]} stalls the main loop. No controller is attached: the UART is
a pty nobody answers on.

  1. a running loop is never ended (several intervals);
  2. a stall shorter than the interval, and one that ends inside the grace period, are survived;
  3. SIGSTOP for longer than interval + grace, then SIGCONT (the installer's stop-first switch), is survived;
  4. a stall for good ends the process with SIGALRM after interval + grace, and /tmp/merakiplus_hang.log says so;
  5. without MERAKIPLUS_SIM_HANG_S nothing is armed (every other SIM test runs that way).
"""
import argparse
import json
import os
import pathlib
import shutil
import signal
import socket
import subprocess
import sys
import tempfile
import time

HERE = pathlib.Path(__file__).resolve().parent
ROOT = HERE.parent
FAILS = []
HANG_S = 2          # the test interval; the SIM's grace period is then 2 s as well


def check(name, cond, detail=""):
    print(f"  [{'PASS' if cond else 'FAIL'}] {name}" + (f" — {detail}" if detail and not cond else ""))
    if not cond:
        FAILS.append(name)


class Ui:
    def __init__(self, ui_bin, hang_s):
        self.dir = pathlib.Path(tempfile.mkdtemp(prefix="merakiplus-hang-")).resolve()
        sb = self.dir / "root"
        (sb / "customer").mkdir(parents=True)
        (sb / "dev" / "input").mkdir(parents=True)
        shutil.copy(ROOT / "sim" / "fixtures" / "config.json", sb / "customer" / "config.json")
        self.master, slave = os.openpty()           # the "UART": kept open, never answered
        self.ctrl = self.dir / "ui.ctrl"
        self.log = sb / "tmp" / "merakiplus_hang.log"
        self.state = self.dir / "state.jsonl"
        env = dict(os.environ, MERAKIPLUS_SIM="1", MERAKIPLUS_SIM_ROOT=str(sb), MERAKIPLUS_ROOT=str(sb),
                   MERAKIPLUS_SIM_TTY=os.ttyname(slave), MERAKIPLUS_SIM_STATE=str(self.state),
                   MERAKIPLUS_SIM_FB=str(sb / "fb.bin"), MERAKIPLUS_SIM_CTRL=str(self.ctrl),
                   MERAKIPLUS_CONFIG=str(sb / "customer" / "config.json"), MERAKIPLUS_NOGRAB="1", MERAKIPLUS_NOBL="1",
                   MERAKIPLUS_SWITCH_DRY="1")
        env.pop("MERAKIPLUS_SIM_HANG_S", None)
        if hang_s:
            env["MERAKIPLUS_SIM_HANG_S"] = str(hang_s)
        self.p = subprocess.Popen([str(ui_bin)], env=env, stdout=subprocess.DEVNULL, stderr=subprocess.PIPE, text=True)
        os.close(slave)
        for _ in range(200):
            if self.state.exists() and self.state.stat().st_size > 0 and self.ctrl.exists():
                break
            if self.p.poll() is not None:
                raise RuntimeError("the SIM build died at startup: " + (self.p.stderr.read() or ""))
            time.sleep(0.05)
        else:
            raise RuntimeError("the SIM build did not come up")

    def send(self, req, wait=True, timeout=10.0):
        s = socket.socket(socket.AF_UNIX, socket.SOCK_STREAM)
        s.settimeout(timeout)
        s.connect(str(self.ctrl))
        s.sendall((json.dumps(dict(req, id=1)) + "\n").encode())
        if not wait:
            return s                                # keep it open: the UI never answers a stall for good
        line = s.makefile("r").readline()
        s.close()
        return json.loads(line) if line else None

    def alive(self):
        return self.p.poll() is None

    def ping(self):
        try:
            r = self.send({"cmd": "ping"}, timeout=3.0)
            return bool(r and r.get("ok"))
        except (OSError, ValueError):
            return False

    def close(self):
        if self.alive():
            self.p.kill()
        self.p.wait()
        os.close(self.master)
        shutil.rmtree(self.dir, ignore_errors=True)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--bin", default=str(ROOT / "build" / "merakiplus_sim"))
    a = ap.parse_args()
    ui_bin = pathlib.Path(a.bin)
    if not ui_bin.is_file():
        sys.exit(f"{ui_bin} missing — run ./build.sh host first")

    print(f"== hang watchdog armed (interval {HANG_S} s, grace {HANG_S} s) ==")
    ui = Ui(ui_bin, HANG_S)
    try:
        time.sleep(3 * HANG_S)
        check("a running main loop is not ended (3 intervals)", ui.alive() and ui.ping())

        r = ui.send({"cmd": "hang", "ms": 1000})
        check("a stall shorter than the interval is survived", ui.alive() and bool(r and r.get("ok")), str(r))

        r = ui.send({"cmd": "hang", "ms": HANG_S * 1000 + 1000})
        time.sleep(HANG_S + 1)      # past the point where the grace period would have run out
        check("a stall that ends inside the grace period is survived (the first signal only warns)",
              ui.alive() and bool(r and r.get("ok")) and ui.ping(), str(r))

        ui.p.send_signal(signal.SIGSTOP)
        time.sleep(2 * HANG_S + 2)  # stopped for longer than interval + grace
        ui.p.send_signal(signal.SIGCONT)
        time.sleep(2 * HANG_S + 1)
        check("SIGSTOP for longer than interval + grace, then SIGCONT, is survived (the stop-first switch)",
              ui.alive() and ui.ping())
        check("no hang was logged so far", not ui.log.exists())

        t0 = time.monotonic()
        s = ui.send({"cmd": "hang"}, wait=False)
        try:
            ui.p.wait(timeout=2 * HANG_S + 6)
        except subprocess.TimeoutExpired:
            pass
        dt = time.monotonic() - t0
        s.close()
        check("a main loop that stalls for good ends the process with SIGALRM",
              ui.p.returncode == -signal.SIGALRM, f"returncode {ui.p.returncode}")
        check(f"… after interval + grace (about {2 * HANG_S} s), not earlier",
              2 * HANG_S - 2.2 <= dt <= 2 * HANG_S + 3, f"{dt:.1f} s")
        txt = ui.log.read_text() if ui.log.exists() else ""
        check("… and /tmp/merakiplus_hang.log (inside the sandbox) has one line naming the time",
              txt.count("\n") == 1 and "main loop stalled" in txt and "unix time 1" in txt, repr(txt))
    finally:
        ui.close()

    print("== not armed (no MERAKIPLUS_SIM_HANG_S: every other SIM test) ==")
    ui = Ui(ui_bin, 0)
    try:
        r = ui.send({"cmd": "hang", "ms": 6500}, timeout=15.0)
        check("a 6.5 s stall is survived when the watchdog is off", ui.alive() and bool(r and r.get("ok")), str(r))
    finally:
        ui.close()

    print(f"\ntest_hang: {'FAILED: ' + '; '.join(FAILS) if FAILS else 'ALL OK'}")
    return 1 if FAILS else 0


if __name__ == "__main__":
    sys.exit(main())
