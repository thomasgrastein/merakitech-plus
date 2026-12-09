# Secure updates (OTA) for Meraki+ — inventory and plan

Status: **phases 1a and 1b implemented** (v6.21: hardened companion installer, launcher, release directories and
automatic rollback — see [Phase 1a — implemented](#phase-1a--implemented-2026-11-22) and
[Phase 1b — implemented](#phase-1b--implemented-2026-11-22)); **1a + 1b fully hardware-verified** (v6.22 ordinary
update + trial rollback 2026-11-23; **v6.25 signed install + pre-Wi-Fi crash fallback + user power-cut replays
2026-11-26** — see "Hardware results" under phase 1b); **phase 2 implemented 2026-11-23** (signed release manifests,
offline Ed25519 key, v6.23 is the first signed release — see [Phase 2 — implemented](#phase-2--implemented-2026-11-23)
and [signing.md](signing.md)).
**Phase 3 implemented 2026-11-26, released with v6.26; first real on-device update on a Gen 1 machine 2026-12-03** (INSTALL NOW,
development build → signed v6.26; on-device HTTPS check + fetch with consent, SYSTEM › UPDATES — see
[Phase 3 — implemented](#phase-3--implemented-2026-11-26) and its "Hardware results"). Phase 4 (automation) is
a plan, not implemented. It builds on the vendor A/B mechanism described in
[boot.md](boot.md) and refines its §7 (vendor OTA interaction).
Confidence: **H** = proven from code or an on-device observation; **M** = strong inference; **L** = guess.

The machine was **offline** during this round, so the inventory in §2 is **static** (vendor scripts, the stock binary,
earlier read-only on-device snapshots). The read-only probes that close the remaining gaps are listed in §10.

Hard rules this plan keeps everywhere:

- **Slot A (`/customer/demo_v9`, `/customer/libs`, …) is never written** by Meraki+ or by its updater.
- **The boot flag `/customer/new` keeps its meaning** (present = boot slot B). Updates never set or clear it; only the
  user does (installer `--persist`, `revert.sh`, the BOOT UI row).
- **`revert.sh` keeps working** from every intermediate state, and the backups in `merakiplus/boot/` are never touched.
- **No new listening port.** Updates are outbound-only, user-triggered or explicitly opted in.
- **No reboots by tools.** A new version is activated by an in-place exec (same PID, see §5.5) or at the next power-on.

---

## 1. Summary

| Topic | Recommendation |
|---|---|
| Source | GitHub releases of this repo (as today), plus a **signed release manifest** (`manifest.json` + `manifest.sig`, Ed25519) that lists every asset with size and SHA-256. |
| Trust | **Ed25519 signature** (signify-compatible, pure Ed25519) made **offline** by the maintainer — CI cannot sign. Public keys (primary + cold backup) are embedded in the device helper and the installer. MD5 stays only as a legacy display value. |
| Transport | **Two transports, one verifier.** (a) LAN push from a companion computer (today's `install.sh`, hardened) — always available, no device TLS needed. (b) Later, an opt-in **on-device fetch over HTTPS** by a small static helper (BearSSL, pinned roots). Both end in the same on-device `merakiplus_upd verify+stage` code path. |
| Atomicity | Versioned **release directories** in `/new_customer/merakiplus/rel/`, a **state file** as the single commit point (tmp + fsync + rename), fsync **before** every rename. All assets of a version switch together. |
| Rollback | A tiny static **boot launcher** becomes `/new_customer/demo_v9` (the name the vendor watchdog restarts). It starts the selected release, counts starts that never became *healthy*, and falls back **current → previous → stock UI from slot A** without touching the flag. This also closes today's worst failure mode: a build that crashes before Wi-Fi is up (§3.3). |
| Consent | Off by default. SYSTEM › UPDATES: CHECK NOW → shows version + notes → INSTALL (now, when idle) or AT NEXT START. Optional later: notify-only automatic check, and auto-install at the next power-on. **Never during an activity**; never while asleep (the display has no power then). |
| Vendor OTA | Layered: (0) while Meraki+ runs, no vendor update code runs at all; (1) block the vendor OTA domain in the router (recommended for `--persist` users); (2) optional runtime hosts pin after a probe; (3) **detect and repair**: Meraki+ and the installer recognise vendor OTA traces and offer a re-install. |
| Effort | Phase 0 probes 0.5 d · 1a hardening 1–1.5 d · 1b launcher + rollback 3–4 d · 2 signed manifests 2 d · 3 on-device fetch 5–7 d · 4 opt-in automation 1.5–2 d. About **14–18 agent-days**, plus user-attended hardware sessions. |

Phase order deliberately differs from "fetch first, sign later": **no device-side download ships before signature
verification exists** (§9).

---

## 2. Inventory (task A)

### 2.1 Storage

| Item | Finding | Conf. |
|---|---|---|
| Flash | Raw NAND (`/proc/mtd`): IPL/UBOOT (×2), ENV, KERNEL, RECOVERY, rootfs (+ `_bak`), KEY_CUST, miservice, LOGO and one **UBI** device holding the volumes `customer`, `appconfigs`, `new_customer`. | H |
| `/customer` (slot A) | `ubi0:customer`, UBIFS, ~76 MB, **~43 MB free**. Holds the stock UI, its libs, `demo.sh`, `test.sh`, `upgrade.sh`, `config.json`, the boot flag. | H |
| `/new_customer` (slot B) | `ubi0:new_customer`, UBIFS, ~109 MB, **~60 MB free** with Meraki+ installed. Created by `demo.sh` with `ubimkvol` if missing; mounted rw at every boot. | H |
| `/tmp` | tmpfs, ~47 MB nominal but backed by RAM; the display has only **~22 MB free RAM**. Never stage downloads or long logs there. | H |
| rootfs, `/etc` | rootfs read-only vs. writable and whether `/etc` is tmpfs is **unknown** (the vendor `upgrade.sh` writes `/etc/fw_env.config`, so `/etc` is writable at least at runtime). Probe P4. | M |
| Wear | UBI does wear levelling across the whole UBI device; UBIFS is designed to survive power cuts (journal, atomic rename). A release is ~0.5 MB and changes a few times a month → negligible wear. The only frequent writer the plan adds is the launcher's start counter, and it writes **only during a trial** (§5.4), never in steady state. Bad-block / erase counters: probe P1. | M |
| Where backups live | `/new_customer/merakiplus/boot/` (`demo_v9.vendor` = slot B's original program, `demo.sh.bak`, `merakiplus.state`). Settings backups in `merakiplus/cfgbak/`. A staged copy of the UI in `merakiplus/merakiplus`. Survive vendor OTAs in practice (the vendor tar only writes its own paths). | H |
| Room for A/B copies | **Yes, with a wide margin.** One Meraki+ set (UI ~300 KB, sound helper ~9 KB, three WAVs ~95 KB, switcher ~80 KB) is about **0.5 MB**; keeping current + previous + one staged version costs ~1.5 MB of ~60 MB free. | H |

Housekeeping note: development installs accumulate old binaries in `merakiplus/` (a few MB on the author's machine). The
installer should only ever keep what the state file references (§5.3), and offer to remove stray files.

### 2.2 On-device tooling

| Tool | Finding | Conf. |
|---|---|---|
| Shell | busybox **1.20.2** (old). `ash`, `md5sum`, `tar`, `gzip`, `nc` (with `-l`, used by the installer), `base64`, `awk`, `sed`, `sync`, `mv`. `sha256sum` likely (busybox ≥ 1.14) — probe P2. | H / M |
| wget | busybox 1.20.2 `wget` has **no HTTPS** (TLS support arrived in later busybox versions). Useless for GitHub, which is HTTPS-only. | M |
| curl / TLS | No `curl` binary seen. The stock UI links **libcurl 7.76.1 + OpenSSL 1.1** from `/customer/libs`. Their CA bundle location is unknown (probe P3). Using them would tie our updater to vendor libraries that a vendor OTA can replace, and both are end-of-life. | H / M |
| Crypto for us | Nothing usable on the device for signatures. **Our own static helper** can carry Ed25519 + SHA-256 (Monocypher, ~15 KB, CC0/BSD-2) and, for on-device HTTPS, a TLS client (BearSSL, MIT, ~150–250 KB static). Verification cost on the Cortex-A7: milliseconds. | H |
| Clock | The SoC clock is UTC; the stock UI sets it via an HTTP time service + `hwclock -w`; Meraki+ does not sync time. Whether the RTC keeps time across a power cut is **unknown** (probe P6). TLS certificate checks therefore must not depend on a correct clock (§6.2). | H / M |
| cron / boot hooks | No cron seen. Boot hooks: `/customer/demo.sh` (vendor; Meraki+ adds one guard line only with `--gesture`) and `/customer/test.sh new_customer`, which restarts **whatever `/new_customer/demo_v9` is**. That file is the one hook we fully own in every slot-B boot. | H |
| Firewall / hosts | `iptables` not seen and netfilter modules are not in the vendor `insmod` list → probably no on-device firewall. `/etc/hosts` + glibc resolver: probe P4. | M |
| Boot ID | `/proc/sys/kernel/random/boot_id` is standard on Linux 4.9 — used to tell "same boot" from "new boot" without a reliable clock. Probe P2. | M |

### 2.3 The vendor OTA mechanism (what could clobber Meraki+)

Static analysis of the stock UI (`demo_v9` 1.1.1-69, function names are its own symbols) plus the published manifest
and the boot scripts:

| Step | What happens | Conf. |
|---|---|---|
| Check | `app_wifi_thread` calls `Image_check_ver` and `mcu_check_ver` after Wi-Fi comes up. They fetch `https://oss.sanbontft.com/ota/62091/<language>/release.json` (and the MCU manifest) to `/tmp/getlatestversion` / `/tmp/getMculatestversion` and compare the version strings. **Check is automatic; it downloads only the manifest.** | H |
| Apply | `deal_ota_update` is called only from the `onHandle` event handlers of `page_software_update` / the MCU update page → **download + apply is user-initiated** from the stock Software Update page. | M (probe P8 confirms) |
| Download | Into `/customer`: the new UI as `demo_temp` (MD5-checked), `libs.tar.gz`, `fonts.tar.gz`, `audio.tar.gz`, `video.tar.gz` (MD5-checked, extracted **into `/customer`**), `image.tar.gz` (MD5-checked, renamed to `temp.tar.gz`). The manifest's `*_check` / `commond_before` / `commond_after` fields are **shell commands run as root** — the channel is unsigned (MD5 only). | H |
| Immediately | If `libs.tar.gz` contains `demo.sh` / `test.sh` / `upgrade.sh`, they are moved into `/customer` (**replaces `demo.sh` → our guard line disappears**) and `test.sh` + `upgrade.sh` are copied into `/new_customer/` (harmless to us: we do not use those copies). Slot A's `demo_v9` is replaced. | H |
| Next boot | `demo.sh` sees `/customer/temp.tar.gz`: **flag absent** → extracts into `/new_customer` (very likely including a `demo_v9`, because a fresh slot B must be bootable from the tarball alone) and **sets the flag**; **flag present** (our `--persist` state) → extracts into `/customer` and **removes the flag**. | H (script) / M (tar content) |
| Full system | `upgrade.sh` runs `otaunpack` + `reboot` if a `SStarOta.bin.gz` appears in the new slot's `imgs/` — a full firmware flash (kernel/rootfs). Not triggered so far, but possible. | H |
| MCU | `mcu_tmp.bin` → flashed to the controller over the UART. A new controller firmware may change the protocol Meraki+ relies on (developed against controller fw 5.1.4). | H |

**What can clobber Meraki+:** (a) `/new_customer/demo_v9` (today the UI itself; in this plan the launcher) when a tar is
extracted into slot B; (b) our `demo.sh` guard line; (c) the boot flag (set or cleared). **What survives:**
`/new_customer/merakiplus/` (the tar writes its own paths only — M), slot-A-independent backups, settings in
`config.json` (stock format; the OTA strips only `softversion`).

**Key structural fact (H):** the vendor check/download code lives inside the stock UI. While Meraki+ is the running UI
(slot-B boot), **no vendor OTA code runs at all**, and Meraki+ never contacts the vendor servers. Exposure exists only
while the stock UI runs: a boot without the flag, after "SWITCH TO ORIGINAL NOW", or after a launcher fallback to stock
(§5.4).

### 2.4 Today's install / revert flow and its failure modes

Flow (`tools/merakiplus.py`, called by `install.sh`): read-only inspect → fetch binaries (local `bin/` or raw GitHub at a
ref) and **MD5-check them on the computer** → confirm "machine idle" → backups once → for each file: `nc -l` upload to
`<dest>.part` on the same filesystem, MD5 re-read, `mv` over the destination, `sync` → copy the staged UI over
`/new_customer/demo_v9` via `.tmp` (cp, sync, MD5, mv, sync) → activate by **watchdog exec-reload** (`kill -TERM`; the
vendor watchdog restarts slot B within ~1–2 s) or a stop-first runtime switch → verify the live `/proc/<pid>/exe` MD5 and
that it still runs after 5 s. `revert.sh` mirrors it (stop-first switch back to slot A, restore `demo.sh` and slot B from
the backups, restore the original flag).

| Failure | Today | Severity |
|---|---|---|
| Power cut during an upload | `.part` file left over; destination untouched. | low |
| Power cut right after `mv` in `push()` | `push()` renamed **before** any `sync` of the new data (the MD5 check reads the page cache, not flash). On UBIFS a rename can reach flash before the data → a truncated/zeroed file at the final name was possible. `atomic_copy()` already synced before its rename, so `/new_customer/demo_v9` was safe; the sound helper and WAVs (pushed directly) were not. | medium — **fixed in 1a** (sync before every rename) |
| Interrupted multi-file update | Files are replaced one by one → mixed versions possible (e.g. new WAVs with the old UI). Switcher and shim are only refreshed with `--gesture`, so installed copies can lag behind `bin/` (observed on the author's machine; harmless today). | low–medium |
| New build crashes at start | The vendor watchdog restarts it every ~1–2.5 s forever. The installer notices (5 s check) and tells the user to revert — **if the computer is still connected**. | high |
| **Crash before Wi-Fi is up, with `--persist`** | In a slot-B boot **Meraki+ itself brings up Wi-Fi** (the stock UI normally does it). A build that crashes before its network guard runs (~4–5 s after start) leaves the display **without Wi-Fi → no telnet → no `revert.sh`**, at every power-on (the flag persists). The gesture switcher only switches A→B. Recovery would need the serial console. | **critical (soft brick)** — closed by the launcher in 1b |
| ETXTBSY | Avoided: the running file is never opened for writing; a rename gives the new inode a name while the old one keeps running (`/proc/<pid>/exe` then reads "… (deleted)", which the installer handles). | none |
| Full flash | Fresh installs check ~1.2 MB free; updates do not. A full volume makes the `.part` write fail → MD5 mismatch → abort, old file intact, `.part` left over. | low |
| Watchdog race | Handled: exec-reload via the watchdog, or SIGSTOP-first switching. | none |
| Wrong download | Prevented on the computer by the pinned MD5 table in the installer (which itself comes from the same Git ref — no independent authenticity). | medium (closed in 2) |

---

## 3. Threat and failure model

### 3.1 What we defend against

1. **Corruption**: truncated/garbled downloads, flash write errors, interrupted copies.
2. **Power loss at any instant** (the PMIC cuts the display after a ~0.8 s power-button hold, the controller's sleep cuts
   it too, and users pull plugs).
3. **A bad Meraki+ release** that crashes, hangs or never reaches a working state on some machine.
4. **Supply chain**: a compromised GitHub account, a leaked CI token, a tampered mirror/CDN, a malicious pull request
   that slips into a release. → Releases must be **signed offline**; CI and GitHub alone cannot produce an update
   devices accept.
5. **Rollback/freeze tricks**: serving an older, validly signed release with known bugs.
6. **Vendor OTA** overwriting or bypassing Meraki+ (§7).

### 3.2 What we cannot defend against (and say so)

- **The LAN.** The display ships an unauthenticated root telnet server. Anyone on the same network already has full
  control; signatures do not change that. Meraki+ keeps telnet because it is also the recovery path. Users must isolate
  the machine (README *Security and OTA*).
- A compromised maintainer signing key. Mitigation: offline key, a cold backup key for rotation (§6.1).

### 3.3 Why rollback must not depend on the network

In a slot-B boot, Meraki+ is the process that starts Wi-Fi. Any rollback that needs a computer, telnet or a network
fetch fails exactly in the worst case (an early crash). Hence the launcher (§5.4) decides **locally, at start time**,
and its last resort is the stock UI from slot A — which brings up Wi-Fi by itself and makes the device reachable again.

---

## 4. Release source and manifest (task B1)

GitHub releases stay the only source. Changes to what a release carries:

| Asset | Today | Plan |
|---|---|---|
| `merakiplus` (UI), `merakiplus_snd` | release assets | unchanged |
| `audio/*.wav` | raw repo files | **also release assets** (the manifest must cover every installed file) |
| `merakiplus_boot` (launcher), `merakiplus_upd` (updater) | — | new release assets (phases 1b/2) |
| `switcher`, `grab_shim.so` | raw repo files | release assets, listed in the manifest's `platform` section |
| `MD5SUMS` | release asset | kept (legacy, display only) |
| `SHA256SUMS` | — | new (phase 1a, CI) |
| `manifest.json` + `manifest.sig` | — | new (phase 2, **signed offline**) |

Manifest (illustrative; canonical JSON, UTF-8, sorted keys, no floats; the signature covers the exact bytes):

```json
{
  "format": 1,
  "product": "merakiplus",
  "board": "sat62091m",
  "version": "6.21",
  "seq": 27,
  "channel": "stable",
  "released": "2026-12-01",
  "min_from_seq": 20,
  "requires": { "launcher": 1, "switcher": 2, "data_schema": 3, "mcu_fw_tested": ["5.1.4"] },
  "release": [
    { "name": "demo_v9", "src": "merakiplus", "size": 306024, "sha256": "…", "mode": "755" },
    { "name": "merakiplus_snd", "src": "merakiplus_snd", "size": 8912, "sha256": "…", "mode": "755" },
    { "name": "audio/start.wav", "src": "start.wav", "size": 45484, "sha256": "…", "mode": "644" },
    { "name": "merakiplus_upd", "src": "merakiplus_upd", "size": …, "sha256": "…", "mode": "755" }
  ],
  "platform": [
    { "name": "launcher", "src": "merakiplus_boot", "version": 1, "size": …, "sha256": "…" },
    { "name": "switcher", "src": "switcher", "version": 2, "size": …, "sha256": "…" }
  ],
  "base_url": "https://github.com/<owner>/merakitech-plus/releases/download/v6.21/",
  "notes_url": "https://github.com/<owner>/merakitech-plus/releases/tag/v6.21"
}
```

- `seq` is a strictly increasing integer (versions like `6.18.1` make string comparison fragile). Devices store the
  highest accepted `seq` and refuse lower ones from the network (§6.3).
- `release` = files that live in a versioned release directory and switch atomically together.
  `platform` = fixed-path components that change rarely (launcher, switcher/shim) and are updated separately (§5.6).
- `base_url` pins the tag, so a moving "latest" link cannot mix assets from two releases.
- Discovery uses the fixed URL `…/releases/latest/download/manifest.json` (+ `.sig`): no GitHub API, no JSON paging, no
  rate-limit token. A release without a manifest returns 404 → "no update" (safe default).

---

## 5. On-device design (tasks B3–B5)

### 5.1 Components

| Component | What | Where | Lifetime |
|---|---|---|---|
| `merakiplus_boot` ("launcher") | Static musl ARM binary, target size < 40 KB, no network, no UI. Chooses which release to exec. | `/new_customer/demo_v9` (the only path the vendor watchdog starts in a slot-B boot) | Updated rarely, only through the companion (phases 1–3). |
| `merakiplus_upd` ("updater") | Static musl helper: manifest + signature verify, SHA-256, staging, state transitions, later the HTTPS fetch. Runs to completion and exits; **never a daemon, never listens**. | inside each release directory | Ships with every release. |
| Meraki+ UI | Gains: find its assets relative to its own executable; *healthy* marker; SYSTEM › UPDATES; exec-reload. | `rel/<seq>/demo_v9` | per release |

### 5.2 Layout

```
/new_customer/demo_v9                 launcher (was: the UI itself)
/new_customer/merakiplus/
  rel/27-6.21/                        one directory per installed release (complete set)
    demo_v9  merakiplus_snd  merakiplus_upd  audio/*.wav  manifest.json  manifest.sig
  rel/26-6.20/                        previous release (kept for rollback)
  ota/state                           the commit point (see 5.3)
  ota/stage/                          downloads in progress (*.part), removed after use
  ota/lock                            flock for every writer (launcher, UI, updater)
  ota/status                          small progress/result file read by the UI (bytes, not logs)
  boot/  cfgbak/  lang  schedule  …   unchanged: backups, gesture parts and shared settings (not versioned)
```

The UI binary keeps the file name `demo_v9` inside its release directory, so the vendor watchdog's `ps | grep demo_v9`
and the installer's `*/demo_v9` process scan keep matching. `/proc/<pid>/exe` becomes the release path, which needs
small compatibility changes (§5.6).

### 5.3 The state file — the single commit point

`ota/state` is a small `key=value` text file, always replaced by **write `state.tmp` → fsync → rename → fsync the
directory** (busybox `sync` in scripts). Fields:

```
format=1
current=27-6.21          release that is known good (committed)
previous=26-6.20         last known good before it (rollback target)
pending=                 release on trial ("" = none)
tries=0                  starts of `pending` that did not become healthy
starts=…                 boot_id + count of starts in this boot (crash-storm detection)
max_seq=27               highest seq ever accepted (anti-rollback for network installs)
trial_seq=6.26-ab12cd34 28   seq of the release the on-device updater staged; counts as max_seq only once it is
                         `current` (committed healthy), so a rolled-back trial can be retried (phase 3)
fallback=                "stock" while the launcher is falling back to slot A
last=ok|rolled_back:<release>:<reason>|…   shown once by the UI
```

Every transition is one state rewrite: **stage → verify → rename the staged directory into `rel/` → write
`pending=<new>` (commit point) → activate → healthy → write `current=<new>, previous=<old>, pending=`**. Garbage
collection deletes only `rel/` entries that `current`, `previous` and `pending` do not name, and partial leftovers in
`stage/`.

### 5.4 Launcher algorithm (boot-count + success-marker rollback)

On every start (boot, watchdog restart, exec-reload):

1. Take `ota/lock`. Read `ota/state`; if missing or unparseable, use `current`'s last good copy (`state.bak`, kept by
   every writer) or else the newest complete release directory.
2. **Trial:** if `pending` is set: `tries += 1`, write the state (fsync) **before** exec. If `tries > 3`, or more than
   6 starts happened in this boot within 10 minutes (boot_id + uptime, no wall clock needed): mark
   `last=rolled_back:<pending>:crashloop`, clear `pending`, continue with `current`.
3. **Steady state:** no write at all (no wear). Before exec, check that `rel/<current>/demo_v9` exists and matches the
   SHA-256 recorded in that directory's manifest (~300 KB, a few ms). On mismatch or a crash storm on `current`: switch to
   `previous`.
4. **Last resort:** if neither release is usable, set `fallback=stock` and exec the **stock UI from slot A** exactly like
   the installer's revert path does: `chdir /customer`, `LD_LIBRARY_PATH=/customer/libs:/config/wifi`,
   `execv("/customer/demo_v9")` with argv0 `./demo_v9`. Slot A is executed, never written; the flag is untouched. The
   stock UI brings Wi-Fi up, so the device becomes reachable for `install.sh`/`revert.sh`.
5. Exec the chosen `rel/<x>/demo_v9` with `chdir` to its directory, argv0 `./demo_v9`, and
   `MERAKIPLUS_REL=<dir>`, `MERAKIPLUS_TRIAL=1` when on trial. `execv` keeps the PID, so the watchdog never sees a gap.

**Healthy** (written by the UI, under the lock): the UI has drawn its first frame, has exchanged valid frames with the
controller for ≥ 30 s, and has run ≥ 60 s. Then it commits (`current=<pending>`, `previous=<old current>`,
`pending=`, `tries=0`). Before healthy, the UI shows a discreet "trial" note in SYSTEM › UPDATES.

Trade-offs: three quick power cycles during the first minute of a trial roll back a good release (safe direction; the
UI then offers "TRY AGAIN"). Crashes that start only after the healthy point are not auto-rolled back; the user has
ROLL BACK in SYSTEM and `revert.sh` (the UI and Wi-Fi are up by then).

### 5.5 Activation without reboot

- **Exec-reload (preferred):** the UI, when idle and confirmed, stops its own activities, closes its descriptors
  (frame buffer, UART, the input grab is released on close) and calls `execv("/new_customer/demo_v9")`. Same PID → no
  watchdog race, works in both watchdog slots (a slot-A boot where Meraki+ was started by the gesture), and needs no
  `kill()` (Meraki+'s "no kill() calls" invariant holds). The controller sees a 1–3 s UART gap, the same as today's
  installer reloads.
- **At next start:** only `pending` is written; the launcher picks it up at the next power-on. Zero disruption and the
  natural window for automatic installs (§8).
- Fallback: exit and let the vendor watchdog restart `/new_customer/demo_v9` (only valid when the watchdog slot is B).

### 5.6 Scope of an update and version compatibility (task B5)

| Group | Members | Updated how | Compatibility rule |
|---|---|---|---|
| Release set | UI, sound helper, WAVs, updater, manifest | Always together, one atomic switch (5.3). Partial updates of single files are not offered. | Inside one release everything matches by construction. |
| Platform: launcher | `/new_customer/demo_v9` | Companion only (phases 1–3); atomic rename after the new launcher passes `--selftest` **on the device** against a scratch state directory. | `requires.launcher` in the manifest; the updater refuses a release that needs a newer launcher and tells the user to run `install.sh`. |
| Platform: switcher + shim | `merakiplus/boot/` (fixed paths, referenced by the `demo.sh` guard line) | Companion, only when `--gesture` is installed; atomic rename; the running switcher is restarted after the swap. | The switcher must classify "any exe under `/new_customer/`" as Meraki+ (today it compares with exactly `/new_customer/demo_v9`, which breaks once the UI runs from `rel/`). → `requires.switcher`. |
| Shared data | `config.json` (stock format), `lang`, `schedule`, `cfgbak/`, presets later | Never versioned; every release must read older **and newer** formats (ignore unknown keys) so a rollback is safe. `requires.data_schema` names the newest format a release writes. | Rollback to a release with a lower `data_schema` is allowed only if the files on disk are within its range; otherwise the UI warns before rolling back. |
| Controller firmware | powerMcu (vendor) | Never by Meraki+ | `mcu_fw_tested`; the UI warns once if the controller reports an untested version (probe P9: confirm the UI can read it). |

Required code changes for the launcher layout (all phase 1b): the UI reads assets from `MERAKIPLUS_REL` (fallback: its
own exe directory, then the legacy fixed paths); the installer's `verify_running`, `stop_first_switch` and the
switcher's mode check accept `/new_customer/…/demo_v9`; `revert.sh` restores `/new_customer/demo_v9` from the vendor
backup exactly as today and removes `rel/` + `ota/` (backups stay).

### 5.7 Power loss at every step

| Phase | What is on flash after a cut | Next start |
|---|---|---|
| Download / upload into `stage/*.part` | partial files, unreferenced | current release runs; stage is cleaned on the next updater run |
| Hash check, fsync | same | same |
| Rename `stage/<x>` → `rel/<x>` | either the stage or the complete release directory (UBIFS rename is atomic) | current runs; an unreferenced `rel/<x>` is resumed (re-verified) or collected |
| State rewrite `pending=<x>` | old or new state, never a mix (tmp + fsync + rename) | old: current runs. new: trial starts |
| Trial start | `tries` was persisted before exec | trial continues; counts toward the rollback limit |
| Healthy commit | old or new state | old: the trial continues and commits again after 60 s |
| Garbage collection | a half-deleted unreferenced directory | collected again |
| Launcher swap (companion) | old or new launcher (rename after fsync and on-device selftest) | whichever is there runs |

The only single point of failure left is a **broken launcher** — the same exposure as today's UI binary, but the
launcher is ~1/10 of the code, has no UI/network/UART, changes rarely, is tested by fault injection (§9) and is
selftested on the device before every swap.

---

## 6. Integrity, authenticity, transport (tasks B2–B3)

### 6.1 Signatures

- **Algorithm:** Ed25519 over the exact `manifest.json` bytes, stored in **signify format** (pure Ed25519, key ID in the
  header). Tooling: `signify` on Linux/macOS, or a small `tools/sign_manifest.py`. Verification: Monocypher in
  `merakiplus_upd` (C, compiled with `zig cc` like everything else), and a vendored pure-Python RFC 8032 verifier in
  `tools/merakiplus.py` (the Python standard library has no Ed25519).
- **Keys:** generated offline. The primary key lives on the maintainer's machine (passphrase-protected) and never in
  CI or GitHub secrets; a **cold backup key** is stored offline. Both public keys are embedded in the updater and the
  installer. Rotation: a release signed by the old key ships binaries that trust the new key.
- **Signing flow:** CI builds and publishes the release as today (unsigned). The maintainer runs
  `tools/sign_release.py v6.21`, which downloads the release assets, **rebuilds `bin/` locally with the official
  toolchain and compares byte for byte** (the builds are reproducible), writes the manifest with `seq = previous + 1`,
  signs it and uploads `manifest.json` + `manifest.sig`. Until that upload, devices see "no update".
- **Hashes:** SHA-256 for every file in the manifest. MD5 is kept only as a familiar display value and is never trusted.

### 6.2 Transport options compared

| | A. LAN push from a companion (hardened `install.sh`) | B. On-device HTTPS fetch |
|---|---|---|
| Needs on the device | nothing new (busybox `nc`), plus the verifier | a TLS client + trust anchors (≈ 200 KB), correct redirects |
| Works for | anyone with a computer on the same network | anyone, from the machine's own screen |
| New exposure | none (outbound from the computer; telnet already exists) | outbound HTTPS to GitHub from the display (privacy: GitHub sees the public IP; no identifiers sent, User-Agent `merakiplus/<version>`) |
| Failure modes | computer disconnects mid-way (handled by staging) | TLS failure, clock, GitHub down, captive networks |
| Trust | signature verified on the computer **and** on the device | signature verified on the device |

**Recommendation:** ship A first (phases 1–2), then B as an opt-in feature (phase 3). Both feed the same
`merakiplus_upd stage <dir>` → `verify` → `commit-pending` code on the device, so there is exactly one verifier.

On-device TLS details (phase 3):

- **Static BearSSL** inside `merakiplus_upd`; no dependency on the vendor's libcurl/OpenSSL (which a vendor OTA can
  replace and which are end-of-life).
- **Pinned trust anchors** for the hosts involved (`github.com` and the release-asset CDN host it redirects to),
  limited to a small set of public roots; refreshed with each release. Hostname verification on.
- **Clock independence:** certificate validity is checked against `max(system clock, the helper's build date)`, so a
  device whose RTC reset to 1970 still validates; a far-future clock is treated as "unknown" → use the build date.
- Redirects: follow at most 5, HTTPS only, only to the pinned host list.
- Limits: manifest ≤ 64 KB, each asset ≤ the size in the manifest (streamed to flash while hashing; nothing in RAM or
  `/tmp`), total timeouts.
- TLS gives confidentiality and an early failure; **authenticity still comes only from the signature**, so a
  TLS-interception middlebox can at worst block updates, never install one.

### 6.3 Anti-rollback

- A network install (on-device fetch or companion default) requires `seq > max_seq`.
- `max_seq` counts only releases that became **healthy**: the on-device updater records `trial_seq=<name> <seq>` when it
  stages, and that seq raises `max_seq` only once the launcher has committed `<name>` as `current` (the updater and the
  companion both apply the rule; the next on-device install writes it into `max_seq`). A trial that was rolled back is
  therefore offered again and can be retried from SYSTEM › UPDATES; a genuinely older signed release is still refused.
  (Implemented this way in phase 3, 2026-11-27, after review: raising `max_seq` at staging showed a rolled-back release
  as UP TO DATE and locked out a retry.)
- **Rolling back to `previous`** (already installed, verified when it was installed) is always allowed — it is a local
  choice, not a downgrade attack.
- An explicit downgrade to an older release is possible only from the companion with `--allow-downgrade` (LAN presence
  is required anyway); it resets `max_seq` and is logged in the state file.
- `min_from_seq` lets a release refuse to be installed over very old layouts (forces `install.sh` for big migrations).

---

## 7. Vendor OTA defense (task B7)

| Layer | What | Covers | Cost / risk | Recommendation |
|---|---|---|---|---|
| 0. Structural | While Meraki+ runs, stock code (and its OTA check) does not run. Meraki+ never contacts vendor servers. | all slot-B time | none | keep, document |
| 1. Network | Block `oss.sanbontft.com` (DNS/firewall) in the router, e.g. a UniFi DNS block / traffic rule. | stock sessions | user effort; also blocks vendor fixes incl. controller firmware | **recommended for `--persist` users** (README already says so) |
| 2. On-device pin | At runtime, point the vendor OTA host to `0.0.0.0` in `/etc/hosts` — only if probe P4 shows `/etc` is volatile (tmpfs) **and** the stock UI resolves through `/etc/hosts`. Applied by the launcher (slot-B boots) or the guard line (when `--gesture` is installed). Never written into the rootfs. | stock sessions started from a slot-B boot | small; resets at power-off, so no lasting change to the vendor system | **optional, opt-in, after P4** |
| 3. Detect + repair | Meraki+ (at start) and `install.sh status` look for vendor OTA traces: `/customer/temp.tar.gz` or `demo_temp`, slot A changed, guard line missing, `/new_customer/demo_v9` not ours, flag flipped. The UI shows a one-time notice; `install.sh` repairs (re-installs launcher/guard line, keeps backups, takes the new vendor `demo.sh` as the new baseline). | everything | small | **always** |
| Accept + re-apply | Let the vendor update, then run `install.sh` again. | — | the window between vendor update and re-install runs stock | documented path for users who want vendor/controller fixes |

**Recommended stance:** layers 0 + 1 + 3, layer 2 after the probe. Users who want a vendor update: `revert.sh` → update
in the stock UI → `install.sh` (Meraki+ then checks the controller firmware version against `mcu_fw_tested` and warns
if it is new).

The no-flag row in [boot.md](boot.md) §7 changes slightly with the launcher: a vendor tar extracted into slot B most
likely replaces `/new_customer/demo_v9` (the launcher) — the `rel/` directories survive, so a repair is a re-install of
the launcher only.

---

## 8. Consent, scheduling and UX (tasks B6, B8)

### 8.1 Rules

- **Default: off.** Without opt-in, Meraki+ makes no network request beyond what it does today (Wi-Fi + DHCP).
- **Never during an activity:** grind, brew, steam, hot water, flush/cleaning, a confirmation dialog, an error state, or
  a pending controller frame. INSTALL NOW additionally requires that the machine is idle and confirmed by the user.
- **Never while asleep:** the controller's sleep removes the display's power. Automatic installs therefore use "at next
  start" (the launcher switches at power-on, before the UI starts heating-related work).
- Downloads may run while idle; an activity started during a download pauses the download (it continues later or is
  discarded — staging makes both safe).
- Settings (Meraki+'s own settings file, not `config.json`): `UPDATES` = OFF / CHECK (notify only) / AUTO (download and
  install at next start). `AUTO` is introduced only in phase 4.

### 8.2 SYSTEM › UPDATES (new section)

| Row | Content |
|---|---|
| VERSION | `V6.21` (+ `TRIAL` until healthy) |
| UPDATES | OFF / CHECK / AUTO |
| CHECK NOW | runs the check; result toast |
| LAST CHECK | relative time or `NEVER`; error code on failure |
| INSTALL V6.22 | visible when an update is staged or available: opens notes (first lines) → INSTALL NOW / AT NEXT START |
| ROLL BACK TO V6.20 | visible when `previous` exists; confirmation |

Progress: a thin bar on the row (`DOWNLOADING 42 %`, `VERIFYING`, `READY`). Failures are toasts with a short reason;
details go to `ota/status` (small, overwritten, not a growing log).

Draft strings (EN / DA), to be fitted into the 264 px row budget by the string pipeline:

| Key | EN | DA |
|---|---|---|
| TX_PG_UPDATES | UPDATES | OPDATERINGER |
| TX_SL_UPD_MODE | UPDATES | OPDATERINGER |
| OPT OFF / CHECK / AUTO | OFF · CHECK · AUTO | FRA · TJEK · AUTO |
| TX_UPD_CHECK | CHECK NOW | TJEK NU |
| TX_UPD_LAST | LAST CHECK | SENESTE TJEK |
| TX_UPD_NEVER | NEVER | ALDRIG |
| TX_UPD_INSTALL | INSTALL %s | INSTALLÉR %s |
| TX_UPD_NOW | INSTALL NOW | INSTALLÉR NU |
| TX_UPD_NEXT | AT NEXT START | VED NÆSTE START |
| TX_UPD_ROLLBACK | ROLL BACK TO %s | RUL TILBAGE TIL %s |
| TX_UPD_TRIAL | TRIAL | PRØVE |
| TX_T_UPD_NONE | UP TO DATE | OPDATERET |
| TX_T_UPD_AVAIL | %s AVAILABLE | %s KLAR |
| TX_T_UPD_BUSY | NOT WHILE THE MACHINE IS BUSY | IKKE MENS MASKINEN ARBEJDER |
| TX_T_UPD_NET | NO CONNECTION TO GITHUB | INGEN FORBINDELSE TIL GITHUB |
| TX_T_UPD_SIG | UPDATE REJECTED: SIGNATURE | OPDATERING AFVIST: SIGNATUR |
| TX_T_UPD_HASH | DOWNLOAD DAMAGED · TRY AGAIN | DOWNLOAD BESKADIGET · PRØV IGEN |
| TX_T_UPD_SPACE | NOT ENOUGH SPACE | IKKE NOK PLADS |
| TX_T_UPD_OLDER | OLDER VERSION REFUSED | ÆLDRE VERSION AFVIST |
| TX_T_UPD_LAUNCHER | NEEDS INSTALL FROM A COMPUTER | KRÆVER INSTALLATION FRA COMPUTER |
| TX_T_UPD_DONE | UPDATED TO %s | OPDATERET TIL %s |
| TX_T_UPD_ROLLED | %s FAILED · BACK ON %s | %s FEJLEDE · TILBAGE PÅ %s |
| TX_T_UPD_VENDOR | VENDOR UPDATE DETECTED · RUN INSTALL | PRODUCENT-OPDATERING FUNDET · KØR INSTALL |

---

## 9. Failure modes and handling (task B9)

| Failure | Detection | Result | User sees |
|---|---|---|---|
| Corrupt / truncated download | size + SHA-256 per file before the rename into `rel/` | stage discarded; current unchanged | DOWNLOAD DAMAGED |
| Tampered asset or manifest | signature, then per-file SHA-256 | rejected before anything is staged | UPDATE REJECTED: SIGNATURE |
| Flash full | `statfs` before staging (need 2 × set + 1 MB) and write errors | abort, stage cleaned | NOT ENOUGH SPACE |
| Flash write error / bit rot | re-hash from flash after fsync (drop caches first); launcher hash check at start | stage discarded / launcher falls back to previous | toast after rollback |
| Power loss in any phase | §5.7 | always a complete, verified release or stock | nothing, or a rollback toast |
| New release crash-loops | launcher `tries` / crash storm | rollback to previous within seconds, no network needed | %s FAILED · BACK ON %s |
| Both releases unusable | launcher | stock UI from slot A, Wi-Fi up, `fallback=stock` recorded | stock UI; `install.sh status` explains |
| New release runs but misbehaves | user | ROLL BACK in SYSTEM, or `revert.sh` | — |
| TLS failure / wrong clock | BearSSL error; clock floor = build date | no update | NO CONNECTION TO GITHUB (+ code) |
| GitHub unreachable / rate limited / captive portal | HTTP status, timeouts, non-JSON body | no update; next check later | NO CONNECTION TO GITHUB |
| Downgrade attempt (older signed release) | `seq ≤ max_seq` | refused | OLDER VERSION REFUSED |
| Mixed-version assets | impossible by construction (release directory + one state switch); platform components gated by `requires` | — | NEEDS INSTALL FROM A COMPUTER when a platform part is too old |
| Launcher too old for a release | `requires.launcher` | refused | NEEDS INSTALL FROM A COMPUTER |
| Vendor OTA ran | §7 layer 3 | repair via `install.sh` | VENDOR UPDATE DETECTED |
| Two writers at once (UI commit vs. updater) | `ota/lock` (flock) | serialised | — |
| Update requested during an activity | idle gate | deferred | NOT WHILE THE MACHINE IS BUSY |

---

## 10. Phasing, effort, tests (task C)

Effort is in focused agent-days and excludes waiting for hardware sessions.

### Phase 0 — read-only probes (0.5 d, needs the machine on and the user's go-ahead)

All read-only; no writes, no reboots. Stream long output off the device, never into `/tmp`.

| # | Probe | Answers |
|---|---|---|
| P1 | `cat /proc/mtd /proc/mounts; df -k; ls /sys/class/ubi/; cat /sys/class/ubi/ubi0/{bad_peb_count,max_ec,reserved_for_bad,total_eraseblocks}; cat /sys/class/ubi/ubi0_*/name /sys/class/ubi/ubi0_*/data_bytes` | volume sizes, wear and spare blocks |
| P2 | `busybox` (applet list); `ls -l /bin /sbin /usr/bin /usr/sbin`; `which sha256sum sha1sum xz flock`; `cat /proc/sys/kernel/random/boot_id` | tooling, boot ID |
| P3 | `ls -l /customer/libs/ | grep -i -E 'ssl|crypto|curl'`; `ls -la /etc/ssl /etc/ssl/certs /usr/share/ca-certificates 2>&1`; `strings /customer/libs/libcurl.so* | grep -i -E 'ca-bundle|cacert|/etc/ssl'` | whether the vendor TLS stack verifies, CA location (for the record; the plan does not depend on it) |
| P4 | `ls -l /etc/hosts /etc/resolv.conf /etc/nsswitch.conf; grep -E ' / | /etc ' /proc/mounts`; `ls /proc/net/ip_tables_names 2>&1; ls /config/modules/4.9.84/ | grep -i -E 'netfilter|ip_tables|xt_'` | hosts pin feasibility, firewall feasibility |
| P5 | `free; cat /proc/meminfo | head -5; cat /proc/loadavg` (idle and during a brew if the user is brewing anyway) | RAM headroom for TLS |
| P6 | `date -u; hwclock -r` right after a natural power-on (user powers on; no tool reboot) | whether the RTC survives power-off |
| P7 | `cat /proc/<ui pid>/status | grep -i vm` and the start-up timeline from `/tmp/merakiplus_net.log` | UI memory, when Wi-Fi is up after start (defines "crash before Wi-Fi") |
| P8 | Only if the user happens to run the stock UI: `ls -l /customer/demo_temp /customer/temp.tar.gz /tmp/getlatestversion 2>&1; cat /tmp/getlatestversion` | confirms "check automatic, apply manual" |
| P9 | DIAGNOSTICS screen / UI log: does Meraki+ see the controller firmware version? | basis for `mcu_fw_tested` |
| P10 | `stat -c %X /dev/ttyS1; date +%s` twice, a few seconds apart, while Meraki+ runs; `ls -lue /dev/ttyS1` | confirms the 1a health check's controller-link signal (tty atime) and which applet measures it |

### Phase 1a — hardened companion install (1–1.5 d)

- `push()`: `sync` before the rename; free-space check for updates too; remove stale `.part` files.
- Releases gain `SHA256SUMS` and the WAVs, switcher and shim as assets (CI); the installer pins SHA-256 alongside MD5.
- Post-install health check extended from 5 s to 60 s with a clear "run `revert.sh` now" path.
- `install.sh status`: vendor OTA trace detection (§7 layer 3); offer to remove stray old binaries.
- Tests: `tests/test_installer.py` (mock device) for sync ordering, space errors and OTA-trace detection.
- Hardware: one ordinary update on the user's machine, observed, idle.
- Risk: low.

### Phase 1a — implemented (2026-11-22)

Installer, CI and docs only — **no shipped binary changed** (no version bump; `bin/` and the device UI are
the v6.20 builds). What `tools/merakiplus.py` does now:

| Item | Implementation |
|---|---|
| Sync before rename | `push()`: upload to `<dest>.part` → md5 (+ SHA-256) → `chmod` + `sync` → `mv` + `sync` → re-verify. `atomic_copy()` already did cp + `sync` → md5 → `mv` + `sync`; the state file is now written tmp → `sync` → `mv` → `sync` as well. Power cut before the rename: destination untouched, a stale temp file; after it: the complete new file. |
| Stale temp files | `status` counts `*.part` / `.*.tmp` left by interrupted runs (only our own temp names); `install` removes them. |
| Stray old builds | `status` lists files in `/new_customer/merakiplus/` that carry the Meraki+ marker and are neither the staged copy nor running. `install` offers to remove them interactively; with `--yes` they are kept (never deleted unasked). |
| Free space | checked for updates too: all uploads + the slot-B copy + 512 KB. |
| SHA-256 | `BIN_SHA256` / `AUDIO_SHA256` pinned next to `BIN_MD5` / `AUDIO_MD5`; every file is checked against both on the computer before upload. On the display SHA-256 is checked in addition to md5 **only when its busybox has `sha256sum`** (detected once per run; not yet proven on this firmware, probe P2), otherwise md5 stays the gate. `tests/hygiene.py` keeps both tables in sync with `bin/` and `audio/`. |
| Release assets | CI publishes `SHA256SUMS` next to `MD5SUMS` (kept for compatibility) and adds `switcher`, `grab_shim.so` and the three WAVs as assets. |
| 60 s health check | after activation: the same PID must stay alive for 60 s (no crash, no watchdog restart), must hold the controller link `/dev/ttyS1` open, and the controller must be talking — measured read-only through the tty layer, which updates the device node's access time on every successful read (8 s granularity): last data ≤ 20 s old. Failure → `HEALTH CHECK FAILED: …` + `./revert.sh --ip …`, exit 1, no automatic rollback (1b). If neither `stat -c %X` nor `ls -e` is available, the link activity is reported as not measurable (a warning, not a failure). |
| Vendor OTA detection (§7 layer 3) | `status` and `install` report: `/customer/temp.tar.gz` or `/customer/demo_temp` (an update waiting for the next boot), slot B no longer Meraki+, gesture installed but the guard line missing, `demo.sh` (without our line) or slot A changed since install (baselines `sh_md5` / `a_md5` in `merakiplus.state`, refreshed by every install), boot flag cleared together with a changed slot A. The advice is to re-run `install.sh` with the previous options; a re-install repairs everything and keeps a newly found vendor slot-B program as an extra backup (`demo_v9.vendor.<md5>`; the first backup is never overwritten). The vendor tarball itself is never touched. No router or hosts blocking (§13 decision 6). |
| Tests | `tests/test_installer.py` against the mock display: sync-before-rename for every staged rename, SHA-256 rejection of a tampered binary, display without `stat`/`sha256sum`, health check success and its three failure paths (crash, silent link, link not open) followed by a working revert, free space on update, temp-file and stray-build handling, every vendor trace and the repair. |

Deviations from the plan text above, all deliberate:

- **No UI-side indicator yet.** §7 layer 3 also mentions a one-time notice in Meraki+; that needs a UI change
  and lands with phase 1b (together with the UI's own *healthy* marker). The installer is the detector in 1a.
- **"Controller talking" is measured from outside** (tty access time) instead of a UI-written marker, so no
  binary had to change. Phase 1b replaces it with the UI's own healthy commit (frames ≥ 30 s, run ≥ 60 s).
- **Probe P10 (new, read-only)** for the next hardware session: `stat -c %X /dev/ttyS1; date +%s` twice a few
  seconds apart while Meraki+ runs (confirms the atime signal and the `stat` applet), and `printf abc | sha256sum`
  (P2). Until then the installer degrades to warnings, never to a false success.
- Hardware: the "one ordinary update on the user's machine" — **done 2026-11-23** (v6.22, first `rel/`-layout install;
  see the phase 1b "Hardware results" table).

### Phase 1b — implemented (2026-11-22)

Shipped as **v6.21** (the first release with the phase 1a installer too). **Fully hardware-verified on the
reference machine**: ordinary update + trial rollback 2026-11-23 (v6.22), and signed v6.25 install + pre-Wi-Fi
crash fallback + user power-cut replays 2026-11-26 (see "Hardware results" below).

| Item | Implementation |
|---|---|
| Layout | `/new_customer/demo_v9` = the launcher; `/new_customer/merakiplus/rel/<version>-<sha8>/` = `demo_v9` (UI), `merakiplus_snd`, `audio/*.wav`, `MANIFEST` (`file <path> <size> <sha256>` per file); `ota/state`, `ota/healthy`, `ota/launch.log`, `ota/lock`. Settings, backups and the gesture parts stay where they were. |
| Launcher | `src/merakiplus_boot.c`, static musl ARMv7, ~60 KB (stdio; the plan's 40 KB target was not pursued), no UI/network/UART, no signals. Algorithm as §5.4 with these concrete rules: a trial (`pending`) gets `tries+1` written (tmp → fsync → rename → fsync dir) **before** the exec; at the 4th start without a healthy marker (3 failed starts) or when its files do not match the `MANIFEST` it is rolled back (`last=rolled_back:<name>:crashloop|damaged`). A trial that wrote `ota/healthy` is committed at the next launcher start (or by the installer right away). Steady state writes **nothing** to flash: per-boot counters live in `/tmp/merakiplus_launch` (boot id, release, PID of the last start, starts in a row without a healthy marker, start times). A level (current → previous → stock) is left for the rest of the boot after 3 starts in a row without healthy, a 7th start within 10 min, or a `MANIFEST` mismatch. An explicit start (`MERAKIPLUS_LAUNCH=gesture|reload|install`) resets the level. Stock = `chdir /customer`, slot A's `LD_LIBRARY_PATH`, `execv /customer/demo_v9`, argv0 `./demo_v9`, Meraki+ variables removed. The UI gets `MERAKIPLUS_REL`, `MERAKIPLUS_RELNAME`, `MERAKIPLUS_TRIAL`, `MERAKIPLUS_FALLBACK`, `MERAKIPLUS_NOTE`. `--dry`, `--selftest <dir>`, `--version`. |
| Healthy | The UI writes `/tmp/merakiplus_healthy` (`boot=<boot_id> pid=<pid> rel=<name> state=healthy`) once it has run ≥ 60 s **and** the controller has answered without a gap (link up = a frame within 1.5 s) for ≥ 30 s; on a trial also `ota/healthy` on flash. A deliberate exit (SWITCH TO ORIGINAL, exec-reload, SIGTERM) writes `state=exit`, so it does not count as a failed start. boot_id + PID make a marker from an earlier boot or process worthless. |
| Activation (§13 decision 3) | The installer writes `pending=<new>` and, when the running UI is v6.21+, `/tmp/merakiplus_reload`. The UI checks it every 2 s and, only when idle (HOME or the OFF screen, no activity, nothing in the write queue, no save, no dialog, no touch, no sound playing), marks every descriptor close-on-exec and `execv`s the launcher — same PID, no signal. A busy machine defers it (the installer says so; the trial starts when idle or at the next power-on). Older UIs: the 1a paths (watchdog exec-reload / stop-first switch). `--no-activate`: next power-on. |
| Installer | Stages `rel/.stage-<name>` (every file uploaded or copied on the display, md5 + SHA-256 when available, synced), writes the `MANIFEST` last, `sync`, one rename. First install with this layout: the running v6.17–v6.20 UI is copied into its own release directory (rollback target, `current`), the new one becomes `pending`. Then the state file, then the launcher: uploaded next to slot B, **selftested on the display**, synced, renamed over `/new_customer/demo_v9`. After healthy: commit (`current`/`previous`) and removal of release directories nobody references. Health failure: exit 1, the trial stays (the launcher rolls it back after 3 failed starts), `./revert.sh` advice. An installed switcher is refreshed (it must classify `rel/<name>/demo_v9` as Meraki+) and the running one restarted with the guard line's `LD_PRELOAD`. `status`: launcher, releases, trial, last rollback, this boot's level, healthy marker. `revert.sh`: as before, plus `rel/`, `ota/` and the flat sound files are removed; backups stay. |
| UI | v6.21: release-relative sound helper/WAVs (`MERAKIPLUS_REL`, else its own exe directory, else the v6.18–v6.20 paths); a release exe counts as slot B; the SYSTEM line shows `· TRIAL` / `· V6.22 FAILED` / `· FALLBACK` / the vendor notice; one-time toasts for a rollback and a vendor update. The plan's SYSTEM › UPDATES section (CHECK NOW, INSTALL, ROLL BACK) belongs to phase 3. |
| Vendor OTA notice (§7 layer 3, deferred from 1a) | The UI checks at start for `/customer/temp.tar.gz`, `/customer/demo_temp`, and an installed gesture without its `demo.sh` line. |

Power cut at each step (all verified by replay, see Tests):

| Step | On flash after a cut | Next start |
|---|---|---|
| Upload/copy into `rel/.stage-<name>` | partial stage, unreferenced | old program or launcher as before; the next install removes the stage |
| Rename stage → `rel/<name>` | no `rel/<name>` or the complete one | as before |
| State write (installer or launcher) | the old or the new state file (tmp + sync + rename + sync) | the release the old or the new state names |
| Launcher upload + selftest | `.demo_v9.launcher` (removed by the next install), old `/new_customer/demo_v9` | the old program (vendor or the previous Meraki+) |
| Launcher rename | old program or the launcher; releases + state were synced before | old program, or the launcher starts the trial / current |
| Launcher `tries+1` before the exec | old or new `tries` | the trial again (counts towards the limit) |
| Healthy marker / commit | old or new | uncommitted: the next start commits it |
| Revert | slot B is restored before `rel/` is removed | vendor program; leftovers are removed by the next revert |

Tests (all without hardware):

- `tests/launcher_watchdog.sh` — the vendor watchdog (restart after every exit) with fake UIs: crash before Wi-Fi on a
  first install (3 trial starts → stock), crash in every release (new ×3 → current ×3 → previous ×3 → stock; after a
  power cycle again, with no state write), healthy trial → commit, healthy-on-flash survives a power cut, healthy then
  crashing (7th start in 10 min → previous), hang, damaged current / trial, clean exits, no state file, stage names;
  the environment the UI gets. Runs with the host build in CI and with the static ARM build in an arm32v7 container
  (`python3 tests/test_launcher.py --arm`, local).
- `tests/test_launcher.py` — selftest + the model + **power-cut replay**: every launcher file operation is logged
  (`MERAKIPLUS_BOOT_OPLOG`); for every prefix the flash contents are rebuilt keeping only synced data (renames after
  the last directory sync landed or not, unsynced data truncated or junk), and the launcher must parse the old or the
  new state and start the same release as without the cut. A build without the fsync before the rename fails it.
- `tests/test_installer.py` — every 1a scenario adapted, plus: migration of a v6.20 `--persist --gesture` install
  (release copy, trial, watchdog activation, commit, switcher restart, no-op re-install, revert), **installer power-cut
  replay** (the mock snapshots `/new_customer` at every `sync`; each snapshot, with temp data synced or junk, must boot a
  complete release — the launcher's host build decides — or the untouched old program), update by exec-reload (same
  PID), deferral while busy and the reload once idle, collection of old releases, `--no-activate`.
- UI self-test section *v6.21 OTA phase 1b* (release paths, healthy timing incl. a link gap, markers, the SYSTEM line
  and toasts in EN + DA within their pixel budget, vendor traces, the idle gate).

Deviations from the plan text above, all deliberate:

- **No `merakiplus_upd`, no signed manifest yet** (phase 2): release names are `<version>-<sha8>` instead of
  `<seq>-<version>`; the `MANIFEST` is written by the installer from its pinned SHA-256 table. No `max_seq`.
- **Steady-state demotion is per boot**, not persistent: a release that crash-loops is tried again after the next power
  cycle (a few seconds) — self-healing for transient causes, no flash wear. Only a failed trial is rolled back for good.
- **No ROLL BACK button** in the UI yet (phase 3 UPDATES section); `./revert.sh` remains the manual way back.
- **The installer commits** after its health check instead of waiting for the next launcher start; the launcher commits
  a healthy trial itself when no installer is around.
- **`ota/lock`** is taken by the launcher only (non-blocking, ≤ 2 s); the installer writes the state only before it
  activates and after the health check, and uses its own temp name.

Next hardware session (user present; §13 decision 5; together with phase 0 probes P1–P10) — **all done
2026-11-26 with v6.25** (see "Hardware results (2026-11-26)" below; probes P1–P10 recorded in the session report):

1. Ordinary update to v6.21 with `./install.sh` (idle machine): migration, launcher selftest on the display, watchdog
   activation, healthy marker, commit; `./install.sh status`. — **done 2026-11-23 with v6.22**; signed update
   (seq 3 > max_seq 2) **done 2026-11-26 with v6.25**.
2. **Clear the boot flag first** (user-approved write), so every power cycle returns to stock. — **done** (flag cleared
   before the 2026-11-26 tests; restored to JA at session end).
3. Canary releases built for the test (not published): one that exits at once → 3 starts → rollback; one that crashes
   before Wi-Fi with the flag set → stock fallback brings Wi-Fi back (telnet reachable). — **both done** (exit-canary
   2026-11-23 and 2026-11-26; pre-Wi-Fi canary **2026-11-26**, flag JA temporarily, user power cycle).
4. Power cuts **performed by the user** at announced points (during a trial start, right after a commit); any
   injected long power-button press needs explicit approval per session. — **done 2026-11-26** (two user cuts:
   trial/rollback-commit boundary + staging rename point; no long-press injection used).
5. Restore the flag; revisit the vendor OTA block decision (§13 decision 6) before stock runs during these tests.
   — **done** (flag JA restored; decision 6 unchanged — no block, nobody opened the stock Software Update page).

#### Hardware results (2026-11-23, reference machine, v6.22)

Session report: `ONDEVICE-v622-HW-SESSION.md` in the development workspace (evidence `ondevice/v622_hw_session/`).
The machine auto-powered-off (15 min idle) while the owner was away; the destructive power-cut tests were stopped on
the owner's instruction and are pending a user-attended session. End state is safe: boot flag cleared (next boot =
stock A), v6.22 committed and healthy in `rel/`, config byte-identical to baseline, backups intact, `/tmp` wiped by
the power-off. Two unreferenced test release directories remain on flash (harmless; the launcher only starts what the
state names; GC removes them on the next install) — removal is in the report's restore runbook.

| Test | Result |
|---|---|
| Ordinary update (first `rel/` install) | **PASS.** Flat v6.20 migrated to `rel/6.20-42cd7b9d` (rollback target); `rel/6.22-1e586718` staged (md5 + SHA-256, MANIFEST last, sync, one rename); state `pending` written tmp→sync→rename→sync; launcher uploaded, **selftest 8/8 on the display**, synced, renamed over `/new_customer/demo_v9`; watchdog exec-reload (no reboot); same PID healthy after 59 s (controller link live); installer committed `current=6.22`, `previous=6.20`; switcher refreshed (release-path classification) and restarted; slot A / demo.sh / config / backups untouched. |
| Trial rollback (flag cleared) | **PASS.** A deliberately broken canary (`TESTEXIT-<sha8>`, exits at once; built for the test, never published, removed afterwards) staged with the installer's own `install_release` and set `pending`; activated by the running v6.22's exec-reload when idle. The launcher wrote `tries` 1→2→3 to flash before each exec; the vendor watchdog supplied the restarts; the 4th start rolled back: `last=rolled_back:TESTEXIT-<sha8>:crashloop`, `pending` cleared, v6.22 running and healthy again. SYSTEM showed the amber *"V6.22 · VTESTEXIT FAILED"* line (fb). No power cycle was needed. |
| Pre-Wi-Fi crash → stock fallback | **PENDING.** Canary built (crashes after ~4 s, before Wi-Fi); the test needs the flag set and a user power cycle. Design: state `current`/`previous` → two crash-canary dirs, boot, crash-storm demotion current→previous→stock, telnet returns via stock Wi-Fi, then restore. |
| Power-cut replay (staging / trial) | **PENDING.** The staging window (full v6.22 set re-staged under a TEST name) completed without a cut — the owner was not at the machine. The container replay tests (96 installer states, launcher oplog prefixes) remain the exhaustive evidence; hardware confirms the real UBIFS in the next session. |

#### Hardware results (2026-11-26, reference machine, v6.25 — 1b complete)

Session report: `ONDEVICE-OTA-HW-SESSION.md` in the development workspace (evidence `ondevice/ota_hw_session/`).
User present throughout; all physical power cuts / power-ons performed by the user (no agent reboot, no long-press
injection). Boot flag cleared before the tests (§13 decision 5), restored to JA at the end. Probes P1–P10 recorded
in the report; the phase-3 prerequisites are answered: **sha256sum yes** (busybox 1.20.2, correct RFC vector),
**CA bundle no** (ship pinned anchors in the static helper, as §6.2 plans), **RTC survives power-off** (hwclock =
system clock = correct time after every cut; the old ~1 h boot jump is the stock HTTP time sync, not RTC loss),
**RAM ample** (MemAvailable ~66 MB vs the plan's ~22 MB estimate), no on-device firewall (no netfilter), `/etc/hosts`
absent (layer-2 hosts pin stays deferred, decision 6). End state: signed v6.25 current + healthy, flag JA, config
byte-identical, backups intact, all TEST releases removed, `/tmp` clean.

| Test | Result |
|---|---|
| Signed update v6.25 (seq 3 > max_seq 2) | **PASS.** Real `install.sh` from origin/main `ad2ecf6`: manifest Ed25519-valid (key `26f673cde8584ba0`), all 8 installed files match; `rel/6.25-bb620afa` staged (md5 + SHA-256, MANIFEST last, sync, one rename); state `pending` + `max_seq=3`; launcher already current (no swap); **exec-reload same PID, no reboot**; healthy 59 s; committed `current=6.25`, `previous=6.24-f3e30271` (the user-approved ruler dev build); GC removed the unreferenced signed v6.24 dir. Live `/proc/<pid>/exe` sha256 `bb620afa…` = release; fb SYSTEM "MERAKI+ V6.25"; config unchanged. |
| Trial rollback (flag cleared) | **PASS.** `TESTEXIT-96703369` (exits at once; built for the test, never published, removed afterwards) staged with the installer's own `install_release`, `pending` set; activated by the running v6.25's exec-reload when idle. Launcher wrote `tries` 1→2→3 to flash before each exec; 4th start rolled back (`last=rolled_back:TESTEXIT-96703369:crashloop`); v6.25 running and healthy again; SYSTEM showed the amber *"V6.25 · VTESTEXIT FEJLET"* line (fb). No power cycle needed. |
| Pre-Wi-Fi crash → stock fallback | **PASS.** Flag JA temporarily; state `current=TESTCRASH-1c3ec085`, `previous=TESTCRASH2-1c3ec085` (same canary: SIGSEGV after ~4 s, before Wi-Fi — P7 shows Wi-Fi UP at ~9 s); user power cycle → boot B → launch log `crash storm on TESTCRASH (3 starts without healthy)` (up=19 s) → `crash storm on TESTCRASH2` (up=34 s) → **`stock UI from slot A`** (up=34 s); `/tmp/merakiplus_launch` level=2 rel=stock; exe `/customer/demo_v9`; **telnet returned via stock's own Wi-Fi** (~60 s). State untouched (steady state writes nothing). The `--persist` pre-Wi-Fi soft brick is closed on real hardware. |
| Power-cut replay (trial + staging) | **PASS (2 user cuts).** Cut 1 landed at the trial's rollback-commit boundary: the fsynced state on flash is the complete post-rollback state, the best-effort launch.log entry was lost (state is the commit point, by design); no temp leftovers; release intact; stock booted clean. Cut 2 landed at the staging rename point: the **complete** `TESTCOPY` release dir on flash (hashes match), no `.stage-` leftovers, no half-written final names, state untouched — UBIFS rename atomicity confirmed on the real device. The container replays (96 installer states, launcher oplog prefixes) remain the exhaustive evidence. |

### Phase 1b — launcher, release directories, auto-rollback (3–4 d) — the original plan

- `src/merakiplus_boot.c` (launcher), state file library shared with the updater, UI changes (asset path,
  healthy commit, exec-reload, SYSTEM shows version/trial/ROLL BACK), switcher and installer compatibility (§5.6),
  migration (current UI → `rel/<seq>`; launcher installed last, by atomic rename) and `revert.sh` support.
- **Container tests (arm32v7):** a model of the vendor watchdog loop + fake UIs (crash at once / crash after 10 s /
  hang / healthy / exits) → assert rollback after 3 tries, crash-storm detection, stock fallback (a stub
  `/customer/demo_v9`), no state writes in steady state.
- **Crash-consistency tests (host):** all file operations go through a small layer (write, fsync, rename, unlink). A
  test build records the operation log; the harness replays every prefix, keeping only data that was synced before the
  cut, then runs the launcher on the result and asserts: it starts a complete, hash-correct release or stock — never a
  partial file. Covers every power-cut point of §5.7 exhaustively.
- **Sim:** SYSTEM › UPDATES previews in EN/DA; selftest checks for the idle gate and trial/rollback toasts.
- **Hardware (user present):** first with the **boot flag cleared** so a power cycle always returns to stock (a write the
  user approves beforehand): install launcher + current release, verify commit after 60 s; install a deliberately
  crashing canary release built with a **test key** → verify automatic rollback; then a canary that crashes before Wi-Fi
  → verify the stock fallback brings Wi-Fi back; then power-cut tests at announced phases, performed **by the user**
  (unplug, or a power-button hold ≥ 0.8 s). Injecting a long power-button press would also cut power, so it counts as
  an agent-triggered reboot and is never done without explicit approval. Finally the user restores the flag.
- Risk: medium (new critical binary); mitigated by size, the exhaustive tests and the on-device selftest before swap.

### Phase 2 — signed manifests (2 d)

- Offline key generation (user decision on custody), `tools/sign_release.py` (download, reproducible rebuild compare,
  manifest, sign, upload), Monocypher in `merakiplus_upd`, pure-Python verifier in the installer, `seq`/`max_seq`.
- Companion installs verify on the computer **and** on the device (`merakiplus_upd stage/verify/commit-pending`).
- Tests: RFC 8032 vectors; tampered manifest/asset/signature; wrong key; older `seq`; `requires` mismatches; manifest
  canonicalisation.
- Hardware: one signed update via the companion.
- Risk: low; key handling is the main human risk.

### Phase 2 — implemented (2026-11-23)

Tooling, installer, CI and docs; **no shipped binary changed** (no version bump). Details, runbook and threat model:
[signing.md](signing.md).

| Item | Implementation |
|---|---|
| Key | Ed25519, generated on the maintainer's Mac with OpenSSL 3 (`tools/sign_release.py keygen`): `~/.merakiplus/signing_ed25519.pem`, PKCS#8 encrypted with scrypt + AES-256-CBC, mode 600; warm backup of the encrypted file in the maintainer's cloud drive, cold USB copy recommended, passphrase kept separately (§13 decision 2). Key id `26f673cde8584ba0`. Public key pinned in `keys/merakiplus-release.pub`, `tools/merakiplus.py` `TRUSTED_KEYS` and `src/merakiplus_upd_keys.h` (`tests/hygiene.py` keeps them equal and rejects private keys in the tree). |
| Manifest | `manifest.json`, format 1, canonical JSON (sorted keys, indent 1, ASCII, no escapes/floats, ≤ 64 KiB): `assets` (every release asset incl. the SIM builds and both sum files: size + SHA-256), `release` (the release-directory set), `platform` (launcher, switcher, shim), `seq`, `version`, `tag`, `commit`, `released`, `base_url` (pinned to the tag). `manifest.sig` in signify format. |
| Signing | `tools/sign_release.py sign <tag>`: download all assets → `seq` = highest re-verified signed seq + 1 → rebuild the tagged source in a temporary worktree with the official zig 0.17.1 + own cache → byte compare (fresh build = committed `bin/` at the tag = asset; the non-reproducible ones = committed; WAVs = `audio/`; sums recomputed) → manifest → sign (passphrase prompt) → verify with the pinned keys and the device verifier → `--upload` → re-download + `verify-release`. |
| Companion | `install.sh` verifies the signed manifest of `v<VERSION>` (from `--bin-dir` or the GitHub release) on the computer before anything changes on the display: signature, format, every installed file listed with the same size + SHA-256, `seq ≥ max_seq` of the display. Records `max_seq` in `ota/state` (the deployed launcher keeps unknown keys). Unsigned or unreachable → a warning and the pinned table as before; `--require-signed` makes it an abort; `--allow-downgrade`. New `merakiplus.py verify-release DIR`. |
| Device verifier | `src/merakiplus_upd.c` (CLI, strict JSON subset parser with canonical re-serialization, file hashing) + `src/merakiplus_crypto.zig` (Ed25519 + SHA-256 from the Zig standard library). Static ARMv7 ~96 KB, reproducible. `verify` / `sha256` / `keys` / `--selftest` (RFC 8032 + SHA-256 vectors). **Built and tested, not shipped.** |
| CI | `release.yml` publishes `manifest.unsigned.json` (no `seq`, never trusted; the signer cross-checks it) and refuses a re-run whose assets no longer match an existing signed manifest. CI never has the key. `ci.yml` runs `tests/test_upd.py`. |
| First signature | **v6.23 signed as seq 1** (all 13 assets matched a local official-zig rebuild byte for byte); `manifest.json` + `manifest.sig` uploaded to the published release (assets, notes and the Latest flag unchanged). The pair is kept as `tests/fixtures/release-v6.23/`. |
| Tests | `tests/test_upd.py` (118 checks incl. 32 cases run by both verifiers, ARM32 container with `--arm`), installer scenario *2: signed release manifest* (12 checks), `build.sh` selftest, hygiene. |
| Hardening (v6.25) | The companion installer is **signed by default** (unsigned / unreachable / mismatching → abort; `--allow-unsigned` for development builds, refused on a display with `max_seq` unless `--allow-downgrade`), downloads only from release tags; `release.yml` builds **drafts** and never changes a release; `sign_release.py` reviews the diff since the last signed tag, checks an out-of-repository key pin, signs and publishes; immutable releases. See [release-process.md](release-process.md). |

Deviations from the plan text above, all deliberate:

- **No on-device verification yet.** The plan has companion installs verify "on the computer **and** on the device"
  in phase 2. The device verifier exists and is tested (host + ARM32), but shipping it is a shipped-binary change
  that needs a release decision and a hardware check, and the machine was off. It ships with phase 3 (or a release
  that stages it into `rel/<x>/` first). Until then the installer verifies on the computer, and the display checks
  md5 (+ SHA-256 where available) after every upload, as since phase 1a.
- **Zig standard library instead of Monocypher** for Ed25519/SHA-256: no third-party crypto source in the repository;
  the toolchain is already the trust base of every binary. The CLI is C like the launcher.
- **`merakiplus_upd` has no `stage` / `commit-pending` yet** — only `verify` and `sha256`. Staging and the state
  commit stay in the installer (phase 1b) until phase 3 moves them on the device.
- **OpenSSL holds the private key** (encrypted PKCS#8) instead of a signify secret-key file; the public key and
  signature files are signify-format. The key number is derived (SHA-256(pk)[:8]), not random.
- **No `requires` / `min_from_seq` in format 1.** Nothing needs them yet. When phase 3 adds them as fields a verifier
  must enforce, they come with `format: 2`, so that format-1 verifiers refuse such a manifest instead of ignoring the
  new field.
- **No separate cold backup key**: the maintainer keeps backup copies of the one encrypted key (signing.md §3 covers
  loss and rotation). The verifiers accept several keys, so one can be added later.
- **Release directory names** stay `<version>-<sha8>`; `seq` lives in the manifest and `max_seq` in `ota/state`.
- Hardware ("one signed update via the companion"): **done** — signed v6.24 (seq 2) installed 2026-11-26
  (`ONDEVICE-v624-UPDATE.md`), signed v6.25 (seq 3) installed 2026-11-26 with probes P1–P10
  (`ONDEVICE-OTA-HW-SESSION.md`).

### Phase 3 — on-device check + fetch with consent (5–7 d)

- BearSSL in `merakiplus_upd`, pinned anchors, redirect handling, clock floor, streaming to `stage/`, status file.
- UI: SYSTEM › UPDATES (OFF/CHECK), CHECK NOW, INSTALL NOW / AT NEXT START, progress, toasts, idle gate.
- **Container tests:** a local HTTPS server with a test CA and the test signing key: 200/302/404/500, truncated body,
  slow body, wrong host in a redirect, expired/not-yet-valid certificate with the clock at 1970, signature/hash/seq
  failures, disk full (small loop-mounted volume).
- **Sim:** UPDATES rows, toasts, idle gate (an update offered during a brew is deferred), EN/DA previews.
- Hardware: CHECK NOW against the real GitHub release; install a real signed release; observe RAM during TLS.
- Risk: medium (TLS code size, anchor maintenance). Effort is dominated by TLS integration and tests.

### Phase 3 — implemented (2026-11-26)

**Released with v6.26** (CHANGELOG [6.26], *Updates on the machine (OTA phase 3)*),
**first real on-device update on a Gen 1 machine 2026-12-03** ("Hardware results" below). `merakiplus_upd` ships from now on (bin/, release asset, installed into every
release directory).

| Item | Implementation |
|---|---|
| TLS | `src/merakiplus_upd_net.c`: BearSSL (`third_party/bearssl/`, MIT, unmodified, commit `7bea48e`), statically linked; **TLS 1.2 only, ECDHE + AEAD** (ChaCha20-Poly1305, AES-GCM), hostname verification. No vendor libcurl/OpenSSL. Static ARMv7 helper ~270 KB (the phase 2 verifier was ~96 KB). |
| Anchors | **9 pinned self-signed roots** in `keys/tls/` → `src/merakiplus_upd_anchors.h` (`tools/gen_anchors.py`, checked by `build.sh` + hygiene): github.com's Sectigo chain (E46 + its USERTrust ECC cross-signer, R46 + USERTrust RSA) and the asset CDN's Let's Encrypt chain (Root YR + its X1 cross-signer, YE, X2), plus DigiCert Global Root G2 (the CDN's previous chain). The live chains were inspected 2026-11-26. Rotation risk and the update procedure: [keys/tls/README.md](../keys/tls/README.md). |
| Hosts + redirects | only `github.com`, `release-assets.githubusercontent.com`, `objects.githubusercontent.com`, port 443; the first URL and every redirect target are checked **before** connecting (HTTPS only, no port, no user info), at most 5 redirects; relative redirects stay on the same host. Discovery: the fixed `…/releases/latest/download/manifest.json` + `.sig` (two redirects today). |
| Clock | certificates are checked at `max(clock, floor)` (floor = 2026-11-26 in the anchors header); a clock > 20 years past the floor also uses the floor. The RTC survives power-off (P6), so the floor is only the fallback. |
| Limits | URLs and redirect targets ≤ 4095 bytes (GitHub's signed asset URLs are ~900 today and vary per download; the first draft's 1 KiB request buffer was too small — review 2026-11-27), manifest ≤ 64 KiB, signature ≤ 4 KiB, notes ≤ 8 KiB, each asset ≤ its signed size (Content-Length checked first), header ≤ 16 KiB, socket timeouts 20 s, deadline 90 s (check) / 15 min (install); bodies are streamed (chunked or length) — nothing large in RAM or `/tmp`. |
| `check` | fetch manifest + signature → **Ed25519 first, then the format** → `seq` vs. `max_seq` (incl. a committed `trial_seq`; older = refused, equal, the installed version or the **running** one = up to date, 404 = no signed release; the UI passes `--running <its release>`, because right after INSTALL NOW the new release runs as a trial that the launcher commits only at its next start — until then `ota/state` still names the old one as current) → the launcher in slot B must be the manifest's `platform` launcher (else *blocked=launcher*: install from a computer, §5.6) → the signed `notes.txt` (hash-checked). **Writes nothing on flash** (only the status file in `/tmp`). |
| `install --version V` | the same verification again (and `V` must still be the latest: *changed* otherwise), never the running release (`--running`: refused as *current* without touching `ota/state` or `ota/healthy`), anti-downgrade `seq > max_seq`, no other trial pending; GC of stages, damaged and unreferenced releases (never current / previous / pending / running); free space ≥ 2 × release + 1 MB; every release file streamed into `rel/.stage-<name>/` with size + SHA-256, fsync, re-read from flash; `MANIFEST` in the installer's format; `sync`, **one rename** into `rel/<version>-<sha8>`; then under `ota/lock` `pending=<name>`, `tries=0`, `trial_seq=<name> <seq>` — **not** `max_seq`, which the seq joins only after the healthy commit (§6.3) — (tmp + fsync + rename + fsync dir; unknown state keys kept; `ota/healthy` removed). GC runs under `ota/lock` and skips directories changed in the last 10 minutes (a computer install in progress). Idempotent: a release staged before is not downloaded again. `SIGPIPE` is ignored (a reset connection is a reported error). |
| IPC | the UI starts the helper as a child (no inherited descriptors, stdio → `/dev/null`) and **only reads** `/tmp/merakiplus_upd.status` (key=value, replaced atomically: op, state, phase, result, error, pct, version, notes1..4); it reaps the child with `waitpid` and never signals it. One helper at a time (`/tmp/merakiplus_upd.lock`). |
| UI | SYSTEM › **UPDATES** (the row below DIAGNOSTICS; the four sections + DIAGNOSTICS stay where they were): the version or what is new (*V6.26 NEW*, *V6.26 READY*, *42 %*). The UPDATES view: installed version + trial/fallback/failed line, last check, the consent note *ONLY WHEN YOU TAP · DOWNLOADS NOTHING*, CHECK NOW. A newer release opens the **install view**: its ultrashort notes, *DOWNLOADS ONLY AFTER YOUR CHOICE*, **AT NEXT START** / **INSTALL NOW**; back = no download. Locks (only BACK + the reason): updater missing, release for another launcher, this version still on trial. EN + DA. |
| Activation | AT NEXT START: `pending` only; the launcher starts the trial at the next power-on (or any launcher start). INSTALL NOW: HOME, then the exec-reload of phase 1b once idle (same PID, no reboot). The trial/rollback machinery is unchanged (3 failed starts → previous → stock). |
| Consent | **off by default**: without a tap nothing is contacted. CHECK NOW downloads only the manifest, signature and notes; release files only after AT NEXT START / INSTALL NOW. Check and install are refused during an activity (and while a write is pending); the reload waits for idle HOME. No automatic check (phase 4). |
| Release notes on the machine | every release carries a CHANGELOG `### On the machine` subsection (1–12 bullets — 1–4 until v6.27 —, ≤ 36 ASCII characters), published as the signed asset `notes.txt` (`release_notes.py --device`, which refuses a section with more than one such subsection instead of taking the first). Enforced: hygiene (every Unreleased block and every release after 6.25), `release.yml` (no draft without it), `sign_release.py` (no signature without it; regenerated from the CHANGELOG at the commit and compared). |
| Licenses | `THIRD-PARTY-NOTICES` (BearSSL, Zig standard library + compiler runtime, musl — all MIT) is a release asset and built into the updater (`merakiplus_upd notices`); `LICENSE` points to it. BearSSL stays unmodified: `tests/hygiene.py` locks the git tree hashes of `third_party/bearssl/src` + `inc` to upstream `7bea48e`; `.gitattributes` marks `third_party/` vendored. |
| Live canary | `.github/workflows/live-canary.yml` (weekly + on demand, separate from the merge gate): `tests/live_canary.py` runs `check` (production build) and a full `install` (temp root) against the real GitHub with only the pinned roots, and measures every signed asset URL — a CA rotation, TLS or URL-format change shows up before machines fail. |
| Release tooling | `merakiplus_upd` + `notes.txt` are release assets; `merakiplus_upd` joined the manifest's `release` set (`sign_release.py RELEASE_FILES`) and the installer's release directory; anchors, BearSSL, the HTTPS client and `gen_anchors.py` are trust anchors (CODEOWNERS, signing review). |

Tests (no hardware): `tests/test_ota_fetch.py` — the helper's TEST build (`-DMERAKIPLUS_UPD_TEST`: also trusts a
test CA / key from the environment and connects every pinned host to a local port; never shipped — the production
binaries are checked for the absence of these hooks) against `tests/ota_fixture.py` (Python TLS server with GitHub's
redirect chain, a throwaway test CA, ECDSA + RSA server certificates, test-key-signed releases): available / up to
date / no release / older / bad, missing and unknown-key signatures / launcher mismatch; untrusted CA, wrong host name,
expired and not-yet-valid certificates, the clock floor at 1970 and in 2255, a plausible late clock not floored;
unpinned-host / http / port / user-info redirects, loops, relative redirects; 404 / 500 / refused connection; install
(files, modes, MANIFEST = installer format, state, GC, temp files, **the launcher starts the staged trial**), tampered /
oversize / truncated / missing assets, a server stalling mid-transfer, a helper killed mid-download and run again,
chunked bodies, changed release, trial pending, no space, no state, idempotent re-install, one run at a time; GitHub-sized
signed URLs by default, requests of 1023 / 1024 / 1025 / 1500 / 2048 bytes, the 4095-byte maximum and a refused 4096;
**rollback then check** (the rolled-back release is offered and installable again, after the healthy commit it is
current and older releases are refused), **the running not yet committed trial** (`check --running` = up to date,
`install --running` refused, `ota/healthy` kept) — on the host and as the static ARMv7 build in the arm32v7 container (`--arm`).
UI self-test section *OTA phase 3* (fake helper: default off, consent, busy gate, AT NEXT START / INSTALL NOW, errors,
locks, progress, no inherited descriptor, EN + DA fit). Simulator scenarios `ota_update_consent`, `_declined`,
`_older`, `_badsig`, `_offline`, `_redirect`: the UI SIM build runs the **real** updater (TEST build) through
`sim/fixtures/ota/upd_sim.py` against the TLS stand-in. Previews 132–140. A live `build/merakiplus_upd_host check`
against the real GitHub (v6.25, two redirects, both pinned chains) passed on 2026-11-26.

Deviations from the plan text above, all deliberate:

- **No OFF / CHECK / AUTO mode row.** Phase 3 is manual only: nothing happens without a tap, which is the plan's
  default OFF. The mode row arrives with phase 4 (automatic check / AUTO).
- **No ROLL BACK button** yet; automatic rollback (1b) and `revert.sh` remain the ways back.
- **The download is not paused by an activity.** It is network-only (the UI keeps full control of the machine);
  starting a check/install and the activation are gated, never the transfer itself.
- **No `requires` / `min_from_seq`** (format 1 stays): the launcher rule is "the manifest's platform launcher equals the
  installed one", else the release is offered only via a computer.
- **The trial is committed by the launcher** at its next start (as since 1b), not by the UI right after healthy.
- **One anchor set for all three hosts** (not per host): a CA move between GitHub's hosts does not break updates.
- **The release notes come from a mandatory CHANGELOG subsection** (`### On the machine`), not from the GitHub
  release body (which would need the API host and is not signed).
- **The UPDATES row sits below DIAGNOSTICS** (one row of scrolling when SYSTEM is closed) instead of being a fifth
  section, so the v6.17 layout of the other five rows is unchanged.

Hardware verification plan (user-attended; what is recorded so far is in "Hardware results (2026-12-03)" below the list):

1. Install this build with `./install.sh --allow-unsigned` (development build) — or, better, after the release PR the
   signed release — so that `rel/<x>/merakiplus_upd` exists. `merakiplus_upd --selftest` and `--version` on the
   display; check `cat /etc/resolv.conf` (the vendor default DNS 1.2.4.8 / 114.114.114.114, probe P4) resolves
   `github.com` (`merakiplus_upd check` reports *dns* otherwise).
2. CHECK NOW on the screen with Wi-Fi up: the pinned anchors validate the **live** github.com (Sectigo) and asset-host
   (Let's Encrypt) chains through the two redirects; *UP TO DATE* (same seq) or the next release + its notes.
   Observe RAM during TLS (`free`, the helper's `VmRSS`) and that the UI stays responsive (helper runs at nice 10).
3. With a newer signed release published: back out of the install view (nothing in `rel/`, state unchanged), then
   AT NEXT START (staged dir, `pending`, `max_seq`), power cycle by the user → trial → healthy → committed.
4. INSTALL NOW on another release: HOME, exec-reload (same PID), trial, healthy, commit at the next launcher start.
5. Anti-downgrade: `max_seq` above the latest seq on the display (state edit with the user's OK, restored after) →
   *OLDER VERSION REFUSED*.
6. Rollback: a deliberately failing **test-signed** canary cannot be fetched from GitHub (production key only) — the
   1b canary procedure via the installer stays the rollback test; confirm the on-device staged trial rolls back the
   same way (3 failed starts).
7. Failure paths: Wi-Fi off / router blocking GitHub → *NO CONNECTION TO GITHUB*, no stage left over; check the clock
   floor only if the RTC is ever found wrong.
8. Record the live chains (`openssl s_client` from a computer) next to the session report; if GitHub changed CA,
   update `keys/tls/` before the release.

#### Hardware results (2026-12-03, Gen 1, development build → v6.26)

Performed and reported by the maintainer; no logs or device state were recorded.

| Item | Result |
|---|---|
| Update from the screen (items 2 + 4) | **PASS.** A development build with the updater fetched the signed **v6.26** (seq 4, commit `38c4fd2`) from the real GitHub through SYSTEM › UPDATES and installed it with **INSTALL NOW** |
| Version after the update | **PASS.** DIAGNOSTICS → VERSION shows `V6.26` |
| CHECK NOW on v6.26 (item 2) | **PASS.** Up to date |
| Power cycle (item 4) | **PASS.** Still v6.26 afterwards, so the trial did not roll back (the commit itself is inferred; `ota/state` was not read) |

Not recorded: the on-device self-test and DNS probe (item 1), RAM and UI responsiveness during TLS (item 2), back out of the
install view + AT NEXT START (item 3), same PID at the reload (item 4), and items 5–8. No Gen 2 result is recorded.

### Phase 4 — opt-in automation (1.5–2 d)

- UPDATES = CHECK: check after Wi-Fi comes up and then at most once a day while on; notify only.
- UPDATES = AUTO: download while idle, install **at next start** only; never INSTALL NOW automatically.
- Stable channel only; pre-releases only by companion.
- Tests: sim time-warp scenarios (check cadence, deferral, no install during activity).
- Risk: low once phases 1–3 are done.

### Vendor OTA layer 2 (0.5–1 d, after P4)

Runtime hosts pin in the launcher/guard line, opt-in, never in the rootfs; tests in the container; one hardware check
that the stock UI's check fails cleanly while pinned.

### What runs where

| Test | Host / container | Sim | Hardware |
|---|---|---|---|
| Launcher state machine, crash loops, stock fallback | ✔ (arm32v7 container, watchdog model) | | confirm once with a canary |
| Power-cut consistency | ✔ (operation-log replay, exhaustive) | | a few user-performed cuts |
| Signatures, hashes, anti-rollback | ✔ | | one real signed update |
| HTTPS fetch | ✔ (local TLS server) | | one real fetch |
| UI rows, strings, idle gate | | ✔ | visual check |
| Vendor OTA detection | ✔ (mock device) | | only if a real vendor OTA happens |
| UBIFS behaviour itself | | | not tested by us (relied upon; P1 records its health) |

---

## 11. Security posture (task B10)

- No new listening sockets, no daemon: the updater runs on demand and exits.
- New outbound traffic only with opt-in: HTTPS to GitHub, no identifiers, no telemetry.
- No secrets on the device beyond what is already there (Wi-Fi credentials in `config.json`). The updater never logs
  `config.json`, never sends it anywhere, and only holds public keys.
- Telnet stays open (vendor; also our recovery path). The plan does not make it worse; it remains the main local risk,
  and the README keeps telling users to isolate the machine.
- Signing keys never in CI; CI can build and publish, but cannot make devices accept anything.
- Supported versions: only the latest release (SECURITY.md); devices on old releases can always update through the
  companion path.

---

## 12. Open questions for the user

1. **On-device network access:** today the README promises that Meraki+ contacts no servers. Is an opt-in, default-off
   HTTPS check to GitHub acceptable? (If not: phases 1–2 only; the companion stays the transport.)
2. **Key custody:** where the primary signing key lives (passphrase-protected file vs. hardware token) and who keeps the
   cold backup key.
3. **AUTO mode:** is "download automatically, install at next power-on" acceptable, or should every install need a tap?
4. **Stock fallback:** when both Meraki+ releases fail, may the launcher start the stock UI automatically (recommended:
   it restores Wi-Fi and thus the recovery path), or should it keep retrying Meraki+?
5. **Hardware sessions:** OK to clear the boot flag for the phase 1b tests (and restore it afterwards), and who performs
   the power cuts?
6. **Vendor OTA:** activate the router block now (recommended before phase 1b), and is the on-device hosts pin wanted?
7. **Pre-releases:** should owners be able to opt into a beta channel, or stable only?
8. **Gen 2:** untested hardware at the time of writing (since confirmed running Meraki+ v6.23, community report,
   issue #1); should the updater refuse to run when the board fingerprint differs (recommended), as
   the installer already does?

---

## 13. Decisions (resolved by the maintainer)

All eight open questions above are answered. This section is the binding record; where a decision differs from the
recommendation in the plan, the decision wins.

1. **On-device network access: YES, opt-in.** The display may contact GitHub over HTTPS to check and fetch updates,
   default-off. The README's "contacts no servers" promise must be updated to describe the opt-in updater (phase 3).
2. **Key custody: passphrase-protected file.** The primary Ed25519 signing key lives as a passphrase-protected file on
   the maintainer's own computer; a cold backup key is kept offline by the maintainer. No hardware token required.
3. **Activation: automatic at next power-on / when idle.** Downloading requires an explicit consent tap; once a version
   is downloaded and verified, activation happens automatically at the next power-on or when the machine is idle and
   confirmed — no extra tap per install. Never during an activity.
4. **Stock fallback: YES.** When both Meraki+ releases fail their health checks, the launcher automatically starts the
   stock UI from slot A (read-only; boot flag untouched). This restores Wi-Fi and the recovery path.
5. **Hardware sessions: YES.** The boot flag may be cleared for phase 1b power-cut/rollback tests and restored
   afterwards, so any power cycle returns to stock. The user performs all physical power cuts; long-press injection
   needs explicit approval per session.
6. **Vendor OTA block: NOT YET.** No router (UniFi) block and no on-device hosts pin for now. Risk accepted: while
   Meraki+ runs, the vendor update code does not run. Revisit before phase 1b hardware tests, since a stock boot during
   testing is exposed to vendor OTA; the detect-and-repair layer still applies.
   **Revisited (maintainer, after phase 1b shipped):** still no block; the risk is accepted for the phase 1b hardware
   tests as well. Mitigation during tests: vendor download/install is user-triggered from the stock Software Update
   page, so nobody navigates there while stock runs; the detect-and-repair layer (installer `status` + on-screen
   notice) remains the safety net.
7. **Channel: stable only.** No beta channel.
8. **Board guard in the updater: NO.** The updater does not refuse non-Gen1 board fingerprints (maintainer's choice,
   deviating from the recommendation). The installer's existing board check is unchanged. Consequence: Gen2 or other
   boards are not blocked by the updater itself. Gen 2 has since been confirmed running Meraki+ v6.23 (community
   report, issue #1); this decision is unchanged, and detailed hardware verification on non-Gen1 remains out of scope
   and at the owner's risk.
