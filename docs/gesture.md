# GESTURE-FIX v6.12 — simpler center-hold gesture + grab bypass + automatic raw range

**Status:** verified on the device, 2026-11-18 (§6). The gesture is the default since v6.12
([CHANGELOG](../CHANGELOG.md)). Boot integration: [boot.md](boot.md).

---

## 1. Root cause (gesture debugging, 2026-11-18)

The A→B gesture did **not trigger physically** on the device with the corner gesture. Findings:

* The touch hardware + driver work (131 IRQs; the stock UI reacts to buttons after an IC reset via
  the driver's sysfs). Orientation CORRECT (the grinder circle top-left opened the grinder).
* The device's ABS_MT raw range is **0..480** — not 4095 as tinj/the sim assumed.
* `/tmp/switcher.log` had no event lines at all while the IRQ count moved. The cause is that the stock
  `demo_v9` grabs `/dev/input/event0` exclusively (`EVIOCGRAB`), so the read-only switcher never sees events.

Consequence: the gesture needs (1) a gesture that can be performed physically without hitting
stock buttons, and (2) a **grab bypass** so the switcher sees events while the stock UI is running.

---

## 2. New gesture specification (v6.12)

| Parameter | Value |
|---|---|
| Gesture | **ONE continuous hold ≥ 5000 ms** in the center of the screen — no multi-press |
| Zone | circle around **(240,240)** with radius **40 px** (the finger must stay inside the zone for the whole hold) |
| Trigger | on **release** after a valid hold (the driver only reports changes; a still hold produces no events in between) |
| Cooldown | 10 s after a trigger |
| Fallback | `SWITCHER_GESTURE=corner` = 3× long press ≥ 1500 ms in x<90, y<90 within 6 s (see [boot.md §2](boot.md#2-gesture-specification)) |

**Environment configuration** (default = center 5000 ms):

| Env | Default | Effect |
|---|---|---|
| `SWITCHER_GESTURE` | `center` | `corner` selects the corner fallback |
| `SWITCHER_HOLD_MS` | 5000 (center) / 1500 (corner) | minimum hold time |
| `SWITCHER_CENTER_X` / `_Y` | 240 / 240 | gesture center |
| `SWITCHER_CENTER_R` | **40** | gesture radius in px (1..240) |

### 2.1 The center is verified to be non-interactive — but a radius of 60 would collide

Measured on a capture of the stock home screen with `measure_stock_home.py`: the four activity buttons
(Grinder/Hot Water/Brew/Steam) are circles with centers ≈ (160,154), (320,154), (160,326), (320,326) and radius
≈ 72 px. **The center (240,240) is background** (between the buttons). But the nearest button edge is only
**≈ 45 px** from the center:

| Button center | Distance to (240,240) | Edge (r≈72) |
|---|---|---|
| (160,154) | 117.5 px | 45.5 px |
| (320,154) | 117.5 px | 45.5 px |
| (160,326) | 117.5 px | 45.5 px |
| (320,326) | 117.5 px | 45.5 px |

A radius of ~60 px would overlap the buttons' touch area: a finger drifting 50 px towards a button during the hold
would trigger the stock button (the stock UI receives ALL touches, also during the gesture). The default radius is
therefore 40 px (5 px margin to the nearest edge), which still allows for finger jitter of ±5–10 px. The radius can be
raised with `SWITCHER_CENTER_R`, at the cost of that drift risk. On the sleep screen the center is also background
(any touch only wakes the screen). On other stock pages the center may contain navigation (harmless — actuators are
only started from the four buttons, with confirmation).

---

## 3. Grab bypass (priority a → b → c, automatic fallback in the switcher)

**(a) Duplicate node (automatic):** the switcher opens **ALL** touch nodes (`event0..9` with
`ABS_MT_POSITION_X`, names TECHWIN/tw31xx preferred) read-only **at the same time** and reads from
all of them (max 4). If there is a duplicate node that the stock UI does not grab, it delivers events
→ the gesture works without interfering with the stock UI. Both nodes being live is harmless: the
gesture state machine is idempotent with respect to duplicated down/up events, and the cooldown
prevents a double trigger. `EVIOCGABS` also works on a grabbed node (a grab only blocks event
delivery, not ioctls) → the raw range is detected regardless. The on-device check was passed by this path (§6).

**(b) Sysfs fallback (automatic):** the tw31xx driver exposes **`lu_coordinate_x`,
`lu_coordinate_y`, `point_num`** in sysfs (found in the strings of the driver module `tw31xx_new.ko`). A grab only affects
evdev clients — not sysfs. The switcher automatically scans `/sys/bus/i2c/devices/*/` (override: `SWITCHER_SYSFS_DIR`)
and polls every 50 ms. **Blindness detection:** if evdev has delivered 0 events since start while sysfs sees touches
(point_num > 0) for ≥ 3 s, it switches automatically to the sysfs source (logged: "evdev BLIND … switching to sysfs
(bypass b)"). If evdev delivers events again, it switches back. `SWITCHER_SOURCE=evdev|sysfs` forces a source;
`SWITCHER_SYSFS_SCREEN=1` if the coordinates are already pixels (default: raw in the detected range — on the device
raw 0..480 ≈ pixels, so the difference is ≤ 1 px and harmless for the center zone).

**(c) LD_PRELOAD shim:** `grab_shim.c` → `grab_shim.so` (ARM EABI5 hard-float, **freestanding `-nostdlib`**: no
DT_NEEDED, no UND symbols — only raw EABI syscalls (ioctl 54, readlink 85) → loads into the stock glibc/armhf process
without a libc dependency). The shim interposes `ioctl` and returns **0 for `EVIOCGRAB` without a
kernel call** — but **ONLY** in processes whose `/proc/self/exe == /customer/demo_v9` (stock,
including watchdog restarts and the runtime B→A launch). All other ioctls and all other processes
(including merakiplus in B mode) get an unchanged pass-through → **merakiplus's own grab is preserved** (no
phantom touches in the SIGSTOPped stock UI). The stock UI believes it is grabbing, but is not → the
read-only switcher sees events.

The export is added to demo.sh's guard line (see [boot.md §4](boot.md#4-installation-procedure-when-the-device-is-online)).
The `-f` test makes a missing .so harmless; the export is inherited by the `test.sh` watchdog → a
stock UI restarted by the watchdog also gets the shim.

**Risk (c):** the stock UI ONLY loses its exclusivity on event0 — evdev still delivers to the stock
UI as before (a grab only takes events away from *other* readers). The stock UI's own input behavior
is unchanged; merakiplus's grab in B mode is unchanged. The shim is only used when (a) and (b) fail.

---

## 4. Raw range alignment (screen ↔ raw identical everywhere)

Common formula (the inverse of tinj.c): `screen = (raw−min)·480/(max−min+1)`;
injection: `raw = px·(max−min+1)/480` (floor → ±1 px rounding, harmless for the zone).

| Component | Range source | Fallback |
|---|---|---|
| switcher (device) | `EVIOCGABS` (ST+MT, MT takes precedence) when opening each node | **0..480** (device constant) |
| switcher (file mode) | `SWITCHER_RAW_MAX` | **0..480** (sim-fed streams pass 4095) |
| tinj / tinj_hold | `EVIOCGABS` | **0..480** |
| merakiplus (device) | `EVIOCGABS` in `inp_open` | 4095 (only if ALL ioctls fail — does not happen on the device) |
| merakiplus (SIM) | declared 0..4095 (SIM HAL, no ioctl) | — |
| sim/proto.py | `touch_raw(px, rmin, rmax)`; `DEVICE_RAW_MAX = 480` as a constant | default 4095 = the SIM's declared range |

`pick_ranges()` (pure logic) is unit-tested: no ioctl replies → 0..480; MT takes precedence over ST;
a 4095 reply → 4095 (automatic detection works both ways).

---

## 5. Local verification

| Gate | Result |
|---|---|
| `build.sh` (ARM static switcher/tinj_hold + ARM .so + host builds, `-Wall -Wextra -Werror`) | 0 warnings |
| `grab_shim.so` ELF gate: no DT_NEEDED, no UND symbols, only `ioctl` exported, hard-float | pass (build.sh gate) |
| `switcher_selftest` (center hold, limits, drift, corner fallback, scaling for both ranges, pick_ranges, sysfs samples, env, mode logic) | pass |
| `grab_shim_selftest` (decision matrix + live ioctl no-op/pass-through) | pass |
| `test_switcher.py` (file-mode e2e: center positive/negative, raw-4095 override, corner positive/negative, center-vs-corner, env override) | pass |
| Legacy upgrade: a v6.11 guard line is upgraded to the new one, exactly ONE line | pass |

Checksums of the shipped binaries are in [bin/MD5SUMS](../bin/MD5SUMS).

---

## 6. On-device verification (2026-11-18)

**Result: verified on the device, 2026-11-18. All gates green.** The bypass that worked is (a): a single touch
node that the stock UI does not grab delivers the events.

The check plan covered, with the user at the machine and the stock UI idle:
1. preflight (stock A running, config baseline md5 unchanged, machine idle);
2. node inventory: touch nodes and raw ranges (0..480);
3. grab diagnosis: which touch nodes deliver events while the stock UI runs;
4. sysfs probe: `point_num`/`lu_coordinate_x/y` samples while the center is held;
5. bypass selection by priority (a, then b, then c);
6. switcher restart; the startup log shows the CENTER hold and the sources;
7. A→B by a user's center hold of ≥ 5 s, no reboot (exe link `/new_customer/demo_v9`, switcher log);
8. B→A by the on-screen "Switch to original NOW" button;
9. final gates: config md5 unchanged, flag absent, switcher running.

The check procedure is not part of the repository. The checks needed no reboot and no writes to config, flag, UART or fb.
Device writes were limited to the boot binaries, and for bypass (c) only, to demo.sh and one restart of the stock UI.

---

## 7. REVERT (undo the grab bypass / gesture fix)

`./revert.sh` removes all of this (README). The parts, by hand:

* **Gesture only:** `kill $(pidof switcher)`, then `rm -f /new_customer/merakiplus/boot/switcher`. The guard line is
  harmless without the binary (the `[ -x … ]` gate, boot.md §5.2).
* **Shim only:** `rm -f /new_customer/merakiplus/boot/grab_shim.so`. The guard line exports `LD_PRELOAD` only if the
  file exists. The running stock UI keeps the preload until it restarts: `kill $(pidof demo_v9)` makes the watchdog
  restart it without the preload (or reboot).
* **Corner gesture instead of the center:** start the switcher with `SWITCHER_GESTURE=corner` (env in the guard line or
  a manual start). The corner logic is unchanged and tested.

---

## 8. Impact on the sim

* `sim/proto.py`: `DEVICE_RAW_MAX = 480` is a constant; `touch_raw`/`touch_stream` keep the SIM's declared 0..4095.
* `sim/run_e2e.py` (`run_gesture`) sets `SWITCHER_RAW_MAX=4095` and the scenario's `SWITCHER_GESTURE` for the switcher it runs.
* `merakiplus.c` is unchanged: the device path detects the raw range via `EVIOCGABS`. The 4095 fallback applies only if all
  ioctls fail.

---

## 9. Deliverables (v6.12)

| File | Contents |
|---|---|
| `boot/switcher.c` | center-hold gesture + multi-node (a) + sysfs fallback (b) + automatic raw range |
| `boot/grab_shim.c` | LD_PRELOAD bypass (c), freestanding ARM .so |
| `boot/tinj_hold.c` | long press injector with `gesture center/corner` |
| `boot/test_switcher.py` | file-mode end-to-end test of the switcher |
| `boot/measure_stock_home.py` | geometry measurement of the stock home screen (radius rationale) |
| `build.sh` | builds and self-tests (host and ARM) |
