# Changelog

All notable changes to Meraki+. All dates are 2026.

## [Unreleased]
### On the machine
- PRE-INFUSION: AUTO ends by weight
- Fix: a frozen screen restarts
- Fix: a stuck update trial ends
- Hidden Wi-Fi: OTHER NETWORK
- Caps key: 1 tap one, 2 taps stay on
- Internal: update screen text fix
- MQTT / Home Assistant, off by default
- MQTT: set up on the screen
- Milk sensor fault: brewing works
- Fix: right weight after a cup lift
- Updates: fewer computer installs
- Dial-in: taste counts when close

### Added
- **MQTT and Home Assistant** ([ui-guide](docs/ui-guide.md) §35, [data format](docs/integrations.md)): Meraki+ can send the machine's
  state, events, counters and a record of every shot (with its weight curve on a topic of its own) to an MQTT broker on your own
  network. Off by default, and send only: there is no command topic and nothing can control the machine. Set up once on the
  display or with `tools/merakiplus.py mqtt`; *SYSTEM › MQTT* shows the state and switches it on and off. Home Assistant finds the machine by itself.
  A small separate program, `merakiplus_mqtt`, does the network part and refuses a broker outside your network. Tested in the
  simulator with a real Mosquitto broker and Home Assistant 2026.12.3, not yet on a machine.
- **MQTT set-up on the display** ([ui-guide](docs/ui-guide.md) §35): *SYSTEM › MQTT › SET UP* asks the network for an MQTT broker and for
  Home Assistant, or takes a typed address. It then asks for the login, tries it once and saves only if the broker accepts it. The search
  never tries address after address. CHANGE BROKER keeps the old broker in use until the new one works; FORGET removes the address and the login. A
  display set up with the computer command keeps its connection, and the command stays as the alternative. `mqtt --disable` no
  longer cuts a password at a `#`, which the display's keyboard can type. Not yet run on a machine. Scenarios `mqtt_setup_typed`,
  `mqtt_setup_found`, `mqtt_change_fails` and `mqtt_change_broker`.
- **Hidden networks** ([ui-guide](docs/ui-guide.md) §31): **OTHER NETWORK**, the last row of the
  network list, says that the stock UI does not reconnect to such a network, then takes its name and its password.
  For such a network `wpa_supplicant.conf` has `scan_ssid=1`, without which it is not found; the stock UI does not set it.
  A network picked from the list does not get that line, as it makes the machine send the network's name when it scans.
  If Meraki+ takes over a supplicant that has not joined a hidden network 8 s after the start, it gives it its own conf once.
  Tried on a Gen 2 (controller V5.1.4), also after a power cut and after a switch from the stock UI.
- **Automatic pre-infusion** ([ui-guide](docs/ui-guide.md) §33): PRE-INFUSION is now OFF · TIMED · MANUAL · AUTO. In AUTO
  Meraki+ ends pre-infusion by itself once PRE-INF. WEIGHT is in the cup (0.5 to 4 g, default 1 g), with the frame END PRE-INFUSION already sends. The
  button stays, and so does the controller's own 30 s limit, so a shot without a weight reading still goes on. Needs
  controller firmware 5.0 or newer. Dial-in does not judge these shots. Tried on a Gen 2 machine
  (controller V5.1.4) at 1 g; other weights in the simulator only. Simulator: event `pre_weight`, scenarios `auto_preinfusion` and `auto_preinfusion_no_coffee`.

### Changed
- **Dial-in listens to the taste of a shot that is 2.5 to 4 s off** ([#82](https://github.com/thomasgrastein/merakitech-plus/issues/82),
  [dial-in](docs/dial-in.md) §3). It used to show the same dose change for SOUR and for BITTER. Now one rated shot is enough. When
  the taste fits the time (fast and SOUR, slow and BITTER) the dose moves 0.2 g at once. When it does not (fast and BITTER, slow
  and SOUR) the dose stays, the shot's time becomes the target, also in place of an earlier GOOD, and the brew weight moves 2 g.
  Not rated, it still takes a second miss, and HOME now asks *FAST · TASTE?* or *SLOW · TASTE?* on the first (was: *PULL ONE
  MORE*). The first shot after a grinder change still gets one more. Not yet run on a machine.
  Simulator: scenario `dial_in_taste_early`.
- **Caps key on the Wi-Fi keyboard** ([ui-guide](docs/ui-guide.md) §31): one tap on ⇧ makes only the next letter a capital
  (ring around the key), two quick taps keep capitals on (filled key) until ⇧ is tapped again. It used to stay on after one tap.
- **A changed launcher no longer sends every later on-screen update to a computer** ([ota-plan](docs/ota-plan.md) §5.6). The
  updater accepted only the exact launcher a release was built with. The signed manifest now names the lowest launcher
  version the release needs and the checksums of the launchers earlier signed releases shipped; a genuine one that is new
  enough is accepted, an unknown, damaged or too old one still needs a computer. An on-screen update never replaces the
  launcher. The updaters in v6.28 to v6.30 keep the old rule, so this release itself is installed from a computer. The
  launcher is now version 3 (the trial fix below). CI and the signing tool ask what a changed launcher means for updates.
  Not yet run on a machine.

### Fixed
- **The weight no longer stays negative after the cup is lifted** ([ui-guide](docs/ui-guide.md) §27). Since v6.30, HOME kept
  showing a negative weight (*−100.0*) when you lifted the cup after a brew or hot water, or lifted a jar after taring it. It stayed
  until you tapped it. Now HOME shows the clock as soon as you lift the cup after a brew or hot water. After your own tare
  the negative weight stays for 1 minute, so you have time to fill the jar and put it back; then the clock returns. If you scoop beans
  out of a jar that is still on the scale, the negative weight stays. Display only: nothing is sent to the controller. Simulator: scenario
  `scale_cup_lifted`.
- **Taking the cup off the scale no longer adds to the shot's weight** ([ui-guide](docs/ui-guide.md) §24, [data format](docs/integrations.md)
  §5.6). A hand presses on the cup before it lifts it, and the highest reading after the stop was kept: on HOME, in the MQTT shot
  record with its ratio and counter, and for dial-in. A push on a cup that stayed could also end the record early. A jump now has to
  hold before it counts, and a lift is recognised by the empty scale. The dose had the same fault when the portafilter was
  taken off. HOME, dial-in and the record now share one weight per scale; hot water on HOME follows it too. In the recordings
  the scale jumps by up to 14.4 g before a cup is lifted and 20 g before a portafilter is. Not yet run on a machine.
- **A milk sensor fault no longer blocks the whole machine** ([#88](https://github.com/thomasgrastein/merakitech-plus/issues/88),
  [ui-guide](docs/ui-guide.md) §36). Meraki+ refused every start while any error bit was set. The milk sensor's (word 35
  `0x0010`) alone now blocks only steam started from the display, which stops by that sensor; grind, brew, hot water and
  the cleaning cycle start as usual, as on the stock UI, and HOME says MILK SENSOR FAULT. Steaming with the lever shows ERR instead of the
  milk temperature. Any other fault still blocks everything. A start refused by a fault no longer shows a pop-up over
  the ERROR label when the screen already names the fault.
  Simulator: the milk bit alone no longer stops a running activity other than display steam; scenario `fault_milk_sensor`.
  Not yet run on a machine with that fault.
- **Dial-in card: the dose line gives its reason** ([ui-guide](docs/ui-guide.md) §32). When the grinder should move and an earlier
  dose trim ends, the line says *DOSE BACK TO 18.5 G* instead of *DOSE 18.3 > 18.5 G*, and it no longer hides *GET THE TIME
  RIGHT FIRST*.
- **A Meraki+ that freezes no longer stays frozen** ([remote-access](docs/remote-access.md), *What stays open*). The vendor
  watchdog only restarts a UI that is gone, and the launcher only falls back after starts that ended, so a UI that hung
  (alive, main loop stalled) was neither restarted nor replaced; with `--persist` and a build that hung at every boot there
  was no screen, no Wi-Fi and no telnet. The main loop now re-arms a timer on every pass (`alarm()`); after 20 s without
  one, plus 5 s of grace so that a stopped-and-continued process survives, Meraki+ ends itself. The launcher then counts a
  failed start: three in a row bring the previous release, three more the stock UI with telnet. One line goes to
  `/tmp/merakiplus_hang.log`; a cleaning cycle that was armed is disarmed like at an orderly exit (best effort). The timer is
  cancelled before the exec-reload, so it never follows the process into the launcher or a stock UI.
  `MERAKIPLUS_NOHANG=1` switches it off. Tests: `tests/test_hang.py` (new, in CI), simulator ctrl `hang`.
  Not yet run on a machine.
- **A trial whose try cannot be counted is not started** (launcher, [ota-plan](docs/ota-plan.md) §5.4). The launcher writes
  `tries` to flash before it starts a release on trial and rolls back after three. It did not look at the result of that
  write: with the flash full or read-only the counter stayed where it was, and a new build that crashed at every start was
  started for ever, in front of a current release that worked (the crash-storm check leaves a trial alone). The launcher now
  starts the current release instead and tries the pending one again once the state can be written. Test:
  `tests/launcher_watchdog.sh`, a new case. Not rebuilt in `bin/` (release PR).
- **`revert.sh` no longer restores a damaged backup of slot B's program.** The backup was checked only against its own md5,
  so one that had been damaged on the flash went into slot B, and on a display that booted slot B before Meraki+ the boot
  flag was kept on it. The installer now records the backup's md5 when it takes it (`bak_b_md5` in `merakiplus.state`);
  revert restores the backup only if it still has that md5, starts with an ELF header and is not a Meraki+ build (the last
  two as the on-display REMOVE MERAKI+ checks them; they also cover installs made before the record). Otherwise slot B is
  left empty, the flag is removed and the stock UI in slot A boots; the file is kept and the output says why. Tests:
  `tests/test_installer.py`, three new scenarios.
- **`revert.sh` removes the boot flag before it touches slot B.** On an install with `--persist` where slot B had no vendor
  program, the revert deleted Meraki+ from slot B first and the flag second: a power cut or a dropped connection between the
  two left the flag pointing at an empty slot B, which boots to nothing (no stock UI, so no Wi-Fi and no telnet). The order is
  now the one [boot.md](docs/boot.md) §5.1 describes and the on-display REMOVE MERAKI+ already used; the flag is set again only
  after a vendor program is back in slot B. Test: `tests/test_installer.py`, a new scenario in which the mock display checks
  the flag / slot B pair at every `sync`.
- **The update install view no longer keeps a pointer to a local buffer.** The view's version text pointed to a buffer that was
  gone when the function returned (since the on-device updates of 2026-11-26). The display never draws this text, as it shows
  the release notes there, but the simulator writes it to its state log: with garbage bytes in it those lines could not be
  read, and the scenarios `ota_update_consent` and `ota_update_declined` failed or passed depending on the build.

## [6.30] — 2026-12-23
**Dial-in: every shot is judged against a target time and the result says the one thing to change. Wi-Fi can be set up on
the screen, pre-infusion can be ended by hand, a tap on the weight tares, the display speaks German, a screensaver, and
Meraki+ can be removed without a computer. Auto off is more reliable, and EXTRACTION no longer flashes during
pre-infusion.**
**Hardware status:** a development build of this source (version string V6.29) ran healthy on the maintainer's machine on
2026-12-23 (installer health check: no restart in 60 s, controller link live), and auto off switched it off. Checked by an
owner on a Gen 2 (controller V5.1.4): dial-in in ASK FIRST and AUTO, manual pre-infusion, the EXTRACTION fix, REMOVE
MERAKI+ and SYSTEM › WI-FI. Not yet verified on a machine: the tare, JOINED only after the password was accepted, Wi-Fi with
no network saved, dial-in's dose and temperature trims, and a power cut during REMOVE MERAKI+ (simulated only).
### On the machine
- Dial-in: every shot gets advice
- Wi-Fi setup on the screen
- PRE-INFUSION: MANUAL, tap END
- Tap the weight to tare
- German display language
- Screensaver: the machine naps
- Remove Meraki+ from the screen
- Grinder hint: 2 FINER, SET TO 13
- Tell it the taste; GOOD sets target
- Fix: auto off turns off reliably
- Fix: EXTRACTION no longer flashes
- CHECK NOW: backup DNS servers

### Added
- **Manual pre-infusion** ([ui-guide](docs/ui-guide.md) §33): PRE-INFUSION is now OFF · TIMED · MANUAL.
  In MANUAL a brew stays in pre-infusion until you tap **END PRE-INFUSION**, 30 s at most (the controller's own limit, so it
  also holds if the display hangs). Needs controller firmware 5.0 or newer. Dial-in does not judge these shots.
  Verified on a Gen 2 machine (controller V5.1.4): END PRE-INFUSION, the 30 s limit, and a shot with steam running.
