# bin/ — prebuilt Meraki+ binaries (our code only)

| File | What | Built from |
|---|---|---|
| `merakiplus` | **Meraki+ v6.31** device binary (static ARMv7, musl). Installed as `/new_customer/merakiplus/rel/<version>-<sha8>/demo_v9`. | `src/merakiplus.c` |
| `merakiplus_boot` | the launcher (static ARMv7, no UI/network/UART). Installed as `/new_customer/demo_v9`; starts the chosen release and rolls back (docs/ota-plan.md phase 1b) | `src/merakiplus_boot.c` |
| `merakiplus_upd` | the on-device updater (static ARMv7: Ed25519/SHA-256 from the Zig standard library, TLS = BearSSL with the pinned roots of `keys/tls/`). Installed into each release directory; SYSTEM › UPDATES runs it (`check`, `install`). Never a daemon, no listening socket (docs/ota-plan.md phase 3) | `src/merakiplus_upd.c`, `src/merakiplus_upd_net.c`, `src/merakiplus_crypto.zig`, `third_party/bearssl/` |
| `merakiplus_nfc` | CoffeeSense NFC tag reader (static ARMv7, musl). Installed into each release directory; the UI starts it while NFC TAGS is not OFF. Reads MIFARE Classic tags; writes the roast date record in block 1 (docs/nfc-plan.md §14) and, from v6.29, a preset in the stock format with read-back of every block and an undo store (docs/presets-spec.md §6), looks the payload key up at run time in the stock program on the machine (never shipped, docs/nfc-plan.md §6) | `src/merakiplus_nfc.c` |
| `merakiplus_mqtt` | MQTT helper (static ARMv7, musl). Installed into each release directory; the UI starts it only when MQTT is set up. It only publishes, refuses a broker outside the own network, and does the search and the login test of *SYSTEM › MQTT › SET UP* (docs/integrations.md) | `src/merakiplus_mqtt.c` |
| `merakiplus_snd` | sound helper (ARMv7, dynamic against the display's glibc 2.28; `dlopen`s the display's own `libmi_*.so` at run time). Installed into each release directory, next to `audio/` | `src/merakiplus_snd.c` |
| `switcher` | gesture switcher daemon (center-hold 5 s → stock to Meraki+), only with `--gesture` | `boot/switcher.c` |
| `grab_shim.so` | tiny LD_PRELOAD shim so the switcher can see touches while the stock UI runs (only with `--gesture`) | `boot/grab_shim.c` |
| `tinj_hold` | touch injector used for on-device testing of the gesture | `boot/tinj_hold.c` |
| `keyinj` | key injector used for on-device testing of the power button | `src/keyinj.c` |
| `merakiplus_sim_arm` | SIM build (no hardware) as static ARMv7 | `src/merakiplus.c -DMERAKIPLUS_SIM` |
| `merakiplus_sim-linux-x86_64`, `merakiplus_sim-macos-arm64` | SIM builds for running `sim/` without zig | `src/merakiplus.c -DMERAKIPLUS_SIM` |

`MD5SUMS` lists every file; `tools/merakiplus.py` pins SHA-256 and md5 of every file it installs
(`BIN_SHA256`/`BIN_MD5`, `AUDIO_SHA256`/`AUDIO_MD5`) and refuses anything that differs. Releases also carry `SHA256SUMS`.
**No vendor firmware, libraries or scripts are included here or anywhere in this repository.**

## Provenance of the ARM binaries

**v6.31 (2026-12-31, MQTT and Home Assistant, AUTO pre-infusion, hidden Wi-Fi networks, dial-in by taste, launcher 3):**
`merakiplus` (`3aa4a92e…`), `merakiplus_mqtt` (new, `d8a85d2a…`), `merakiplus_boot` (launcher 3: a trial whose start cannot be
counted is not started, `fda0d613…`), `merakiplus_upd` (accepts a compatible older launcher, `4d99f29e…`), `merakiplus_sim_arm` and
the two host SIM builds were rebuilt from the v6.31 source with the official zig 0.17.1 (cold cache). `merakiplus_nfc`,
`merakiplus_snd`, `switcher`, `tinj_hold`, `keyinj`, `grab_shim.so` and `audio/` are byte-identical to v6.30. This
`merakiplus_boot`, byte for byte, has run on the maintainer's Gen 1 machine since 28 December 2026; what is not yet verified on a
machine is in the [CHANGELOG](../CHANGELOG.md).

