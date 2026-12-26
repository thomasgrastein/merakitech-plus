# BOOT — boot persistence + on-device UI switching (MerakiTech Gen 1, Sanbon SAT62091M)

The display has two program slots: **slot A** (`/customer`, the stock UI) and **slot B** (`/new_customer`, Meraki+).
A flag file decides which slot boots. A gesture on the stock screen switches to Meraki+ without a reboot; Meraki+
switches back with a button.

Since v6.21, `/new_customer/demo_v9` is Meraki+'s **launcher** (`src/merakiplus_boot.c`): the watchdog and the gesture
switcher start it, and it `exec`s (same PID) the UI from `/new_customer/merakiplus/rel/<version>-<sha8>/demo_v9`, or,
when no Meraki+ version works, the stock UI from slot A. Where this document says "merakiplus = `/new_customer/demo_v9`",
read "the launcher, then a release". The switcher treats both paths as B mode. Details: [ota-plan.md phase 1b](ota-plan.md#phase-1b--implemented-2026-11-22).

Evidence: the gesture switch A→B was verified on the device (see [gesture.md §6](gesture.md#6-on-device-verification-2026-11-18)).
The power-button behaviour was measured on the device with v6.14 live in slot B ([power.md](power.md)).
As of v6.21 the launcher's rollback and power-cut tests on hardware were still open (CHANGELOG 6.21).

---

## 1. The mechanism

### 1.1 Vendor A/B boot (unchanged, reused)
`/customer/demo.sh` (the vendor boot script):
1. PWM backlight + GPIO panel init + `pinit.sh`.
2. Mounts the UBI volume `ubi0:new_customer` → `/new_customer` (**slot B**). `MOUNT_SUCCESS=1` on
   success.
3. OTA handling (§7): `/customer/temp.tar.gz` is unpacked into the *opposite* slot.
4. insmod list (touch `tw31xx.ko`, buttons `k62091.ko`, network, USB…).
5. **Slot branch:** if the flag file `/customer/new` exists AND the mount succeeded →
   **boot B**: `cd /new_customer; export LD_LIBRARY_PATH=…:/new_customer/libs:/config/wifi;
   ./demo_v9 &; /customer/test.sh new_customer &`.
   Otherwise → **boot A**: the same pattern from `/customer` with `/customer/libs`.

**The flag `/customer/new` is the entire persistence mechanism:** `touch` = boot B, `rm` = boot A. No
other persistent state is required.

### 1.2 The watchdog — only the NAME is checked
`/customer/test.sh` runs a 1 s loop: `ps -A | grep "demo_v9"` → empty? → `resetdemo <slot>` (cd + LD_LIBRARY_PATH +
`./demo_v9 &`). It **only checks that a process name matches `demo_v9`** — no heartbeat, no exe path, no slot.
Consequences (all used/deliberate):
* Our UI installed as `/new_customer/demo_v9` satisfies the watchdog (the name is `demo_v9`).
* A SIGSTOPped process counts as "alive" (the PID exists). The runtime switch relies on this.
* **Watchdog race on a runtime switch:** if the PID disappears completely, the watchdog restarts
  *its own slot's* binary within ~1 s. A naive "kill A → wait → launch B" can therefore end with A on
  top of B (two UIs fighting over fb/UART). The solution is **SIGSTOP-first** (§3.2).
* The watchdog's slot is fixed at boot (`test.sh customer` / `test.sh new_customer`). After a runtime
  switch, the watchdog slot may therefore differ from the running UI — harmless: crash → the watchdog
  restarts the *boot slot's* binary (safe fallback), and the next reboot follows the flag again.

### 1.3 The two switching directions
| Direction | Who | How | Reboot? |
|---|---|---|---|
| A→B (stock→merakiplus) | **the switcher daemon** | secret gesture (§2) → SIGSTOP-first switch (§3.2) | no |
| B→A (merakiplus→stock) | **merakiplus itself** (§9) | "Switch to original NOW" button: launch A, exit | no |
| Boot choice A/B | the user / BOOT UI toggle (§9.1) | `touch`/`rm /customer/new` | yes (next boot) |

In B mode merakiplus grabs `/dev/input/event0` exclusively (`EVIOCGRAB`), so the switcher gets no events and idles.
When merakiplus exits (the B→A button), the grab is released automatically (process death, also on `kill -9`), and
the switcher observes again → the gesture can switch back to B. **Both directions work without a reboot, and the
switcher never has to handle B→A itself.**

---

## 2. Gesture specification

**The default is one continuous CENTER hold ≥ 5000 ms** within a radius of 40 px around (240,240), triggered on
release. The corner gesture below is the fallback (`SWITCHER_GESTURE=corner`). The center is background on the stock
home screen. The radius is 40 px (not ~60) because the nearest button edge is ~45 px from the center (measured:
`measure_stock_home.py`). Env: `SWITCHER_HOLD_MS`, `SWITCHER_CENTER_X/Y/R`. Grab bypass (the stock UI's EVIOCGRAB):
see [gesture.md §3](gesture.md#3-grab-bypass-priority-a--b--c-automatic-fallback-in-the-switcher).

| Parameter (corner fallback, `SWITCHER_GESTURE=corner`) | Value |
|---|---|
| Zone | top-left corner: **x < 90 and y < 90** (480×480 screen pixels) |
| Recommended point | **(75,75)** — inside the round active area (distance to the center ≈ 233 < 240) and background on the stock home screen |
| Count | **3** long presses |
| Hold time per press | **≥ 1500 ms** (the finger must stay in the zone for the whole hold) |
| Window | first press down → third press up **≤ 6000 ms** |
| Example timing | 3×1600 ms hold + 2×300 ms pause = 5400 ms (tinj_hold's `gesture corner`) |
| Cooldown | 10 s after a trigger (no repeated switches) |

Details:
* A press ONLY counts if it started in the zone, stayed in the zone for the whole hold and lasted
  ≥ 1.5 s. Short taps and presses outside the zone are ignored (they do not reset the sequence). If
  the window expires, counting starts over.
* Coordinates are scaled from touch raw with the same formula as the inverse in tinj.c:
  `screen = (raw−min)·480/(max−min+1)`. The switcher reads the axis range via `EVIOCGABS` when opening.
  The fallback range is 0..480 (the device's actual range); the SIM's streams pass `SWITCHER_RAW_MAX=4095`.
* **Safety on the stock UI:** the zone is background on the home screen — the Grinder circle
  (center ≈ (155,155), radius ≈ 68) does not reach into x<90, y<90 (the nearest point (89,89) is ≈ 93
  from the circle's center). This was checked on a framebuffer capture of the stock home screen. On the sleep screen the zone is
  also background. The gesture should be performed from the home/sleep screen; on other stock pages
  the corner may contain navigation (harmless — actuators are only started from the four activity
  buttons with confirmation).
* **Read-only:** the switcher opens the node `O_RDONLY|O_NONBLOCK` and NEVER writes to it. The stock
  UI's input queue is not affected (evdev delivers to all readers; only `EVIOCGRAB` would steal
  events — the switcher never does that).
* Physical reach caveat: whether the touch controller reports all the way out into the square corners
  (outside the round glass) has not been verified live. That is why (75,75) is recommended, which is
  safely inside the round area. Injection via tinj_hold works regardless (an evdev write bypasses the
  controller).

---

## 3. The switcher daemon (`switcher.c`)

### 3.1 Behavior
* Static ARM binary (`zig cc -target arm-linux-musleabihf -mcpu=cortex_a7 -static`, 0 warnings with
  `-Wall -Wextra -Werror`). No dependencies, no libc requirement beyond musl.
* Started from demo.sh's guard line (§4) — in **both** boots. In B mode it idles (merakiplus's grab starves
  it of events, by design).
* Input discovery (grab bypass a): ALL touch nodes are opened read-only at the same time
  (event0..9 with `ABS_MT_POSITION_X`, names "TECHWIN"/"tw31xx" preferred) — a duplicate node that the
  stock UI does not grab delivers events. Override: `SWITCHER_INPUT=<node>`. Sysfs fallback (b):
  `lu_coordinate_x/y` + `point_num` polls if evdev is blind (`SWITCHER_SYSFS_DIR`, `SWITCHER_SOURCE`,
  `SWITCHER_SYSFS_SCREEN`).
* **Grab conflict/open error = idle loop:** if the node cannot be opened (or disappears), it retries
  every 500 ms without crashing. A grabbed node can still be opened — it just delivers no events
  (that is the B mode idle).
* Loop: `poll` with a **50 ms** timeout; read errors (EAGAIN normal, ENODEV/EIO → reopen). No writes
  to UART/fb/config/input. No reboot. No grab.
* Single instance: `flock` on `/tmp/switcher.lock` (an extra instance exits immediately).
* Log: `/tmp/switcher.log` (UTC timestamps, rotation at 64 KB). B's stdout/stderr on a runtime switch
  → `/tmp/merakiplus_boot.log`.
* Signals: SIGTERM/SIGINT → clean exit (used by revert/emergency and by REMOVE MERAKI+, §5.4).
* Gesture timing follows the **event timestamps** (kernel `input_event.time`), not the wall clock —
  robust against scheduling delays and makes file-mode testing possible.
* Test hooks (env): `SWITCHER_INPUT_FILE` (raw evdev stream from a file/FIFO), `SWITCHER_RAW_MAX`
  (file-mode default is 480 = the device's range), `SWITCHER_LOG`, `SWITCHER_LOCK`,
  `SWITCHER_GESTURE`, `SWITCHER_HOLD_MS`, `SWITCHER_CENTER_X/Y/R`.

### 3.2 Mode check + SIGSTOP-first switch (A→B)
On a trigger:
1. `pidof demo_v9` → for each PID: `readlink /proc/<pid>/exe`.
   * `/customer/demo_v9` → **A**; `/new_customer/demo_v9` → **B**; other/none → ignore.
   * B running (or mixed A+B) → **no action** (logged). No demo_v9 → no action.
2. **SIGSTOP A's PID** — the watchdog still sees the PID → no restart race.
3. `fork` + `setsid` + `chdir /new_customer` + `LD_LIBRARY_PATH=/new_customer/libs:/config/wifi` +
   `execl /new_customer/demo_v9` (argv0 `./demo_v9` so the watchdog grep matches).
4. Verify B: `/proc/<child>/exe == /new_customer/demo_v9` within 2 s.
5. **SIGKILL A** + wait for exit (≤ 2 s). Log "switch A→B DONE" ("skift A→B FÆRDIG" in builds before the English log text).
6. **Fallback if B did not come up:** SIGCONT A + kill the B fork → original UI back, no harm. (A held
   the fb/UART fds while stopped; B could therefore not own them alone until A was gone — but B
   initializes fb/UART while A is stopped, and the MCU resyncs on the UART header.)

Worst case on a power loss in the middle of a switch: the flag is unchanged → the next boot follows the
flag (A if not set). demo.sh's guard line is `[ -x … ] &&` → a missing binary = no switcher, the stock
UI boots normally.

### 3.3 Self-test (locally, without the device)
* `switcher_selftest` (host build of the same C file, `-DSWITCHER_SELFTEST`, run by `build.sh`) covers: gesture happy
  path, 2 holds, too short, outside the zone, too slow a window, finger leaving the zone, limits (89/90), raw scaling,
  mode classification, decision logic ([A]→switch, [B]→idle, [A,B]→idle, [A,A]→idle, []→idle), repeated trigger, window
  expiry, taps between holds, MT-only stream.
* `test_switcher.py`: end-to-end through **the real daemon code** (`switcher_host`, file mode):
  synthetic 16-byte evdev stream (positive + 4 negative) → proves the trigger + that the mode check
  executes and is safe without demo_v9 ("no demo_v9 → no action").
* The tracking ID arrives before the position in the same batch, so the corner position is latched at the first
  `SYN_REPORT` after the down event.

---

## 4. Installation procedure (when the device is online)

Install with `./install.sh --ip ADDR --gesture` (add `--persist` to start Meraki+ at every boot). The installer backs up
the vendor files first, installs the switcher and the guard line, and is idempotent. `./revert.sh --ip ADDR` undoes it
(§5). See the [README](../README.md).

**Prerequisites:** the device in **A mode** (stock UI running), `/new_customer` mounted, and **OTA blocked or the risk
accepted** (§7 — recommended: block `oss.sanbontft.com` on the firewall BEFORE the install).

The installer adds one guard line to `/customer/demo.sh`, before the slot branch and after the mounts and insmod:

```sh
[ -x /new_customer/merakiplus/boot/switcher ] && { [ -f /new_customer/merakiplus/boot/grab_shim.so ] && export LD_PRELOAD=/new_customer/merakiplus/boot/grab_shim.so${LD_PRELOAD:+:$LD_PRELOAD}; /new_customer/merakiplus/boot/switcher & }
```

The file is replaced atomically (copy to a tmp file, md5 gate, rename, sync). The `-x` and `-f` tests make a missing
binary or shim harmless. A guard line from an older version is upgraded to this one.

**Boot choice:** the BOOT UI toggle in SYSTEM (§9.1), or `./install.sh --persist`, which writes the flag `/customer/new`.
Takes effect at the next boot.

**Manual verification after install (telnet):**
```sh
md5sum /customer/demo.sh /new_customer/demo_v9 /new_customer/merakiplus/boot/switcher
grep -n switcher /customer/demo.sh          # exactly ONE line, before the "starting from B" branch
pidof switcher                               # running (started at boot)
cat /tmp/switcher.log
```

---

## 5. Revert procedures

> End users: `./revert.sh --ip ADDR` performs a full revert without rebooting (see the
> [README](../README.md#remove-meraki-revert)). The procedures below are the underlying manual steps.

### 5.1 Full revert test (one call, verified pattern)
`./revert.sh` runs these steps, each with an md5 gate: restore `demo.sh` from `demo.sh.bak` (atomic tmp+mv, md5 equal to the
original) → stop the switcher → remove the flag → restore B's `demo_v9` from `demo_v9.vendor` (md5 equal to the original;
the flag always goes before slot B is touched, so a revert that is cut short never leaves the flag pointing at an empty slot B;
a backup that no longer has the md5 the installer recorded for it (`bak_b_md5` in `merakiplus.state`), is not an ELF file or is a
Meraki+ build is not restored: slot B is then left empty, the flag removed, and the stock UI in slot A boots)
→ remove the files it installed from `/tmp` → check that the config md5 is unchanged. Slot A's stock UI is left untouched.

### 5.2 Manual revert (telnet, if the script cannot run)
```sh
# 1. demo.sh back (atomic, md5 gate):
cp /new_customer/merakiplus/boot/demo.sh.bak /customer/.demo_sh.tmp
md5sum /customer/.demo_sh.tmp        # must match the original (see §6)
mv /customer/.demo_sh.tmp /customer/demo.sh && sync
# 2. remove the switcher + the flag:
kill $(pidof switcher) 2>/dev/null
rm -f /customer/new && sync
# 3. reboot → stock A:
reboot
# 4. (optional) B's vendor binary back:
cp /new_customer/merakiplus/boot/demo_v9.vendor /new_customer/.demo_v9.tmp
md5sum /new_customer/.demo_v9.tmp    # must match the vendor md5 (§6)
mv /new_customer/.demo_v9.tmp /new_customer/demo_v9 && sync
```
**Only disable the gesture (keep the install):** remove the guard line manually (the same tmp+mv
pattern with an edited copy) or `rm /new_customer/merakiplus/boot/switcher` — the `[ -x … ]` gate then
makes the line harmless.

### 5.3 Emergency (automatic on any error in a device step)
If an installer step fails, it stops and asks you to run `./revert.sh`. Use §5.2 for the manual equivalent.

### 5.4 On the display: *SYSTEM › STOCK UI › REMOVE MERAKI+* (issue #52)
The same result as `./revert.sh --purge`, done by the UI itself (`rm_check` … `rm_finish` in `src/merakiplus.c`). Slot A's
program is never written. The order is chosen so that a power cut at any point leaves a machine that starts:

1. **Check** (read-only). `demo.sh` with our line needs a sane `demo.sh.bak`; Meraki+ in slot B needs `demo_v9.vendor` (an
   ELF file that is not Meraki+) or the installer's note that slot B was empty. Anything missing: refused, nothing changed.
2. **Stage.** `demo.sh` without our line, and the copy of slot B's program, are written next to their targets, made executable
   (`/etc/profile` runs `demo.sh` directly), synced, read again and compared byte by byte. A failure removes them: still nothing changed.
3. **Commit.** The flag is removed, `demo.sh` is renamed into place, slot B's program is renamed into place (or removed when
   slot B was empty). From the first step on, a restart starts the stock UI. The flag stays when it was set before Meraki+
   and slot B has its own program back. `demo.sh` is the file as it is now minus our line, so a change made by a stock
   update survives; without such a change it is byte for byte the backup. A program in slot B that is not ours is left alone.
4. **Switch.** The stock UI is started as in §9.2, without the touch shim in `LD_PRELOAD`. If it does not start, Meraki+
   takes the devices back and stops here; the same button continues.
5. **Finish**, only once the stock UI runs: SIGTERM to the process whose executable is our `switcher`, then
   `/new_customer/merakiplus` is deleted (no symlink followed, no other file system entered) with the leftovers in `/tmp`.

A power cut between 3 and 5 leaves the stock UI with an unused `/new_customer/merakiplus`; `./revert.sh --purge` removes it.
Until the next power-on the watchdog is still the one the boot started (§9.2): if the machine booted from slot B, slot B was
empty before Meraki+ and the stock UI crashes, it takes a restart to get a screen back. The log is
`/tmp/merakiplus_remove.log` (RAM).

---

## 6. MD5 table (template + locally measured values 2026-11-17)

The stock firmware checksums below are the reference for the §7 detection. Checksums of the shipped binaries are in
[bin/MD5SUMS](../bin/MD5SUMS).

| File | md5 (stock firmware) |
|---|---|
| `/customer/demo.sh` (vendor original) | `45b8f5d3f79b5eb5c5b405963426d9d4` |
| `/customer/demo_v9` (vendor A) and `/new_customer/demo_v9` (vendor B) | `d44c2414b2ac6f0c9370ed6c9f549903` |

---

## 7. OTA interaction (IMPORTANT RISK)

The vendor OTA (`/customer/temp.tar.gz`, an unsigned channel from `oss.sanbontft.com`) is handled in demo.sh BEFORE the
slot branch:

| Flag at OTA time | The OTA does | Consequence for us |
|---|---|---|
| `/customer/new` exists (B active) | unpacks into **/customer (A)**, **removes the flag** | next boot = stock A (new version). merakiplus in B untouched but inactive. If the update ships its own `demo.sh`, our guard line is **overwritten** → the switcher no longer starts; the gesture is dead until a re-install. |
| no flag (A active) | unpacks into **/new_customer (B)**, **sets the flag** | next boot = **B = the vendor's new demo_v9 — our launcher is overwritten!** (the `demo_v9.vendor` backup and `merakiplus/` survive, as the tar only touches its own paths). The machine boots vendor B without our knowledge; slot A keeps the older stock UI. If the guard line survived, the switcher still runs but takes the vendor program at `/new_customer/demo_v9` for Meraki+ (B mode) and ignores the gesture. |
| mount failed | only unpacks into A | like row 1 without a flag change. |

In addition, the OTA strips `softversion` from `config.json`, which changes the config md5.

Seen on a Gen 1 ([issue #43](https://github.com/thomasgrastein/merakitech-plus/issues/43), stock `1.1.1-69` → `-70`, flag
not set): row 2 exactly. `-70` went into slot B and set the flag, slot A kept `-69`, and `-70` did not ship a `demo.sh`
(the guard line and the switcher survived). Users are told to set BOOT UI to Meraki+ before a stock update (row 1);
Meraki+, `status` and the installer warn when the flag is not set ([compatibility.md](compatibility.md#stock-updates)).

**Recommendation for persistence:** block `oss.sanbontft.com` (and optionally `pro.ip-api.com`) on the
LAN firewall for as long as our UI should be persistent. Without blocking: accept that a vendor OTA can
(a) remove the switcher line and (b) replace merakiplus in B + force a B boot. Detection:
`md5sum /customer/demo.sh /new_customer/demo_v9` against the §6 table + `ls /customer/new`. Recovery:
run `./install.sh` again (it backs up the current files before it changes them). The backups in `merakiplus/boot/` survive an OTA, but **the
vendor OTA's new A demo.sh then becomes the new "original"** (the backup takes the current one as the
truth; document the version change in the md5 table).

---

## 8. Risks

1. **`/customer/demo.sh` (slot A's boot script) is touched** — the only change in slot A: ONE guard
   line, installed atomically, with an md5-verified backup (`demo.sh.bak`). The risk
   of a corrupt demo.sh is minimized by tmp+mv on the same file system + an md5 gate before the mv.
   Power loss between cp and mv: either the old or the new file, never half (rename is atomic).
2. **The switcher only observes input** (read-only, no grab, no writes to UART/fb/config). It cannot
   steal touches or affect the stock UI's queue. Worst case on a crash: no gesture switch (idle); the
   watchdog/stock UI are unaffected (the name `switcher` does not match the watchdog grep).
3. **Accidental gesture triggering:** the default needs one stationary ≥ 5 s hold within 40 px of the center, which is
   background on the home screen. The corner fallback needs 3 stationary ≥ 1.5 s holds in a 90×90 px corner within 6 s.
   Realistic unintended sources are a long press while cleaning the screen or a child holding a finger on the screen.
   The consequence is mild: the UI switches to merakiplus (no actuator
   start; merakiplus never starts grind/brew without an explicit button + 650 ms hold), and the user can
   switch back with merakiplus's "Switch to original NOW" button (§9) or the kill+launch pattern (§5.2).
   The gesture only works A→B. **Disable:** remove the guard line via revert (§5.1/§5.2) or
   `rm …/boot/switcher` (the gate makes the line harmless).
4. **Watchdog slot mismatch after a runtime switch** (§1.2): crash after a switch → the watchdog
   restarts the boot slot's binary. A safe fallback, but surprising if you expect "stay in our UI".
   The next reboot normalizes it.
5. **SIGSTOP in the middle of a UART write** (A is stopped before B starts): a partial frame to the MCU
   — the MCU resyncs on the header (low risk, accepted).
6. **merakiplus's own writes** (v6 SAVE → config.json + MCU registers) are unchanged (the save path: [dev/UI_v6.md §5](dev/UI_v6.md)); the boot deliverable adds no new config writes.
7. **B boot with our UI = no stock sleep control:** merakiplus v6 has keep-awake (word1=0 every 30 s) and
   controls sleep itself; on a B boot the stock UI's sleep logic is not active. Expected behavior, but
   noted.
8. **Root telnet open to the LAN** — unchanged by this deliverable. Since REMOTE ACCESS, Meraki+ keeps
   telnet closed while it runs and the launcher starts it again before a stock fallback
   ([remote-access.md](remote-access.md)); while the stock UI runs it is open, and isolating the machine is still
   recommended.

---

## 9. UI requirements (SYSTEM page)

These controls are implemented in merakiplus (`src/merakiplus.c`, SYSTEM page). This section is the specification they follow.

### 9.1 Boot UI toggle (persistence choice)
* Placement: the SYSTEM page, a row "BOOT UI" with a toggle/button pair.
* Shows the current state: check whether `/customer/new` exists (`access()`/`stat()`): exists →
  "Our UI (B) at boot"; does not exist → "Original (A) at boot".
* On a switch to B: `open("/customer/new", O_CREAT|O_WRONLY, 0644); close(); sync();`
  On a switch to A: `unlink("/customer/new"); sync();`
* Takes effect at the NEXT boot (no reboot from the button). Help text: applies at the next restart; an OTA can
  overwrite this choice (§7).
* Must NOT touch demo.sh or other files. Error (read-only fs) → show the error, keep the old state in
  the UI.

### 9.2 "Switch to original NOW" button (runtime B→A, no reboot)
The order is critical because of the watchdog race (§1.2) and fb/UART ownership:
1. **Stop our own activity first:** stop UART polling/timers and fb rendering; **close the
   `/dev/ttyS1` fd** (and the fb fd) so stock A does not share the UART with us.
2. **Launch stock A:** `fork()`; in the child: `setsid()`, `chdir("/customer")`,
   `setenv("LD_LIBRARY_PATH", "/customer/libs:/config/wifi", 1)`, stdio → `/dev/null` (or
   `/tmp/a_relaunch.log`), `execl("/customer/demo_v9", "./demo_v9", NULL)`. (argv0 MUST contain
   `demo_v9` so the watchdog grep matches.)
3. **Wait ~300–500 ms** in the parent (A initializes fb/UART), **then exit** (`_exit(0)`). During the
   overlap merakiplus must NOT read the UART or render the fb (fds closed in step 1). The watchdog now sees
   A's PID → no restart.
4. **Do NOT touch the flag** (`/customer/new`) — a runtime switch ≠ a boot choice. **Do not kill
   demo_v9** — launch + our own exit is enough (merakiplus never kills demo_v9).
5. The exit automatically releases `EVIOCGRAB` on event0 → the switcher observes again and the
   gesture (A→B) is available immediately.
6. Log the switch (merakiplus's own log) with time + reason ("user button").
* Known consequence (documented in [UI_v6.md](dev/UI_v6.md)): if we booted B, the watchdog is `test.sh new_customer`
  → if A crashes later, B is restarted. The next reboot follows the flag. Acceptable; no action
  required.

### 9.3 General requirements (unchanged guarantees)
* merakiplus must never write to `/customer/demo.sh`, `/customer/demo_v9`, `test.sh`, pinit or libs. The one exception:
  REMOVE MERAKI+ takes our own line out of `demo.sh` (§5.4).
* Config writes only via the established v6 pattern ([dev/UI_v6.md §5](dev/UI_v6.md): tmp+rename,
  cfgbak, md5 log) — the boot deliverable only reads the config md5 as a gate.
* On a B boot merakiplus runs the binary directly, without a stock process to resume. Exit codes are logged to
  `/tmp/merakiplus_boot.log` if started by the switcher.

---

## 10. Local verification (deliverable 4) — evidence

| Check | Result |
|---|---|
| ARM build, static, 0 warnings (`-Wall -Wextra -Werror`) | ✓ (`build.sh`; `file switcher tinj_hold` = "statically linked" ARM EABI5) |
| C self-test (gesture/scaling/mode logic) | passes (`build.sh host`) |
| End-to-end file mode (`test_switcher.py`) | passes |

The device checks are recorded in [gesture.md §6](gesture.md#6-on-device-verification-2026-11-18)
(gesture A→B, B→A) and [power.md](power.md) (power button, v6.14 in slot B).

---

## 11. File inventory (this directory)

| File | Purpose |
|---|---|
| `switcher.c` | daemon source (gesture + mode check + SIGSTOP-first switch) |
| `tinj_hold.c` | touch injector with long press + `gesture` (tests) |
| `grab_shim.c` | LD_PRELOAD shim for the EVIOCGRAB bypass (fallback c) |
| `evprobe.c` | touch node and raw range probe |
| `test_switcher.py` | end-to-end file-mode test harness |
| `measure_stock_home.py` | geometry of the stock home screen (radius rationale) |
| `dev/` | helper scripts from development; the installer is `../install.sh` (implemented in `../tools/merakiplus.py`) |
