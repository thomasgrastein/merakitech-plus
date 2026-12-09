# bin/ — prebuilt Meraki+ binaries (our code only)

| File | What | Built from |
|---|---|---|
| `merakiplus` | **Meraki+ v6.27** device binary (static ARMv7, musl). Installed as `/new_customer/merakiplus/rel/<version>-<sha8>/demo_v9`. | `src/merakiplus.c` |
| `merakiplus_boot` | the launcher (static ARMv7, no UI/network/UART). Installed as `/new_customer/demo_v9`; starts the chosen release and rolls back (docs/ota-plan.md phase 1b) | `src/merakiplus_boot.c` |
| `merakiplus_upd` | the on-device updater (static ARMv7: Ed25519/SHA-256 from the Zig standard library, TLS = BearSSL with the pinned roots of `keys/tls/`). Installed into each release directory; SYSTEM › UPDATES runs it (`check`, `install`). Never a daemon, no listening socket (docs/ota-plan.md phase 3) | `src/merakiplus_upd.c`, `src/merakiplus_upd_net.c`, `src/merakiplus_crypto.zig`, `third_party/bearssl/` |
| `merakiplus_nfc` | CoffeeSense NFC tag reader (static ARMv7, musl). Installed into each release directory; the UI starts it while NFC TAGS is not OFF. Reads MIFARE Classic tags; its only write is the roast date record in block 1, on SAVE (docs/nfc-plan.md §14), looks the payload key up at run time in the stock program on the machine (never shipped, docs/nfc-plan.md §6) | `src/merakiplus_nfc.c` |
| `merakiplus_snd` | sound helper (ARMv7, dynamic against the display's glibc 2.28; `dlopen`s the display's own `libmi_*.so` at run time). Installed into each release directory, next to `audio/` | `src/merakiplus_snd.c` |
| `switcher` | gesture switcher daemon (center-hold 5 s → stock to Meraki+), only with `--gesture` | `boot/switcher.c` |
| `merakiplus_boot` | `c0035acd75049bea2570a6ea99c4ab5d` | `./build.sh` → `build/merakiplus_boot` |
| `grab_shim.so` | tiny LD_PRELOAD shim so the switcher can see touches while the stock UI runs (only with `--gesture`) | `boot/grab_shim.c` |
| `tinj_hold` | touch injector used for on-device testing of the gesture | `boot/tinj_hold.c` |
| `keyinj` | key injector used for on-device testing of the power button | `src/keyinj.c` |
| `merakiplus_sim_arm` | SIM build (no hardware) as static ARMv7 | `src/merakiplus.c -DMERAKIPLUS_SIM` |
| `merakiplus_sim-linux-x86_64`, `merakiplus_sim-macos-arm64` | SIM builds for running `sim/` without zig | `src/merakiplus.c -DMERAKIPLUS_SIM` |

`MD5SUMS` lists every file; `tools/merakiplus.py` pins SHA-256 and md5 of every file it installs
(`BIN_SHA256`/`BIN_MD5`, `AUDIO_SHA256`/`AUDIO_MD5`) and refuses anything that differs. Releases also carry `SHA256SUMS`.
**No vendor firmware, libraries or scripts are included here or anywhere in this repository.**

## Provenance of the ARM binaries