**v6.30 (2026-12-23, dial-in, Wi-Fi setup, manual pre-infusion, tare, German, screensaver, REMOVE MERAKI+):** `merakiplus`
(`26929911…`), `merakiplus_upd` (more DNS servers to ask, `83f2c5e6…`), `merakiplus_sim_arm` and the two host SIM
builds were rebuilt from the v6.30 source with the official zig 0.17.1 (cold cache). `merakiplus_boot`, `merakiplus_nfc`,
`merakiplus_snd`, `switcher`, `tinj_hold`, `keyinj`, `grab_shim.so` and `audio/` are byte-identical to v6.29. A development
build of this source (same code, version string V6.29) ran healthy on the maintainer's machine on 2026-12-23; what is not yet
verified on a machine is in the [CHANGELOG](../CHANGELOG.md).

**v6.29 (2026-12-16, PRESETS, weight/first drops/flow instead of ≈BAR, stop by time, V4.0.6 EXTRACTION, stock-update
warning):** `merakiplus` (`d496ed5f…`), `merakiplus_nfc` (PRESETS: `wscan` / `write` / `undo`, `9e277bde…`),
`merakiplus_sim_arm` and the two host SIM builds were rebuilt from the v6.29 source with the official zig 0.17.1 (cold
cache). `merakiplus_boot`, `merakiplus_upd`, `merakiplus_snd`, `switcher`, `tinj_hold`, `keyinj`, `grab_shim.so` and
`audio/` are byte-identical to v6.28. A development build of this source (same code, version string V6.28) ran healthy
on a Gen 1 machine on 2026-12-16; writing tags is not yet verified on hardware (the UI shows a one-time BETA note).

**v6.28 (2026-12-13, shot time, brew temperature like stock, telnet closed while Meraki+ runs, UI polish):** `merakiplus`
(`d766dec5…`), `merakiplus_boot` (launcher 2: restores the vendor telnetd before it falls back to the stock UI,
`b7d5eba2…`), `merakiplus_sim_arm` and the two host SIM builds were rebuilt from the v6.28 source with the official zig
0.17.1 (cold cache). `merakiplus_upd`, `merakiplus_nfc`, `merakiplus_snd`, `switcher`, `tinj_hold`, `keyinj`,
`grab_shim.so` and `audio/` are byte-identical to v6.27. A development build of this source (same code, version string
V6.27) ran on a Gen 1 machine on 2026-12-13, including the shot time after a brew and SYSTEM › REMOTE ACCESS.

**v6.27 (2026-12-09):** `merakiplus`, `merakiplus_upd`, `merakiplus_sim_arm` and the two host SIM builds were rebuilt from
the v6.27 source with the official zig 0.17.1 (cold cache). `merakiplus_boot`, `merakiplus_nfc`, `merakiplus_snd`, `switcher`,
`tinj_hold`, `keyinj`, `grab_shim.so` and `audio/` are byte-identical to v6.26. **Not yet verified on a machine.**

**Hardware status of the other builds in this release:**

- v6.26 updater path: on 2026-12-03 a Gen 1 machine updated itself from a development build to v6.26 through SYSTEM › UPDATES
  (INSTALL NOW) and stayed on v6.26 after a power cycle ([docs/ota-plan.md](../docs/ota-plan.md), phase 3).
- v6.26 roast date: a date saved from the UI came back from the tag after CLEAR on a Gen 1 machine (2026-12-02, an earlier build).
  The tag reader itself is not yet verified on a machine ([docs/nfc-plan.md](../docs/nfc-plan.md) §13).
- v6.25 grind-size ruler and bean-container message: verified on a Gen 1 machine (2026-11-26, under the previous version string).
- v6.22 hot water by weight and manual hot water: verified live on a reference machine with controller V5.1.4 (2026-11-23),
  with the launcher's trial rollback; manual water on a controller 5.1.2 or older is not verified
  ([docs/water-dosing-compat.md](../docs/water-dosing-compat.md) §11.5).
- v6.20 steam during a brew: verified on a machine on 2026-11-22 ([docs/concurrent-brew-steam.md](../docs/concurrent-brew-steam.md) §11).
- `merakiplus_snd`: fixed in v6.18.1 after it failed to load on a machine; the speaker path is confirmed there
  ([docs/audio.md](../docs/audio.md) §3).
- `grab_shim.so`: the build verified on a real machine; its bytes have not changed since.

