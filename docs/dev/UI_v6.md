# UI_v6 — Meraki+ display UI: design and implementation notes

**Source:** `src/merakiplus.c` (one file, plain C, no dependencies) · **Shipped binary:** `bin/merakiplus` (static ARMv7, built by `./build.sh`) · **Revert:** `./revert.sh` ([README](../../README.md#remove-meraki-revert)) · **Boot integration:** [boot.md](../boot.md) · **Spec:** [PARITY.md](PARITY.md) and `sim/fixtures/parity_spec.json` · **Versions and dates:** [CHANGELOG.md](../../CHANGELOG.md)

**Identifier:** the product is **Meraki+**; `merakiplus` is the technical identifier (source file, binary, `/new_customer/merakiplus/`, environment variables, logs). The UI is in **English (default)** and **Danish**; this document quotes the English texts.

**Status:** results of on-device runs are not recorded in this document; see §11 and the linked docs. The alignment of `SET[]` with the spec was checked automatically (the checker is not in this repository). Estimated and locked parameters are listed in [ui-guide.md §4.4](../ui-guide.md#44-what-is-still-estimated-or-locked).

---

## 1. What's new compared to v4

| Area | v4 | v6 |
|---|---|---|
| Keep-awake | wrote `word1=1` (= sleep/drain, **bug**) | writes **`word1=0`** at start + every 30 s; every 3 s if the mirror shows `word1≠0` |
| Writes | power/awake only | a write queue with CRC + ACK wait + **one** retransmit (150 ms → retransmit → 300 ms → error); a **frame policy** on every cmd6 frame: write bands, trigger words and per-word spec range (§7a) |
| Activities | inert pills | GRIND / BREW / WATER / STEAM with observed recipes, **hold-to-start** (650 ms), STOP for steam |
| Settings | none | 24 config rows on 3 pages (21 editable, 2 locked, 1 sensor) + UI LANGUAGE (its own file), stepper detail, SAVE/CANCEL, atomic `config.json` persistence with backup + md5 log |
| Phases | idle/grind/brew/hot water | + **STEAM** (`work_sta & 0x4020`), ASLEEP (`word1==1` or bit 8 cleared), ERROR (E1/E2/E3), OFFLINE, HEATING UP/READY, DONE |
| Graphics | 5×7 block font, full-page redraw | a custom anti-aliased stroke font, AA primitives, a gauge with glow, a dirty-rect compositor, slide/crossfade, ripple, toasts, splash |
| Input | events also go to demo_v9's queue | `EVIOCGRAB` (exclusive) — see §7.4 |
| Poll | words 0..111 | + `cmd3 sub112 len3` every second (words 112..114 for pre-infusion/group temp) |

Kept unchanged: the global circle clip (chord mask in `pset`/`hspan`, R=234), the 10 Hz poll pattern (sub0/sub33 @ 50 ms alternating + sub56 @ 200 ms), CRC counters, the cmd9 version reply, a graceful exit on SIGINT/SIGTERM, **the run.sh contract** (SIGSTOP/SIGCONT; run.sh is not changed).

---

## 2. Design system

**Colors** (near-black with a radial vignette, ordered dither against banding; pure black outside R=234):

| Token | RGB | Use |
|---|---|---|
| text 1 / 2 / 3 | 242,244,247 / **176,183,196** / **140,147,162** | values / sub-lines / micro labels — contrast measured in the self-test: text 3 ≥ 4.5:1 on the background, surfaces 1 and 2; text 2 ≥ 7:1 |
| disabled | 98,105,120 | inactive icons, stepper signs at the limit, offline hero, disabled SAVE — ≥ 3:1 (large glyphs), deliberately weaker than text 3 |
| surface 1 / 2 / 3 | 25,28,35 / 37,41,51 / 52,57,70 | chips, buttons, pressed state |
| accent "crema" | 244,192,122 | **the only UI accent**: settings values, SAVE, stepper ring, splash |
| ok / warning / error | 98,222,168 / 255,190,84 / 255,96,96 | toasts, CRC chip, errors |

Semantic phase colors (used consistently on the gauge fill, lit ticks, phase chip, sub-line, chart and active button):

| Phase | Color | | Phase | Color |
|---|---|---|---|---|
| OFFLINE | gray 124,130,144 | | GRINDING | lime 174,228,112 |
| ASLEEP | indigo 136,144,222 | | PRE-INFUSION | blue 92,180,255 |
| ERROR | red 255,96,96 | | EXTRACTION | copper 255,142,68 |
| HEATING UP | amber 255,186,84 | | HOT WATER | cyan 70,216,230 |
| READY / DONE | mint 98,222,168 | | STEAM | violet 198,152,255 |

**Typography:** a custom stroke font (stroke-drawn glyphs on a 10-unit grid, rasterized with a distance field → real anti-aliasing, cached per size). Deliberately **upper-case typography with letter spacing**; numbers are **tabular** (all digits the same width, so values do not jump). Full ÆØÅ. Scale (cap height px): XS 11 · S 14 · M 18 · L 26 · XL 44 · XXL 66 (hero number). Icons (bean, cup, drop, steam) are glyphs in the same engine.

> Design decision: a stroke font rather than a scaled 5×7 bitmap font, because a 5×7 font scaled ×8 gives staircase edges. Still plain C without dependencies; the font data is ~70 lines in the source.

**Grid:** a centered column; everything lies inside the gauge's inner radius (~193). List rows: 336×50 px chips, 58 px pitch, corner radius 16. Pills: fully rounded, a 2 px soft shadow.

**Gauge:** a 270° arc (135°→405°), center line r=214, thickness 14, round ends, a dark→light gradient along the fill, a white "head" dot, a soft glow ±5 px, 50 ticks (every 5th larger) r 225..232 that light up in the phase color up to the value, a white **target marker** across the ring. During a brew a thin white inner ring (r=198) = weight progress towards the auto-stop.

**Motion:** exponentially eased gauge fill (τ≈110 ms) · a sweep from zero when the gauge changes scale (temperature ↔ weight ↔ pressure) · a 300 ms color crossfade on a phase change · touch ripple (360 ms) · a pressed state on all buttons · a hold ring around the activity button · a pulsing ring on the active activity · page slide 260 ms (ease-in-out) · crossfade 200 ms into/out of the detail · toast fade/slide · splash with an arc sweep (1.5 s).

---

## 5. The save path: order and reload semantics

SAVE is **all-or-nothing** and runs in this order (the same as the stock UI's onClick handlers: MCU first, then config — PARITY §5 item 8):

1. **Guards:** value within the range, config loaded, no activity in progress, link up (for MCU parameters), write queue empty.
2. **MCU write** (if the parameter has a word): a cmd6 block through the frame policy → wait for the `0x86` ACK with echo. No ACK after one retransmit → toast *"SAVE FAILED · NO ACK · NOT SAVED"*, the config is not touched.
3. **config.json persistence** (`cfg_set_int`): fresh read → md5 → `cfgbak/config.json.orig` is created if it is missing (**pristine, never overwritten**) → `cfgbak/config.json.bak` (rolling) → new contents where **only the number token** of the one top-level field has been replaced → `/customer/.merakiplus_cfg.tmp` → `fsync` → reread and compared → `rename()` → `fsync` of the directory → a line in `cfgbak/config_writes.log` → the flag file `cfgbak/RESTART_NEEDED`. The same steps (`cfg_commit`) save *SYSTEM › WI-FI*'s `ssid` + `password` + `wifionoff` in one write (`cfg_set_wifi`; string values in cJSON's escapes; a missing key is added, a duplicated one refused; the log line has lengths only).
4. If step 3 fails, the **old** value is sent to the MCU again (rollback), and the UI shows *"CONFIG ERROR · NOT SAVED"*.

**Format parity with the stock UI.** The stock UI's `setNumber` immediately writes the whole tree with `cJSON_Print` (`fseek/ftruncate/fwrite/fflush/fsync`, PARITY §1.2). merakiplus keeps the safer pattern (tmp + rename + backup + md5), but the result is **byte-identical** to what the stock UI would have written itself. An independent re-creation of the `cJSON_Print` format showed that (a) the baseline file is in exactly that format, (b) merakiplus's file after a SAVE equals `cJSON_Print(baseline with the field changed)`, (c) the field order is unchanged and no field has been added. merakiplus never adds keys and never touches strings or `presetStore`.

**Reload semantics (PARITY §1.4):**

| Who | When a SAVE takes effect |
|---|---|
| **The controller (MCU)** | **immediately** — the cmd6 write is ACKed before the config is touched |
| **merakiplus** | immediately |
| **The stock UI (demo_v9)** | **only after a restart** (`kill $(pidof demo_v9)`; the watchdog starts it again in < 4 s). At startup it reads `config.json` and **boot-pushes** the values to the controller itself: `cmd6 sub1 len30` (words 1..30) + `cmd6 sub112 len3` (words 112..114) |

This means:
* After a restart the config, the stock UI and the controller are **automatically in sync** — also for a field whose MCU write might have been lost.
* **Without** a restart (only exit → SIGCONT; *SWITCH TO ORIGINAL NOW* in run.sh mode) the stock UI keeps running with its **old RAM mirror**. It shows old values, and its next block write (e.g. a brew start `sub5 len18`, which sends words 11/14/17 along) sends the **old** values to the controller again. Its own next config write also writes out its old tree. Therefore: **restart demo_v9 after an merakiplus SAVE, before the stock UI is used.** `RESTART_NEEDED` marks that this is pending, and merakiplus prints a reminder on stdout on exit.
* **merakiplus never kills demo_v9 itself** — that would break the run.sh contract (run.sh SIGCONTs the PID it started with). The restart is a manual step.
* The UI text in the detail view therefore says *"CONTROLLER NOW + CONFIG"* / *"STOCK UI: AFTER RESTART"*.

Paths can be redirected: `MERAKIPLUS_CONFIG` (default `/customer/config.json`), `MERAKIPLUS_BAKDIR` (default `/new_customer/merakiplus/cfgbak`), and `MERAKIPLUS_LANGFILE` (default `/new_customer/merakiplus/lang`; the UI language, which does **not** go through the save path).

---

## 6. Activity control

Frames are built by `act_push()`; only the config-derived fields are substituted, the rest is as observed. The self-test compares them **byte for byte incl. CRC** with the recorded frames:

| Activity | Block | Contents | Source | Stop |
|---|---|---|---|---|
| GRIND | sub3 len4 | `1, dose, 60, 1` | live capture | auto at weight · **STOP GRIND** = `sub6 len1` word 6 = 0 ([§18](../ui-guide.md#18-manual-stop-v613)) |
| BREW | sub5 len18 | `60,0,0,0,1,0,temp,0,60,level,60,0,water,0,0,0,0,1` | live capture | auto at weight (predictive) · **STOP BREW** = `sub22 len1` word 22 = 0 ([§18](../ui-guide.md#18-manual-stop-v613)) |
| WATER | sub9 len11 | `1,0,temp,0,60,level,60,1,water,0,0` | live capture | auto at weight · **STOP WATER** = `sub16 len1` word 16 = 0 (+ `sub19 len1` word 19 = 0 if word 19 ≠ 0) ([§18](../ui-guide.md#18-manual-stop-v613)) |
| STEAM | sub24 len8 | `1, target, 0,0,0,0,0,0` | live capture (byte-identical with the stock UI) | auto at milk (word 48) ≥ target (word 25) · **STOP STEAM** = the same block with word24=0 — only for latched steam |

* **Before BREW** the MCU mirror is compared with the config; only on a difference are `sub23 len1` (brew weight) and/or `sub112 len3` (pre-infusion + group temp) sent first. word113 is only compared on the high byte ([ui-guide §4a](../ui-guide.md#4a-quirks-from-the-spec--and-what-merakiplus-does-about-them), item 7). If a frame in the sequence cannot be queued, none of them are queued.
* **Guards** (otherwise a toast with the reason): link up, not ASLEEP, no error code, no activity in progress, write queue empty, all frame-relevant config values loaded and within spec, and the water mode is the observed one (`hotWaterMode=1` auto) — manual water has no observed recipe. Grinding by time (`grindMode=2`) starts since stop by time ([ui-guide.md §30](../ui-guide.md#30-stop-by-time-grind-mode--brew-mode--time)).
* **Intent:** every start frame declares which start words it may set (GRIND 3+6, BREW 9+22, WATER 9+16, STEAM 24). Everything else is rejected (§7a).
* **The auto-stop expectation** is shown in the sub-line (*"AUTO-STOP AT 36.0 G · OR STOP"*; *"AUTO-STOP AT 65.0° · OR STOP"*) and as a marker/inner ring.
* **Manual STOP:** while grind, brew or water is running, **STOP GRIND / STOP BREW / STOP WATER** is shown where the start icons are (touch area 180 × 56 px). Tap → *"STOPPING WATER…"* → stop frame → *"WATER STOPPED"* once the MCU has cleared the bits. Details: [§18](../ui-guide.md#18-manual-stop-v613).
* **Steam (proven live with the stock UI; the capture notes are not in this repository):** after the start, *"STARTING STEAM…"* is shown; the steam starts by itself about 0.2 s after the write, without the wand being opened. The chip is then **STEAM·AUTO** with the target (word 25), the auto-stop expectation and a STOP button. If the wand is opened without a start from the screen (flush), the chip is **STEAM·WAND**: no auto-stop expectation, no STOP button — it stops when the wand is released, and merakiplus sends nothing. Steam on top of a brew (work_sta `5327`) is shown as the brew's page with a steam badge and the milk temperature in the stat row. The concurrent-phase cases are in [concurrent-brew-steam.md](../concurrent-brew-steam.md).
* HOME has no REVERT button. The way back to the stock UI is SYSTEM → *SWITCH TO ORIGINAL NOW* (blocked during an activity; the MCU auto-stops by itself), the switcher gesture and run.sh's trap.

---

## 7. Protocol and system details

1. **Keep-awake:** `AA 55 06 01 01 00 00 C5 33` (word1=0). Start sequence: `sub0=[1]`, `sub1=[0]`.
2. **Phase detection** (`phase_raw`): `0x4020` → STEAM · bit 6 → GRINDING · bits 1+2 → brew (bit 9 = extraction) · bits 1+3 → HOT WATER · E1/E2/E3 ≠ 0 → ERROR · `word1==1` or bit 8 cleared → ASLEEP · word40 < word11 − 2.0 °C → HEATING UP · otherwise READY. `phase_raw` is what the guards and the state contract use. HOME shows `phase_main`: grind / brew / water take precedence over steam, and the steam path is decided by word 24 while `0x4020` is set (≠ 0 → AUTO, sticky; = 0 → WAND; word 44 bit0 / word 46 confirm).
3. **Error/empty states:** OFFLINE after 1.5 s without a valid frame · CRC chip for 10 s after a CRC error · error codes decoded into plain language (registermap §2.7; the code E1/E2/E3 is shown dimmed in the chart field with a reference to DIAGNOSTICS) · the empty chart says what you can do (*HOLD AN ICON TO START* / *SWIPE FOR SETTINGS*, or the reason why the start is blocked).
4. **`EVIOCGRAB`:** while demo_v9 is SIGSTOPped, the kernel still puts every touch into its evdev queue, and it replays them after SIGCONT. The UI has many touches in the middle of the screen — exactly where the stock UI's Grinder/Brew/Steam/Hot Water buttons are — so merakiplus takes an exclusive grab of the input device and releases it on exit. **Side effect:** `tinj` (another process) cannot inject while the grab is held. `MERAKIPLUS_NOGRAB=1` disables the grab for tinj runs.
5. **Read-only:** `MERAKIPLUS_READONLY=1` blocks all cmd6 writes (also keep-awake and the boot push) — for the first screen/touch round.
6. **Boot push:** after the start sequence, when the link is up and work_sta has been read: `cmd6 sub1 len30` + `cmd6 sub112 len3` from config.json — the stock UI's own two blocks — through the frame policy and the write queue. If an activity is already running at startup, it is skipped (activity guard). `MERAKIPLUS_NOBOOTPUSH=1` disables it.
7. **RX parser:** a frame is only accepted with its full length and a valid CRC; a candidate with an impossible length is discarded immediately, and an incomplete candidate is discarded after 400 ms (`RX_RESYNC_MS`), so the parser finds the next `AA 55`. Counted on DIAGNOSTICS (*RX CRC / RESYNC*).
8. **Clock:** all times are `ms_t` (`int64_t`), derived from `CLOCK_MONOTONIC`. The main loop's timers are in `lt`. A 32-bit clock (`long` on the device) wraps after 24.86 days, so a build with a 32-bit clock must not run as a permanent slot B boot.
9. **Re-push after an MCU restart:** if the version request (`0x89`) arrives again more than 200 ms after the boot push, or words 112 and 113 are both 0 in three reads in a row on an idle machine, the boot push is sent again — the same blocks, the same frame policy, the same activity guard; at least 5 s between two, at most 3 signature-triggered ones per 10 min. DIAGNOSTICS: *RE-PUSH n · 1-30*. `MERAKIPLUS_NOBOOTPUSH=1` also disables it.

---

## 7a. Safety assertions: the frame policy

The MCU has **no range checks** (cmd6 = `memcpy` + ACK), and some words are triggers that the MCU consumes: 3/6/9 = start/tare, **26/27 = weight calibration (writes MCU flash)**, **30 = MCU reboot**. Therefore **every** cmd6 frame — settings SAVE, activity start, sync before a brew, keep-awake, rollback — goes through one gate, `wq_push_t()` → `frame_policy()`, before it can reach the UART:

| Layer | Rule | Enforced |
|---|---|---|
| Write bands | only words 0..31 and 112..114 | runtime |
| **TRIG_NEVER** = words 26, 27, 30 | must **never** be ≠ 0. No caller can allow them | runtime **+ compile time** (`_Static_assert`: no intent mask overlaps TRIG_NEVER) |
| **TRIG_START** = words 3, 6, 9, 16, 22, 24 | may only be ≠ 0 in a frame if the caller has explicitly named the word (`I_GRIND`, `I_BREW`, `I_WATER`, `I_STEAM`) | runtime + compile time (intent ⊆ TRIG_START) |
| Per-word range (`word_ok`) | words 4/11/14/17/23/25/2/112/113/114 must lie within the `SET[]` range · words 5/13/15 = 60 · word 0 = 1 · word 1 = 0 · **all other words = 0** (7, 8, 10, 12, 18–21, 26–31) | runtime |

Consequences: merakiplus cannot send calibration, reboot, drain (28/29), self-test (8), sleep/drain (word1 = 1) or the manual water switch (19) — not even through a future code bug. A settings SAVE can never start an activity. Three paths are allowed by an explicit intent, and no other caller can use them: **STOP STEAM** clamps the target word into the range, so a stop can never be rejected; power-off (`I_POWEROFF`, word 0 = 0) only from the physical power button ([ui-guide §19](../ui-guide.md#19-the-power-button-v614)); and the back-flush arm, word 20 = 1 (`I_CLEAN`), only from *SYSTEM › CLEANING* ([ui-guide §28](../ui-guide.md#28-cleaning-cycle-v627-issue-25)).

A rejected frame is not queued, is counted in `wq.n_block` (DIAGNOSTICS: the fourth number in **CMD6 OK·RTX·ERR·BLOCK**, amber if ≠ 0) and gives the toast *"REJECTED BY FRAME POLICY"* / *"WRITE REJECTED"*. On exit merakiplus prints the count on stdout. **Expected value in all normal use: 0.**

**Audit of the frames against the write atlas (PARITY §3)** — no deviations found; the frames send 0 in words 26/27/30:

| Frame | Atlas | Trigger words in the frame | Result |
|---|---|---|---|
| GRIND `sub3 len4` | §3.1 | 3 = 1, 6 = 1 (intended) | byte-identical with BREW W1 |
| BREW `sub5 len18` | §3.2 | 9 = 1, 22 = 1 (intended); 6 = 0, 16 = 0 | byte-identical with BREW W3 |
| WATER `sub9 len11` | §3.3 | 9 = 1, 16 = 1 (intended); 19 = 0 | byte-identical with the stock UI's water frame |
| STEAM start/stop `sub24 len8` | §3.4 | 24 = 1/0; **26 = 27 = 30 = 0**, 28/29/31 = 0 | byte-identical with the stock UI's steam frames |
| sync `sub23 len1`, `sub112 len3` | §3.7–3.8 | none | ok |
| settings SAVE (10 word types) | §3.7–3.8 | **never covers** words 3/6/9/16/22/24/26/27/30 | ok — `grindMode` is sent as `sub2 len1`; the stock UI's `sub2 len2` would also send start word 3 |
| keep-awake `sub0=[1]`, `sub1=[0]` | §3.8 | none | ok |

`sub18 len14` (steam mirror sync, §3.5) and `sub4 len21/22` (NFC/preset, §3.6) are not used by merakiplus.

---

## 8. Rendering and performance

* **Layers:** `bgpure` (vignette, built once) → `bgbase` (+ the page's static text) → `slay` (+ gauge) → `canvas` (+ widgets + overlays).
* **Gauge LUT:** angle/coverage/glow per pixel are computed once; per frame only the pixels in the changed angle interval are recomputed.
* **Widgets** have a signature (a hash of the contents) and a fixed rect; they are only drawn when the signature changes or their rect is hit by damage.
* **Present:** only dirty rects are copied to the fb; because of the page flip the union of this and the previous frame's rects is copied. No change → no flip. 30 fps during animation/touch, 10 fps otherwise.

Measured on the Mac (host), not on the device:

| Scenario | host ms/frame |
|---|---|
| brew, animated gauge + chart + numbers | 0.03 (max 0.07) |
| full rebuild of a page | 0.19 |
| page slide | 0.17 |
| idle without changes | 0.001 |

Even with a pessimistic factor of 100 for the Cortex-A7 this is below the 30 ms budget, but it is an extrapolation. **The DIAGNOSTICS page shows the real frame time on the device** (`FRAME MS NOW/MAX`, max over 5 s) — it must be read in the test (§11 C).

---

## 9. Remaining assumptions and deferred items

**Assumptions that remain after the alignment:**
* The two ESTIMATE maxima and the volume selector's mapping ([ui-guide §4.4](../ui-guide.md#44-what-is-still-estimated-or-locked)).
* `grindMode` is written as `sub2 len1`. The stock UI uses `sub2 len2`, which also writes word 3 (the grind start trigger); merakiplus deliberately keeps the trigger word out of the frame. The MCU is a plain `memcpy`, so word 2 gets the same value.
* The meaning of `Temperature` (0 = °F, 1 = °C) is the spec's; `timemode` is proven from the code ([ui-guide §4a](../ui-guide.md#4a-quirks-from-the-spec--and-what-merakiplus-does-about-them)).
* The language names come from the spec's index order 0..10 and are shown in the UI language. The field only controls the stock UI, and only after its restart.

**Item 8 of the alignment — language, time zone, presets:**
| Topic | Decision | Why |
|---|---|---|
| **STOCK LANG.** | **unlocked**, 0..10 | The spec proves the table: 11 language strings @ 0x166d84..0x166df4, index 0..10, confidence H. The handler [0xe1c78] is only `setLangType(idx)`. I have also checked that the language choice does not affect OTA: `GetUpdateLatestVersion` [0x1375b4] uses a **hard-coded** `"English"` in the manifest URL |
| **TIME ZONE** | **locked** | The spec gives `min`/`max` = null: "UTC offset index" without a table size. The field drives `time_sync_thread` + the DST calculation; an index outside the table has not been proven harmless |
| **Presets** (`presetStore`) | **deferred** | The spec gives the block frame (`sub4 len22`, words 4..25) and the field names (`name, iconId, grind, dose, brewTemp, yield, steamLevel, milkTemp`, `currentIndex`, `presetAppliedIndex`), but **not** a complete proven format: `template_words` is null, there are 6 numeric fields vs. 5 words (4/11/23/14/25) without a field→word mapping or units, and the current `presetStore` is `{}`, so there is no example of the serialization. Saving a preset also requires writing a nested object and adding the key `presetAppliedIndex` — merakiplus's writer deliberately only replaces one number token and never adds keys. Guessing here would write a structure the stock UI might not be able to parse |
| **NFC** | deferred | requires the MF522 driver + card format; the spec itself recommends leaving it out |

**Other deferred items:**
| Topic | Why |
|---|---|
| Manual stop of grind / brew / water | Implemented: see [ui-guide §18](../ui-guide.md#18-manual-stop-v613). |
| Manual water (`hotWaterMode=2`) | no observed start recipe; the start is blocked with an explanation. The setting can still be saved — it then applies to the stock UI. (Grinding by time: ui-guide.md §30) |
| Volume preview, merakiplus's own auto-sleep | a SAVE of a sound setting plays a test tone instead of a preview ([ui-guide §20](../ui-guide.md#20-sound-v618)); merakiplus keeps the machine awake by design |
| Pressure | the machine has no pressure reading (word 51 is power); see [calibration.md §16](../calibration.md#16-word-51-is-power-not-pressure-issue-22) |
| Kinetic scrolling | direct dragging is enough for 5–10 rows |

---

## 10. Build and preview

Build everything with `./build.sh` (device, tools, host SIM, self-tests → `build/`) or `./build.sh host` (only what CI needs). Toolchain: zig 0.17.1. The device line in `build.sh` is `zig cc -target arm-linux-musleabihf -mcpu=cortex_a7 -static -O2 -s src/merakiplus.c`. The step-by-step commands, the self-test and the preview build are in [CONTRIBUTING.md](../../CONTRIBUTING.md).

The preview build (`-DMERAKIPLUS_PREVIEW`) has these modes: `--selftest <config.json>` · `--bench <config.json>` · `--dump-table` (SET[] as TSV) · `--dump-strings` (the string table as TSV: id, class, EN, DA) · `--textw "TEXT"…` (pixel widths) · `--is-merakiplus <file>…` (the BOOT UI guard's binary recognition; exit 0 = all are merakiplus). Previews are written as framebuffer dumps.

The self-test covers: the observed activity frames (keep-awake, GRIND, BREW, WATER, STEAM start/stop), byte-identical incl. CRC; word 112/113 packing for all combinations of pre-infusion switch, pressure, time and pause; a trigger-word audit (no settings frame covers a trigger or start word, and every activity frame has exactly its intended start words); negative tests (word 30 = 1, words 26/27 ≠ 0, start words without or with the wrong intent, out-of-spec values), all rejected and counted; the equivalence of the boot push with the stock UI's own model of the config → mirror mapping; the layout and touch targets; config persistence (every editable field saved as min → max → original, md5 back at the baseline); and out-of-spec handling (proven limits are not extended, an enum outside the table gives no lookup outside the name array).

Check results (self-test counts, previews, spec alignment) come from the commands in CONTRIBUTING.md. Counts from earlier versions are not kept here.

---

## 11. ON-DEVICE TEST PLAN (for the integration engineer)

> **Language:** a fresh installation starts in **English**. The texts quoted here are the English strings.

The order goes from harmless to running actuators; stop at the first deviation. Run results are not recorded in this document; the linked docs hold them (e.g. [power.md](../power.md) for the power button).

**A. Preparation**
- [ ] Baseline: `pidof demo_v9`, `md5sum /customer/config.json` (expected `<config-md5-redacted>`), `cat /sys/class/pwm/pwmchip0/pwm2/duty_cycle` (expected 37), fb capture.
- [ ] Fetch a local copy of `/customer/config.json` (independent of merakiplus's own backups).
- [ ] Upload the binary to `/tmp`, md5 round trip. Install only after B–F, with run.sh unchanged.

**B. Read-only round** — `MERAKIPLUS_READONLY=1 MERAKIPLUS_NOGRAB=1`
- [ ] Splash → HOME is shown; fb capture of all 5 pages; `check_circle.py` = 0 violations.
- [ ] DIAGNOSTICS: LINK OK, RX OK increases, RX CRC / RESYNC = 0 / 0, CMD6 = 0/0/0/0, **FRAME MS MAX < 30**; scroll one row: BOOT PUSH = OFF / OFF (read-only sends nothing).
- [ ] The values in the three lists match `config.json`; no row is red (out of spec); `MIRROR 112-114` shows `0104 0605 70` (or `0104 0606 70` if there has been a brew since the stock UI's boot — see L).
- [ ] WATER SENSOR (STEAM · WATER) follows the BREW BOILER number on HOME; the row has no −/+.
- [ ] TIME FORMAT shows **24-HOUR** (config `timemode=1`), HOME's top line shows a 24-hour clock, and the stock UI's clock is 24-hour. If not, the finding in [ui-guide §4a](../ui-guide.md#4a-quirks-from-the-spec--and-what-merakiplus-does-about-them) is wrong: report back.
- [ ] Swipe + edge tap change the page; SYSTEM → *SWITCH TO ORIGINAL NOW* → SWITCH NOW → demo_v9 SIGCONT, the stock UI redraws itself.

**C. Write round without actuators**
- [ ] Start without `MERAKIPLUS_READONLY`. DIAGNOSTICS: AWAKE = YES, WORK_STA = `0101`, CMD6 OK ≥ 4 (PowerOn, awake and the two boot push blocks — see Q), ERR = 0, **BLOCK = 0**. The boilers hold their temperature for 5 min (a keep-awake that writes `word1=1` would let them cool down).
- [ ] FRAME MS during slide, scroll and hold repeat: read MAX.

**D. EVIOCGRAB** (a physical finger, without `MERAKIPLUS_NOGRAB`)
- [ ] Tap around on HOME and in the lists, then *SWITCH TO ORIGINAL NOW*: the stock UI must **not** react to any of the touches.
- [ ] `kill -9` on merakiplus: the grab is released, the stock UI reacts normally to touch after SIGCONT.

**E. Settings matrix** — for each row: open → change → SAVE → verify → set back → SAVE → verify

| Parameter | Test change | Verify after SAVE |
|---|---|---|
| BRIGHTNESS | 9 → 5 → 9 | duty 37 → 65 while editing (live), 65 after SAVE, 37 after revert; CANCEL restores the duty |
| BREW TEMP | 87.0 → 88.0 → 87.0 | DIAGNOSTICS CMD6 OK +1; `word 11` = 880 (the HOME sub-line shows TARGET 88.0°) |
| GROUP HEAD | 70 → 80 → 70 | `MIRROR …/114` = 80; cannot go above 80 (estimate) |
| PRE-INF. PRESSURE | 4 → 3 → 4 | `MIRROR 112` = `0103` → `0104`; cannot choose anything but 3/4 |
| STEAM LEVEL | MEDIUM → STRONG → MEDIUM | word 14 = 4 → 3 |
| HOT WATER | 40 → 50 → 40 g | word 17 = 500 → 400; steps of 10 g |
| STOCK LANG. (config only) | ENGLISH → GERMAN → ENGLISH | config only (`language` 0 → 1 → 0); see F for the stock UI |
| PRE-INF. TIME | 6 → 7 → 6 | `MIRROR 113` = `0705` |
| PRE-INFUSION | ON → OFF → ON | `MIRROR 112` = `0004` → `0104` |
| GRIND DOSE | 18.5 → 18.0 → 18.5 | word 4 |
| MILK TEMP | 65.0 → 60.0 → 65.0 | word 25 |
| VOLUME (config only) | 31 → 30 → 31 | only the config changed, the CMD6 counter unchanged |

For **every** SAVE:
- [ ] `md5sum /customer/config.json` = `md5_after` in the last line of `cfgbak/config_writes.log`.
- [ ] A `diff` against the previous version shows **only** the one number changed.
- [ ] `cfgbak/config.json.orig` still has the baseline md5; `config.json.bak` = the version before.
- [ ] No `/customer/.merakiplus_cfg.tmp` left behind.
- [ ] After the whole matrix: `md5sum /customer/config.json` = baseline.
- [ ] Error path: a stopped MCU reply cannot be provoked safely — skip; covered by the self-test.

**F. Reload semantics**
- [ ] Save one change, *SWITCH TO ORIGINAL NOW*: the stock UI still shows the **old** value (expected), and merakiplus has printed the restart reminder on stdout.
- [ ] `kill $(pidof demo_v9)` → the watchdog restarts it → the stock UI shows the **new** value → set it back via merakiplus or the stock UI, verify the baseline md5.
- [ ] Optional: STOCK LANG. → GERMAN, restart demo_v9, the stock UI is in German; set back to ENGLISH + restart.

**G. Activities** (supervised, water in the tank, hand on the switch)
- [ ] GRIND (portafilter in): hold the button → phase GRINDING within 3 s → auto-stop near the dose → DONE. Compare the TX frame with `aa 55 06 03 04 01 00 b9 00 3c 00 01 00 5d 6e`.
- [ ] WATER (cup underneath): auto-stop near 40 g.
- [ ] BREW: PRE-INFUSION (blue) ≈ 6 s → EXTRACTION (copper) → auto-stop ≈ 34–37 g; the inner ring reaches 100 %.
- [ ] A short tap on an activity button does **not** start anything.

**H. Steam session with milk** (the recipe was proven live with **the stock UI**; use **R2–R6** for the latched-steam behaviour)
- [ ] Cold milk in the jug, probe/nozzle down. Hold STEAM → *"STARTING STEAM…"*.
- [ ] The steam starts on the write alone, after about 0.2 s (answered live). If the wand is opened without a write, it is a flush (R4).
- [ ] During steam: WORK_STA has bits 5+14 (`4121`), phase STEAM, hero = milk temp rising, marker at 65 °C.
- [ ] **Auto-stop:** does the MCU stop by itself at ≥ 65.0 °C? Note the final temperature (overshoot) and whether word 24 goes to 0.
- [ ] **Manual stop** in a new session: tap STOP STEAM at ~45 °C → does the steam stop? TX = `aa 55 06 18 08 00 00 8a 02 … 0c f7`.
- [ ] Timeout behavior if the steam does not start (the UI resets after 15 s; what does the MCU do with word 24 = 1? — still open). **If word 24 stays at 1, do not just carry on — write 0 via STOP or the stock UI.**

**J. Trigger word audit on the device** (PARITY §6.2 — words 26/27/30 must never be ≠ 0)
- [ ] Record merakiplus's TX during all of E + G + H (UART sniff or `strace -e write` on merakiplus's PID). Decode every `AA 55 06 SUB LEN …` frame and confirm: no frame has word 26, 27 or 30 ≠ 0; words 3/6/9 ≠ 0 **only** occur in the three start blocks (`sub3 len4`, `sub5 len18`, `sub9 len11`); no settings SAVE covers a start word.
- [ ] DIAGNOSTICS after the whole session: **BLOCK = 0** (the policy has had nothing to reject) and ERR = 0.
- [ ] No MCU reboot: RX OK increases continuously, LINK has not been DOWN, the boiler temperatures have not had a dip.
- [ ] No unintended calibration: put a known weight on before and after the session — WEIGHT on HOME shows the same.

**K. Boot push sync** (PARITY §1.4)
- [ ] Save BREW TEMP 87.0 → 88.0 and GROUP HEAD 70 → 80 in merakiplus (the controller + config now have 880 / 80). *SWITCH TO ORIGINAL NOW*.
- [ ] While merakiplus is **not** running: restore the config from `cfgbak/config.json.orig` with tmp+mv, but do **not** restart demo_v9 yet. Now the config = 870/70, the controller = 880/80.
- [ ] `kill $(pidof demo_v9)` and record the UART during startup: expect `AA 55 06 01 1E …` (sub1 len30) and shortly after `AA 55 06 70 03 04 01 05 06 46 00 C7 02` (sub112 len3).
- [ ] Start merakiplus with `MERAKIPLUS_READONLY=1` (no writes from merakiplus): the HOME sub-line shows *TARGET 87.0°* (word 11 = 870) and `MIRROR …/114` = 70. The controller has therefore been synced from the config by the stock UI's boot, not by merakiplus.
- [ ] If word 11 is still 880: the boot push does not exist in the form the spec describes — report back; §5 must then be corrected.

**L. The breakTime quirk** (PARITY §4 — MCU 0x1E10 overwrites word113 lo; see also [ui-guide §4a](../ui-guide.md#4a-quirks-from-the-spec--and-what-merakiplus-does-about-them))
- [ ] After a fresh demo_v9 startup: `MIRROR 113` = `0605` (time 6, pause 5).
- [ ] Brew once with PRE-INFUSION = ON. During or after the brew: `MIRROR 113` = **`0606`** — the low byte has become the pre-inf. time. Note the duration of the PRE-INFUSION phase (the TIME field).
- [ ] Set the pause time to e.g. 9 s in **the stock UI** (merakiplus deliberately has no editor), restart merakiplus: PAUSE TIME shows 9, `MIRROR 113` = `0609`. Brew again: `MIRROR 113` = `0606`, and PRE-INFUSION lasts the same as before. That is the quirk demonstrated.
- [ ] Counter-test: set PRE-INF. TIME 6 → 8 in merakiplus and brew: `MIRROR 113` = `0808`, and PRE-INFUSION lasts about 2 s longer.
- [ ] PRE-INFUSION = OFF and brew: `MIRROR 113` low byte = `00`, no blue phase. Set everything back.

**M. Close the estimates** (PARITY §6.6)
- [ ] In the stock UI: count the options in the pickers for pre-inf. time, pre-inf. pressure, pause and group temp, and note the highest value. Also note which config values the discrete sound selector (High/Medium/Low/Mute) writes. The result closes the two SF_EST rows and the volume hint.

**N. Boot slot and runtime switch** — after an install with `--persist` ([boot.md §4](../boot.md#4-installation-procedure-when-the-device-is-online))
- [ ] **N1 · Guard in an A boot via run.sh:** the bottom of SYSTEM shows BOOT UI = ORIGINAL (editable if merakiplus is installed as `/new_customer/demo_v9`). The bottom of DIAGNOSTICS: FLAG = NOT PRESENT, STARTED FROM = RUN.SH, SLOT B = MERAKI+ FOUND, SWITCHER DAEMON = RUNNING, STOCK PROCESS = PAUSED.
- [ ] **N2 · Flag:** choose MERAKI+ → SAVE; `ls -l /customer/new` (empty file), `cat /new_customer/merakiplus/cfgbak/boot_ui.log`. Choose ORIGINAL → SAVE; the file is gone. `md5sum /customer/demo.sh /customer/config.json` unchanged. Restart with the flag set → merakiplus boots (DIAGNOSTICS: STARTED FROM = SLOT B, STOCK PROCESS = NONE).
- [ ] **N3 · `LD_LIBRARY_PATH`:** in a slot B boot: `tr '\0' '\n' </proc/$(pidof demo_v9)/environ | grep LD_LIBRARY`. If there is a prefix in front of `/new_customer/libs`, that is what merakiplus preserves. Then run with `MERAKIPLUS_SWITCH_DRY=1`, tap SWITCH NOW and read the path in `boot_ui.log`.
- [ ] **N4 · Runtime switch B→A:** in a slot B boot, HOME = READY: SYSTEM → SWITCH TO ORIGINAL NOW → SWITCH NOW. Expect *"SWITCHING TO ORIGINAL"*, then the stock UI without a restart. `for p in $(pidof demo_v9); do readlink /proc/$p/exe; done` = only `/customer/demo_v9`; `ls /proc/$(pidof demo_v9)/fd` contains no fd inherited from merakiplus; **touch works in the stock UI** (that is the grab test); `cat /new_customer/merakiplus/cfgbak/boot_ui.log`. Record the UART during the switch: expect the stock UI's boot push (`AA 55 06 01 1E …`), no half frames from merakiplus.
- [ ] **N5 · The watchdog race:** repeat N4 ten times (back with the gesture). Two `demo_v9` must never be running afterwards, and merakiplus must not come back by itself.
- [ ] **N6 · Back with the gesture:** a 5 s hold in the centre of the screen → merakiplus; DIAGNOSTICS shows the event from `/tmp/switcher.log`.
- [ ] **N7 · Known consequence:** after N4, `kill $(pidof demo_v9)` → the watchdog starts **merakiplus** (slot B), not the stock UI. Expected.
- [ ] **N8 · HOME:** HOME has no touch zone where the REVERT pill was (taps on 150..330 × 404..480 do nothing); *SWITCH TO ORIGINAL NOW* starts the stock UI in a slot B boot and is a clean exit in run.sh mode.
- [ ] **N9 · Exit reminder:** run.sh mode, save one setting, *SWITCH TO ORIGINAL NOW* → SWITCH NOW → the reminder is shown; EXIT → the stock UI shows the old value; `kill $(pidof demo_v9)` → the new one. Repeat without SAVE: no reminder. Repeat after a machine restart (the file is still there): no reminder.
- [ ] **N10 · Blocking:** start steam, try SWITCH NOW → *"WAIT UNTIL THE ACTIVITY ENDS"*, merakiplus keeps running.
- [ ] **N11 · Error path (optional, if you dare):** `chmod -x /customer/demo_v9` makes the row locked; restore the x bit right afterwards.
- [ ] **N12 · REMOVE MERAKI+ (#52; installed with `--persist --gesture`):** note `md5sum /customer/demo.sh /customer/demo_v9 /customer/config.json /new_customer/merakiplus/boot/demo.sh.bak /new_customer/merakiplus/boot/demo_v9.vendor`. SYSTEM → STOCK UI → REMOVE MERAKI+ → CONTINUE → REMOVE NOW. Expect *"REMOVING MERAKI+"*, then the stock UI without a restart, reacting to touch. Then: `demo.sh` = the md5 of its backup, `/new_customer/demo_v9` = the md5 of `demo_v9.vendor`, `demo_v9` and `config.json` in `/customer` unchanged, no `/customer/new`, no `/new_customer/merakiplus`, `pidof switcher` empty; `cat /tmp/merakiplus_remove.log`. Restart: the stock UI, Wi-Fi connected. Install again: works.

**O. Language and product name**
- [ ] **O1 · Default:** the first start without `/new_customer/merakiplus/lang` (`ls` shows that the file does not exist): the splash shows the wordmark MERAKI with a "+" badge, *"ADVANCED BREWING INTERFACE"* and the version with *"CONFIG LOADED"*; HOME is in English with the title line MERAKI+ above the phase chip; the bottom of DIAGNOSTICS (ABOUT): *"ENGLISH · DEFAULT (NO FILE)"*.
- [ ] **O2 · Live switch:** SYSTEM → UI LANGUAGE (top row) → **+**: the whole screen switches to Danish immediately (title UI-SPROG, buttons ANNULLER / GEM) → GEM → toast *"SPROG GEMT · DANSK"*. No restart. `cat /new_customer/merakiplus/lang` = `da`, `wc -c` = 2. Go through all 5 pages in Danish; fb captures of them + `check_circle.py` = 0 violations.
- [ ] **O3 · Independent of the stock UI:** after O2 `md5sum /customer/config.json` is unchanged, `grep language /customer/config.json` unchanged, `cfgbak/config_writes.log` has no new line, there is no new `RESTART_NEEDED`, and the DIAGNOSTICS CMD6 counters are the same (no frame sent).
- [ ] **O4 · Remembered:** exit (*SWITCH TO ORIGINAL NOW*) and start again (or restart in a slot B boot): Danish from the first frame (splash: *"AVANCERET BRYGGE-INTERFACE"*); DIAGNOSTICS / ABOUT (OM): *"DANSK · FRA FIL"*.
- [ ] **O5 · Fallback:** `echo sv > /new_customer/merakiplus/lang` → start: English, ABOUT shows *"ENGLISH · UNKNOWN FILE VALUE"* in amber. `rm` the file → *"DEFAULT (NO FILE)"*. `echo da > …` (with a newline) → Danish.
- [ ] **O6 · CANCEL:** UI LANGUAGE → change → CANCEL: the language goes back, the file is unchanged.
- [ ] **O7 · STOCK LANG. is something else:** STOCK LANG. → GERMAN → SAVE only changes `language` in the config (as in E); Meraki+ stays in its own language. Set it back.
- [ ] **O8 · Product name:** go through fb captures of all pages in both languages: the name is Meraki+ everywhere, and there is no generation designation anywhere.
- [ ] **O9 · °F layout:** TEMP UNIT = °F → in the BREW and STEAM · WATER lists the label and value do not touch each other; the HOME sub-line during steam is not clipped. Set back to °C.
- [ ] **O10 · Frame time:** read FRAME MS MAX right after a language switch (full redraw + new glyphs in the cache).

**P. Toast without ACK**
- [ ] **P1 · Device binary:** `strings /new_customer/demo_v9 | grep -c MERAKIPLUS_SIM` = 0 (the device binary, not the SIM build).
- [ ] **P2 · Toast:** provoke a SAVE without an ACK if it can be done safely (otherwise skip): the toast is *"SAVE FAILED · NO ACK · NOT SAVED"*, and the config is unchanged.

**Q. Boot push and RX resync**
- [ ] **Q1 · New cells:** DIAGNOSTICS: *RX CRC / RESYNC* = `0 / 0`; scroll down one row: *BOOT PUSH 1-30* = OK and *BOOT PUSH 112-114* = OK (green).
- [ ] **Q2 · run.sh mode, idle machine — record merakiplus's TX** (UART sniff or `strace -e write` on merakiplus's PID) from the start: after `aa 55 06 00 01 01 00 c5 5f` and `aa 55 06 01 01 00 00 c5 33` come **`aa 55 06 01 1e 00 00 01 00 00 00 b9 00 3c 00 … 62 3e`** (67 bytes, sub1 len30) and **`aa 55 06 70 03 04 01 05 06 46 00 c7 02`** (sub112 len3) — with the baseline config. Each has one ACK (`aa 55 86 …` with the same payload). DIAGNOSTICS: CMD6 = `4 / 0 / 0 / 0`. Note the ACK latency for the 30-word block, and whether RTX is 0.
- [ ] **Q3 · The same block as the stock UI:** compare Q2's two frames byte for byte with the stock UI's own from test plan K (same config). If a word differs, PARITY §1.3–1.4 is incomplete: report back, and run with `MERAKIPLUS_NOBOOTPUSH=1` for now.
- [ ] **Q4 · No side effect in run.sh mode:** after Q2 WORK_STA is still `0101`, the boiler temperatures hold, RX OK increases continuously (no MCU reboot), WEIGHT on HOME is unchanged (no calibration), `MIRROR 112-114` = `0104 0605 70`.
- [ ] **Q5 · Slot B boot, cold start (the reason for the boot push):** set the flag, switch off and on. When HOME is shown: the sub-line does **not** show *TARGET 92.0°*; DIAGNOSTICS shows word 11 = 870, word 4 = 185, word 14 = 3, word 17 = 400, word 23 = 360, word 25 = 650 and `MIRROR 112-114` = `0104 0605 70`; BOOT PUSH = OK / OK. The brew boiler heats towards 87.0 °C. Note work_sta during the heating — are there bits beyond `0101`?
- [ ] **Q7 · The activity guard:** start a brew in **the stock UI**, and start `run.sh` while it runs. The brew continues to its target weight without interruption; DIAGNOSTICS: BOOT PUSH = SKIPPED / SKIPPED, CMD6 OK = 2. Repeat with steam (nozzle in milk): the steam does not stop when merakiplus starts.
- [ ] **Q8 · Config out of spec:** with a copy of the config where `brewTemper` = 1200 (`MERAKIPLUS_CONFIG=<copy>`): BOOT PUSH 1-30 = REJECTED, 112-114 = OK, BLOCK = 1, and word 11 on the controller is unchanged. Fix the value with a SAVE in merakiplus: BOOT PUSH 1-30 changes to OK.
- [ ] **Q9 · Disable:** `MERAKIPLUS_NOBOOTPUSH=1` → BOOT PUSH = OFF / OFF, CMD6 OK = 2 (no boot push).
- [ ] **Q10 · RESYNC over a long session:** let merakiplus run through E + G + H and read *RX CRC / RESYNC* at the end. Expected `0 / 0`. If RESYNC is above 0, note both numbers, and whether LINK has been DOWN — a single count there must not cause OFFLINE.

**R. Phase semantics, clock and re-push**
- [ ] **R1 · Unchanged DIAGNOSTICS:** the boot push row is called *BOOT PUSH 1-30* / *BOOT PUSH 112-114* (OK / OK) — **not** *RE-PUSH …*. `strings /new_customer/demo_v9 | grep -c MERAKIPLUS_SIM` = 0.
- [ ] **R2 · Latched steam** (nozzle in cold milk; start with the STEAM button, **do not touch the wand**): the sub-line briefly shows *STARTING STEAM…*; within about 0.3 s the chip is **STEAM·AUTO**, the label *MILK · TARGET 65.0°*, the sub-line *AUTO-STOP AT 65.0° · OR STOP*, and STOP STEAM is visible. The chip must never show *STEAM·WAND*. The steam stops by itself at about 65 °C; CMD6 OK has only increased by 1 (the start write) — merakiplus has not sent any stop. Then DONE with *DONE IN … S · RISES ≈4° MORE*. Note how high the hero gets over the next ~12 s (stock-UI capture: 68.9 °C).
- [ ] **R3 · Manual STOP during latched steam:** start again, tap STOP STEAM at about 40 °C: toast *STOPPING STEAM…*; the chip stays *STEAM·AUTO* until the steam has stopped (no *STEAM·WAND* flash); then DONE.
- [ ] **R4 · Wand / flush alone** (do not touch the screen; open the wand for 3–4 s): the chip is **STEAM·WAND**, the label *MILK PROBE · NO TARGET*, the sub-line *NO AUTO-STOP · RELEASE WAND*; **no STOP button** — the four buttons are there, STEAM highlighted; the CMD6 counters stand still. Release: DONE with *DONE IN … S* (without a note). On DIAGNOSTICS during the flush: PHASE = *STEAM·WAND*, WORK_STA = `4121` (possibly with pulses).
- [ ] **R5 · Wand above the target:** hold the wand open towards the probe until the hero shows above 65 °C: the steam continues (as in the stock-UI capture); merakiplus still shows *STEAM·WAND*, no DONE, no frame. The start buttons answer *ACTIVITY IN PROGRESS*.
- [ ] **R6 · Concurrent phases:** start a brew; open the wand for about 3 s in the middle of the extraction. Chip **EXTRACTION**, right below it the badge **STEAM·WAND**; the hero is the weight and keeps rising; the stat row is *TIME · ≈BAR · EST. · MILK*; BREW **and** STEAM are highlighted; no STOP button. Release: the badge disappears, FLOW is back, the brew runs to its target, and *DONE IN …* is the whole brew time. Note WORK_STA if DIAGNOSTICS can be reached (`5327`).
- [ ] **R7 · No false re-push:** after the whole session (E + G + H + R2–R6): the DIAGNOSTICS row is still called *BOOT PUSH 1-30*. If it says *RE-PUSH n · 1-30*: note the number, the cells' outcome, WORK_STA, and what happened right before — it means an MCU restart, or that the controller also sends `0x89` outside its startup (not seen in any capture).
- [ ] **R8 · Slot B boot with the wand open (optional):** a cold start in a slot B boot, hold the wand open while merakiplus starts: BOOT PUSH = SKIPPED (the guard). Release the wand: within about 5 s the row is called *RE-PUSH 1 · 1-30* with OK / OK, word 11 = 870, and `MIRROR 112-114` = `0104 0605 70`. The sub-line on HOME no longer shows *TARGET 92.0°*.
- [ ] **R9 · Long running (the clock):** cannot be forced on the device. Let merakiplus run as long as possible in a slot B boot (preferably more than 25 days); note `cat /proc/uptime`, and that HOME still updates, RX OK increases, FRAME MS is as before, and keep-awake keeps the machine awake. **A build with a 32-bit clock must not be used for a permanent slot B boot.**

**I. Wrap-up**
- [ ] Exit (*SWITCH TO ORIGINAL NOW*), `pidof demo_v9` unchanged (unless F/K/L restarted it), config md5 = baseline, PWM duty = 37, `/tmp` cleaned up, `cfgbak/` reviewed, `RESTART_NEEDED` removed after the last demo_v9 restart.


### S · Manual STOP (v6.13) — run once the machine is on and idle

Procedure (passive, no touch injection): merakiplus runs from a temporary copy with `MERAKIPLUS_NOBOOTPUSH=1` and `MERAKIPLUS_NONET=1`; the stock UI is SIGSTOPped; `/dev/ttyS1` is traced with strace; a person at the machine holds the activity icon and taps **STOP** after about 2 s; merakiplus is then stopped, so run.sh's trap SIGCONTs the stock UI. There is no reboot and no write to the config, flag or slots; a safety net stops merakiplus after 240 s.

Decision criteria: the stop frame byte for byte, ACK, work_sta bits cleared, flow dropped, no other writes, stock PID unchanged, config and flag unchanged — see [ui-guide §18.1](../ui-guide.md#181-stop-frames--byte-for-byte-with-evidence).

- [ ] **S1 · water** (cup under the spout). Expected: `aa 55 06 10 01 00 00 c0 0f` → ACK ~20–280 ms → work_sta `030B` → `0101` (bit 3 cleared) within ~0.5 s, flow (word 52) → 0, toast *WATER STOPPED*.
- [ ] **S2 · grind** (optional; beans + cup). Expected: `aa 55 06 06 01 00 00 c4 47` → bit 6 cleared, grinder current (word 58) drops.
- [ ] **S3 · brew** (optional; portafilter with coffee). Expected: `aa 55 06 16 01 00 00 c0 87` → bits 1+2+9+12 cleared, valve pulse `0105` for ~0.2 s and the pump stops.

### T · The power button (v6.14) — run once the machine is on and idle

Procedure (passive): merakiplus runs from a temporary copy with `MERAKIPLUS_NONET=1`; the stock UI is SIGSTOPped. **Boot/re-push is ON** (the MCU wakes with a reset and must get the config back). The open input nodes are noted (expected `/dev/input/event0` + `/dev/input/event1`) and `/dev/ttyS1` is traced with strace. A person at the machine holds the power button for ~2 s (TURNING OFF… → OFF), `pwm2/enable` is read, and after ≥ 10 s the button is held again (TURNING ON… → HOME). merakiplus is then stopped (run.sh SIGCONTs the stock UI; merakiplus turns the backlight on at exit).

No reboot, no config/flag/slot writes. Safety net: 300 s. *(The on-device run found that the hardware cuts the display's power — see [power.md](../power.md).)*

- [ ] **T1 · power off:** cmd8 (alarm 0/0/0) → ≥ 80 ms → `aa 55 06 00 02 00 00 00 00 56 94` → ACK; word 0 = 0; the controller silent ≥ 3 s; `pwm2/enable = 0`; no keep-awake in the meantime.
- [ ] **T2 · power on:** the controller wakes (the 0x89 round); `aa 55 06 00 01 01 00 c5 5f` + `aa 55 06 01 01 00 00 c5 33` → ACK; word 0 = 1; re-push → words 11/14/25/114 = config.
- [ ] **T3 · afterwards:** stock PID unchanged and running, backlight as before, config md5 + flag unchanged, display uptime growing.
- [ ] **T4 (optional, manual):** hold the button during a brew → toast *STOP THE ACTIVITY FIRST · THEN OFF*, nothing is sent; after the brew a new hold powers off.

---

## 12. Files

The files that belong to this UI, as they are in this repository:

| File | Contents |
|---|---|
| `src/merakiplus.c` | the UI, one source for the device build and the SIM build (`-DMERAKIPLUS_SIM`) |
| `bin/merakiplus` | the shipped device binary, see [bin/README.md](../../bin/README.md) |
| `build.sh` | builds the device, SIM and preview binaries and the self-tests → `build/` |
| `sim/` | the simulated MCU and the E2E runner: [README](../../sim/README.md), contract [CONTRACT.md](../../sim/CONTRACT.md) |
| `sim/fixtures/parity_spec.json` | the spec that `SET[]` is aligned with |
| `docs/dev/PARITY.md` | the spec alignment, the write atlas (§3) and the stock UI's save and boot behaviour (§1) |
| `boot/` | the switcher, the launcher and the boot installation ([boot.md](../boot.md)) |
| `tools/` | the release and pinning tools ([CONTRIBUTING.md](../../CONTRIBUTING.md)) |
| run.sh | the stock start script on the device (not in this repository); v6 does not change it (SIGSTOP/SIGCONT contract) |

---

## 13. SIM build and E2E (v6.4)

The UI can run **without hardware** against the simulated MCU ([sim/](../../sim/), contract: [sim/CONTRACT.md](../../sim/CONTRACT.md)). It is the same source file; `-DMERAKIPLUS_SIM` only swaps out the three file nodes and adds a test surface on top. The device build contains none of it.

### 13.1 Build and run

```sh
./build.sh host                                     # build/merakiplus_sim (used by sim/run_e2e.py) + self-tests
python3 sim/selftest.py                             # SIM self-test
python3 sim/run_e2e.py --all --quick --parallel 4   # five core scenarios, English (about 45 s)
python3 sim/run_e2e.py --all                        # all scenarios; --ui-lang da for Danish (long; CI and release)
```

| Binary | Built with | Used for |
|---|---|---|
| `build/merakiplus` | `zig cc -target arm-linux-musleabihf -mcpu=cortex_a7 -static -O2 -s` | the device |
| `build/merakiplus_sim` | `zig cc -DMERAKIPLUS_SIM -O2 … -lm` (the host; macOS has no static libc) | **the one `run_e2e.py` starts** (auto-detected) |
| `build/merakiplus_sim_arm` | as the device + `-DMERAKIPLUS_SIM` (static ARMv7) | the contract's build line; `bin/merakiplus_sim_arm` is the shipped copy |
| `build/merakiplus_preview` | `-DMERAKIPLUS_PREVIEW` (see §10) | previews and self-test |

### 13.2 HAL: what the SIM build swaps out

| On the device | In the SIM | Environment |
|---|---|---|
| `/dev/ttyS1` | a pty slave from `mcu_sim.py`; the same `uart_open()`/`uart_flush()` (raw 8N1, non-blocking) | `MERAKIPLUS_SIM_TTY` (required) |
| `/dev/fb0` + page flip | one 480×480 BGRA buffer in memory. `fb_present()` copies **only the rects the compositor reports as changed** — like the device — and the buffer is written to a file (tmp + rename; at most 10 Hz, always on a page/phase/toast change) | `MERAKIPLUS_SIM_FB` (required) |
| `/dev/input/event0` + `EVIOCGRAB` | a FIFO with raw 16-byte evdev records (the same as `tinj_hold`). No grab, no `EVIOCGABS`. Records are processed according to their **timestamps**, and the decoding is the device's own `inp_poll()` | `MERAKIPLUS_SIM_TOUCH` |
| `/customer`, `/new_customer`, `/proc`, `/tmp` | under the sandbox root (`rp()`); the config, backup directory and language file follow the root unless their own variable is set | `MERAKIPLUS_SIM_ROOT` (required; `/` is rejected), `MERAKIPLUS_CONFIG`, `MERAKIPLUS_BAKDIR`, `MERAKIPLUS_LANGFILE` |
| backlight sysfs | never written; the preview value is in the state JSON | — |
| `sync()` after a flag change | left out (no global sync on the host) | — |
| — | state JSONL: one line per rendered frame if the contents have changed; otherwise at least every 90 ms | `MERAKIPLUS_SIM_STATE` (required) |
| — | a ctrl socket with test hooks (§13.4) | `MERAKIPLUS_SIM_CTRL` |

Exit codes: 0 normal · 2 environment error · 3 the pty cannot be opened · 4 fb/touch cannot be opened · 130 SIGINT. `MERAKIPLUS_SIM_NOBOOTPUSH=1` disables the boot push; `MERAKIPLUS_SIM_BOOTPUSH_GUARD=1` gives the SIM build the device's activity guard (skip instead of defer); `MERAKIPLUS_SIM_NOPROVISION=1` leaves the sandbox as the runner made it (then BOOT UI and SWITCH NOW are locked).

**File access:** after the preprocessor, the SIM build's file calls were checked: the only fixed path without the sandbox root is `/dev/null`, and there is no reference to `/dev/fb0`, `/dev/input`, `/dev/ttyS1`, `/sys/class`, `EVIOCGRAB` or `FBIO*`.

### 13.3 State JSON

One line per rendered frame when something in the line has changed since the previous one (the RX counter `crc_ok` and the frame time fields do not count as a change), otherwise at least every 90 ms. A register value the UI has had on a frame is therefore always in the stream.

The contract's fields (`t_ms`, `view`, `page`, `phase`, `work_sta`, `regs`, `lang`, `boot_flag`, `crc_ok`, `crc_bad`, `cmd6`, `frame_ms`, `toast`, `config_oor`, `config_missing`, `link_up`, `save`, `activity_pending`, `regs_s`, `boot_pushed`, `client`, `version`) plus:

| Field | Contents |
|---|---|
| `phase` / `phase_ui` | `phase_raw()` (never `DONE`) / what the chip shows (`DONE` for 8 s after an activity) |
| `page` / `view_raw` / `tab` | `home` · `settings` · `detail` · `sys` · `diag` · `bye` / `splash` · `main` · `detail` · `sys` · `bye` / `home` · `brew` · `steam` · `system` · `diag` |
| `shown` | what the screen shows: HOME = chip, hero, unit, label, sub-line and the three stat pairs; editor = label, value, saved value, range, locked/saving |
| `toast` | `text` = the table's **Danish** text (the assertion language), `shown` = the text on the screen, `id` = string id, `kind` = ok/err/warn/info |
| `lang` / `ui_lang` / `lang_src` | `config.language` (the stock UI's language) / Meraki+'s own language (`en`/`da`) / where it comes from |
| `boot_flag`, `next_boot`, `boot_lock`, `exe_slot`, `self_exe` | the flag (read fresh), what the next restart gives, the BOOT UI lock, which slot merakiplus runs from |
| `switch` | `mode` (launch/cont), `locked`, `dry`, `bye`, `stock_n`, `switcher_pid`, `child`, `last_evt` |
| `restart_needed` | `file`, `pending` (is a stock UI with an old mirror waiting?), `stamp` (`boot_id=… mono_s=…`) |
| `cmd6` + `blok`, `wq_n` | ok / retx / fail / block; `blok` = frames rejected by the frame policy (DIAGNOSTICS "BLOCK") |
| `boot_push` | `sub1_len30` and `sub112_len3`: ok / noack / blocked / nocfg / skipped (the activity guard); `runs` |
| `rx_resync` | discarded header candidates (impossible length, watchdog, overflow) — DIAGNOSTICS "RESYNC". `crc_bad` is, as before, CRC errors on whole frames |
| `phase_main` / `phases` | HOME's main activity (grind / brew / water take precedence over steam) / all active ones, the main activity first — e.g. `["EXT","STEAM"]` at work_sta `5327`. `phase` is unchanged (`phase_raw()`: steam first) |
| `steam` | `on`, `kind` (none / unknown / auto / wand), `last_kind`, `concurrent`, `wand_sw` (word 44 bit0 or word 46), `wand_seen`, `ord24`, `target` (word 25), `milk` (word 48), `stop_btn` (is the STOP button shown?) |
| `shown.badge` | the steam badge during concurrent phases (otherwise `null`); `shown.chip` is *STEAM·AUTO* / *STEAM·WAND* during steam |
| `repush` | `count`, `ver` (triggered by `0x89`), `defaults` (triggered by the start value signature), `last`, `armed`, `ver_reqs` (number of `0x89` received), `defaults_sig` |
| `save` | `state` = pending / ok / fail / rejected / unchanged, `param`, `value` — also for a SAVE started by touch |
| `frame_ms`, `frame_ms_max`, `frame_ms_avg`, `frame_ms_peak`, `frames` | the last frame, max since the previous line, average and max over the whole run, number of rendered frames |

### 13.4 Test hooks (ctrl socket)

The hooks call the **same functions as a tap** and bypass neither the guards nor the frame policy:

| Hook | What it does in the UI |
|---|---|
| `action {name}` | `act_request()` — the button without the hold time. All guards apply. `steam_stop` = STOP STEAM |
| `save {param,value}` | opens the row's editor, sets the value, `save_begin()`. Not exposed/locked: *LOCKED*. Outside the range or step: *OUT OF LIMITS* |
| `touch {x,y,ms}` | the same record sequence as `tinj_hold`, put in the touch queue |
| `page {name,…}` | navigation; `detail` takes `param`, `settings` takes `tab`, `sys` takes `x` |
| `boot_flag {value}` | BOOT UI → choose → SAVE (`sys_confirm` → `boot_flag_set` with the guard) |
| `runtime_switch` | SWITCH TO ORIGINAL NOW → SWITCH NOW (`sys_confirm` → `do_switch`). The dry run shows the goodbye screen for 1 s |
| `raw_write {sub,words}` | emulates a **stock UI write**. The only relaxation of the frame policy: word1 ∈ {0,1}. word1=1 pauses merakiplus's keep-awake until a `raw_write` with word1=0 |
| `config_reload` | the language file + config are read again, and the boot push is repeated |
| `layout` | the real touch targets in the current view (for e.g. `sim/play.py`) |
| `net {name}` | the Wi-Fi MODEL (the SIM build has no real stack): `kill` (wpa_supplicant + udhcpc die, the IP/route remain), `ip_drop`, `if_down` (the IP remains, the routes are gone), `cold` (no wlan0), `ap_down` / `ap_up`, `bad_password` / `good_password` (issue #52: the AP refuses / accepts the password), `status`. The network guard reacts as on the device; `MERAKIPLUS_SIM_NET=cold\|off` at start. State JSON: `net{state, iface, ifup, wpa_pid, dhcp_pid, carrier, ip, gw, heals, boots, heal_ms, init_runs, wpa_starts, dhcp_starts, conf_writes, fails}` and `wifi{cfg, ssid_len, psk_len, reconfigures, wpa_state, status, note, row, list{on, scanning, nowpa, reads, n, names, sec}, wizard{ssid, psk_len, from_list, typed}}` (SYSTEM › WI-FI; never the saved name or any password; `list.names` are the networks in range as shown). The model answers `SCAN` / `SCAN_RESULTS` with a fixed neighbourhood (`NM_BSS`: two access points of one name, an open, a hidden, a UTF-8, a WEP, a WPA3-only and an 802.1X network); before the first scan only the associated AP. `page wifi_list` opens the list; its rows are `net_0`… and `net_other` (OTHER NETWORK); the keyboard's `text` is a password's `*` (never the text, also while the eye shows it on screen: `kbd.reveal`; layout `reveal` is the eye). The model's supplicant reads its conf: without a network block it only scans (no carrier, STATUS `INACTIVE`); the hidden network is called `Back Room` and is only found with `scan_ssid=1` |
| `ping`, `state_now`, `fb_dump {path}`, `exit {code}` | as in the contract |

If the write queue is busy at the moment an `action`/`save` hook arrives (e.g. with a keep-awake), the hook waits up to 600 ms — like a tap a moment later.

### 13.5 What the SIM build does that the device does not

| | SIM build | Device build |
|---|---|---|
| **Boot push** `sub1 len30` + `sub112 len3` | at startup **and** on `config_reload`; an activity **defers** it (contract behavior). `MERAKIPLUS_SIM_BOOTPUSH_GUARD=1` gives the device's guard | at startup; if an activity is already running, **it is skipped** (activity guard) |
| Dry run of SWITCH NOW | goodbye screen for 1 s + toast | log + toast only |
| `sync()`, backlight, `EVIOCGRAB` | no | yes |

Everything else — the main loop, poll rotation, RX parser with the resync watchdog, keep-awake, write queue (block limit 30 words in both), ACK/retransmit, frame policy, the boot push's word layout and state machine, the save path, activity guards, boot/switch logic, drawing code — is the same code.

### 13.6 What the E2E environment says nothing about

* **The device's frame time.** The SIM figures were measured on the host and cannot be scaled up to the device. The device's must be measured on the device (DIAGNOSTICS shows it).
* **Pixel exactness.** An ARMv7 compilation of the same code does not give bit-identical images to the host's.
* fb mmap/page flip, touch electronics, OTA and the real MCU's timing — see [sim/README.md](../../sim/README.md) §6.

---

## 15. Development iteration (DEV-ITERATION-POLICY)

The full E2E suite takes more than 35 minutes and is not run for each change.

| When | What is run | Time |
|---|---|---|
| **Every iteration** | `./build.sh host` (host SIM and self-tests) · `python3 sim/selftest.py` · `python3 sim/run_e2e.py --all --quick --parallel 4` (5 core scenarios, English) | the quick run about 45 s |
| **Targeted** | one scenario with `python3 sim/run_e2e.py --scenario <name>` | minutes |
| **CI and release milestones** | the full E2E gate in CI ([CONTRIBUTING.md](../../CONTRIBUTING.md)), i.e. `python3 sim/run_e2e.py --all` against the English UI | long |

The report always states which level was run. A green quick run is not the same as a green full suite. Results from an earlier full run may be quoted, but they must be labelled with the binary (md5) they were run against.


---

## 17. UX review (v6.11)

A review of **all** pages and states. The criteria: information hierarchy, whether the screen can be read at arm's length, touch targets, feedback and affordances, whether the navigation can be found, label text and capitals, colour semantics, error, empty, offline and sleep states, the use of the round screen, and contrast. Findings were prioritised by **effect for the user ÷ risk** (P1 = do it now, P2 = do it if it is cheap, P3 = deferred).

The "Finding" column quotes the texts the UI had before the review; the outcome column describes the current behaviour.

### 17.1 Findings, priority and outcome

| # | Finding (before) | Prio | Outcome |
|---|---|---|---|
| E1 | **Stat labels ran together:** *GROUP STEAM BOILER WEIGHT* (a 115 px label in a 94 px column, 6 px of air) read as one line. The same applied to *KVÆRN-TRIN* (grinder step, 100 px) and *TRYK RÅ* (pressure raw) | P1 | **Done.** *STEAM* (*DAMP*) at idle, *BOILER* (*KEDEL*) in the steam trio (*TIME · STEAM · LEVEL* would read as "steam level"), *STEP* and *RAW*. The self-test now requires ≥ 16 px of air between two labels (`STAT_GAP`) |
| O3 + E2 | **HOME at idle:** *NO ACTIVITY* repeated the phase chip and did not say what you could do. *BREW TEMP SET TO 87.0°* was a long F_XS line | P1 | **Done.** The empty chart field now shows **HOLD AN ICON TO START** and **SWIPE FOR SETTINGS**. If nothing can be started, it shows the reason (the guard's text, amber on a config error). The sub-line is **TARGET 87.0°** in F_S, and the label is **BREW BOILER · NOW**, so hero = now and sub-line = target |
| O1 | **Could not be found:** settings only via swipe or invisible edge zones. "Hold to start" was only shown in a toast after a wrong tap | P1 | **Done.** A **gear** below the page dots (touch area 64 × 46 px) opens BREW, and the start hint is in the chart field (see O3). Edge taps now also work on the lists. The page name is already the title on all pages except HOME, where *MERAKI+* is the title. The dots have therefore not been given labels |
| O4 | **Technical language for the user:** *WAKING CONTROLLER · WORD 1 = 0*, *NO REPLY FROM CONTROLLER*, *E2 · BREW BOILER SENSOR*, notes such as *WORD 11 · BREW BOILER SETPOINT* / *WORD 112 HI BYTE*, toasts with *ACK*, *FRAME POLICY*, *WRITE QUEUE*, *STOP SENT · WORD 24 = 0* | P1 | **Done.** The texts are now *WAKING UP…*, *NO CONNECTION TO THE MACHINE* and *BREW BOILER SENSOR FAULT*. The E code is shown dimmed in the chart field (*CODE E2 · SEE DIAGNOSTICS*). The notes describe the effect (*TARGET FOR THE BREW BOILER*, *SOAKS THE PUCK BEFORE FULL PRESSURE*, *THE MACHINE ONLY KNOWS 3 AND 4* …). Toasts: *SAVE FAILED · NO REPLY*, *THE MACHINE DID NOT ANSWER*, *BLOCKED BY A SAFETY RULE*, *BUSY · TRY AGAIN*, *STOPPING STEAM…*. Word numbers only appear on DIAGNOSTICS and in §4. A self-test checks that no user-facing string (HOME, toast, note, footer) contains word numbers, ACK, frame policy or write queue |
| O9 | **Contrast:** micro labels (text 3 = 104,111,126) had 3.5:1 on the background and 2.9:1 on list rows, at 11 px capitals with thin strokes | P1 | **Done.** Text 3 is now 140,147,162: 5.7 / 5.5 / 4.7:1 on background / surface 1 / surface 2. Text 2 is now 176,183,196: 8.7 / 8.5 / 7.2:1. Disabled elements have been given their own color, 98,105,120 (3.2:1, large glyphs), so "off" still looks off. The progress ring during a brew has kept its old color |
| O5 | **Swipe vs. scroll:** a slanted gesture (e.g. dx 70, dy 45) that started slightly horizontally changed the page in the middle of a list | P1 | **Done.** The axis is locked during the first 14 px. A page change requires a horizontal start, ≥ 60 px and ≤ ~30° (\|dx\| ≥ 1.7·\|dy\|). A gesture that starts vertically never changes the page, not even on HOME |
| O6 | **No back affordance** in the detail and system views apart from CANCEL | P1 | **Done.** A **close chevron** at the top (touch area 88 × 46 px) and **swipe down** (≥ 70 px, vertical, not started on −/+). Both have the same semantics as CANCEL, so nothing is saved |
| O2 | **Touch targets** | P1 (measurement) | **Were already fine.** They are now measured through `hit_test()` in the self-test: icons 60 × 61, −/+ 85 × 85, rows 352 × 58, CANCEL/SAVE 136 × 64, gear 64 × 46, chevron 88 × 46. The only exception was DIAGNOSTICS' GRAPH pill at 300 × 40, which is now **300 × 44** |
| O8 | **HOME during a brew:** the chart text *PRESS. ≈BAR · EST.* repeated the stat field's *≈BAR · EST.* | P2 | **Done.** The chart is called **PRESSURE**, and the stat field **≈BAR EST.**. The basis (anchor 4 bar = raw 358) is still in the toast on a tap on the chart and on DIAGNOSTICS |
| O7 | **DIAGNOSTICS:** 16 cells in one block grid, raw counters before the link status. Boot, network and pressure only came after 8 rows | P2 | **Partly.** DIAGNOSTICS is now divided into sections: **STATUS** at the top (link, phase, E1/E2/E3, awake, network, version, boot push), then BOOT · SLOT · SWITCHER, NETWORK, GRAPH and PRESSURE · ESTIMATE, then **RAW COUNTERS · SERVICE** (rx, crc, work_sta, cmd6, current, frame, mirror, md5) and ABOUT at the bottom. The cells' contents are unchanged. *Deferred:* folding the raw counters behind a toggle (see 17.2) |
| O10 | **Tap feedback** | P2 | **Was already consistent:** a ripple on all targets, a pressed color on rows, −/+, pills, icons (+ hold ring) and the GRAPH pill. The new targets (gear, chevron) have the same pressed state. Previews `70_home_gear_pressed` and `71_detail_back_pressed` |
| E3 | The error and offline states had no way forward | P2 | **Done** via the hint: *CODE E2 · SEE DIAGNOSTICS* and *DETAILS IN DIAGNOSTICS* |
| E4 | The sub-line at idle (the most important message: target, offline, error) was in the smallest font | P2 | **Done.** F_S when the text fits in the field. During activities it is still F_XS |
| E5 | The four activity icons have no text below them | P3 | **Deferred.** There are 20 px between the icon row and the dots. Four labels in F_XS would be squeezed against the gear. The hold hint in the chart field and *HOLD · BREW 36.0 G* in the sub-line while holding cover the need |
| E6 | The detail footers *CONTROLLER NOW + CONFIG / STOCK UI: AFTER RESTART* are technical language | P3 | **Deferred.** They describe a real two-UI semantics (PARITY §1.4), and the E2E scenarios quote toasts with the same wording (*GEMT · CONTROLLER + CONFIG*). It should be reworded together with the test work stream |
| E7 | *HOLD AN ICON …* is also shown while you are holding an icon (the sub-line then shows *HOLD · BREW …*) | P3 | **Accepted.** It is redundant, but not wrong. Hiding the hint would cause a 650 ms flash |
| E8 | The hero *--.-* offline reads as dashes | P3 | **Unchanged.** It is now in the "disabled" color, and the sub-line clearly says *NO CONNECTION TO THE MACHINE* |
| E9 | The page dots do not show names | P3 | **Unchanged** (see O1: the title is on the page) |

### 17.2 Deferred — and why

* **The raw counters folded behind a toggle (O7, second half).** It changes DIAGNOSTICS' scroll geometry dynamically and moves the GRAPH pill's touch area, which the self-tests, previews (`DG_SC_*`) and the E2E profile rely on. DIAGNOSTICS is an expert page, so a separate section further down gives most of the gain without that risk.
* **Labels below the icons (E5)** and **rewording the detail footers (E6):** see the table.
* **Labels on the page dots (O1):** the title is already on the pages. An extra layer of text at y 430 would compete with the gear.

### 17.3 Deliberately unchanged

The review left these unchanged: the phase colours and the gauge (the ring r ≥ 200 above y 380), the display conditioning, the pressure estimate, the weight latch and dead band, EN/DA, the circle clip, the frame policy, the RAW toggle, and the boot and switch flows.

---