- **Tare** ([#65](https://github.com/thomasgrastein/merakitech-plus/issues/65), [ui-guide](docs/ui-guide.md) §27): with something on
  the brew scale at rest, a tap on the weight makes it the zero. A tared jar reads negative when lifted and shows only the beans when it is
  back. Any weight, also a negative one, now stays on screen; only about 0 g for 5 s (was: under 1 g for 1.5 s) brings the clock back. A cup
  lifted after a brew or hot water therefore reads negative until you tare (before, the face re-zeroed itself after 1.5 s). A brew or water
  start drops the tare. Display only: nothing is sent to the controller. Simulator: state `scale`, layout `scale`, scenario `scale_tare`.
- **German** display language (*SYSTEM → DISPLAY · SOUND → UI LANGUAGE*: Deutsch): umlauts, a QWERTZ keyboard with Ä Ö Ü, the simulator
  (`--lang de`). Tag text shows the same in every language.
- **Dial-in** ([docs/dial-in.md](docs/dial-in.md), [ui-guide](docs/ui-guide.md) §32). After a brew by weight the
  result's TIME label becomes the verdict and the one thing to change (*FAST · 2 FINER*, *SLOW · DOSE −0.2 G*,
  *ON TARGET · TASTE?*). A tap opens the dial-in card: the shot on a time ruler around the target with the bean's earlier
  shots, SOUR · GOOD · BITTER, what changes (from > to), APPLY / UNDO, RESET DIAL-IN.
  - **Time:** within 2.5 s is on target; 2.5–4 s off is a 0.2 g dose trim (max ± 0.4 g), but only when the shot
    before missed the same way (the first miss says *PULL ONE MORE*); more than 4 s is a grinder hint at once, 1–4 steps
    (3 s per step to start with, learned per bean). The first shot after a dial change gets 1.5 s slack. A shot under
    10 s or under 85 % of the brew weight is not counted; a brew by time is not judged.
  - **Taste:** GOOD makes that shot's time the bean's target. SOUR / BITTER move one lever per answer, in turn: brew
    weight ± 2 g (max ± 4 g, ratio 1:1.5–1:3), the target time ± 3 s with its grinder hint, brew temperature ± 1 °C
    (max ± 2 °C). A shot that is off its time gets *GET THE TIME RIGHT FIRST* and no taste lever on top of its time
    advice: one change a shot.
  - **The grinder hint** shows on HOME at rest (*SET GRINDER TO 13*), on the GRIND page's ruler (*DIAL-IN 13* in place
    of the tag's range) and on the bean card, until the dial is there.
  - **DIAL-IN MODE** (BREW): OFF · ASK FIRST (default: nothing changes without APPLY) · AUTO (dose, weight and
    temperature are applied by themselves; UNDO on the card). **TARGET TIME** 20–40 s, default 28 s.
  - **Per preset:** the trims, target and last six shots are kept per preset (or for "no preset"), sixteen beans, in
    `/new_customer/merakiplus/dialin`. A trim is a layer on top of the recipe: `config.json` is never written, a tag
    is never written, saving the row yourself drops its trim. **TO PRESET** on a dialled-in bean writes the recipe as
    it stands into the library entry.
  - Frames: only the single-word writes a SAVE of GRIND DOSE, BREW WEIGHT or BREW TEMP sends, through the same frame
    policy. The grinder dial (word 37) is never written.
  - Checked on one Gen 2, in ASK FIRST and AUTO; the docs say what is still open and what AUTO is for ([docs/dial-in.md](docs/dial-in.md) §8–9).
- Simulator: opt-in `grind_model` event (the shot time follows the dial and the dose), ctrl `dial`, state `dial`
  ([sim/CONTRACT.md](sim/CONTRACT.md)).
- **Screensaver (issue #53).** After 10 min without a touch, a button press or any activity, the screen dims (backlight 2,
  or lower if BRIGHTNESS is lower) and shows the splash's machine asleep: its display dark with closed eyes, a few z's
  rising, and — with AUTO OFF on — it dreams of the time left: a thought bubble by its display says *⏻ 18 MIN*. The machine breathes — it slowly grows and shrinks
  (±7 % over 8 s) and bobs a few pixels up and down — so no edge stays lit in one place. The stock UI has the same (~600 s, fixed);
  Meraki+ makes it a row: *SYSTEM › SCHEDULE › SCREENSAVER* = off / 2 / 5 / 10 / 15 min (default 10), saved as `saver=`
  in Meraki+'s own schedule file. A touch wakes it without reaching the page underneath; a short press of the power
  button (as in the stock UI), a brew, steam or grind at the machine, an error or a toast wake it too. Since it shows
  the countdown, auto off's 30 s warning does not wake it: the machine powers off from the saver and the screen stays
  dim through *TURNING OFF…*. It only shows over a page at rest (never over an editor, a sheet or a SAVE), sends
  nothing to the controller and writes no config. SIM: ctrl `idle`, state `saver`, scenario `screensaver`; selftest section *issue #53*.
- **REMOVE MERAKI+ on the display (issue #52).** *SYSTEM › STOCK UI › REMOVE MERAKI+*, asked twice, does what `./revert.sh
  --purge` does, without a computer: `demo.sh` and slot B's program as before the install, the boot flag back, the gesture
  switcher stopped, `/new_customer/merakiplus` deleted, the stock UI started without a restart. Settings saved to the machine
  and Wi-Fi stay. Everything is checked and copied before the first change; when a backup is missing or damaged it refuses
  and says why. Tested on a Gen 2; a power cut during the removal was only simulated ([docs/ui-guide.md](docs/ui-guide.md) §34, [docs/boot.md](docs/boot.md) §5.4).

### Fixed
- **Auto off and the power button.** A failed keep-awake write could discard the power-off command.
  PowerOff now waits for its own turn and can also confirm shutdown from a fresh OFF status if the
  write echo is lost. It retries for up to five seconds unless the machine becomes busy.
  An unconfirmed attempt returns to HOME without playing the start jingle.
- **EXTRACTION flashed during PRE-INFUSION.** V5.1.4 can switch the pump-drive bit (WORK_STA bit 9) on for about 0.2 s in the
  middle of pre-infusion; Meraki+ took that for the end of it. The display flashed, and the chart and the shot result marked the
  end of pre-infusion too early. Before the pre-infusion time is up the bit now has to stay on for 1 s; after it, EXTRACTION
  shows at once as before. Display only: the brew itself, its time and its weight were never affected.
- German UI wording. Clearing the active bean now says **ABWÄHLEN** because the recipe stays on the tag.
  Dial-in labels undo as **RÜCKGÄNGIG** and shows the proposed change once above **ANWENDEN**.
  Shorter NFC prompts and clearer power diagnostics and auto-off warnings fit the round display.
- Simulator state: `shown.x` said `ota` while NFC TAGS · BETA was shown (now `nfc_beta`, as the contract says).
- **CHECK NOW with the display's DNS servers blocked.** The vendor's defaults are two public servers in China; behind a
  router that blocks that region every check ended in *NO CONNECTION TO GITHUB*. When they do not answer, the updater now
  asks the router (the default gateway, any brand), then 1.1.1.1 and 8.8.8.8 if the router has no DNS service. The display's own DNS settings are not changed
  ([docs/ota-plan.md](docs/ota-plan.md)).
- Preserve the newest accepted signed update sequence when installing an unsigned development build.

### Documentation
- [Integration design](docs/integrations.md#510-records-across-files-mqtt-and-https) proposes a shared JSON
  format for shot and recipe records, recording quality, tasting and local history. Includes a
  [shot schema and reference records](docs/schema/README.md).

### Wi-Fi ([#52](https://github.com/thomasgrastein/merakitech-plus/issues/52))
#### Fixed
- A wrong password no longer shows *JOINED · WAITING FOR AN ADDRESS* before *THE NETWORK REFUSED THE PASSWORD* (seen on a
  Gen 2). The link is already up while the password is being checked; the page now says JOINED once `wpa_supplicant`
  reports `COMPLETED`, and never CONNECTED during a handshake. The simulator's `net bad_password` raises the carrier too.
#### Added
- **SYSTEM › WI-FI** shows the saved network, whether the machine is connected (and its address), and why not: the
  password was refused, the network was not found, or there is no Wi-Fi module (`wlan0`). **CHANGE** lists the networks
  in range (signal, padlock, the saved one ticked; WEP / WPA3-only / 802.1X greyed); a tap asks for the password (shown
  as `*`, an eye shows it) on the PRESETS keyboard, now with capitals, digits and every printable sign. With no network saved or Wi-Fi
  off, the list starts Wi-Fi just to scan (no network joined until CONNECT). **CONNECT** saves them to
  `config.json` the way the stock UI does (one write, backups, the log has lengths only) and tells the running
  `wpa_supplicant` to RECONFIGURE over its control socket — no restart, no kill.
- **DIAGNOSTICS:** the NET line says *NO WLAN0* when the interface never appeared.
#### Documentation
- [docs/ui-guide.md](docs/ui-guide.md) §31.

## [6.29] — 2026-12-16
**PRESETS: every CoffeeSense tag you tap is kept in a library of bean recipes; make your own, edit them on the screen
with an on-screen keyboard, apply them without a tag, and write them to a tag in the stock format (BETA) — never over
another recipe by accident. Brewing shows weight, first drops and flow instead of the ≈BAR estimate, grind and brew can
stop by time, V4.0.6 controllers show EXTRACTION again, and Meraki+ and the installer warn before a stock update would
replace Meraki+.**
**Hardware status:** a development build of this source (version string V6.28) ran healthy on a Gen 1 machine on
2026-12-16 (installer health check: no restart in 60 s, controller link live). Writing tags (PRESETS, roast date) is
not yet verified on hardware — hence the one-time BETA note before the first write. The UI's decisions are covered by
the selftest (`st_pe`), the helper's write path by `tests/test_nfc.py` against the fake chip, and both together by the
`presets_write_chain` scenario (the real helper's fake-reader TEST build). Hardware checks HW14–HW20 in
[docs/presets-spec.md](docs/presets-spec.md) §12.
### On the machine
- PRESETS: every tapped tag is kept
- Make, edit and APPLY presets
- WRITE TAG in stock format (BETA)
- Brew: WEIGHT, DROPS, FLOW (#22)
- Grind and brew by time
- V4.0.6: EXTRACTION shown again
- Warning before a stock update
- Roast date: SAVE TO TAG
- Shows where the NFC mark is
- PRESETS one tap from HOME
- Chart: flow + pre-infusion tick
- SWITCH shows the right gesture back
### Added
- **Stop by time** ([ui-guide.md §30](docs/ui-guide.md#30-stop-by-time-grind-mode--brew-mode--time)): GRIND MODE = TIME
  (the stock setting; blocked up to v6.28 with *GRIND = TIME · USE STOCK UI*) with a GRIND TIME, and a new BREW MODE =
  TIME with a BREW TIME (from the start, pre-infusion included; the stock UI has no brew by time). Meraki+ sends the
  STOP at the set time to 0.1 s; the start frame carries the controller's own limit just past it as a backstop
  (word 5 / 13 = ceil + 1; word 23 = 99 g in BREW TIME) and puts stock's values back after the run. The times live in
  Meraki+'s own file `/new_customer/merakiplus/timing`. Requested on Reddit.
- **PRESETS editor** ([presets-spec.md](docs/presets-spec.md) §4.3–§4.4, §7): a preset has its own page — name and
  roaster (keyboard), DETAILS (type, origins, elevation, process, roast, flavours, picture as pick lists with the writer
  application's catalogue and thumbnails), the four recipe tiles (number view), tag space, WRITE TAG | APPLY, MORE
  (UPDATE FROM MACHINE, MAKE A COPY, DELETE). Every change is saved to the library at once and never touches the machine.
- **On-screen keyboard** (`X_KBD`): QWERTY (+ ÆØÅ in Danish), a 123 layer, the key enlarged under the finger, ⌫ repeat, field and
  tag-space limits live.
- **Writing a recipe to a tag** (§6): the UI builds the writer application's JSON byte for byte; the helper gains
  `wscan` / `write` / `undo`, AES-128-CBC encryption, read-back of every block, an undo store and resuming a cut-off
  write. Blank and own tags are written at once; another recipe is saved to PRESETS first and replaced only after a
  1.5 s hold, bound to that tag's UID and payload CRC; data, locked and other tags are refused.
- SIM: pages `pcard` / `pdet` / `pick`, ctrl `lib` ops `write` / `new`, ctrl `kbd`, state `lib.open` and
  `shown.kbd` / `number` / `more` / `write`; scenarios `presets_edit` and `presets_write_chain` (sim/CONTRACT.md v6.29).
- **NFC is BETA:** the first WRITE TAG (a preset or a roast date) opens a one-time note: the stock UI can only read
  tags, writing them is new and in development, every write is checked, problems go to GitHub. GOT IT goes on to the
  write and is kept in `/new_customer/merakiplus/nfc-beta` (SIM: `nfc_beta` in `shown.x`; scenarios start with it seen
  unless `"nfc_beta_unseen": true`).
### Changed
- **No more ≈BAR** ([#22](https://github.com/thomasgrastein/merakitech-plus/issues/22), thanks wilkinsm89): word 51 is
  the controller's metered electrical power in 0.1 W (`power_p1`) for the whole machine, not a pressure, so the ≈BAR
  figure was scaled power and read ~25 % high on 120 V machines. A brew now shows WEIGHT · DROPS (time to the first
  drops) · FLOW g/s; the gauge is weight / target; the chart is the flow area + the weight line with a tick where
  pre-infusion ended; the shot result shows WEIGHT · DROPS · BREW TEMP. DIAGNOSTICS: POWER · WORD 51 in W + the raw
  word (replaces PRESSURE · ESTIMATE). The chart tap toast is gone. SIM state: `power_w`, `w51`, `first_drops_ms`,
  `pre_end_ms` replace `press`; the result's `bar` is now `first_drops_ms` / `pre_end_ms`.
- **PRE-INFUSION → EXTRACTION on V4.0.6 controllers** ([#36](https://github.com/thomasgrastein/merakitech-plus/issues/36),
  thanks defung): V4.0.6 never sets WORK_STA bit 9 (pump at full drive), so a brew showed PRE-INFUSION to the end. On a
  controller that reports a version below 5.0, Meraki+ now switches to EXTRACTION once the pre-infusion time the
  controller runs (word 113 hi; the config before the boot push) has passed since the brew bits came up, and at once
  when pre-infusion is off; bit 9 still wins if it comes. V5.x and an unreadable version are unchanged.
- The library card is a page of its own (`PG_PCARD`); DELETE moved into MORE (tap twice).
- The reader sits under the machine's printed NFC mark, not behind the display (spec Q-P6 answered): the write view and
  the empty library draw that mark (a bean in rings) and every placement text says *ON THE MARK*.
- PRESETS list: `+ NEW` is the first row; a state word only when it says something (*ACTIVE*, *ON TAG*, *EDITED*).
- The rim gauge is drawn on the presets screens only when it shows something (a number in its range, the hold to
  replace, the write); no empty gauge behind the keyboard, MORE or the write view.
- UPDATE FROM MACHINE needs two taps and is grey when nothing would change; DELETE ignores a second tap within 400 ms.
- WRITE TAG with one missing field (*+ FLAVOUR*) opens that field instead of the write view.
- PRESETS is one tap from HOME at rest: the PRESETS pill (also with an empty library), or a round list button beside
  an active bean's pill or the cleaning reminder.
- **Roast date to a tag:** SAVE TO TAG on the roast date wheels opens the same write view as a preset (WRITE ROAST
  DATE, the bean's name): *place the tag on the mark* with the date, then *written and checked* or *not written* with
  the reason and *roast date saved here, not on the tag*. Only the bean's own tag is written. The date used to be sent in
  the background with a toast. SIM: `shown.write.roast`.
- **Where the mark is:** the write view and the empty PRESETS page draw the machine as the manual does (line art,
  front, a little from above): the water tank behind, the hopper and the steam wand fading out at the sides, the brew
  column with the mark in amber on its top behind the display. A bag of coffee with the tag on its label comes down
  onto the mark and the mark answers; when the tag moved, the bag is lifted off to the side and the mark's ring breaks. The
  empty PRESETS page shows the bag above the mark. The write view's text sits lower to make room.
- **One wording for writing a tag:** WRITE TAG / place the tag on the mark everywhere; a library card's last line is the
  preset's origin only (*read from a tag*, *made here*), without the tag's UID.
### Fixed
- SIM state: the page key and the view key tables had fewer entries than pages / views (an out-of-bounds read on the
  newer ones).

### Stock updates
A stock update goes where the boot flag points, not into the running slot. Without the flag it lands in slot B and
replaces Meraki+ ([#43](https://github.com/thomasgrastein/merakitech-plus/issues/43)). Display and installer text only:
no new frame, no new device write.
#### Changed
- **BOOT UI** says where a stock update goes: *STOCK OTA KEEPS MERAKI+* · *OTA UPDATES THE ORIGINAL UI* for MERAKI+, and for ORIGINAL in amber
  *STOCK OTA REPLACES MERAKI+* · *PICK MERAKI+ BEFORE AN OTA* (before: *OTA MAY OVERWRITE THIS*).
- **SWITCH TO ORIGINAL NOW** without the boot flag shows an amber pill, *UPDATING STOCK? TAP HERE FIRST*, instead of
  *FRESH START · READS CURRENT CONFIG*. It opens **UPDATING STOCK?**: set BOOT UI to MERAKI+ before switching, otherwise
  the update replaces Meraki+, and we suggest waiting until the update is confirmed on GitHub. Its SET BOOT UI opens BOOT
  UI with MERAKI+ picked, and SAVE returns to SWITCH, now without the pill.
- **Installer:** `status` has a *stock updates* line (slot A and Meraki+ kept, or WOULD REPLACE Meraki+ and how to avoid
  it). When the stock UI runs from slot B, `status` explains that layout instead of the plain "install again" advice, and
  `install` warns that it replaces that stock UI (backup kept). An install without `--persist` ends with the reminder.
- **The gauge is no longer a backdrop.** System views (BOOT UI, SWITCH, UPDATES, REMOTE ACCESS, the bean card, the exit
  reminder, the cleaning view before it is armed) and choice editors (ON/OFF, a language, a mode) have no ring. It stays where
  it measures: HOME while something runs, the editor of a number (also a preset's), writing a tag, the cleaning timer.
- **Two-value choices are two buttons.** OFF/ON, WEIGHT/TIME, AUTO/MANUAL, °F/°C, 12/24 H, ENGLISH/DANSK and BOOT UI's
  ORIGINAL/MERAKI+ show both values side by side; a tap picks one. No −/+ and no big value text for a choice of two.
#### Fixed
- **SWITCH TO ORIGINAL NOW** named the old gesture back to Meraki+ (*3 LONG PRESSES · TOP LEFT CORNER*). It now
  says *BACK HERE: HOLD THE CENTER* · *ONE FINGER · 5 S*, the switcher's default since v6.12. The BOOT UI footer no
  longer points to *BOOT.md §7*.
#### Documentation
- [docs/compatibility.md](docs/compatibility.md#stock-updates): *Stock updates*, with the way back when an update already
  went into slot B; README *Security and OTA*.
- [docs/boot.md](docs/boot.md) §7 and [docs/ota-plan.md](docs/ota-plan.md) §2.3 corrected from the `-69` → `-70` report:
  slot A keeps the older stock UI, that update shipped no `demo.sh`, and the surviving switcher takes the vendor program in
  slot B for Meraki+.

## [6.28] — 2026-12-13
**The shot time is the big number while you brew and after, the brew temperature reads like the stock UI, telnet is
closed while Meraki+ runs, and a calmer HOME with an illustrated cleaning guide.**
**Hardware status:** the brew temperature is verified on a Gen 1, 230 V machine (stock 1.1.1-69, controller V5.1.4). The
release's development build ran on the same display on 2026-12-13: the installer found telnet closed, SYSTEM › REMOTE
ACCESS opened it, and the shot time stayed the hero after a brew.
### On the machine
- Shot time is the big number
- Brew temp reads 5 higher, as stock
- Same heat in the cup as before
- Telnet closed while Meraki+ runs
- REMOTE ACCESS opens it for 15 min
- Above 96: pick a new brew temp
- Stock 85-89 no longer blocks starts
- Pull down from the top for SYSTEM
- Buttons clear of rings and chart
- Flow in g/s, target ratio shown
- Cleaning steps now illustrated
- Swipes follow; START is one tap

### Shot time while brewing
**While brewing and after it, the big number is the shot time.** Display only: no new frame; one new sub-line string (*DOSE 18.0 G · 1:2.0*). Seen on a machine (development build, 2026-12-13). Details: [docs/ui-guide.md](docs/ui-guide.md) (HOME per phase).
#### Changed
- **Brewing shows the shot time as the hero** ([#37](https://github.com/thomasgrastein/merakitech-plus/issues/37)): during
  pre-infusion and extraction the big number is the time since the brew start (*TIME* / *TID*, in S). The weight stops the
  shot by itself (*STOPS AT 36.0 G* stays as the sub-line), so it moves to the first stat field: WEIGHT · ≈BAR · FLOW (with
  steam on top: WEIGHT · ≈BAR · MILK). The gauge, the inner weight/target ring and the chart are unchanged. Grind and hot
  water keep the weight as the hero.
- **The shot time stays the hero after the shot** (DONE and the persistent shot result): *TIME* · the shot's duration in
  S, the yield stays in the first stat field (WEIGHT · ≈BAR · BREW TEMP), and the sub-line is the dose and the real ratio,
  *DOSE 18.0 G · 1:2.0* / *DOSIS 18.0 G · 1:2.0* (before: the yield was the hero again, *DONE IN 28.9 S · 1:2.0*, stats
  DOSE · ≈BAR · BREW TEMP). Nothing jumps when the shot ends: the time and the weight stay where they were.
#### Tests
- Issue #37: two new self-test checks (time hero + WEIGHT stat during pre-infusion and extraction, not during grind / water;
  updated: the time stays the hero at DONE / on the result, WEIGHT first, dose + ratio in the sub-line); the concurrent-steam, dead band and signed-tare checks read the brew weight
  from the WEIGHT stat field.

### Brew temperature like the stock UI
**Brew temperature like the stock UI: the same number, the same range.**
**Hardware status:** verified on a Gen 1, 230 V machine (stock 1.1.1-69, controller V5.1.4): Meraki+ and the stock UI show
the same brew temperature. Read from the stock display program (builds 1.1.1-69 and 1.1.1-70); a 120 V owner's machine on
1.1.1-70 agrees (a stored 830 that the stock UI shows as 88 °C).
**BREW TEMP is now shown and limited exactly like the stock UI. Nothing changes in the cup for a value both accept.**
Details: [docs/ui-guide.md](docs/ui-guide.md) §4.1, [docs/dev/PARITY.md](docs/dev/PARITY.md) (setting 4).
#### Fixed
- **The number.** The stock UI stores the brew temperature 5.0 °C below what it shows (it stores roller × 10 − 50 and
  shows the stored value + 5.0 °C). Meraki+ showed the stored value, so the same setting read 5 °C lower than on the
  stock UI: the stock default was *87.0°* in Meraki+ and 92 °C on stock. Meraki+ now adds the 5.0 °C wherever the set
  temperature is shown: the BREW TEMP row and editor, *BREWS AT 92.0°* / *HEATING TO 99.5° · BREWS AT 92.0°* on HOME, and
  BREW TEMP in the shot result. Your stored value and what the controller gets do not change — only the number does.
  Measured temperatures (boiler, group) are unchanged.
- **The range.** The stock roller is 85–96 °C, which is 800..910 stored. Meraki+ accepted 850..960. A stock setting of
  85–89 °C was therefore reported as *CONFIG OUT OF SPEC* and blocked every start until it was raised (reported by an owner
  on stock 1.1.1-70; it happens on 1.1.1-69 too). It is now accepted and shown as on stock.
- **The top end.** 92.0–96.0 in Meraki+ up to v6.27 sent 920..960 to the controller — up to 5 °C hotter than the stock
  brew-temperature page can set. BREW TEMP now ends at 96.0 = 910. **If you had saved 92.0 or more in an earlier version,**
  the row is *OUT OF SPEC* after the update and starts are blocked until you open BREW TEMP and pick a value (96.0 is the
  highest; your old 92.0 is now called 97.0 and is no longer offered).
#### Changed
- **CoffeeSense tags:** a tag's temperature is the number BREW TEMP shows, so the bean card says *18.8 G → 36 G · 93°*
  without the *(SET 88.0°)* it used to add. Tags from 85 to 96 °C are applied (before: 90 to 101); a tag above 96 °C is
  shown but its temperature is not set.
- No frame, write band or guard changed. The frame policy's range for word 11 follows the setting (800..910).
#### Tests
- UI self-test **745 / 0** in English and Danish (merged with the shot-time change above); `sim/selftest.py` 208 / 0; all
  81 end-to-end scenarios pass; the
  settings matrix scenario regenerated from the corrected `sim/fixtures/parity_spec.json`.
- On the machine (Gen 1, 230 V, stock `1.1.1-69`, controller `V5.1.4`): BREW TEMP, HOME, the shot result and the stock
  UI all show the same brew temperature.

### Telnet closed while Meraki+ runs
**The display's open root shell (telnet, port 23) is closed while Meraki+ runs. You open it from the screen for 15 minutes
when you need it.** Not yet verified on a machine. Details: [docs/remote-access.md](docs/remote-access.md),
[docs/ui-guide.md](docs/ui-guide.md) §29.
#### Added
- **Telnet is stopped while Meraki+ runs.** Once a second, Meraki+ stops any telnetd it did not start itself, but never
  while a session is connected to port 23. The installer that started Meraki+ therefore finishes first, and its telnet
  closes when it disconnects. In a slot-B boot the first check runs before Wi-Fi is up. The firmware starts telnet at
  every boot from a RAM file system, so it cannot be closed for good.
- **SYSTEM › REMOTE ACCESS** (the last row of SYSTEM). OPEN starts the display's own busybox telnetd for 15 minutes. While
  a session is connected, the window is extended a minute at a time, at most 1 hour after OPEN. CLOSE NOW stops every
  telnetd at once. The window survives a reload into a new release or a restart, but not a power cycle. Read-only mode
  leaves telnet alone (*AS STOCK*).
- **Recovery is kept.** When Meraki+ exits in order (SWITCH TO ORIGINAL NOW, run.sh mode, SIGTERM), it starts the
  vendor's `telnetd -l sh` again if none runs. The launcher (version 2) does the same before it falls back to the stock
  UI.
- **Installer:** after an install, it asks Meraki+ to close telnet as soon as the installer has disconnected, and says
  so. If port 23 refuses the connection, `install.sh` and `--scan` now tell you to open REMOTE ACCESS on the screen.
#### Known limits
- Whenever the stock UI runs, telnet is open, as before: every boot without `--persist`, after a revert, after the stock
  fallback.
- A Meraki+ that freezes without crashing now leaves no telnet. With `--persist` that holds after every power cycle, until
  the freeze is gone.
#### Tests
- UI self-test **758 / 0** in English and Danish, with a new section *remote access*. Previews 176–179.
- `tests/test_launcher.py`: the stock fallback restores telnet only when none runs, and `--dry` starts nothing.
- `tests/test_installer.py` scenario `remote_access`.
- `sim/selftest.py`, all 81 end-to-end scenarios (`ia_navigation` counts the new row), the switcher test and
  `tests/hygiene.py` pass.

### UI polish, illustrated cleaning guide
**Buttons that stay clear of the gauge, a brew that reads like a recipe, and a cleaning cycle that shows what to do on the
machine itself.** Display only: no new frame, no new setting. Details: [docs/ui-guide.md](docs/ui-guide.md) §3, §18.2,
§28.
#### Changed
- **STOP / HOLD STEAM while something runs** sit in the action dock, the gauge's open bottom (y 392..432; one pill
  156 × 40, two pills 124 × 40 with 10 px between them). Before, the 54 px pills at y 342 reached into the weight ring,
  its ticks and the chart.
- **START on a feature page is a tap** (before: HOLD TO START, a 650 ms hold). Opening the page is the deliberate step.
  It starts on release with the same frames as the HOME icon's hold; a drag that begins on it starts nothing. HOME's
  icons and HOLD·STEAM keep the hold.
- **SYSTEM hangs above HOME:** pull down anywhere above the icons (or tap the handle at the top edge) and it comes down
  with the finger; push it up from its bottom handle or its header and it goes back. The gear at the bottom is gone.
- **Drags move what they hold:** the swipe back and a header pulled down carry the view with the finger, over the real
  screen it returns to; let go short of half way and nothing changes (an editor keeps its value). Taps that change the
  page use the same motion. A flicked list keeps going and slows down. The ring on every touch is gone.
- **HOME at rest has no phase chip** (before: *READY* / *HEATING UP*): each icon's ring already shows its boiler's
  readiness and the sub-line says where the boiler heats to. Errors, offline, sleep and the result keep their chip.
- **HOME while something runs and on a result** uses a compact grid: hero, sub-line, stats and chart no longer touch; the
  chart has no caption row (the ≈BAR label has the pressure area's colour). Each stat's unit is small and grey.
- **FLOW is grams per second** in the cup (the slope of the weight over the chart's last second); before, the flow meter's
  raw count.
- **The brew's sub-line states the ratio:** *STOPS AT 36.0 G · 1:1.9* (target ÷ the shot's dose — its measured grind,
  else GRIND DOSE).
- **SYSTEM › CLEANING** is led by line drawings of the machine, drawn from its manual and photos in one camera: the blind
  basket going in, a teaspoon of detergent, locking in the portafilter (front-left to straight forward), the extract lever
  moving right, a cut-away of the back-flush (water down while the pump runs, back up through the screen in the pause),
  rinsing the blind basket and brushing the shower screen. PREPARE and DONE step through their pictures every 3 s, with
  the step's number and dots. Under each picture: what to do, then one line of context. *DONE* has a green check.
- **STOP in the running cleaning cycle** is the same red pill as on HOME (before: crema).
- **The splash shows the machine:** a front view in the cleaning pictures' line style above *MERAKI+* and the version; it
  eases in (the picture rises while it fades in, its display lights, then the text) and has no ring. *CONFIG LOADED* and
  the tagline are gone; *CONFIG MISSING* still shows, in amber.
#### Added
- **Illustration format:** `src/illus/*.ill`, small text vector files (fills, round strokes, arcs, animation groups) in the
  UI's colour roles, drawn by the UI's own anti-aliasing; `tools/gen_illus_h.py` builds `src/merakiplus_illus.h`
  (`--check` verifies it is current).

### Installer
- **Easier install on Windows** (and anywhere without git): every release carries **`merakiplus-installer.pyz`**, the
  installer in one file (a zip of `tools/merakiplus.py`, built by `tools/make_pyz.py`). With Python 3.8+ it runs by a
  double-click on Windows, or `python3 merakiplus-installer.pyz` elsewhere. It is byte-reproducible, listed in the signed
  manifest, and `tools/sign_release.py` rebuilds it from the release commit and compares it before signing.
- **Guided mode:** the installer without options (`./install.sh`, `install.cmd`, the `.pyz`, a double-click) asks for
  the display's address or — only if the user chooses it — searches the network, shows what is installed in plain
  words, then offers install / update, check and remove in a menu (arrow keys or numbers) that comes back after each
  action. Options are plain questions, the output is plain steps (every detail is in the log), the command it runs is
  shown, and on Windows the window waits for Enter before it closes.
- **`--scan` finds displays on Wi-Fi:** it waited 0.6 s per address, too short for a display in Wi-Fi power save; now
  4 s, with the addresses checked in parallel (about 10 s for a /24).
- **Windows:** `install.cmd` / `revert.cmd` run the installer from PowerShell or the Command Prompt. Typing `./install.sh`
  there opened the script in another window that closed at once, hiding every message. `.gitattributes` keeps the `.sh`
  scripts LF in a Windows clone (bash in WSL / Git Bash fails on CRLF).
- Hints such as "run ./revert.sh" name the way the installer was started (`.pyz`, `install.cmd` or `install.sh`).

## [6.27] — 2026-12-09
**Boilers that show when they are ready, the back-flush cleaning cycle with a monthly reminder, the net weight for
manual hot water, and a changelog on the machine.**
**Hardware status:** not yet verified on a machine. The cleaning cycle is read from the stock display program and the
controller firmware (V5.1.4).
### On the machine
- Boiler buttons fill as they heat
- Cleaning cycle under SYSTEM
- Changelog in UPDATES, scrollable
- Net weight for manual hot water
- Starts wait for their boiler
- At rest: big clock, three temps
- No hold-progress rings or fills
- Start cleaning, then move the lever
- Lever back or STOP ends cleaning
- Monthly cleaning reminder

### Boiler readiness
**Every button that needs a boiler shows whether that boiler is ready, and waits for it.** Display and guard only: no new
frame, the same ready points as the stock UI. Details: [docs/ui-guide.md](docs/ui-guide.md) §27.
#### Changed
- **Readiness rings:** BREW and WATER (brew boiler) and STEAM (steam boiler) have a ring on the icon's edge — amber and
  filling while the boiler heats (the icon and its target dimmed; each temperature is shown once, in the stats); full in the feature's
  colour when ready.
  GRIND (no boiler) always has the full ring; while something else runs the rings are dimmed. The ring stays 7 px clear of
  the text under it and 8 px of its neighbour.
- **Starts wait for their boiler:** a hold on BREW / WATER / STEAM (or HOLD TO START, or HOLD·STEAM during a brew) while the
  boiler heats sends nothing and says *BREW BOILER HEATING* / *STEAM BOILER HEATING*. Ready = the stock UI's: brew boiler ≥
  BREW TEMP − 2.0 °C (the chip's HEATING UP → READY point), steam heat stage word 63 = 100. On the feature page HOLD TO
  START is an amber heating bar (*HEATING · 63 %*) and the live line keeps its temperatures, in amber.
- **HOME at rest has no gauge:** the arc and its marker are only shown while something runs (and on a result). The sub-line
  explains the boiler: *HEATING TO 99.5° · BREWS AT 87.0°* while heating, *BREWS AT 87.0°* when ready — the controller holds
  the boiler at BREW TEMP + 12.5 °C ([docs/water-dosing-compat.md](docs/water-dosing-compat.md) §1.5). The hint line *HOLD =
  START · TAP = SETTINGS* is gone (the rings say it).
- **READY and HEATING UP are a standby face:** the clock is the hero, the date above it, *BREWS AT 87.0°* (heating: *HEATING TO
  99.5° · BREWS AT 87.0°*) below; the small clock at the top steps aside. Without a set clock the wordmark. Sleep, error, bean
  container and offline keep the boiler temperature. Put something on the scale and the hero becomes its weight (*ON THE
  SCALE*, ≥ 2.0 g for 0.4 s); empty it and the clock returns after 1.5 s. The chart field is empty at rest (no dashed
  baseline, no maintenance-pulse ticks); hints and the chart during activities stay. The stats at rest are the three
  temperatures, GROUP · BREW · STEAM (before: GROUP · STEAM · WEIGHT).
- **No hold progress:** the ring that filled around a held icon and the fill of HOLD TO START / HOLD·STEAM are gone — the
  finger covers them. The sub-line still says what the hold will do; STOP appears when the start is accepted.
#### Fixed
- **The scale face kept the last start's tare:** the controller tares the brew scale when a brew or hot water starts and keeps
  that zero afterwards, so after hot water into a 40 g cup a 100 g object read 60 g at rest. A steady reading ≥ 2 g below zero
  for 1.5 s at rest (nothing on the scale) now re-zeroes the scale face; the next brew / water start drops that zero again.
  Display only: no tare is sent. Self-test check *stale tare* (fails without the fix: 60.0 g).
#### Tests
- UI self-test section *boiler readiness* (14 checks: the guard's ready points, nothing sent while heating, labels and rings,
  the sub-line, no gauge at rest, the clock face, the scale face, the rest stats, ring clearance, the heating bar in both
  languages); scenario `boiler_heating_blocks_start`;
  `idle` checks the rings instead of the rest gauge; previews 155–162.

### Cleaning cycle
**The back-flush cleaning cycle, as in the stock UI: *SYSTEM › CLEANING*.** One new frame use — the stock UI's own arm word
(word 20 = 1), only from that view; the extraction lever starts the controller's program. Closes issue #25. **Read from the
stock display program and the controller firmware (V5.1.4); not yet verified on a machine.** Details:
[docs/ui-guide.md](docs/ui-guide.md) §28, [docs/protocol.md](docs/protocol.md) §5.3.
#### Added
- **SYSTEM › CLEANING** (the last row of SYSTEM): the three preparation steps (blind basket, detergent, lock in), START,
  *MOVE THE LEVER* with a 15-second countdown, then the cycle with the seconds left and the pump pulse (1–4 of 4), and
  *DONE* / *STOPPED* with AGAIN for the second run without detergent. English and Danish.
- **Illustrations:** a cleaning icon (two sparkles) in the view's title, the HOME pill and the row's *DUE*; the three
  preparation steps have numbered rings; *MOVE THE LEVER* has a small slider whose knob moves to the right; the running
  cycle shows one dot per pump pulse (also on *DONE*, green, and *STOPPED*).
- **STOP on the screen** while the cycle runs (the stock running page has none; the lever still stops it too).
- **Cleaning reminder** (Meraki+'s own; the stock UI has none): the day of the last finished cycle is kept in Meraki+'s own
  file `/new_customer/merakiplus/clean`. A month later HOME shows a pill, *CLEANING IS DUE* with the cleaning icon (a tap opens the view), and the
  CLEANING row says *DUE*; otherwise the row shows the age of the last run. A fresh install starts counting on its first
  day with a set clock. *SYSTEM › SCHEDULE › CLEANING REMINDER* (default ON) turns the reminder off.
#### Changed
- **Frame policy:** word 20 = 1 is allowed with the new intent `I_CLEAN`, given only by the cleaning view's START / AGAIN.
  Everything else about word 20 is unchanged: no other code path can set it. `CONTRIBUTING.md` rule 4 and
  [docs/safety.md](docs/safety.md) say so.
- **Fail-safe disarm (word 20 = 0):** after 15 s without the lever, on CANCEL / STOP, when the view is left, when the arm
  is not confirmed, when a cycle outlasts 40 s, at exit, and whenever the controller reports the cycle armed while the
  view is not showing one (for example left armed by the stock UI).
- **While armed or running:** every other start, SAVE, the switch to the stock UI, the power button and auto off are
  held, and the boot push waits. START is refused while an error is shown, while something runs, during sleep, without a
  link and while the lever is already on. The cycle's pump pulses are not shown as a brew.
- **STOCK UI › CLEANING REMINDER is now HIDE CLEAN GUIDE:** the config flag `clearTip` is the stock cleaning tutorial's
  "don't show next time" box, not a reminder. Same flag, same values; only the label and its note changed.
- **Register map corrected:** word 20 is the cleaning arm word (not a water target) and word 45 is the debounced
  extraction lever (not a flow meter) — [docs/registermap.md](docs/registermap.md), [docs/protocol.md](docs/protocol.md) §5.3.
#### Tests
- UI self-test section *cleaning cycle* (policy, the whole cycle, AGAIN, arm timeout, lever back, STOP, chevron, view
  left, reply order, a stale arm, the refusals, no ACK, layout — in both languages); scenarios `backflush_clean` and
  `backflush_stop`; section *cleaning reminder* and scenario `backflush_reminder`; `mcu_sim.py` models the controller's
  program and the lever; previews 163–171.

### Changelog on the machine
**What changed in each release, on the display: *SYSTEM › UPDATES › CHANGELOG*.** Display only; nothing is downloaded.
Details: [docs/ui-guide.md](docs/ui-guide.md) §25.
#### Added
- **SYSTEM › UPDATES › CHANGELOG:** a scrollable page with the `### On the machine` notes of every release, newest first,
  each under *V6.27 · 9 DEC 2026*. They are built into the UI from this file (`src/merakiplus_changelog.h`, generated by
  `tools/gen_changelog_h.py`; `tests/hygiene.py` fails when they disagree), so every build carries its own notes and
  those of every earlier release from v6.26. *RUNNING NOW* marks the release that runs, *INSTALLED* every other one with
  a directory in `rel/` (an installed release without built-in notes says *NO NOTES ON THIS MACHINE*); a release CHECK
  NOW found comes first, *AVAILABLE* / *STARTS AT NEXT START*, with all of its signed notes. The entry is a pill under
  UPDATES' buttons (also when UPDATES is locked); the chevron or a swipe right goes back to UPDATES.
#### Changed
- **Up to 12 notes lines per release** (was 4), each still at most 36 ASCII characters: `tools/release_notes.py`,
  `tests/hygiene.py` and `sign_release.py` (through `release_notes.py`) accept 1–12, and `merakiplus_upd` passes up to
  12 lines (`notes1`..`notes12`). The install view shows up to four; with more it shows three and *+9 MORE · CHANGELOG*,
  which opens the CHANGELOG. A v6.26 display shows the first four, so the most important lines go first.
#### Tests
- UI self-test section *CHANGELOG* (8 checks: the built-in table, RUNNING NOW / INSTALLED / no notes, an available
  release's 12 lines, the pill, scrolling, back to UPDATES and to the install view, the locked view, EN + DA fit);
  `tests/test_ota_fetch.py` (12 of 14 lines kept), `tests/test_upd.py` (12 accepted, 13 refused); previews 172–175.

### Manual hot water
#### Fixed
- **Manual hot water:** HOME shows the dispensed weight when the controller includes the cup in its reading.
  The live display, curve and result use the same zero while AUTO and the raw readings keep using the controller scale.
  Only on controllers ≤ 5.1.2 (or an unreported version): > 5.1.2 tares the scale itself at every water start, so
  there is no idle offset there — the same version gate as AUTO water.

## [6.26] — 2026-12-03
**Results that stay, CoffeeSense tags with the bean on HOME, and updates from the machine's own screen.**
**Hardware status:** tested on a machine by the maintainer (reported 2026-12-03). Individual results of the hardware plans
([docs/nfc-plan.md](docs/nfc-plan.md) §13.3, §14.6; [docs/ota-plan.md](docs/ota-plan.md) phase 3) are not recorded here.
### On the machine
- Results stay until you close them
- Tap a CoffeeSense tag: recipe set
- Bean on HOME, grind and roast date
- Signed updates from the screen

### The bean: background, grind range, roast date
**A tapped CoffeeSense bean now lives on HOME: its picture, its name, a way out, and a card that helps set the grinder for
its age.** Writing a roast date to a tag and reading it back is confirmed on a Gen 1 machine (2026-12-02).
Details: [docs/ui-guide.md](docs/ui-guide.md) §26 and
[docs/nfc-plan.md](docs/nfc-plan.md) §14.
#### Added
- **HOME with a bean:** the picture the tag names, read at run time from the stock UI's own image directory (never shipped,
  never written), behind the whole screen with a soft shadow; light text gets a dark edge. A pill with the bean's name: tap = the
  card, ✕ = leave the bean (before: only CLEAR on the card). A missing or unreadable picture = the plain background.
- **The grinder on the bean card:** the GRIND page's ruler with the tag's recommended size (*TAG 12*), the
  bean's range as a window and the instruction (*2 FINER*,
  *3 COARSER*, *IN RANGE*) live from word 37. After a tap the card stays open while the dial is outside the range. The range
  depends on the age of the beans; it is a rule of thumb, not a calibration. The window is on the GRIND page too. Nothing
  is sent to the controller.
- **Roast date per tag:** three wheels (day, month, year), starting on today when there is no date. SAVE TO TAG keeps it
  on the machine and writes it to the tag; ONLY NOW keeps it only while the bean is active. On the tag it is one 16-byte record in block 1 of sector 0, which neither the stock UI nor the
  CoffeeSense writer uses.
#### Changed
- **The NFC helper writes exactly one block, only on SAVE TO TAG.** The write goes only to block 1,
  only to the tag with the same UID and recipe, only when blocks 1 and 2 are empty or block 1 is ours, and is read back.
  The recipe (sectors 1–15), sector trailers and block 0 have no write path; the chip-model test aborts on any other write
  command (docs/nfc-plan.md §14).
- **The bean card** of a tag with a grind number has CLEAR | DONE; the elevation · process · type · roast line gave way to the
  ruler there (the plain card still has it).
#### Tests
- UI self-test +17 checks (range, live card, date wheels, SAVE / refused / timed-out tag write, pill, PNG decoder incl. 4000 mutated
  files, background, EN/DA fit for every age), `tests/test_nfc.py` `t_roast`, scenario `coffeesense_bean_grind` with the
  real helper, previews 147–154.

### CoffeeSense tags
**Tap an existing CoffeeSense tag: its recipe is set and its bean card appears — like the original UI, with no key
material in this repository. The recipe on a tag is never changed.** Tested on a machine by the
maintainer. Details: [docs/nfc-plan.md](docs/nfc-plan.md)
(§13 — what is implemented, the hardware test plan) and [docs/ui-guide.md](docs/ui-guide.md) §26.
#### Added
- **`merakiplus_nfc`** (new helper, static ARMv7, shipped in every release directory): reads MIFARE Classic 1K tags on
  the reader at `/dev/i2c-1` (0x3F) — key A `FFFFFFFFFFFF`, blocks 4–29 without the sector trailers, one
  authentication per sector; the source contains no value-block or trailer command, its only write is the roast date
  record in block 1 (*The bean*, above), and a chip-model test fails on any other such byte. Base64 → AES-128-CBC → the 17-field JSON, normalized and sanitized. It only touches the reader while
  the stock UI is stopped or absent (checked before every session), resets the chip every session, reads gpio0 but
  never writes it, and reports each tag once per arrival.
- **Key handling:** the payload key is looked up **at run time, by symbol name**, in the stock program already on the
  machine (`/customer/demo_v9`, then the installer's slot-B vendor backup, then an optional user-supplied
  `nfc.key`), checked structurally and kept in the helper's memory only. The repository contains the method, never
  the key or anything derived from it; fixtures use a published test key, `tests/hygiene.py` enforces it and
  `tools/check_no_vendor_key.py` scans a tree against a local stock binary. Legal rationale: docs/nfc-plan.md §6.4.
- **Apply like stock, but safer:** dose ×10 → word 4, brew temperature ×10 − 50 → word 11 (stock's arithmetic), yield
  ×10 → word 23, as single-word frames only where the controller differs, with rollback on a NACK; never a start word,
  never `config.json`. The values form a *tag recipe* layer in Meraki+'s own `presets` file that survives a restart;
  a value outside the editor's range is skipped (not clamped) and the card says so; a SAVE of one of the three rows
  writes `config.json` as before and takes that field out of the layer; CLEAR restores `config.json`'s values.
- **UI:** the bean card (name, roaster, origin, flavours, elevation · process · type · roast, the recipe with the
  resulting BREW TEMP, the grinder recommendation), SYSTEM › COFFEESENSE (NFC TAGS = APPLY ON TAP / ASK FIRST / OFF,
  BEAN CARD with CLEAR) — shown only when a reader answers — and DIAGNOSTICS › NFC · COFFEESENSE (reader, key source
  and state — never the key — last tag, counters, the active recipe). EN + DA.
- **Tests:** `tests/test_nfc.py` (helper: AES/Base64/JSON vectors, 31 fixtures, key provider incl. negatives, the
  daemon against a chip model, key-secrecy scan), UI self-test section (23 checks, incl. `config.json` unchanged), eight
  `coffeesense_*` simulator scenarios (three run the real helper against the chip model end to end), previews 141–146.
#### Fixed
- **First tap after a restart was ignored** (found in the hardware test): after the UI (re)started with a stored tag
  recipe, the first tap of that same tag was read but showed no bean card; only the second tap worked. The UI treated
  *any* first tag event after the start as "resting at start". Now the helper marks a tag that is already on the reader
  at its first poll (`"rest":1`) and only that one is ignored (nfc-plan §5.7); every real tap shows the card. Regression
  tests: UI self-test, `test_nfc.py`, scenarios `coffeesense_restart_first_tap` / `coffeesense_restart_resting`.
#### Not in this change (later phases)
- A tag sound, presets, own NDEF cards. Switching to the original UI does not push the stock values first (its own next block write does).

### Updates on the machine (OTA phase 3)
**Updates from the machine's own screen: SYSTEM › UPDATES (opt-in, default off, signed releases only).**
Tested on a machine by the maintainer. Details: [docs/ota-plan.md](docs/ota-plan.md) (Phase 3 — implemented).
#### Added
- **SYSTEM › UPDATES** (row below DIAGNOSTICS): CHECK NOW asks GitHub for the newest signed release (manifest +
  signature + these notes only, nothing on flash); the install view shows the notes and offers AT NEXT START (the
  launcher starts it at the next power-on) or INSTALL NOW (exec-reload once the machine is idle). The download starts
  only after that choice; never during an activity. A failed new version rolls back by itself (phase 1b).
- **`merakiplus_upd check | install`**: HTTPS with BearSSL (third_party/bearssl, MIT) and 9 pinned root certificates
  (keys/tls/), GitHub hosts only, ≤ 5 redirects, clock floor; Ed25519 signature + anti-downgrade before any asset;
  streamed SHA-256 staging into rel/, state `pending` + `trial_seq` under ota/lock. URLs up to 4095 bytes (GitHub's
  signed asset URLs are ~900 and vary per download). The updater ships in every release directory from now on (bin/,
  release asset, installer).
- **Anti-downgrade counts only healthy releases:** an on-device install raises `max_seq` only after the launcher has
  committed it as healthy (`trial_seq` in ota/state; the computer installer applies the same rule). A release that was
  rolled back is offered again and can be retried; older signed releases are still refused. The release that is
  running is never offered or staged again, also while it is a trial the launcher has not committed yet (right after
  INSTALL NOW): CHECK NOW says UP TO DATE (`--running`).
- **`THIRD-PARTY-NOTICES`** (BearSSL, Zig standard library, musl — MIT): a release asset and built into the updater
  (`merakiplus_upd notices`); `LICENSE` points to it and to `third_party/`. `tests/hygiene.py` locks the vendored
  BearSSL to upstream commit 7bea48e (git tree hashes); `.gitattributes` marks `third_party/` as vendored.
- **Weekly live canary** (`.github/workflows/live-canary.yml`, `tests/live_canary.py`): the updater against the real
  GitHub with only the pinned roots (check, full install, signed-URL lengths); not part of the merge gate.
- **Release notes on the machine:** every release (and every Unreleased block) carries a `### On the machine`
  subsection (1–4 bullets, ≤ 36 ASCII characters), published as the signed asset `notes.txt`; hygiene, release.yml
  and sign_release.py refuse a release without it.

### Persistent result (issue #15)
**The result of every activity (grind, brew, hot water, steam) stays on the screen until you close it.** Display only:
no UART frame, frame-policy rule, guard or config write changed. Tested on a machine by the maintainer. Details:
[docs/ui-guide.md](docs/ui-guide.md) §24.
#### Changed
- **The DONE view after a shot is now a frozen, persistent shot result** on HOME: chip *DONE · 16:34* /
  *FÆRDIG · 16:34* with a round ✕ (44 px touch area), the yield as the big number, *DONE IN 28.9 S · 1:2.0*, the
  shot's own pressure/weight curve, *DOSE · ≈BAR · BREW TEMP*, and the ring = yield vs. target. The four activity
  icons with their targets stay as on HOME (tap = page, hold = start). Values are **captured when the brew ends**
  (before, the 8 s DONE showed the idle machine's live ≈BAR / FLOW): ≈BAR is the highest pressure held for 2 s, the
  dose is the grind measured since the previous shot (else the dose setting), the yield follows the post-drip for 5 s.
- **Grind, hot water and steam get the same persistent result**, with the hero and stats of their own: a grind shows
  the dose on the grind scale (*18.6 G*, *DONE IN 9.5 S*, *TIME · TARGET · SIZE*, its weight curve); hot water the
  dispensed weight (*40.4 G*, *DONE IN 9.0 S*, *TIME · TARGET · BOILER*, *MAN.* for a manual run); steam the milk
  temperature (*68.9°*, *DONE IN 30.2 S*, *TIME · BOILER · LEVEL*). The 8 s DONE after a grind or hot water is gone.
- It stays **until the ✕, the next grind or brew starts, or the machine sleeps** — no timeout. While anything runs
  (or an error / offline / bean message is active) the normal live view takes over and the result returns afterwards.
- **Steam and hot water after a shot add a line instead of replacing it:** when they end, *STEAM 41.3 S* (purple) or
  *WATER 9.0 S* / *VAND 9.0 S* (blue) is added in the third stat field. Steam that ends during the brew is attached to
  the shot. A wand purge shorter than 5 s changes nothing. Without a shot result, a steam or hot-water run replaces the
  previous result with its own. A grind / brew / water status glitch shorter than 0.6 s is ignored.
#### Added
- SIM state JSON `result` {…, kind shot/grind/water/steam, weight, size, manual, boiler}, layout target
  `result_close`; scenarios `shot_result_persistent`, `shot_result_steam_line`, `shot_result_water_line`,
  `shot_result_dismiss`, `shot_result_next_clears`, `shot_result_grind`, `shot_result_water`,
  `shot_result_steam_alone`; UI self-test section *issue #15 persistent result*; previews 119–131.
#### Verification
- UI self-test **631 / 0** EN and DA (648 / 0 after merging with OTA phase 3), also as a 32-bit ARM binary (ARMv7
  container); the section has 28 checks. It caught 7 mutants in the first round, and the generalisation to all four
  activities adds 13 more, all killed (no grind capture, water always/never a line, steam line on any result, no
  glitch guard, no grind settle, live grind size / hero / water hero / boiler, manual ignored, no grind clear, an 8 s
  grind timeout). Scenarios: persistent 31, steam_line 23, water_line 26, dismiss 18, next_clears 26, grind 32, water
  29, steam_alone 27 checks; full E2E **62/62 EN and 62/62 DA** locally (no retries), quick 5/5; `sim/selftest.py`
  204/0; switcher, launcher, `test_upd` 145/145, installer all pass; hygiene + bin/ drift OK (official zig 0.17.1;
  only `merakiplus`, `merakiplus_sim_arm` and the two host SIMs changed, version string then still 6.25).

### Verification of the release build
- UI self-test **689 / 0** EN and DA, quick E2E 5/5, `sim/selftest.py` 208/0, `test_nfc.py` 206/206, `test_ota_fetch.py` 80/80,
  `test_upd.py` 156/156, launcher (144 power-cut states), switcher and installer all pass; hygiene + bin/ drift OK
  (official zig 0.17.1). The full E2E suite (English UI) runs in CI (`merge-gate`).
- Against the last development build only the version string and comments in `src/merakiplus.c` changed.

## [6.25] — 2026-11-26
**Grinder: the measured grind size as a ruler, and a bean container message instead of *ASLEEP*.** Both are display-only
and read-only: no UART frame, frame-policy rule or guard changed, and the grinder calibration is never written.
**Hardware-verified on a Gen 1 machine** (ruler tab 1 / 15 / 30 = word 37 at the dial's FINE end, middle and COARSE
end; mirrored orientation confirmed against the physical dial; bean container lifted → *MANGLER*, back → *KLAR*).
Details: [docs/ui-guide.md](docs/ui-guide.md) (GRIND page, §23).
### Added
- **GRIND page: the measured grind size as a ruler** (*GRIND SIZE* / *MALEGRAD*), between GRIND MODE and HOLD TO
  START: the stock dial unrolled into a *COARSE … FINE* (*GROV … FIN*) scale with a marker and a value tab, **mirrored
  like the physical dial on the bean container** (FINE / FIN at the right end, COARSE / GROV at the left, numbers
  ascending right-to-left; hw-confirmed on Gen 1). The value is
  the controller's grind gear, word 37, which Meraki+ already polls. The scale is 1..30 (labels 1 · 5 · 10 … 30). It is
  0..40 (labels every 10) when the machine's gear-40 point is calibrated: word 75 ≠ 0xFFFF and word 75 − word 65 ≥ 100,
  the same rule as the controller. There the controller can report down to −3. Values outside the scale pin to its ends,
  and the tab still shows the number. With no connection, or before word 37 has been read, it shows *--* with no marker,
  and HOLD TO START is dimmed by its usual guard.
- **Bean container message (work_sta word 33 bit 8, docs/ui-guide.md §23):** lifting the bean container showed
  *ASLEEP* / *SOVER* because bit 8 clear was read as sleep. Stock shows `lackBeenTank.png` for that bit. The new BEAN
  phase shows an amber *MISSING* / *MANGLER* chip and *BEAN CONTAINER MISSING · FIT IT* /
  *BØNNEBEHOLDER MANGLER · SÆT DEN I* on HOME; sleep stays word 1 = 1 / word 0 = 0, offline stays no link. The start
  guards block as before with the new text *FIT THE BEAN CONTAINER* / *SÆT BØNNEBEHOLDEREN I*. Display only.
- SIM state JSON: `grind_size` {value, shown, lo, hi, scale40, marker, pos, pinned, labels, drawn, start}; new
  scenarios `grind_size_ruler` and `bean_container_missing` (SIM `bean_tank` switch event); UI self-test sections
  (7 + 4 checks, EN + DA); previews 113–118.
### Changed
- HOME during a grind: the third stat is **SIZE** / **GRAD** (was STEP / TRIN). It shows word 37 as a signed number
  (*-3*, not *65533*).
### Verification
- UI self-test **603 / 0** EN and DA (sections *grinder size ruler* and *v6.25 bean container*). SIM scenarios
  `grind_size_ruler` 46/46 and `bean_container_missing` 19/19 EN + DA; full E2E EN + DA in CI (`merge-gate`), quick
  E2E 5/5, `sim/selftest.py` 204/0, hygiene + bin/ drift OK (official zig 0.17.1).
- On a Gen 1 machine (the same source with the previous version string): ruler follows the dial live (scale 1..30
  on that machine), HOME stat *GRAD* during a grind, bean container message both ways; 0 CRC errors, no error words,
  `config.json` byte-identical.

### Installer and releases (security hardening)
No device binary changed by these. Details:
[docs/release-process.md](docs/release-process.md), [docs/signing.md](docs/signing.md).
#### Changed (behaviour)
- **Installer: signed by default.** `./install.sh` stops when the files are not covered by a valid signed manifest
  of their release (no manifest, unreachable, or files that differ from it). `--allow-unsigned` installs development
  builds on purpose, with an `UNSIGNED install` warning; on a display that already accepted a signed release it also
  needs `--allow-downgrade`. A bad signature, an unknown key or an older `seq` is refused either way.
  `--require-signed` is still accepted (now the default).
- **Installs come from release tags, never from a branch.** The default `--ref` is the installer's own release tag
  (`v<VERSION>`); `--ref` / `MERAKIPLUS_REF` accept only `vX.Y[.Z]` tags and full commit SHAs. The standalone
  `install.sh` (curl) resolves the **latest published release** and fetches the installer and binaries from that tag.
  README: clone, then check out the latest release tag.
- **Releases: draft → sign → publish.** `release.yml` builds a *draft* release (not public, no tag) and never changes
  an existing release; `tools/sign_release.py sign --upload` signs the draft and publishes it. No unsigned release is
  public any more. It runs on `main` only (no tag trigger; a dispatch on another branch is refused).
#### Added
- **Signing review:** before signing, `sign_release.py` shows the commits, diffstat and changed **trust anchors** since
  the last signed release, checks the three pinned key copies at the release commit against a key pin kept **outside
  the repository** (`~/.merakiplus/trusted-key-pin`, `pin-keys`; a difference is refused unless
  `--accept-key-change`), and asks for the reviewed commit SHA. It refuses to run in CI and to sign a draft whose
  commit is not on `origin/main`.
- **`grab_shim.so` is verifiable:** `build.sh` trims the fresh build deterministically (loaded segments only), which
  reproduces the shipped, on-device-verified file byte for byte; the `bin/` drift check and the signing rebuild now
  cover it.
- **`.github/CODEOWNERS`** for the trust anchors, **Dependabot** for the pinned actions, and a CI warning on PRs that
  touch a trust anchor.
#### Security (CI)
- Every action pinned to a full commit SHA; `persist-credentials: false` on every checkout; read-only workflow token,
  `contents: write` only on the draft-release job (no repository code runs there); cold zig cache (`use-cache: false`)
  for the `bin/` drift check and the release build. `tests/hygiene.py` fails if any of this regresses, or if a trust
  anchor is not code-owned.
- Tests: installer (signed by default, `--allow-unsigned`, `max_seq`, `--ref`, the `install.sh` bootstrap with a fake
  `curl`), signing (key pin, review, draft commit, CI refusal, `release.yml` shape).

### Repository process: pull requests
No code or binary changed. Details: [CONTRIBUTING.md](CONTRIBUTING.md#how-changes-reach-main), [docs/release-process.md](docs/release-process.md).
#### Changed
- **`main` is protected; every change arrives as a pull request.** One required CI check, `merge-gate`, plus one
  maintainer approval for community PRs; force-push and branch deletion are blocked.
- **CI:** `merge-gate` aggregates the quick gate and the full E2E suite (EN + DA). The full suite now runs
  automatically for every change to `src/`, `sim/`, `boot/`, `build.sh` or the CI workflow; docs-only changes
  need only the quick gate.

### Documentation
- [Original CoffeeSense NFC reference](docs/stock-coffeesense-nfc.md) covering the tag format, background
  codes, compatible exports and writing a MIFARE Classic 1K tag.

## [6.24] — 2026-11-25
**Water tank: a real message instead of *UNKNOWN FAULT*** (fixes [#1](https://github.com/thomasgrastein/merakitech-plus/issues/1)).
Removing the water tank showed *ERROR · UNKNOWN FAULT*. The controller reports the tank through error bits that
Meraki+ had no text for; the stock UI shows them as water-tank icons. Details: [docs/ui-guide.md §22](docs/ui-guide.md#22-water-tank-messages-v624-issue-1).
### Fixed
- HOME's error line now names the water supply (code shown dimmed, as before):
  - word 36 `0x8000` → *WATER TANK MISSING* / *VANDTANKEN MANGLER* (E3)
  - word 36 `0x0001` → *WATER TANK LOW · PLEASE REFILL* / *LAVT VANDNIVEAU · FYLD TANKEN* (E3; stock: "Water tank is
    low, please refill water")
  - word 35 `0x8000` → *NO WATER FLOW · CHECK THE TANK* / *INTET VANDFLOW · TJEK TANKEN* (E2; pump ran, no flow)
- Boiler / sensor / mains / scale faults keep priority; any other unmapped bit still reads *UNKNOWN FAULT*.
- **Display only:** the phase (ERROR), the start guards (*ERROR ACTIVE · START BLOCKED*) and the frame policy are
  unchanged; no UART frame changed.
- **Evidence:** static analysis of the Gen 1 controller firmware 5.1.4 (tank check, dry-pump check) and the stock
  display UI. The report came from a **Gen 2** machine — the same bits there are not confirmed yet.
### Verification
- UI self-test **592 / 0** EN and DA (new section *v6.24 water tank messages*: 14 bit combinations × 2 languages,
  guards unchanged, clear → READY, text widths); also as a 32-bit ARMv7 binary (EN + DA). Mutants (mapping removed,
  bits swapped, wrong code mask) fail it. New SIM scenario `fault_water_tank` 35/35 EN + DA (22/35 against the v6.23
  SIM). Full E2E **52/52 EN** and **52/52 DA**, quick E2E 5/5,
  `sim/selftest.py` 204/0, installer suite 152/152, launcher tests (96 power-cut states), switcher 55/0, manifest
  tests 115/115, hygiene + bin/ drift OK (official zig 0.17.1).
- **Not yet on a machine.**
### Also in v6.24: signed releases (OTA phase 2, tooling only)
No device binary changed. Details: [docs/signing.md](docs/signing.md), [docs/ota-plan.md](docs/ota-plan.md#phase-2--implemented-2026-11-23).
#### Added
- **Signed release manifests.** `manifest.json` (every asset with size + SHA-256, a monotonic `seq`, tag and commit)
  + `manifest.sig` (Ed25519, signify format), signed **offline** by the maintainer with `tools/sign_release.py` after
  a byte-for-byte rebuild of the tag with the official zig. CI cannot sign; it publishes `manifest.unsigned.json` for
  comparison and refuses to replace assets under an existing signed manifest. **v6.23 is signed** (seq 1; the two
  files were added to the published release).
- **Installer:** verifies the release's signed manifest on the computer before any change on the display, records the
  newest accepted `seq` on the display and refuses older signed releases (`--allow-downgrade`); `--require-signed`;
  `merakiplus.py verify-release DIR` for downloads; `--bin-dir` also takes the WAVs and a signed manifest.
- **Device verifier** `merakiplus_upd` (C + Zig standard library crypto), built and tested on the host and as a static
  ARMv7 binary in an arm32v7 container — not shipped yet (phase 3).
- Tests: `tests/test_upd.py` (118 checks), installer scenario *2: signed release manifest*, hygiene check that the
  pinned keys agree and that no private key is in the tree.

## [6.23] — 2026-11-23
**Auto off: 30 minutes by default, like the stock UI.** Until now Meraki+'s AUTO OFF was *off* unless you turned it
on, so a machine left alone stayed on and hot; the stock UI always switches off after 30 minutes without use. The
default is now 30 minutes. **An explicit choice is kept:** if your schedule file already says *off* (or 15 / 20 / 60),
nothing changes. Details: [docs/time-scheduling.md §5.1](docs/time-scheduling.md#51-default-and-migration-v623),
[docs/safety.md §3](docs/safety.md#3-where-meraki-differs-from-the-stock-ui).
### Changed
- **AUTO OFF default = 30 min** (*SYSTEM → SCHEDULE → AUTO OFF*, still selectable: off / 15 / 20 / 30 / 60). The
  setting is read from Meraki+'s own file `/new_customer/merakiplus/schedule`:
  - no file, no `autooff=` line, or a value that is not exactly 0 / 15 / 20 / 30 / 60 → **30 min** (an empty or
    garbled value is no longer read as 0);
  - `autooff=0` → **off** (an explicit choice), `autooff=15/20/30/60` → unchanged.
- **Updating from v6.16–v6.22:** never saved a SCHEDULE row → you now get 30 min. Saved any SCHEDULE row → the file
  already holds your AUTO OFF value and it is kept — **including *off*, even if you never touched AUTO OFF itself**
  (Meraki+ cannot tell that apart from a deliberate *off*). To get the stock behaviour, set AUTO OFF to *30 MIN*.
  The installer does not rewrite the file.
- No UART frame, frame-policy rule or `config.json` handling changed; the power-off sequence is the existing one.
### Verification
- UI self-test **588 / 0** EN and DA (6 new checks: the 13-case migration matrix, the SYSTEM row showing 30 MIN with
  no file, explicit OFF surviving a save of another row, the default written as `autooff=30` on the first save,
  explicit OFF staying on through 61 min idle, the default powering off at 30:00 with the warning at 29:30). Setting
  the default back to off fails 4 of them; going back to the old lenient parsing fails the migration matrix.
  The 588 / 0 also holds as a 32-bit ARMv7 binary (EN + DA). `schedule_prewarm` asserts `sched.auto_off = 30` before
  and after the first save (41/41; 39/41 against the v6.22 SIM). Full E2E **51/51 EN** and **51/51 DA**, quick E2E 5/5,
  `sim/selftest.py` 204/0, installer suite 140/140, launcher tests (96 power-cut states), switcher 55/0, hygiene +
  bin/ drift OK (official zig 0.17.1).
- **Not yet on a machine.**

## [6.22] — 2026-11-22
**Hot water: the controller-version gate + manual hot water.** Hot water *by weight* (AUTO: the controller stops at
the set weight) exists only on controllers with firmware **> 5.1.2**. Meraki+ now reads the controller's firmware
string from the status poll it already sends and applies **exactly the stock UI's rule**; every other controller gets
**manual hot water**, which Meraki+ now has. Details: [docs/water-dosing-compat.md §10–§11](docs/water-dosing-compat.md#11-implementation-v622).
Designed and tested against controller firmware **V5.1.4** and the stock display build **1.1.1-69** (README).
### Added
- **Controller version gate:** words 80..87 (copy 88..95) are parsed; AUTO only when the version is **> 5.1.2**, the
  copy matches and there is no scale fault. Not polled yet, empty, unparsable, copy mismatch or ≤ 5.1.2 → manual only
  (fail-safe). No new UART traffic; no owner override; `config.json` is never written by the gate.
- **Manual hot water:** the stock legacy water page's frames — start `cmd6 sub19 len1` word 19 = 1, stop word 19 = 0.
  Runs until **STOP WATER**; no time limit and no display-side weight stop (as in the stock UI). Used on controllers
  that cannot dose and for *WATER MODE = MANUAL* on those that can (v6.21: *"WATER = MANUAL · USE STOCK UI"*).
- **Manual-only WATER page:** no HOT WATER / WATER MODE rows, *MANUAL HOT WATER · RUNS UNTIL YOU TAP STOP* and the
  reason (*CONTROLLER < 5.1.3: NO WEIGHT STOP* / *CONTROLLER VERSION UNKNOWN* / *SCALE FAULT: NO WEIGHT STOP*). HOME: *MAN.*
  under the water icon, *MANUAL · RUNS UNTIL STOP* while it runs. EN + DA.
- **DIAGNOSTICS › CONTROLLER:** the controller's firmware string and what hot water can do (*AUTO + MANUAL* /
  *MANUAL ONLY* / *MANUAL (SCALE)*).
- **Scale fault** (word 35 bits `0x1000`/`0x0400`): manual only; a running AUTO dose is stopped once with word 16 = 0
  if the controller has not cleared it itself (stock `hotWaterUpdate`); HOME says *SCALE FAULT* (code E2).
- Simulator: event `mcu_version`, manual water by word 19 alone, the scale-fault model, state `water`; scenarios
  `dosing_version_detect`, `dosing_gated_old_mcu`, `dosing_scale_fault` (sim/CONTRACT.md addendum v6.22).
### Changed
- **Frame policy:** word 19 is a start word (needs the new manual-water intent); **word 16 = 1 is rejected unless the
  controller doses** — the AUTO start can never reach a controller ≤ 5.1.2. On such a controller STOP WATER sends
  word 19 = 0 only (never word 16).
- The 0x89 answer stays the stock build string `1.1.1-69` (the controller derives a brew-boiler offset from it).
### Verification
- UI self-test **582 / 0** EN and DA, also as a 32-bit ARMv7 binary (new section *v6.22 water dosing gate*, 13 checks);
  `sim/selftest.py` **204 / 0** (T16 new); full E2E **51/51 EN** and **51/51 DA** (`dosing_version_detect` 28, `dosing_gated_old_mcu` 44, `dosing_scale_fault` 34 checks), quick E2E 5/5; installer suite 140/140, launcher tests (96 power-cut states), switcher 55/0, hygiene + bin/ drift OK (official zig 0.17.1). The three new scenarios fail against the v6.21 SIM build (20/28, 20/44, 20/34).
- **Not yet on a machine** (install waits for the next hardware session). The manual frame on a ≤ 5.1.2 controller
  is the stock one but not hardware-tested here; manual mode on the 5.1.4 machine is to be verified live.

## [6.21] — 2026-11-22
**Automatic rollback (OTA plan phase 1b) + the installer hardening of phase 1a.** Every Meraki+ version now lives
complete in its own release directory, and a small **launcher** decides at every start which one runs — falling back on
its own, without a network or a computer, when a version does not work. Details:
[docs/ota-plan.md, phase 1b](docs/ota-plan.md#phase-1b--implemented-2026-11-22). Meraki+ still contacts no servers.
### Added
- **Launcher** (`src/merakiplus_boot.c`, static ARMv7, ~60 KB, no UI/network/UART, never sends a signal) installed as
  `/new_customer/demo_v9` — the program the manufacturer's watchdog restarts. It starts the release named by
  `/new_customer/merakiplus/ota/state` and verifies its size + SHA-256 against the release's `MANIFEST` first.
- **Release directories** `/new_customer/merakiplus/rel/<version>-<sha8>/` (UI, sound helper, sounds, `MANIFEST`),
  staged under `.stage-<name>` and renamed into place in one step after a sync; never rewritten afterwards.
- **Automatic rollback:** a newly installed version runs as a **trial**. If it does not become *healthy* within 3
  starts it is rolled back; a crash storm (3 failed starts in a row, or a 7th start within 10 min) falls back for the
  rest of the boot: **new → previous version → the stock UI from slot A** (read-only; the boot flag is never touched).
  The stock UI brings Wi-Fi up, so a build that crashes before its own Wi-Fi start can no longer lock you out (the
  `--persist` soft-brick case of docs/ota-plan.md §2.4).
- **Healthy marker** written by the UI itself: running 60 s with the controller answering for the last 30 s
  (`/tmp/merakiplus_healthy` with boot id + PID; on a trial also on flash so the launcher commits it). The
  installer's health check now waits for it (the 1a tty-atime measurement remains as the explanation on failure).
- **Exec-reload:** an installed update starts when the machine is **idle on HOME** — the running UI execs the
  launcher itself (same PID: no watchdog race, no signal, no reboot); never during an activity. Older UIs are
  activated through the watchdog as before. `--no-activate` leaves the trial for the next power-on.
- **SYSTEM line** under the title: *MERAKI+ V6.21* · *TRIAL* until healthy, · *V6.22 FAILED* after a rollback,
  · *FALLBACK* when an older version runs this boot, or *VENDOR UPDATE · RUN INSTALL* (EN/DA). One-time toasts after
  the splash: *VENDOR UPDATE FOUND · RUN INSTALL* and *V6.22 FAILED · BACK ON V6.21*.
- **Manufacturer-update notice in Meraki+** (deferred from 1a): a downloaded vendor update waiting for the next boot,
  or `demo.sh` that lost the gesture line.
- `./install.sh status` shows the launcher, current / previous / trial release, the last rollback, this boot's
  fallback level and the healthy marker.
### Changed
- **Migration:** the first v6.21 install copies the running v6.17–v6.20 build into a release directory (the rollback
  target), installs the new version as a trial, writes the state file, and only then renames the launcher over
  `/new_customer/demo_v9` (after an on-display launcher selftest). Backups are untouched; `./revert.sh` restores the
  vendor program in slot B and removes `rel/` + `ota/`.
- **Gesture switcher:** recognises a release started by the launcher as Meraki+ (`rel/<name>/demo_v9`) and asks
  the launcher to try Meraki+ again even after this boot's stock fallback. An installed switcher is refreshed and the
  running one restarted by every install (also without `--gesture`).
- The UI finds its sound helper and sounds in its own release directory.
### Installer hardening (phase 1a, first released with this version)
#### Changed
- **Power-cut safe uploads:** every uploaded file is synced to flash **before** it is renamed into place (before, the
  sound helper, the WAVs, the switcher and `demo.sh` were renamed first and synced after).
- **SHA-256:** the installer pins SHA-256 next to md5 for every file it installs and checks both on the computer;
  on the display SHA-256 is checked too when its busybox has `sha256sum`. Releases carry `SHA256SUMS` (and still
  `MD5SUMS`) and now also `switcher`, `grab_shim.so` and the three WAVs.
- **60 s health check** instead of 5 s: the same Meraki+ process must keep running and the coffee machine's
  controller must be talking to it; otherwise the installer says `HEALTH CHECK FAILED` and points to `./revert.sh`.
- Free space is checked for updates too; temp files of an interrupted run are removed; old development builds are
  listed (and offered for removal interactively).
#### Added
- **Manufacturer-update detection** in `status` and `install`: a vendor update waiting for the next boot, slot B or
  `demo.sh` replaced, slot A changed, boot flag cleared. Re-running `install.sh` repairs it.

### Notes
- Tests: launcher watchdog model 32/32 (host + ARMv7 container), launcher power-cut replay 96 cut states, installer
  140/140 (16 scenarios) (incl. a power-cut replay of a whole migration at every sync point), UI self-test 569/569 checks EN + DA (also as a
  32-bit ARM binary), switcher self-test 55/55.
- `bin/`: new `merakiplus_boot`; `merakiplus`, `switcher`, `merakiplus_sim_arm` and the host SIM builds rebuilt (official
  zig 0.17.1); `merakiplus_snd`, `tinj_hold`, `keyinj`, `grab_shim.so` and `audio/` unchanged. Release assets now include
  the launcher, switcher, `grab_shim.so`, the WAVs, `SHA256SUMS` and `MD5SUMS`.
- Not yet verified on a machine: the rollback and power-cut tests on hardware need the boot flag cleared and
  user-performed power cuts (next hardware session, docs/ota-plan.md phase 1b).

## [6.20] — 2026-11-22
**Steam while you brew.** The controller has always been able to run a latched steam session during a brew (verified on
a real machine with the stock UI, [docs/concurrent-brew-steam.md §11](docs/concurrent-brew-steam.md#11-hardware-verification-2026-11-22--pass));
only Meraki+'s own start guard prevented it. No frame, limit or timing changed: the steam start is the stock one.
### Added
- **HOLD·STEAM on the brew screen** (*HOLD·DAMP* in Danish). While a brew runs and no steam does, the action row is
  STOP BREW (left) + HOLD·STEAM (right). Hold it 650 ms to start steam on top of the brew; a tap only explains. Once
  steam runs, the slot is STOP STEAM. Each activity stops by itself (the shot by weight, the steam at the milk
  temperature) or with its own STOP.
### Changed
- **The activity guard allows a steam start while a brew is the only activity** (pre-infusion or extraction; no steam,
  grind or hot water running; word 24 = 0; no error; nothing in transit). Everything else stays blocked: steam during
  grind or hot water, any start during steam, and grind / brew / water during anything. A brew start during steam is
  not offered (the controller would accept it). No extra power or thermal guard in the UI: the controller runs only one
  heater at a time and keeps the steam heater off during a shot until the steam boiler is 10 °C below its target.
- During a brew STOP BREW is the left-hand 152 px pill (it was the single 216 px pill).
### Notes
- Self-test: new section *v6.20 steam during a brew* (10 checks); six older checks tap STOP BREW in its new place.
  555 checks EN + DA (also as a 32-bit ARM binary). 10 / 10 mutants caught (dev workspace).
- Simulator: the sim now accepts a brew start during steam and models the controller's heater rule during brew + steam
  (`sim/selftest.py` 195/0). Scenarios: `concurrent_brew_steam` (rewritten: a real UI start, 37 checks),
  `concurrent_brew_steam_stops` (35) and `concurrent_steam_blocked` (23), new; all fail against v6.19.
- `bin/`: `merakiplus` `6c0b4cd1…`, `merakiplus_sim_arm` `70bf2555…` and the host SIM builds rebuilt (official zig
  0.17.1); `merakiplus_snd`, `switcher`, `tinj_hold`, `keyinj`, `grab_shim.so` and `audio/` unchanged.
- **Verified on a machine** (after the release): HOLD·STEAM during a brew → both ran, the shot stopped by weight and
  the steam at 65 °C; STOP STEAM mid-brew → the shot carried on
  ([docs/concurrent-brew-steam.md §12](docs/concurrent-brew-steam.md#12-implementation-v620)).

## [6.19] — 2026-11-21
Two sound changes from user feedback. Display and audio only — no UART frame, guard, limit, timing, setting or helper
changed (`bin/merakiplus_snd` is byte-identical to v6.18.1).
### Changed
- **No ready tones at a power-on with hot boilers.** Switching on (or waking) a machine whose boilers are still hot
  played the jingle and both ready tones back-to-back. Now each boiler's ready latch is initialized from its state at
  the power-on: a boiler already at heat stage 100 counts as announced, so **only the jingle plays**. A ready tone now
  always means a real cold → hot transition during the session. The decision uses the last sample of a 1.5 s window
  after the power-on (words 62/63 are polled every 200 ms), so stale values right after a power-on or a wake do not
  count. Re-arming after real cooling, the per-boiler READY TONE setting, mute, OFF/sleep silence and skip-during-activity
  are unchanged. Details: [docs/audio.md §2.6](docs/audio.md#26-power-on-with-hot-boilers-v619).
- **Nicer sounds.** `tools/gen_audio.py` now synthesizes struck-instrument timbres instead of sine beeps: modal
  marimba (1 : 3.9 : 9.2) and glockenspiel (1 : 2.76 : 5.40) partials with mallet attack and damped release, a soft FM
  bell layer and a small Schroeder room. Start jingle = warm marimba + bell arpeggio G4-C5-E5-G5 → C6 (1.4 s); brew
  boiler = low marimba double note G4 → D5 (0.8 s); steam boiler = glockenspiel triple pip E6 G#6 B6 (0.75 s). Still
  our own, stdlib-only, 16 kHz mono; ~95 KB together (was ~68 KB). One sound theme (no theme selector).
### Notes
- Self-test: new section *v6.19 boot-already-hot* (8 checks: boot hot → jingle only; cold → hot during the session →
  tone; mixed; stale samples; 3 × sleep → wake hot → no ready tone; long sleep → tones again); the v6.18 sleep/wake and
  OFF → on checks now expect the jingle only. 545 checks EN + DA (also as a 32-bit ARM binary).
- Simulator: new scenarios `audio_boot_hot_no_ready` and `audio_cold_to_hot_ready`; `audio_power_cycle` now expects
  the jingle only (all three fail against the v6.18.1 build, as they should).
- `audio/` md5: `start.wav` `a03cb807d1cdb629b0614fdb740ec71d`, `ready_extract.wav` `4e7e24f18a80ee2f237e2f5ed220afbe`, `ready_steam.wav` `483d57ef122dc9929b004441fe01bc44` (`AUDIO_MD5`).
- `bin/`: `merakiplus` `e654f668…`, `merakiplus_sim_arm` `8624e302…` and the host SIM builds rebuilt (official zig 0.17.1);
  `merakiplus_snd`, `switcher`, `tinj_hold`, `keyinj`, `grab_shim.so` unchanged.
- **Not yet verified on a machine**: the new sounds need a listen on the real speaker and a power-on with hot boilers
  (docs/audio.md §3.5, steps 3 and 5). Update: run the installer again (`./install.sh`).

## [6.18.1] — 2026-11-21
Fix: **every Meraki+ sound was silent on a real machine** (start jingle, both ready tones, the SAVE test tone). Sound
helper only — no UART frame, guard, limit, timing or sound rule changed.
### Fixed
- **`bin/merakiplus_snd` could not load the display's MI libraries**: `merakiplus_snd --check` on the machine printed
  `dlopen: /lib/libmi_common.so: undefined symbol: sem_post` and exited 4. The display's `libmi_common.so` uses
  `sem_*` / `pthread_*` functions that glibc 2.28 has only in `libpthread.so.0`, without listing it as a dependency;
  the stock UI links libpthread, the v6.18 helper did not (`-ldl` only). The helper now puts `libpthread.so.0` into the
  global scope with `dlopen(RTLD_NOW | RTLD_GLOBAL)` before `libmi_common.so` (WAV and MP3 paths), and is also linked
  against it (DT_NEEDED). `--check` reports `MI_SYS + MI_AO ok (sem_post global)`.
  Details and the hardware findings: [docs/audio.md §3](docs/audio.md#3-hardware-check-and-the-v6181-fix).
### Hardware findings (2026-11-21)
- With the v6.18 helper started with `LD_PRELOAD=/lib/libpthread.so.0` the tones **play from the speaker**: the MI_AO path
  works and the speaker amplifier needs **no extra enable pin** beyond what `demo.sh` sets at boot. Checked with Meraki+
  as the only UI process; playback while a paused stock UI holds the MI layer is still untested.
### Notes
- `tests/hygiene.py` now fails if the helper lacks the `libpthread.so.0` dependency or stops loading it first.
- The v6.18 ARM-container check had used a stand-in `libmi_common.so`; it now runs the helper with byte-exact copies of
  the display's own glibc 2.28 and MI libraries (and its own loader), no LD_PRELOAD: v6.18 helper → exit 4 (`sem_post`),
  v6.18.1 helper → exit 0.
- `bin/`: `merakiplus_snd` `a7659c17…` (was `161edd2c…`); `merakiplus` `cc8c5fb9…`, `merakiplus_sim_arm` `ad29bce0…` and
  the host SIM builds changed only in the version string (V6.18.1). `switcher`, `tinj_hold`, `keyinj`, `grab_shim.so` and
  `audio/` are unchanged. All built with the official zig 0.17.1.
- Update: run the installer again (`./install.sh`); it replaces the helper (md5-gated) and the UI.

## [6.18] — 2026-11-21
Audio feedback: a start jingle and **one ready tone per boiler**. The stock audio path was reversed first:
[docs/audio.md](docs/audio.md). **Display and audio only** — no UART frame, guard, limit or timing changed.
### Added
- **Start jingle** once per power-on (button off → on, sleep → wake, or the first start after the display boots).
  Stock plays the audio track of `video/power.mp4` on its logo page.
- **A different tone per boiler**: one when the **brew boiler** is ready, another when the **steam boiler** is — so you
  can hear which one is hot. Stock plays a single *preheatCompele.mp3* once **both** are. The signal is the controller's
  own heat stage (words 62/63 = 100), the same one stock uses.
- Once per power-on; **re-armed only after the boiler has really cooled** (stage ≤ 30 or 15 °C below its ready point),
  so a shot or a steam session never re-triggers it. Silent while off or asleep; a tone that comes due while
  something runs is dropped, as stock drops sounds during its animations. A link glitch is not a power cycle.
- **SYSTEM › DISPLAY · SOUND** (the section was DISPLAY): **SOUND** off / on / stock sounds (the display's own mp3s,
  if present — never shipped), **READY TONE** off / brew boiler / steam boiler / both boilers, and **VOLUME** (config
  `volume`, moved here from STOCK UI because it now sets Meraki+'s sounds too; capped at 70 like stock, 0 = mute).
  SOUND and READY TONE live in Meraki+'s own file `/new_customer/merakiplus/sound`. SAVE plays a short test tone.
- **DIAGNOSTICS › SOUND**: mode · volume and the last sound with its outcome (*STEAM · PLAYED*, *BREW · SKIPPED*, …).
- **Our own sounds** in `audio/` (`start.wav`, `ready_extract.wav`, `ready_steam.wav`; 16 kHz mono, ~68 KB),
  synthesized by `tools/gen_audio.py` (stdlib only). No vendor audio is in the repository; `tests/hygiene.py`
  rejects any other audio/video file.
- **`bin/merakiplus_snd`** (8 KB, `src/merakiplus_snd.c`): plays one sound through the display's own
  `libmi_ao.so` with exactly the MI_AO calls and parameters of the stock player `libhvplayer.so` (48 kHz, 16 bit,
  6 × 2048 frames, the stock volume → dB curve). It is linked against the display's glibc and loads the vendor
  libraries at run time. The installer now also installs it and the three sounds (md5-gated) and revert removes them.
- Simulator: words 62/63 follow the controller's stage rules once the new `boilers` event switches the heat model on;
  state JSON `audio`; scenarios `audio_boiler_ready`, `audio_muted`, `audio_power_cycle`, `audio_sound_off`; the play
  viewer shows the audio log. Runner keys `sim.init_events` and `sandbox_files` (additive).
- Self-test section *v6.18 sound* (27 checks) + a host self-test of the helper against a mock MI_AO (14 checks).
  Meraki+ never signals the helper (it still contains no `kill()`): the helper ends itself after 8 s.
### Changed
- `docs/registermap.md`: words 62/63 are the boilers' **heat stage** (0/30/60/100), not a heating power.
### Notes
- `bin/`: `merakiplus` `3f02369b…`, `merakiplus_sim_arm` `d2266f86…`, the host SIM builds and the new
  `merakiplus_snd` `161edd2c…`. **All reproducible files are now built with the official zig 0.17.1 release**
  (the toolchain CI installs): the v6.17 files had been built with Homebrew's zig, which writes its own name into
  the ELF `.comment` section — same code, different md5 — so CI's new drift check had failed since it was added.
  `switcher` (`f2b95b16…`), `tinj_hold` and `keyinj` therefore changed in `.comment` only; `grab_shim.so` is unchanged.
  `tests/check_bins.py` now names each mismatch, `tests/hygiene.py` rejects Homebrew-built files in `bin/`, and
  `./build.sh` warns when it runs with a Homebrew zig.
- Verified locally: UI self-test 537/0 EN + DA (also as a 32-bit ARM binary), 9/9 mutation probes caught by the new
  section, simulator self-test 192/0, full E2E 43/43 scenarios (1126/1126 checks) in EN and in DA, installer tests.
- **Not yet heard on a machine** (install deferred). The helper resolves every MI symbol against the display's real
  `libmi_sys.so` / `libmi_ao.so` in a 32-bit ARM container; the speaker path itself is pending a hardware check
  ([docs/audio.md](docs/audio.md#3-hardware-check-and-the-v6181-fix)).

## [6.17] — 2026-11-20
A UX audit of v6.16 and the redesign it led to (the resulting page map: [docs/ui-guide.md §3](docs/ui-guide.md)).
**Display and navigation only** — no UART frame, guard, limit or timing changed.
### Changed
- **One page per function instead of settings lists.** Tap the grind / brew / water / steam icon on HOME
  to open that function's page: a live line (*BOILER 92.4° · GROUP 70°*, *ON THE SCALE 0.0 G*, …), **its own
  settings** as rows, and a labelled **HOLD TO START**. The three flat lists (BREW · STEAM·WATER · SYSTEM,
  31 rows) and the five-page swipe carousel are gone. Holding an icon still starts directly.
- **The icons say what they will do:** each carries its target underneath (*18.5 G · 36 G · 40 G · 65°*).
  A tap used to answer "HOLD THE BUTTON TO START"; now it opens the page that shows the hold.
- **SYSTEM (the gear) is five rows:** four sections — DISPLAY, CLOCK, SCHEDULE, STOCK UI — that open in
  place (one at a time, with a summary on the closed header: language, time, next pre-heat) and the
  **DIAGNOSTICS** entry with the machine's status. Everything that only matters to the stock UI (BOOT UI,
  SWITCH TO ORIGINAL NOW, VOLUME, STOCK LANG., WATER SHORTCUT, CLEANING REMINDER, AUTO TIME, PAUSE TIME) is
  together under STOCK UI.
- **DIAGNOSTICS is no longer a top-level page.** It opens from SYSTEM — or by tapping HOME's error /
  offline line, which now reads *CODE E2 · TAP FOR DETAILS*.
- **One way back:** the chevron at the top of every page and editor (the whole header is the target), or
  swipe right. No page dots, no invisible edge zones; HOME reacts to no swipe.
- **STOP is the biggest thing under the numbers:** 216 × 54 px (was 160 × 44), bright red with white text
  (4.0 : 1 against the background, was 1.9 : 1); two buttons 152 px wide in the larger font.
- **While something runs, the UI is on HOME.** A function's page is never left on screen during an
  activity (started there, on the machine or by the wand) — HOME is the one live view, where STOP is.
- **Less text.** No footer lines under the editors (*CONTROLLER NOW + CONFIG*, *STOCK UI: AFTER RESTART*,
  file paths); no *SAVED VALUE*; the target during an activity is said once and larger (*STOPS AT 36.0 G*
  instead of *IN THE CUP · TARGET 36.0 G* + *AUTO-STOP AT 36.0 G · OR STOP*); *≈BAR* instead of *≈BAR EST.*;
  one hint line on HOME instead of two; *SAVED · ACTIVE NOW* / *SAVED* instead of the config-file toasts; the
  notes no longer say *CONFIG ONLY* / *CMD8*. 25 string ids removed, 11 added; user-facing text −11 %.
- The read-only WATER SENSOR row is now the WATER page's live line.
### Added
- Editors with a long range show *HOLD - OR + TO GO FAST* while the value is untouched.
- A page's live line turns amber and names the reason when a start is blocked (*NO CONNECTION*,
  *GRIND = TIME · USE STOCK UI*, *CONFIG OUT OF SPEC · FIX FIRST*, …).
- Self-test section *v6.17 IA consolidation* (23 checks): every one of the 29 parameters is on exactly one
  page and its editor opens by real taps from HOME (≤ 3 taps) and closes the same way; HOLD TO START
  queues byte for byte the same frames as the icon hold; an activity started while a page is open brings
  HOME back; STOP size and contrast; no text below an editor's buttons; no *CONFIG ONLY* / *CMD8* /
  *· OR STOP* / *EST.* in any user-facing string.
- E2E scenarios `ia_navigation` (real taps through every level, no frame and no config write),
  `feature_page_start` (a brew started from the BREW page runs exactly like the `brew` scenario) and
  `activity_takes_home`.
- SIM contract (additive, `sim/CONTRACT.md` ADDENDUM v6.17): `tab` = home | grind | brew | water | steam |
  system | diag; `shown.live` / `shown.section`; `page` by those names; `layout` targets `gear`, `back`,
  `start`, `sec_*`, `diag` (the `edge_left` / `edge_right` targets are gone). The `page` keys are unchanged.
### Notes
- `bin/`: `merakiplus` `532e4bd5…`, `merakiplus_sim_arm` `dcb74a94…` and the host SIM builds rebuilt;
  `switcher`, `grab_shim.so`, `tinj_hold` and `keyinj` are byte-identical. **Not yet verified on a
  machine** (install deferred). What that leaves open is listed in §7 of the audit.

## [6.16, rebrand] — 2026-11-19
Same UI version (V6.16); rebuilt binaries. Pure rename + migration: control logic, UART frames,
thresholds and the EN/DA UI texts are unchanged except for the displayed file paths.
### Changed
- **One technical identifier: `merakiplus`.** The former internal code name is gone from the repository.
  Source `src/merakiplus.c`; binaries `bin/merakiplus`, `bin/merakiplus_sim_arm`,
  `bin/merakiplus_sim-linux-x86_64`, `bin/merakiplus_sim-macos-arm64`; install directory
  `/new_customer/merakiplus/` (backups, state, gesture switcher, `lang`, `schedule`, `cfgbak/`); environment
  variables `MERAKIPLUS_*`; build macros `-DMERAKIPLUS_SIM` / `-DMERAKIPLUS_PREVIEW`; `--is-merakiplus`;
  binary marker `@(#)merakiplus `; logs `/tmp/merakiplus_net.log`, `/tmp/merakiplus_boot.log`; console
  prefix `== merakiplus:`. The product name on screen stays **Meraki+**; the process stays `demo_v9`
  (vendor watchdog contract).
- On screen only the displayed paths change (`merakiplus/lang`, `merakiplus/schedule`); the schedule
  footer reads `MERAKI+ · merakiplus/schedule` (without ONLY/KUN, so the longer path fits). A frame-by-frame
  comparison of all 180 previews (EN + DA) against the pre-rename build differs only on those screens.
### Added
- **Migration of earlier installs** in `./install.sh` and `./revert.sh`: the old install directory is
  moved to `/new_customer/merakiplus/` (same filesystem, atomic; merged without overwriting if both
  exist), the old staged binary is dropped, a developer `run.sh` is rewritten, the `demo.sh` guard line
  is rewritten by install (removed by revert, which still restores `demo.sh` byte-identically), and older
  Meraki+ builds are recognised by their old marker. All legacy names live in one block of
  `tools/merakiplus.py` marked *legacy migration only*; `tests/hygiene.py` fails if the old identifier
  appears anywhere else (file names, text or binaries). `tests/test_installer.py` covers upgrade, revert,
  dry-run and purge of a pre-rename install.
- `bin/`: `merakiplus` `737db9b9…`, `merakiplus_sim_arm` `9c3f1fdb…` and `switcher` `a5e0128b…` rebuilt
  (renamed strings only); `grab_shim.so`, `tinj_hold` and `keyinj` are byte-identical to before.
  **Not yet verified on a machine** — an installed device migrates at its next `./install.sh`.

## [6.16] — 2026-11-19
### Fixed
- **TIME FORMAT was inverted relative to the stock UI.** The stock `update_time` (0xD5944) XORs the
  `timemode` flag with 1 before testing it, which the v6.1 analysis missed: **`timemode = 1` is 24-hour,
  `0` is 12-hour (A.M./P.M.)**. The row now shows 24-HOUR for 1, and SAVE writes the value the stock UI
  expects. See [docs/time-scheduling.md](docs/time-scheduling.md).
- The cmd8 frame's date/time is the stock UI's **local** time (UTC + time zone + DST); v6.14 sent the
  display's UTC clock.
### Added
- **Clock**: HOME's top line shows the local time (the display's system clock + the stock UI's time zone
  table + daylight saving when `sumtime` is on) in the stock format (`16:35` / `04:35 P.M.`); DIAGNOSTICS
  has a new *TIME · SCHEDULE* block (local time, zone + DST, auto off, last alarm sent, next pre-heat).
  Meraki+ never sets the clock; an unset clock shows the wordmark and arms no alarm.
- **Planned pre-heat**: *SYSTEM → PRE-HEAT / PRE-HEAT AT / REPEAT* (once, every day, Mon–Fri, Sat–Sun).
  The next occurrence is sent as the controller's wake alarm in the power-off cmd8 frame exactly as the
  stock UI does (`performSleepActions` → `powerOffSend(day, hour, minute)`); the controller's sleep task
  wakes and heats at that time. Additionally the alarm is pre-armed with the same frame while the machine
  is on (so a power-off Meraki+ does not see still wakes it) and re-armed after every wake / MCU restart;
  switching the schedule off sends 0/0/0. A one-time pre-heat switches itself off after use. HOME shows the
  next pre-heat.
- **Optional auto off** (*SYSTEM → AUTO OFF*: off / 15 / 20 / 30 / 60 min, default off): the stock power-off
  sequence after that long without touch, button or activity, with a warning 30 s before.
- The schedule and auto off are stored in Meraki+'s own file `/new_customer/merakiplus/schedule`; `config.json`
  is written only by the existing TIME FORMAT / DAYLIGHT SAVING rows. TIME ZONE (still locked) shows the
  stock label and place names.
- Simulator: scenarios `time_display`, `timemode_stock_parity`, `schedule_prewarm` (alarm wake end to end),
  scenario keys `ui_env` / `ui_only`, expect kind `state`, exact-alarm `time_sync_seen`; the sim's MCU now
  clears the cmd8 alarm on a CPU reset (as the firmware's RAM does).
### Changed
- `bin/`: `merakiplus` is now **V6.16**; `merakiplus_sim_arm` and the host SIM builds rebuilt with it; `switcher`,
  `tinj_hold`, `keyinj` and `grab_shim.so` unchanged. Not yet verified on a machine.

## [6.15] — 2026-11-19
### Fixed
- **The HOME graph resets when an activity starts.** Starting a grind, brew or hot water tares the
  weight to 0, but the graph's 40 s window still held the history from before the start — e.g. a
  200–300 g cup placed on the scale — so the y-autoscale was set by the cup step and the 0 → 36 g curve
  looked flat. The graph (pressure, weight and milk series, and the chart filters) now starts over on
  the idle → active transition and scales to the activity. A concurrent activity (steam/wand flush
  during a brew or grind) does not clear it, and a link gap does not count as idle. Within 1.5 s of the
  start a late tare or late weight-source latch re-anchors the curve once. Display only — regs, control,
  auto-stop and thresholds are unchanged; DIAGNOSTICS → GRAPH = RAW still shows raw values.
  See [docs/calibration.md §14.7](docs/calibration.md#147-the-graph-starts-over-when-an-activity-starts-v615).
- Full E2E gate: the replay scenarios now start the recording relative to the UI's clock instead of
  the simulator's process start, and the runner's event clock and the simulator's log times are
  re-based on the UI's clock origin, so the timing windows no longer drift on a busy CI runner.
### Added
- Simulator: scenario `graph_reset` (a cup at rest, then a brew with a wand flush) and the E2E expect kind
  `chart` (asserts the SIM build's `state.chart`, which now also reports `buf`, `w_max`, `w_top`,
  `resets`, `reanchors`, `act_ms`).
### Changed
- Source comments, developer console/log output, simulator tooling and scenario descriptions are now
  English (the bilingual EN/DA UI string table is unchanged). Switcher log lines are English
  (`GESTURE TRIGGERED`, `switch A→B DONE`); merakiplus's DIAGNOSTICS still recognises the old Danish lines.
- `bin/`: plain `./build.sh` builds of these sources (md5s in `bin/MD5SUMS`, `tools/merakiplus.py` and
  `bin/README.md`): `merakiplus` is now **V6.15**; `merakiplus_sim_arm` and the host SIM builds rebuilt with it;
  `switcher`, `tinj_hold` and `keyinj` rebuilt from the translated sources (unchanged by the graph fix);
  `grab_shim.so` is still the on-device-verified build. The new builds are not yet verified on a machine.

## [6.14] — 2026-11-18 — first public release
### Added
- **The physical power button**: the button node (k62091, `event1`) is read read-only; hold 1.5 s →
  the stock UI's power-off sequence (cmd8 time/alarm + word 0 = 0) byte for byte; TURNING OFF… /
  OFF / TURNING ON… screens; power-on sends PowerOn + awake as at boot. New DIAGNOSTICS block
  *POWER BUTTON*.
- **Public package**: `install.sh` / `revert.sh` (tools/merakiplus.py) with fingerprinting, md5
  gates, one-time backups, atomic install, activation without reboot, dry run and idempotency; mock
  display and installer tests; CI; documentation and disclaimer.
### Known limitation
- On the tested hardware the kernel/PMIC cuts the display's power after a ~0.8 s button hold, and the
  controller's sleep turns the display off ~8 ms after the power-off frame. Power off = power loss for
  the display, power on = cold boot (see [docs/power.md](docs/power.md)).

## [6.13] — 2026-11-18
- **Manual STOP for WATER, BREW and GRIND** (previously steam only). Stop frames reverse-engineered
  from the MCU firmware and cross-checked against the stock UI; feedback toasts (stopping… / stopped /
  no reply / not confirmed).

## [6.12] — 2026-11-18
- **Gesture switcher**: a single center hold ≥ 5 s (radius 40 px) in the stock UI switches to Meraki+
  without a reboot (previously: 3 × corner hold). Grab bypass (`grab_shim.so`, only in the stock
  process), automatic touch range, fallback gesture `SWITCHER_GESTURE=corner`.

## [6.11] — 2026-11-17
- **UX review**: plain language (no word numbers in user-facing text), better contrast, start hint,
  gear icon for settings, close chevron and swipe-down to cancel, swipe guard, DIAGNOSTICS grouped.

## [6.10] — 2026-11-17
- **Pressure as a ≈bar estimate** instead of "uncalibrated": linear anchor (pre-infusion 358 raw =
  config `preInfusionPressure`); pulses > 20 bar are shown as *PULSE*. See
  [docs/calibration.md](docs/calibration.md).

## [6.9] — 2026-11-17
- **Calm graph and stable weight**: median-3 + EMA, pulse gate, p90 scale, stable weight source
  (latch), weight dead band ±0.25 g. Display only — control logic uses raw values.

## [6.8] — 2026-11-17
- REVERT button removed from HOME (developer safeguard); the way back is
  *SYSTEM → SWITCH TO ORIGINAL NOW*.

## [6.7] — 2026-11-17
- **Network guard**: Wi-Fi is brought up at boot from slot B (the stock UI used to do it itself) and
  healed automatically; the password is never logged. Word 113 included in the boot push.

## [6.6] — 2026-11-17
- Phase logic based on a live recording (two steam paths, concurrent phases); **64-bit clock** (the
  32-bit clock wrapped after 24.86 days); config re-push when the controller restarts.

## [6.5] — 2026-11-17
- Meraki+ pushes the config to the controller at boot itself (also on the device); the RX parser can
  no longer stall (resync watchdog); new DIAGNOSTICS fields.

## [6.4] — 2026-11-17
- **SIM build and E2E**: the UI runs without hardware against a simulated controller; E2E suite green
  in English and Danish.

## [6.3] — 2026-11-17
- Product name **Meraki+**, splash and wordmark; all text in **English and Danish** (*UI LANGUAGE*).

## [6.2] — 2026-11-17
- **Boot slot integration**: *BOOT UI* (choose what starts) and *SWITCH TO ORIGINAL NOW* (runtime
  switch without a reboot); DIAGNOSTICS boot block.

## [6.1] — 2026-11-17
- **Settings parity**: limits, steps and labels aligned with the stock UI (address-proven), tiers,
  locked/estimated fields marked.

## [6.0] — 2026-11-16
- First v6: design for the round display (custom anti-aliased font, gauge, toasts, splash), 24
  settings with atomic `config.json` save + backup, GRIND/BREW/WATER/STEAM with hold-to-start, write
  queue with CRC + ACK + retransmit and frame policy, keep-awake fix (word 1 = 0), phases including
  steam/sleeping/error/offline.