**Water tank messages (v6.24):** the bit meanings come from static analysis of the Gen 1 controller firmware (5.1.4) and
the stock display UI; not yet verified on a machine, and not yet confirmed for Gen 2 (issue #1 awaits the values).

| File | md5 (this repo) | Built with |
|---|---|---|
| `merakiplus` (V6.31) | `e72dc5a10a4d4bdfab8d75faa8ba26a6` | `./build.sh` → `build/merakiplus` |
| `merakiplus_sim_arm` (V6.31) | `7385319d6e4fb03c01cb766cf52df88b` | `./build.sh` → `build/merakiplus_sim_arm` |
| `merakiplus_boot` (launcher 3) | `b373611c6663dea9a6e4e2379eba90bf` | `./build.sh` → `build/merakiplus_boot` |
| `merakiplus_snd` (V6.18.1) | `a7659c176b8ef78385b0b612a69e81ca` | `./build.sh` → `build/merakiplus_snd` |
| `switcher` | `e02a463c16278545c04b8e4022b8369f` | `./build.sh` → `build/switcher` |
| `tinj_hold` | `e9806fb92e9b8a7e506a34639173c648` | `./build.sh` → `build/tinj_hold` |
| `keyinj` | `a0cbd4bc2a670abe0e250ec34a193843` | `./build.sh` → `build/keyinj` |
| `merakiplus_upd` (V6.31; new in v6.26, OTA phase 3) | `c34db19cf3ae71cf8bf825de84779887` | `./build.sh` → `build/merakiplus_upd` |
| `merakiplus_nfc` (v6.29: PRESETS writes; new in v6.26, CoffeeSense tags) | `9e277bde61eebd5656b697a0e273f229` | `./build.sh` → `build/merakiplus_nfc` |
| `merakiplus_mqtt` (new in v6.31: the publish-only MQTT helper) | `886013d02a3cd31f348cd76aa50e438e` | `./build.sh` → `build/merakiplus_mqtt` |
| `merakiplus_sim-linux-x86_64` (V6.31) | `8b725ff714b4e068c7221ce6df195553` | `zig cc -target x86_64-linux-musl -DMERAKIPLUS_SIM -O2 -static -s src/merakiplus.c -lm` |
| `merakiplus_sim-macos-arm64` (V6.31) | `6b5123aa9ba868d1243c4c1b86a049ef` | `zig cc -DMERAKIPLUS_SIM -O2 -s src/merakiplus.c -lm` (Mach-O builds are not bit-reproducible) |

The ARM builds above are reproducible: running `./build.sh` on the same sources with the **official**
zig 0.17.1 release (the ziglang.org tarball CI installs) gives the same md5 on macOS and Linux,
independent of the build directory and cache location. A distribution zig such as Homebrew's produces the
same code but writes "Homebrew clang/LLD" into the ELF `.comment` section, so its md5 differs.
Note that a zig cache shared with a Homebrew zig of the same version can hand its objects to the official
zig: use a separate `ZIG_GLOBAL_CACHE_DIR`. `tests/hygiene.py` rejects Homebrew-built files in `bin/`. The Linux SIM build (`-target x86_64-linux-musl
-static -s`) is reproducible the same way. `bin/` is rebuilt **once per release, in the release PR**
(`tools/pin_bins.py` copies the builds and updates every checksum); feature and fix PRs do not touch it, so between
releases these files are the last release's builds and may lag the source. `tests/check_bins.py` enforces the
reproducibility whenever `bin/` changes (CI is strict for a change to `bin/` or a `VERSION` bump, and only reports
otherwise) and `release.yml` runs it strictly before every draft: the committed `bin/` must be byte-identical to fresh
builds of these ten reproducible targets (including the trimmed `grab_shim.so`, see below). Only `merakiplus_sim-macos-arm64` (Mach-O is not bit-reproducible) is excluded from that
check; `tests/hygiene.py` still md5-gates every file in `bin/`.

`release.yml` builds the GitHub release as a **draft** from the committed `bin/` assets and `audio/`, with the CHANGELOG
section as notes; the maintainer signs and publishes it ([docs/release-process.md](../docs/release-process.md)). CI does not
rebuild the macOS SIM asset (no macOS runner); it ships exactly what `bin/MD5SUMS` lists.

`grab_shim.so` (`c42076c807c54d477a5868977404186d`) is still the exact build that was verified on a real
machine: its source change was comments/self-test text only and compiles to the same `.so` as before.
Like the earlier verified builds it has only the non-loaded trailer removed (section headers and the
non-loaded sections after the last loadable segment); every loadable segment is byte-identical to the
verified build. Since the security hardening (v6.25) `./build.sh` applies that trim deterministically —
the file is cut at the end of the last program header's file range and `e_shoff`, `e_shentsize`, `e_shnum`
and `e_shstrndx` are cleared — so `build/grab_shim.so` equals this file byte for byte (official zig 0.17.1)
and the drift check and the signing rebuild cover it like every other binary. The bytes did not change.