**v6.27 (2026-12-09, boiler readiness, cleaning cycle, manual hot water net weight, changelog on the machine):** `merakiplus`
(`bf26fe3a…`), `merakiplus_upd` (`8fa18c3f…`), `merakiplus_sim_arm` and the two host SIM builds were rebuilt from the v6.27 source
with the official zig 0.17.1 (cold cache). Since v6.26: boiler readiness and the stale-tare fix (PR #30, #34), the cleaning cycle
(PR #33, issue #25; one new frame use, word 20 = 1 from *SYSTEM › CLEANING* only), the manual hot water net weight (PR #27, #32)
and *SYSTEM › UPDATES › CHANGELOG* with up to 12 notes lines per release (`merakiplus_upd`: `notes1`..`notes12`, a 4 KiB status
buffer; nothing else in the updater changed). `merakiplus_boot`, `merakiplus_nfc`, `merakiplus_snd`, `switcher`, `tinj_hold`,
`keyinj`, `grab_shim.so` and `audio/` are byte-identical to v6.26. **Not yet verified on a machine.**

**v6.26 (2026-12-03, persistent results, CoffeeSense tags + the bean, SYSTEM › UPDATES):** `merakiplus` (`831621dc…`),
`merakiplus_sim_arm` and the two host SIM builds were rebuilt from the v6.26 source with the official zig 0.17.1 (cold cache).
Against the last development build below (`89f59e8d…`) the source differs only in the version string and comments. `merakiplus_upd`
(`36f3df75…`) and `merakiplus_nfc` (`e342db1e…`) ship for the first time, unchanged from the development builds.
`merakiplus_boot`, `merakiplus_snd`, `switcher`, `tinj_hold`, `keyinj`, `grab_shim.so` and `audio/` are byte-identical to v6.25.
**Tested on a machine by the maintainer** (reported 2026-12-03). On 2026-12-03 a Gen 1 machine updated itself from a development
build to this release through SYSTEM › UPDATES (INSTALL NOW) and was still on v6.26 after a power cycle (docs/ota-plan.md,
phase 3, "Hardware results").
The four entries below record the development builds on the way from v6.25, with their status at the time.

**v6.26 development — the bean: background, grind range, roast date (no version bump; built with the V6.25 string):** `merakiplus`
(`89f59e8d…`), `merakiplus_nfc` (`e342db1e…`), `merakiplus_sim_arm` and the two host SIM builds rebuilt with the official
zig 0.17.1. The helper gains its first and only write: the roast date record in block 1 of a tag, on SAVE
(docs/nfc-plan.md §14). The other binaries are unchanged. **Verified on a
Gen 1 machine (2026-12-02) with the build before the last background change** (`merakiplus` `ad92dc5e…`, the same
`merakiplus_nfc`): installed as a trial, healthy; a roast date saved from the UI came back from the tag after CLEAR. The
lighter background itself and the rest of §14.6 are not yet verified on a machine.

**v6.26 development — CoffeeSense first-tap fix (no version bump; built with the V6.25 string):** `merakiplus` (`f503fba5…`),
`merakiplus_nfc` (`ee952689…`), `merakiplus_sim_arm` and the two host SIM builds rebuilt with the official zig 0.17.1: the
helper marks a tag that rests on the reader at its first poll (`"rest":1`) and the UI ignores only that one, so the first
tap after a restart shows the bean card (CHANGELOG, CoffeeSense block, *Fixed*). The other binaries are unchanged.

**v6.26 development — CoffeeSense NFC read (no version bump; built with the V6.25 string):** `merakiplus` (`951ebacc…`, also
contains the unreleased OTA phase 3 and persistent-result changes), `merakiplus_sim_arm` and the two host SIM builds
rebuilt with the official zig 0.17.1. **New: `merakiplus_nfc`** (`65242bf3…`, ~90 KB static ARMv7), shipped in every
release directory: the read-only reader driver, the runtime key lookup and the decode (docs/nfc-plan.md §4–§6). It
contains **no key material**: the key is read on the owner's machine from the stock program. `merakiplus_boot`,
`merakiplus_upd`, `merakiplus_snd`, `switcher`, `tinj_hold`, `keyinj`, `grab_shim.so` and `audio/` are unchanged.
**Not yet verified on a machine** (hardware plan: docs/nfc-plan.md §13). Covered by `tests/test_nfc.py` (chip model,
key provider, fixtures under a test key; host + ARMv7 container), the UI self-test (EN + DA, also as a 32-bit ARM
binary), the `coffeesense_*` simulator scenarios (incl. the full chain with the real helper against the chip model)
and the full E2E suite.

**v6.26 development — OTA phase 3, on-device update fetch (no version bump; built with the V6.25 string):** `merakiplus`
(`3e38d831…`, also contains the unreleased persistent result of issue #15), `merakiplus_sim_arm` and the two host SIM builds rebuilt with the official zig 0.17.1 (SYSTEM › UPDATES:
CHECK NOW, the install view with the release's ultrashort notes, AT NEXT START / INSTALL NOW). **New: `merakiplus_upd`**
(`36f3df75…`, ~275 KB static ARMv7; review fixes 2026-11-27: 4 KiB URLs, max_seq after the healthy commit, built-in
THIRD-PARTY-NOTICES; 2026-12-01: the running release is never offered or staged again, `--running`), now shipped in every release directory: the phase 2 verifier plus HTTPS (BearSSL,
`third_party/bearssl/`, pinned roots `keys/tls/`), `check` and `install`. `merakiplus_boot`, `merakiplus_snd`,
`switcher`, `tinj_hold`, `keyinj`, `grab_shim.so` and `audio/` are byte-identical to v6.25. **Not yet verified on a
machine** (hardware plan: docs/ota-plan.md, "Phase 3 — implemented"). Covered by `tests/test_ota_fetch.py` (local
TLS server, host + ARMv7 container), `tests/test_upd.py`, the UI self-test (EN + DA, also as a 32-bit ARM binary), the
`ota_update_*` simulator scenarios (the real updater against a TLS stand-in for GitHub) and the full E2E suite. A live
`merakiplus_upd_host check` against the real GitHub release (v6.25, two redirects, pinned roots) passed on 2026-11-26.

**v6.25 (2026-11-26, grind size ruler + bean container message):** `merakiplus` (`ac0fa84c…`), `merakiplus_sim_arm`
and the two host SIM builds were rebuilt from the v6.25 source with the official zig 0.17.1. Both changes are display-only
and read-only: the GRIND page shows the grinder's measured grind size (word 37, already polled) on a ruler mirrored like
the physical dial (FINE right, COARSE left), the HOME grind stat is SIZE / GRAD, and a lifted bean container (work_sta
word 33 bit 8) shows *BEAN CONTAINER MISSING* / *MANGLER* instead of *ASLEEP*. No UART frame, frame-policy rule or guard
changed, and the grinder calibration is never written. `merakiplus_boot`, `merakiplus_snd`, `switcher`, `tinj_hold`,
`keyinj`, `grab_shim.so` and `audio/` are byte-identical to v6.24. **Hardware-verified on a Gen 1 machine** with the
same source under the previous version string (`V6.24`; the release build differs only in the version string): the
ruler tab read 1 / 15 / 30 = word 37 with the dial at FINE, middle and COARSE (scale 1..30 on that machine), the
mirrored orientation was confirmed against the physical dial, HOME showed *GRAD* during a grind, and lifting the bean
container showed *MANGLER* with the new subline, putting it back *KLAR*; 0 CRC errors, no error words, `config.json`
byte-identical. Also covered by the UI self-test (EN + DA), `sim/selftest.py` and the full simulator E2E suite (EN + DA)
incl. `grind_size_ruler` and `bean_container_missing`. The MQTT / Home Assistant work is not part of this release.

**v6.24 (2026-11-25, water tank messages — issue #1):** `merakiplus` (`9182753f…`), `merakiplus_sim_arm` and the two
host SIM builds were rebuilt from the v6.24 source with the official zig 0.17.1. The change is display-only: three
controller water-supply bits (word 36 `0x8000` tank missing, `0x0001` tank low, word 35 `0x8000` no water flow) get
their own HOME text instead of *UNKNOWN FAULT* (docs/ui-guide.md §22). No UART frame, frame-policy rule or guard changed.
`merakiplus_boot`, `merakiplus_snd`, `switcher`, `tinj_hold`, `keyinj`, `grab_shim.so` and `audio/` are byte-identical
to v6.23. **Not yet verified on a machine.** The bit meanings come from static analysis of the Gen 1 controller
firmware (5.1.4) and the stock display UI. The issue was reported on a **Gen 2** machine, which runs Meraki+ (v6.23,
community report), but we have not analysed its controller firmware, so it is not yet confirmed that Gen 2 uses the
same water-tank bits (issue #1 awaits the values). Covered by the UI self-test (EN + DA,
also as a 32-bit ARM binary), `sim/selftest.py` and the full simulator E2E suite (EN + DA) incl. `fault_water_tank`.

**v6.23 (2026-11-23, auto off 30 min by default):** `merakiplus` (`79cdf911…`), `merakiplus_sim_arm` and the two
host SIM builds were rebuilt from the v6.23 source with the official zig 0.17.1. The change is the AUTO OFF default
(30 min like the stock UI when the schedule file holds no valid choice; an explicit `autooff=0` stays off —
docs/time-scheduling.md §5.1). No UART frame changed. `merakiplus_boot`, `merakiplus_snd`, `switcher`, `tinj_hold`,
`keyinj`, `grab_shim.so` and `audio/` are byte-identical to v6.22. **Not yet verified on a machine**: covered by the
UI self-test (EN + DA, also as a 32-bit ARM binary), `sim/selftest.py` and the full simulator E2E suite (EN + DA).

**v6.22 (2026-11-22, water dosing gate + manual hot water):** `merakiplus` (`184d76fd…`), `merakiplus_sim_arm` and the two
host SIM builds were rebuilt from the v6.22 source with the official zig 0.17.1. The change is the controller-version gate for
hot water by weight (words 80..87, already polled) and manual hot water (`cmd6 sub19 len1`, the stock legacy page's frame);
docs/water-dosing-compat.md §10–§11. `merakiplus_boot`, `merakiplus_snd`, `switcher`, `tinj_hold`, `keyinj`,
`grab_shim.so` and `audio/` are byte-identical to v6.21. **Partly verified on a machine** (2026-11-23, reference
machine, controller V5.1.4): `merakiplus` `184d76fd…` installed with `./install.sh` (first `rel/` install, committed
and healthy), the controller version read from words 80..87, manual and AUTO hot water live, and the launcher's trial
rollback. Still open: the pre-Wi-Fi crash fallback and the power-cut replays (docs/ota-plan.md "Hardware results"),
and manual water on a controller ≤ 5.1.2 (no such controller available). Before that: the UI self-test (EN + DA,
also as a 32-bit ARM binary), `sim/selftest.py` and the full simulator E2E suite (EN + DA) incl. the three
`dosing_*` scenarios.

**v6.21 (2026-11-22, launcher + automatic rollback, OTA plan phase 1b):** new `merakiplus_boot` (`c0035acd…`);
`merakiplus`, `merakiplus_sim_arm` and the two host SIM builds rebuilt from the v6.21 source (release-relative sound files,
healthy marker, exec-reload, SYSTEM line, vendor-update notice); `switcher` rebuilt (a release started by the launcher is
Meraki+). All with the official zig 0.17.1. `merakiplus_snd`, `tinj_hold`, `keyinj`, `grab_shim.so` and `audio/` are
byte-identical to v6.20. **Not yet verified on a machine**: covered by the launcher watchdog model (host + ARMv7 container),
the power-cut replays, the installer suite, the UI self-test (EN + DA, also as a 32-bit ARM binary) and the switcher self-test.

**v6.20 (2026-11-22, steam during a brew):** `merakiplus`, `merakiplus_sim_arm` and the two host SIM builds were rebuilt
from the v6.20 source with the official zig 0.17.1. The change is the steam start guard (a latched steam start is allowed
while a brew is the only activity) and the HOLD·STEAM button on the brew screen; the frames are the existing stock ones.
`merakiplus_snd`, `switcher`, `tinj_hold`, `keyinj` and `grab_shim.so` are byte-identical to v6.19; `audio/` is unchanged.
**Verified on a machine** (2026-11-22): `merakiplus` `6c0b4cd1…` installed with `./install.sh`; steam during a brew,
the independent auto-stops and STOP STEAM mid-brew checked live (docs/concurrent-brew-steam.md §12).

**v6.19 (2026-11-21, no ready tones at a power-on with hot boilers + nicer sounds):** `merakiplus`,
`merakiplus_sim_arm` and the two host SIM builds were rebuilt from the v6.19 source with the official zig 0.17.1. The
change is the sound engine's power-on latch (display and audio only, no UART frame changed) and the version string;
the new sounds are data (`audio/`, `AUDIO_MD5`), not code. `merakiplus_snd`, `switcher`, `tinj_hold`, `keyinj` and
`grab_shim.so` are byte-identical to v6.18.1. **Not yet verified on a machine**: covered by the UI self-test (EN + DA,
also as a 32-bit ARM binary), the simulator quick E2E suite and the six `audio_*` scenarios (EN + DA).

**v6.18.1 (2026-11-21, sound-helper fix):** `merakiplus_snd` rebuilt from the fixed source (`./build.sh`: `… -lpthread
-ldl`): it now NEEDs `libc.so.6` + `libpthread.so.0` + `libdl.so.2` and `dlopen`s `libpthread.so.0` RTLD_GLOBAL before
the display's `libmi_common.so`, which uses `sem_post` & co. without NEEDing libpthread (the v6.18 helper failed on a
machine with exit 4 — docs/audio.md §3). Checked against byte-exact copies of the display's glibc 2.28 + MI libraries
in an ARMv7 container. `merakiplus`, `merakiplus_sim_arm` and the host SIM builds changed only in their version string.

**v6.18 (2026-11-21, start jingle + per-boiler ready tones):** `merakiplus`, `merakiplus_sim_arm` and the two host
SIM builds were rebuilt from the v6.18 source; **`merakiplus_snd` is new** (`./build.sh`: `zig cc -target
arm-linux-gnueabihf.2.28 -mcpu=cortex_a7 -O2 -s -fno-PIE -no-pie … -ldl`; bit-reproducible, checked by
`tests/check_bins.py`). It links only `libc.so.6` + `libdl.so.2` and loads the display's own `libmi_common.so`,
`libmi_sys.so`, `libmi_ao.so` (and, for the optional stock sounds, `libhvplayer.so`) at run time — no vendor code is
linked or shipped. The change is display and audio only (no UART frame changed; see CHANGELOG / docs/audio.md).
All reproducible files were built with the **official** zig 0.17.1 release (see below), so `switcher`, `tinj_hold`
and `keyinj` differ from v6.17 in the ELF `.comment` section only (no code change); `grab_shim.so` is byte-identical.
**Not yet verified on a machine**: covered
by the UI self-test (EN + DA, also as a 32-bit ARM binary), the helper's self-test against a mock MI_AO, a symbol
check of the helper against the display's real `libmi_sys.so` / `libmi_ao.so` in an ARMv7 container, and the
simulator scenarios `audio_boiler_ready`, `audio_muted`, `audio_power_cycle`, `audio_sound_off`.

**v6.17 (2026-11-20, UX audit + IA consolidation):** `merakiplus`, `merakiplus_sim_arm` and the two host SIM
builds were rebuilt from the v6.17 source. The change is display and navigation only — one page per function
behind its HOME icon, SYSTEM in sections, DIAGNOSTICS behind SYSTEM, shorter texts, a larger STOP button (see
CHANGELOG / docs/ux-audit-v617.md). No UART frame, guard, limit or timing changed: the self-test proves that
HOLD TO START on a page queues byte for byte the same frames as the icon hold, and the frame-vector, policy,
boot-push, STOP, power and scheduling sections of the self-test are unchanged and green. `switcher`,
`tinj_hold`, `keyinj` and `grab_shim.so` are byte-identical to the previous build. **Not yet verified on a
machine** (install deferred); covered by the UI self-test (EN + DA, also as a 32-bit ARM binary), the
simulator quick E2E suite and the new `ia_navigation`, `feature_page_start` and `activity_takes_home` scenarios.

**Rebrand (2026-11-19, still V6.16):** the files were renamed (`merakiplus*`, formerly named after the
internal code name) and `merakiplus`, `merakiplus_sim_arm`, `switcher` and the two host SIM builds were
rebuilt with `./build.sh` from the renamed sources. The only differences are renamed strings (install
directory `/new_customer/merakiplus/`, `MERAKIPLUS_*` variables, the `@(#)merakiplus ` marker, log names
and the displayed `merakiplus/lang` / `merakiplus/schedule` paths); control logic and frames are unchanged.
`grab_shim.so`, `tinj_hold` and `keyinj` are byte-identical (their sources compile to the same output).
The pre-rename V6.16 builds were `2d10173cffb99807d7144619099b49b7` (device UI), `34e64f3b9705e5556e6e09bcbafa3909`
(ARM SIM) and `de0d4920e4e80be32e3a70798886a3c0` (switcher). **Not yet verified on a machine.**

**v6.16 (2026-11-19, time & scheduling):** `merakiplus`, `merakiplus_sim_arm` and the two host SIM builds were
rebuilt from the v6.16 source: the clock on HOME/DIAGNOSTICS, the corrected TIME FORMAT (`timemode` 1 =
24 h, as the stock UI), the planned pre-heat (the stock cmd8 wake alarm, sent at power-off and pre-armed
while on) and the optional auto off (see CHANGELOG / docs/time-scheduling.md). The only new UART frame is
cmd8, which the stock UI and v6.14 already send. `switcher`, `tinj_hold`, `keyinj` and `grab_shim.so` are
byte-identical to the previous build. **Not yet verified on a machine** (install deferred); covered by the
UI self-test (EN + DA, also as a 32-bit ARM binary), the simulator quick E2E suite and the new
`time_display`, `timemode_stock_parity` and `schedule_prewarm` scenarios.

**v6.15 (2026-11-19, graph reset on activity start):** `merakiplus`, `merakiplus_sim_arm` and the two host SIM
builds were rebuilt from the v6.15 source. The only code change since the build below is display-only:
the HOME graph's ring buffer is cleared when an activity starts (see CHANGELOG / docs/calibration.md
§14.7); control logic, frames and thresholds are unchanged. `switcher`, `tinj_hold` and `keyinj` are
byte-identical to the previous build. **Not yet verified on a machine** (install deferred); covered by
the UI self-test (EN + DA, also as a 32-bit ARM binary), the simulator quick E2E suite and the new
`graph_reset` scenario.

**Since 2026-11-19 (English source text)** `merakiplus`, `merakiplus_sim_arm`, `switcher`, `tinj_hold` and
`keyinj` are plain `./build.sh` builds (zig 0.17.1, static, stripped with `-s`, so no build paths are
embedded) of the sources in this repository. The only source change since the on-device-verified v6.14
builds is that comments and developer log/console text were translated from Danish to English (the
EN/DA UI string table is unchanged); the code paths are the same, except that merakiplus's DIAGNOSTICS
switcher-log reader also recognises the switcher's new English log lines. These binaries therefore have
not been re-verified on a machine yet; behaviour is covered by the UI self-test (EN + DA), the switcher
self-test and the simulator E2E suite.

| File | md5 (this repo) | Built with |
|---|---|---|
| `merakiplus` (V6.27) | `bf26fe3ad1d825e2eef375fd771ded13` | `./build.sh` → `build/merakiplus` |
| `merakiplus_sim_arm` (V6.27) | `9f045bcfb0ca4545316304c2db33f5e2` | `./build.sh` → `build/merakiplus_sim_arm` |
| `merakiplus_snd` (V6.18.1) | `a7659c176b8ef78385b0b612a69e81ca` | `./build.sh` → `build/merakiplus_snd` |
| `switcher` | `e02a463c16278545c04b8e4022b8369f` | `./build.sh` → `build/switcher` |
| `tinj_hold` | `e9806fb92e9b8a7e506a34639173c648` | `./build.sh` → `build/tinj_hold` |
| `keyinj` | `a0cbd4bc2a670abe0e250ec34a193843` | `./build.sh` → `build/keyinj` |
| `merakiplus_upd` (V6.27; new in v6.26, OTA phase 3) | `8fa18c3f6d7fa39bc2f08968d53d7350` | `./build.sh` → `build/merakiplus_upd` |
| `merakiplus_nfc` (new in v6.26, CoffeeSense tags) | `e342db1e56c08eb22c3dbf2272ee7128` | `./build.sh` → `build/merakiplus_nfc` |
| `merakiplus_sim-linux-x86_64` (V6.27) | `8c7a374762859ec8d359618c5c95615d` | `zig cc -target x86_64-linux-musl -DMERAKIPLUS_SIM -O2 -static -s src/merakiplus.c -lm` |
| `merakiplus_sim-macos-arm64` (V6.27) | `663422c56e7581bde1a2d3d83c8f5ab6` | `zig cc -DMERAKIPLUS_SIM -O2 -s src/merakiplus.c -lm` (Mach-O builds are not bit-reproducible) |

The ARM builds above are reproducible: running `./build.sh` on the same sources with the **official**
zig 0.17.1 release (the ziglang.org tarball CI installs) gives the same md5 on macOS and Linux,
independent of the build directory and cache location. A distribution zig such as Homebrew's produces the
same code but writes "Homebrew clang/LLD" into the ELF `.comment` section, so its md5 differs — that is
why CI's drift check failed for the v6.17 binaries (built with Homebrew's zig) until v6.18 rebuilt every
reproducible file with the official toolchain (`switcher`, `tinj_hold`, `keyinj` changed only in `.comment`).
Note that a zig cache shared with a Homebrew zig of the same version can hand its objects to the official
zig: use a separate `ZIG_GLOBAL_CACHE_DIR`. `tests/hygiene.py` rejects Homebrew-built files in `bin/`. The Linux SIM build (`-target x86_64-linux-musl
-static -s`) is reproducible the same way. `bin/` is rebuilt **once per release, in the release PR**
(`tools/pin_bins.py` copies the builds and updates every checksum); feature and fix PRs do not touch it, so between
releases these files are the last release's builds and may lag the source. `tests/check_bins.py` enforces the
reproducibility whenever `bin/` changes (CI is strict for a change to `bin/` or a `VERSION` bump, and only reports
otherwise) and `release.yml` runs it strictly before every draft: the committed `bin/` must be byte-identical to fresh
builds of these ten reproducible targets (including the trimmed `grab_shim.so`, see below). Only `merakiplus_sim-macos-arm64` (Mach-O is not bit-reproducible) is excluded from that
check; `tests/hygiene.py` still md5-gates every file in `bin/`.

GitHub releases are built by `.github/workflows/release.yml` as **drafts**: a push to `main` that bumps
`VERSION` past the latest release (or a manual run on `main`) builds, runs the full quick test gate from a cold
zig cache and creates a draft with the committed `bin/` assets (device binary, sound helper, switcher, `grab_shim.so`, the three
WAVs from `audio/`, ARM SIM, Linux SIM, macOS SIM, `MD5SUMS`, `SHA256SUMS`) with the CHANGELOG section as notes. CI never changes an existing release; the
maintainer signs the draft and publishes it (docs/release-process.md). The macOS SIM asset is the committed build from the table above —
CI does not rebuild it (no macOS runner needed), it ships exactly what `bin/MD5SUMS` lists.

`grab_shim.so` (`c42076c807c54d477a5868977404186d`) is still the exact build that was verified on a real
machine: its source change was comments/self-test text only and compiles to the same `.so` as before.
Like the earlier verified builds it has only the non-loaded trailer removed (section headers and the
non-loaded sections after the last loadable segment); every loadable segment is byte-identical to the
verified build. Since the security hardening (v6.25) `./build.sh` applies that trim deterministically —
the file is cut at the end of the last program header's file range and `e_shoff`, `e_shentsize`, `e_shnum`
and `e_shstrndx` are cleared — so `build/grab_shim.so` equals this file byte for byte (official zig 0.17.1)
and the drift check and the signing rebuild cover it like every other binary. The bytes did not change.

Earlier history: the V6.16 builds (after the rename) were `737db9b97dcea27764c682381b70dff2` (`merakiplus`) and
`9c3f1fdb3692283a4c9e1cbaebc05a56` (`merakiplus_sim_arm`). The translated-source v6.14 build of `merakiplus` was `eb4d9360756e391df4cc95f92b875c90`
(`merakiplus_sim_arm` `24c94f930935c7a276e70307c1f48882`). The v6.14 release shipped the on-device-verified builds (on-device md5 of `merakiplus`
`1dd63f42e4b0d649ef851660fc123a10`, shipped trimmed as `8d084f10094305e4be3701bc10fce5de`).
