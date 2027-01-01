# Meraki+ — UI guide

The reference for what the Meraki+ UI shows and does: pages, touch zones, settings, the controller quirks it works
around, and the behaviour of each feature. It describes the current version, **V6.30** (`MERAKIPLUS_VERSION` in
`src/merakiplus.c`). Sections §3, §4, §4a, §18 and §19 are kept only in this file. For a short user guide, see
[README → Usage](../README.md#usage). Addresses in square brackets (e.g. `[0x12bcfc]`) refer to the place in the
original UI program where the limit was read (see [dev/PARITY.md](dev/PARITY.md)).

The UI is available in **English, Danish and German** (*SYSTEM → DISPLAY · SOUND → UI LANGUAGE*). This guide uses the English
labels. The German UI is selected as **Deutsch** and saves `de` in the same Meraki+ language file.
The stock UI keeps its separate language setting. Where a Danish label is useful for cross-reference with the developer notes, it is given in
parentheses.

## 3. Page map and touch

The UI has one root (HOME) and sheets. A feature page is *setup + start*; HOME is *now*: activities also start from the
machine (lever, wand, the pre-heat alarm), so whatever starts, however it starts, the same screen shows it and the same
button stops it. Rejected alternatives: feature pages in a swipe carousel (blind swiping, more pages), one SETTINGS page
with accordion sections (the settings end up away from the feature), and expandable settings on HOME (HOME must stay
readable from a metre away).

```
HOME ─ icon, tap ─► GRIND / BREW / WATER / STEAM   (live line · that feature's settings · START, a tap)
     ─ icon, hold ► starts the activity (650 ms)
     ─ weight on the scale, tap ► tare (§27)
     ─ pull down ─► SYSTEM ─ DISPLAY · SOUND · CLOCK · SCHEDULE · STOCK UI (sections, one open at a time)
     │                     ├ DIAGNOSTICS ─► DIAGNOSTICS
     │                     ├ UPDATES ─► CHECK NOW ─► the install view (OTA, §25)
     │                     └ CLEANING ─► START ─► move the lever ─► the back-flush cycle (§28)
     └ error / offline hint, tap ─► DIAGNOSTICS
```

**Open** by tapping the thing; **go back** with the chevron at the top of every page and editor (the
whole header is the target), or swipe right. There are no page dots, no edge zones and no page swipes.

| Page | Opened by | Contents |
|---|---|---|
| **HOME** | — (root) | clock (or the wordmark while the clock is not set) · phase chip (not for READY / HEATING UP) · gauge · hero number · sub-line · chart (40 s) / one hint line · 3 stats · the 4 activity icons **with their targets underneath** (grind dose, brew weight, water amount, milk temperature) — or the STOP button(s) while something runs · SYSTEM's handle at the top edge |
| **GRIND** | tap the bean icon | live line *ON THE SCALE 0.0 G* · GRIND DOSE (GRIND TIME in TIME mode, §30), GRIND MODE · **GRIND SIZE** ruler: the grinder's measured grind size (word 37, read-only) on a *COARSE … FINE* scale 1..30 (mirrored like the physical dial on the bean container: FINE / FIN right, COARSE / GROV left), or 0..40 when the machine's gear-40 point is calibrated (word 75 ≠ 0xFFFF and word 75 − word 65 ≥ 100); values outside the scale pin to its ends, the tab still shows the number; *--* and no marker without a connection · START |
| **BREW** | tap the cup icon | live line *BOILER 92.4° · GROUP 70°* · BREW WEIGHT (BREW TIME in TIME mode, §30), BREW TEMP, BREW MODE, PRE-INFUSION, PRE-INF. TIME, PRE-INF. PRESSURE, GROUP HEAD (4 in view, the list scrolls) · START |
| **WATER** | tap the drop icon | live line *WATER 99.9°* (word 40 — the "water sensor") · HOT WATER, WATER MODE · START. On a controller that cannot dose (≤ 5.1.2, version unknown, scale fault) there are no rows — *MANUAL HOT WATER · RUNS UNTIL YOU TAP STOP* + the reason (§21) |
| **STEAM** | tap the steam icon | live line *BOILER 130° · MILK 22.6°* · MILK TEMP, STEAM LEVEL · START |
| **SYSTEM** | pull down on HOME, or tap the handle at its top edge | *MERAKI+ V6.30* · four section headers with a summary (**DISPLAY · SOUND** *ENGLISH* · **CLOCK** *16:35* · **SCHEDULE** *06:30 / OFF* · **STOCK UI**) + the **DIAGNOSTICS** row (*OK* / the error code / *DOWN*) + the **UPDATES** row (§25). Closed: 6 rows, with UPDATES (and CLEANING) one short scroll below. A tap on a header opens it (and closes the other) |
| **DIAGNOSTICS** | SYSTEM's last row, or a tap on HOME's error / offline hint | STATUS, BOOT · SLOT · SWITCHER, NET, GRAPH (smooth / raw), POWER · WORD 51, RAW COUNTERS, POWER BUTTON, TIME · SCHEDULE, SOUND, ABOUT — scrolls vertically. Its chevron returns to where it was opened from |

A feature page's live line turns **amber and names the reason** when a start is not possible (*NO
CONNECTION*, *ERROR ACTIVE · START BLOCKED*, *CONFIG OUT OF SPEC · FIX
FIRST*, …); START is then dimmed. **While an activity runs, no feature page is shown**: started
from the page, on the machine or by the wand, the UI is on HOME, where the STOP button is. SYSTEM,
DIAGNOSTICS and an open editor stay.

Modal views: **splash** (boot), **stepper detail** (from a row) and the **system
action** (BOOT UI, switch confirmation, exit reminder; same geometry and button zones as the stepper
detail) as well as the last frame before a runtime switch. The stepper detail has no
footer lines; its status line shows *CHANGED · WAS …*, *SAVING…*, the zone's place names, or — on an
untouched editor with ≥ 20 steps — *HOLD - OR + TO GO FAST*.

**The splash** shows the machine itself — a front view in the cleaning guide's line style (`src/illus/machine.ill`, §28.1):
grinder, brew head with its display, steam column, the ribbed base — above *MERAKI+* and the version (e.g. *V6.30*); when
config.json could not be read, *· CONFIG MISSING* in amber. One motion, like the stock UI: the picture eases up 10 px while
it fades in, its display lights in crema, then the text fades in (settled after ~1.1 s); after 1.5 s the cross-fade to HOME.
Before: the bean icon, the wordmark, *ADVANCED BREWING INTERFACE* and *V6.x · CONFIG LOADED* inside a progress ring.

**The gauge is a scale, never a backdrop.** It shows only where it measures something: HOME while something runs, the
editor of a number (its value and the saved mark), and the cleaning timer. System views (BOOT UI, SWITCH, UPDATES, REMOTE
ACCESS, …) and choice editors (ON/OFF, a language, a mode) have no ring.

**HOME per phase** — the hero number and the gauge change meaning, so the most important value is
always the largest:

| Phase | Hero | Gauge | Stats |
|---|---|---|---|
| READY / HEATING UP | **the clock** (12 h: + *A.M.*/*P.M.*), label = the date (*WED 18 NOV* / *ONS 18. NOV*), sub-line *BREWS AT 92.0°* (HEATING UP: *HEATING TO 99.5° · BREWS AT 92.0°*); the small clock at the top steps aside. Clock not set: the wordmark. **Something on the scale** (≥ 2.0 g for 0.4 s): the weight, label *ON THE SCALE*, sub-line *TAP TO TARE* (§27) | **none** (§27) | group (42), brew boiler (40), steam (47) |
| ASLEEP / ERROR | brew boiler temp (word 40), label *BREW BOILER*, sub-line = the state / error | **none** (the gauge is shown only while something runs; at rest the icons' readiness rings carry the boiler state, §27) | group (42), brew boiler (40), steam (47) |
| GRINDING | dose weight (word 38) | weight / target, marker = target | time, current (58), grinder step (37) |
| PRE-INFUSION / EXTRACTION | **the shot time** since the brew start (pre-infusion included), label *TIME* / *TID*, sub-line *STOPS AT 36.0 G · 1:1.9* (the target is stated once; + the recipe's ratio, target ÷ dose — the shot's own grind, else GRIND DOSE). The hero is the time because the weight stops the shot by itself, and the time is what tells you to grind finer or coarser (issue #37) | weight / target, marker = target | **weight** (39, conditioned + dead band), **DROPS** (the time from the brew start to the first 0.3 g that stays in the cup for 0.5 s; *--* until then), flow in **g/s** (the slope of the cup weight over the chart's last ≥ 1 s; before: the flow meter's raw count, word 52) |
| HOT WATER | weight (39) | weight / target | time, flow (g/s), boiler |
| STEAM | milk temp (word 48) | 20–80 °C, marker = target | time, boiler (word 47), level |
| DONE (8 s) — a short wand purge | final value (a brew: the shot time stays the hero, sub-line *DOSE 18.0 G · 1:2.0* — or straight to its result, §24) | as for the activity | "DONE IN x S" (a brew: weight, drops, flow) |
| **SHOT RESULT** (after a brew; persistent, §24) | the shot time, frozen (label *TIME* / *TID*, S), chip *DONE · 16:34* + ✕ (issue #37) | yield / target, marker = target | weight (the yield), drops, brew temp — or *STEAM / WATER x S* in the third field |
| **GRIND RESULT** (persistent, §24) | the dose on the grind scale (word 38), frozen (label *DOSE*) | weight / target, marker = target | time, target, grind size |
| **WATER RESULT** (persistent, §24) | the dispensed weight, frozen (label *IN THE CUP*) | weight / target (manual: no marker) | time, target (or *MAN.*), boiler |
| **STEAM RESULT** (persistent, §24) | the milk temp, frozen | 20–80 °C, marker = target | time, boiler, level |

**No pressure figure (issue #22):** v6.10–v6.28 showed word 51 scaled to *≈BAR*. Word 51 is the controller's
metered **electrical power** in 0.1 W for the whole machine, not a pressure, and it barely moves at full pump drive,
so it says nothing about the puck. A brew now shows what the machine does measure: the cup's weight, **DROPS**
and **FLOW** (g/s). The chart is the flow area + the weight line, with a dashed tick where pre-infusion ended.
The power is under DIAGNOSTICS → POWER · WORD 51 ([registermap.md](registermap.md)).

**Touch zones** (for testing; pixel coordinates):

| Element | Zone | Gesture |
|---|---|---|
| GRIND / BREW / WATER / STEAM (HOME, idle) | circles r=30 around (150 / 210 / 270 / 330, 372); the target text is at y 405 | **tap** = open the feature's page · **hold ≥ 650 ms** = start (no hold ring — the finger covers it; the screen switches to STOP when the start is accepted). Blocked while that feature's boiler heats (§27) |
| ✕ on the shot / steam result (HOME, §24) | circle r=22 (44 px) around the ✕ right of the chip, y = 90 | tap = dismiss → the live HOME |
| STOP (HOME, while something runs) | one button: 124..356 × 316..376 (232 × 60 px; pill 216 × 46 at y 322) · two buttons (main activity + latched steam): 80..240 and 240..400 × 316..376 (pills 145 × 46, 12 px apart) — inside the gauge's inner ring (v6.17–v6.27: y 342..402, pills × 54, which reached into the weight ring and ticks) | tap |
| SYSTEM's handle (HOME, top edge) | 184..295 × 0..47 (112 × 48 px; not while the dock holds STOP) | tap = SYSTEM (no frame). A pull down anywhere on HOME above the icons (started at y < 332) brings SYSTEM down with the finger; let go past half way (or thrown) it opens, else it goes back up. Before: a gear at the bottom (y 448) |
| SYSTEM's handle (SYSTEM, bottom edge) | 184..295 × 406..479 | tap = back to HOME. SYSTEM pushed up from here or from its header goes back up with the finger; pulling it down does nothing |
| Error / offline hint (HOME, only in those two states) | 88..392 × 236..294 | tap = DIAGNOSTICS |
| **Page header** (every page but HOME) | 160..319 × 14..79 (160 × 66 px: chevron + title) | tap = back · pull down = back: the page moves down with the finger over the screen it returns to (SYSTEM: push up instead) |
| Swipe right (every page and editor but HOME) | anywhere, not started on −/+; ≥ 60 px, started horizontally (axis lock in the first 14 px), ≤ ~30° skew | back: the view moves right with the finger over the screen it returns to; let go short of half way, or with the drag more than ~30° off, and it comes back (an editor keeps its unsaved value). A swipe left does nothing; HOME's only drag is SYSTEM's pull down |
| List row k | x 64..416, y center 121 + 58·k − scroll (feature pages: the list ends at y 342, SYSTEM at 394) | tap = the editor / open-close the section / the system action / DIAGNOSTICS; vertical drag scrolls |
| START (feature pages) | 116..363 × 344..403 (248 × 60 px; pill 232 × 48) | **tap** = start, on release (the UI returns to HOME). Opening the page was the deliberate step; HOME's icons and HOLD·STEAM keep the 650 ms hold. Before: HOLD TO START, a 650 ms hold (v6.17-v6.27). A drag that starts on it starts nothing · blocked = a toast with the reason · while the boiler heats the pill is an amber heating bar (*HEATING · 63 %*, §27) |
| BOOT UI / SWITCH TO ORIGINAL NOW | the first two rows of SYSTEM › STOCK UI | tap opens the system action |
| REMOVE MERAKI+ | the last row of SYSTEM › STOCK UI | tap opens the first of two questions (§33) |
| *UPDATING STOCK? TAP HERE FIRST* (SWITCH TO ORIGINAL NOW, only while BOOT UI = ORIGINAL) | 60..419 × 244..281 (the amber pill under the status line) | tap opens *UPDATING STOCK?*: set BOOT UI to MERAKI+ before switching, or a stock update replaces Meraki+ (issue #43); the footer suggests waiting until the update is confirmed on GitHub. Its SET BOOT UI opens BOOT UI with MERAKI+ picked; BACK / SAVE there, and BACK on the sheet, return to SWITCH, where the pill is gone once the flag is set |
| DIAGNOSTICS | the whole field y 86..394; the GRAPH pill 90..390 × 44 px high | vertical drag scrolls; tap on the pill = smooth / raw |
| Close chevron (detail + system view) | 196..283 × 34..79 (88 × 46 px) | tap = CANCEL / BACK |
| Swipe down (detail + system view) | anywhere, not started on −/+ | ≥ 70 px vertical, ≤ ~30° skew = CANCEL / BACK |
| − / + | circles r=42 around (84,184) / (396,184) | tap = one step; hold = repeat (170 → 90 → 45 ms, ×5 steps after ~28 repeats) |
| Two-value choice (OFF/ON, WEIGHT/TIME, AUTO/MANUAL, °F/°C, 12/24 H, ENGLISH/DANSK, BOOT UI) | two pills 62..233 and 246..417 × 150..217, instead of −/+ and the hero | tap = pick that value (the picked pill is filled); tapping the picked one again changes nothing. SAVE / CANCEL as in any editor |
| CANCEL / SAVE | 100..236 / 244..380 × 284..348 | tap |
| BACK (locked row / sensor) | 170..310 × 284..348 | tap; −/+ do not exist |

---

## 4. Settings table (what is actually implemented)

One table (`SET[]`) is the single source of truth for label, config field, word, limits, step and
status. All numbers are **raw config units** and inclusive. The **Status** column: **PROVEN** =
range and step are address-proven in PARITY.md §2 · **ESTIMATE** = min and step are proven, max is an
estimate · **LOCKED** = shown without an editor · **SENSOR** = read-only measured value.

The tables below keep the grouping of the spec (tier 1 espresso, tier 1 steam/water, config-only). The
page each row appears on: GRIND DOSE, GRIND MODE, GRIND TIME → **GRIND** · BREW WEIGHT, BREW TEMP, BREW MODE, BREW TIME, PRE-INFUSION,
PRE-INF. TIME, PRE-INF. PRESSURE, GROUP HEAD → **BREW** · HOT WATER, WATER MODE → **WATER** (the WATER SENSOR
is that page's live line, not a row) · MILK TEMP, STEAM LEVEL → **STEAM** · UI LANGUAGE, BRIGHTNESS, TEMP UNIT,
SOUND, READY TONE, VOLUME → **SYSTEM › DISPLAY · SOUND** (VOLUME sits here, not under STOCK UI, because it also sets
Meraki+'s sounds) · TIME FORMAT, DAYLIGHT SAVING, TIME ZONE → **SYSTEM › CLOCK** ·
PRE-HEAT, PRE-HEAT AT, REPEAT, AUTO OFF, SCREENSAVER, CLEANING REMINDER → **SYSTEM › SCHEDULE** · BOOT UI, SWITCH TO ORIGINAL NOW, STOCK LANG.,
WATER SHORTCUT, HIDE CLEAN GUIDE, AUTO TIME, PAUSE TIME, REMOVE MERAKI+ → **SYSTEM › STOCK UI** (what only the stock UI
reads, and the ways back to it).

### 4.1 Espresso (spec tier 1) — the GRIND and BREW pages
| Label | config field | Word | Write on SAVE | Min..max / step | Shown as | Status |
|---|---|---|---|---|---|---|
| GRIND DOSE | `autoGrindWeight` | 4 | sub4 len1 | 10..309 / 1 | 1.0–30.9 g | **PROVEN** [0xf4984] |
| GRIND MODE | `grindMode` | 2 | sub2 len1 | 1..2 | 1 WEIGHT / 2 TIME | **PROVEN** [0x122180] |
| GRIND TIME | — (own file `timing`) | 5 in the start frame (§30) | — | 20..590 / 1 | 2.0–59.0 s; in TIME mode it takes GRIND DOSE's row | Meraki+ |
| BREW WEIGHT | `autobrewWeight` | 23 | sub23 len1 | 100..990 / 10 | 10–99 g | **PROVEN** [0x12be5c] |
| BREW TEMP | `brewTemper` | 11 | sub11 len1 | 800..910 / 10 | 85.0–96.0 °C (**stored value + 5.0 °C**, see below) | **PROVEN** [0x12bcfc], [0x12c404] |
| BREW MODE | — (own file `timing`) | 13 + 23 in the start (§30) | — | 1..2 | 1 WEIGHT / 2 TIME | Meraki+ (stock has no brew by time) |
| BREW TIME | — (own file `timing`) | — | — | 50..590 / 1 | 5.0–59.0 s from the brew start, pre-infusion included; in TIME mode it takes BREW WEIGHT's row | Meraki+ |
| PRE-INFUSION | `preInfusionSwitch` | 112 high byte | sub112 len2 | 0..1 (+ MANUAL, AUTO in the file `timing`) | OFF / TIMED / MANUAL / AUTO (§33) | **PROVEN** [0x103858]; MANUAL, AUTO: Meraki+ |
| PRE-INF. TIME | `preInfusionTime` | 113 high byte | sub113 len1 | 5..15 / 1 (ceiling 60) | 5–15 s; not a row in MANUAL and AUTO (§33) | **ESTIMATE** (max) |
| PRE-INF. PRESSURE | `preInfusionPressure` | 112 low byte | sub112 len2 | 3..4 / 1 | 3–4 bar | **PROVEN** (MCU 0x1E10 only knows 3 and 4) |
| PAUSE TIME | `breakTime` | 113 low byte | — (no editor) | — | 5 s | **LOCKED** (no effect, §4.5) |
| GROUP HEAD | `headTemper` | 114 | sub114 len1 | 30..80 / 10 (ceiling 100) | 30–80 °C | **ESTIMATE** (max) |

**BREW TEMP is shown 5.0 °C above the stored value, like the stock UI (from v6.28).** The stock
brew-temperature page stores what its roller shows minus 5.0 °C and shows the stored value plus 5.0 °C; its roller is
85–96 °C, so `brewTemper` / word 11 is 800..910 and the stock default 870 reads 92 °C. Meraki+ does the same wherever the
set temperature is shown (the BREW TEMP row and editor, *BREWS AT …*, the shot result, the bean card); measured
temperatures (boiler, group) are shown as the controller reports them. Up to v6.27 Meraki+ showed the stored value
unchanged and accepted 850..960: the same setting read 5 °C lower than on the stock UI, a stock setting below 90 °C was
reported as *CONFIG OUT OF SPEC*, and 92.0–96.0 in Meraki+ sent 920..960, which the stock brew-temperature page cannot set. A value above
910 saved by such a version is now *OUT OF SPEC*: open BREW TEMP and pick a new value (96.0 is the highest).

### 4.2 Steam and hot water (spec tier 1) — the STEAM and WATER pages
| Label | config field | Word | Write on SAVE | Min..max / step | Shown as | Status |
|---|---|---|---|---|---|---|
| MILK TEMP | `AtuoSteamTarge` | 25 | sub25 len1 | 450..700 / 10 | 45.0–70.0 °C | **PROVEN** [0x12bf80] |
| STEAM LEVEL | `steamGears` | 14 | sub14 len1 | 1..4 / 1 | GENTLE / MILD / MEDIUM / STRONG | **PROVEN** [0xdd028] |
| HOT WATER | `autoHotWaterTarget` | 17 | sub17 len1 | 300..5000 / 100 | 30–500 g in steps of 10 g | **PROVEN** [0xfbf0c] |
| WATER MODE | `hotWaterMode` | (16/19 in the start block) | — config only | 1..2 | 1 AUTO / 2 MANUAL (MANUAL starts manual water, §21) | **PROVEN** [0x11344c] |
| WATER SENSOR | *(none)* | 40 (read-only) | — no write exists | — | live, e.g. 99.9 °C | **SENSOR** [0x112c9c] |

### 4.3 SYSTEM (config only — no MCU write)
| Label | config field | Min..max | Shown as | Spec tier | Status |
|---|---|---|---|---|---|
| **UI LANGUAGE** | *(none — its own file `/new_customer/merakiplus/lang`)* | 0..1 | ENGLISH / DANSK (endonyms) | — | merakiplus's own setting; **not** a spec parameter and not in `--dump-table` |
| BRIGHTNESS | `backlight` | 1..10 | live preview (PWM `duty = 100 − 7·v`) | 2 | **PROVEN** 0..10; **0 deliberately left out** (duty 100 = a dark screen the user cannot find their way back from) |
| VOLUME | `volume` | 0..100 | 0–100 | 2 | **PROVEN** for the slider; UI hint about the discrete selector (§4.4). Also Meraki+'s sound volume, capped at 70 like stock (0 = mute) — [audio.md](audio.md) |
| **SOUND** | *(none — its own file `/new_customer/merakiplus/sound`, `sound=`)* | 0..2 | OFF / ON / STOCK SOUNDS | — | merakiplus's own setting: the start jingle + ready tones; STOCK SOUNDS = the display's own `/customer/audio/*.mp3` if present |
| **READY TONE** | *(none — the same file, `ready=`)* | 0..3 | OFF / BREW BOILER / STEAM BOILER / BOTH BOILERS | — | merakiplus's own setting: which boiler announces itself (its own tone each) |
| TEMP UNIT | `Temperature` | 0..1 | 0 °F / 1 °C — also controls merakiplus's display | 2 | **PROVEN** |
| STOCK LANG. | `language` | 0..10 | 11 languages, Danish not among them (the names are shown in the UI language) | 2 | **PROVEN**; only controls the stock UI |
| WATER SHORTCUT | `hotWaterShortcut` | 0..1 | OFF / ON | 2 | **PROVEN** |
| DAYLIGHT SAVING | `sumtime` | 0..1 | OFF / ON | 2 | **PROVEN** |
| HIDE CLEAN GUIDE | `clearTip` | 0..1 | OFF / ON | 2 | **PROVEN** — the stock cleaning tutorial's "don't show next time" box, not a reminder (§28) |
| **CLEANING REMINDER** (§28) | *(none — its own file `/new_customer/merakiplus/clean`, `remind=`)* | 0..1 | OFF / ON | — | merakiplus's own setting, under SCHEDULE: the monthly *CLEANING IS DUE* line on HOME |
| TIME FORMAT | `timemode` | 0..1 | **0 = 12-HOUR / 1 = 24-HOUR** | 3 | **PROVEN** [`update_time` 0xD5944: `model[0x59]` is XORed with 1 at 0xD5970] |
| AUTO TIME | `Automatically` | 0..1 | OFF / ON | 3 | **PROVEN** |
| TIME ZONE | `timeZone` | — | `UTC+01:00` + place names | 3 | **LOCKED** (set in the stock UI) |
| PRE-HEAT · PRE-HEAT AT · REPEAT | *(none — `/new_customer/merakiplus/schedule`)* | off/on · 00:00–23:55 · once / every day / Mon–Fri / Sat–Sun | the next occurrence is sent as the controller's wake alarm | — | Meraki+'s own ([time-scheduling.md](time-scheduling.md)) |
| AUTO OFF | *(same file)* | off / 15 / 20 / 30 / 60 min (default 30) | power-off after that long without touch or activity | — | Meraki+'s own (stock: fixed 30 min); no file / no valid value → 30, explicit `autooff=0` stays off ([time-scheduling.md §5.1](time-scheduling.md#51-default-and-migration-v623)) |
| SCREENSAVER | *(same file, `saver=`)* | off / 2 / 5 / 10 / 15 min (default 10) | the dimmed sleeping machine after that long without touch or activity, with a ⏻ n MIN dream bubble (time to auto off) when auto off is on | — | Meraki+'s own (stock: fixed ~600 s); issue #53 ([time-scheduling.md §5.2](time-scheduling.md#52-screensaver-issue-53)) |

### 4.4 What is still estimated or locked
| Row | What is uncertain | How the UI shows it | Why it is justifiable |
|---|---|---|---|
| PRE-INF. TIME | the picker's number of options has not been mapped (PARITY §6.6); max 15 = the stock UI's own default | **`MAX = ESTIMATE`** in amber next to the range + `≈` in front of the value in the list | 5–15 s is harmless; the field is one byte |
| GROUP HEAD | the same picker anomaly; the spec's max of 80 is itself a cautious estimate | **`MAX = ESTIMATE`** + `≈` | E1 only triggers at > 110 °C; 80 is far below |
| VOLUME | the stock UI has two controls: a 0–100 slider (what merakiplus edits) and a discrete High/Medium/Low/Mute selector whose mapping has not been mapped | **`STEPS = ESTIMATE`** + `≈` (the note says *"MERAKI+ + STOCK UI SOUNDS"*) | config only, no MCU write |
| PAUSE TIME | max unknown — and the value has no effect | locked, amber note *"NO EFFECT · PRE-INF. TIME IS USED"* | §4.5 |
| TIME ZONE | the size and meaning of the index table | locked, *"SET IT IN THE STOCK UI"* | an invalid index could break the stock UI's time/DST logic |

**The estimate rule:** if the stock UI itself has saved a value above my estimated max (e.g.
`headTemper=90`), that is evidence that the picker reaches it, and the range is extended to that value
— but never above the ceiling (60 s / 100 °C). **Proven** limits are never extended.

**Verify online** (§11 M): count the picker's options for pre-inf. time/pressure/pause and group temp
in the stock UI, and correct `max` in the two SF_EST rows.

### 4.5 Deliberately removed, locked or not exposed
| Field | Decision | Rationale (spec) |
|---|---|---|
| hot water **temperature** | **live line on the WATER page**, not a setting | The stock UI has no setpoint: the temperature shown is the e-boiler's measured value (word 40, `hotWaterTemperUpdate` 0x112c9c). It is shown where you would look for it — at the top of the WATER page |
| `breakTime` | **locked**, the value is shown | The MCU recipe 0x1E10 copies `preInfusionTime` into the low byte of word113, and brew-ctl uses that byte as the pre-infusion length — the separate pause value is always replaced. An editor would be a button with no effect. The value is still packed into word113 lo, so the frames are identical to the stock UI's |
| `brewMode` | **removed** | vestigial: `get/setExtractModeValue` has 0 callers |
| `sleepMode`, `sleepModeSetting` | **removed** | no editor in the stock UI (the setters have 0 callers); sleep timing is hard-coded (~600 s screensaver / ~1800 s power-off). merakiplus keeps the machine awake itself (§7.1); its own AUTO OFF and SCREENSAVER rows are under SCHEDULE |
| `theme` | not exposed | the field does not exist in `config.json`, and `getTheme` has **0 callers** in `demo_v9` (only its definition) — a saved value would never be read. In addition, merakiplus never adds keys |
| `presetStore` / NFC | deferred | §9 |
| Wi-Fi (`ssid`, `password`, `wifionoff`) | *SYSTEM › WI-FI* (§31), not a settings row | a network is set in one step, not field by field; the same keys the stock UI writes |
| `init`, `patch`, version fields | not exposed | must not be touched / not user settings |
| calibration (words 26/27), reboot (word 30), drain (28/29), self-test (8) | not exposed **and** impossible to send | §7a |
| back-flush (word 20) | *SYSTEM › CLEANING*: the arm word only, with its own intent, only from that view | §28 |

### 4.6 Range guard (three layers)
1. **The stepper** clamps to the range and snaps to the step grid.
2. **SAVE** rejects anything outside the range; an activity start is blocked if a config value used in
   a cmd6 frame is out of spec or missing (*"CONFIG OUT OF SPEC · FIX FIRST"*).
3. **The frame policy** (§7a) rejects any frame with a word outside its range — even if layers 1–2
   should have a bug.

A config value outside a proven range can only occur if the file was changed outside the stock UI. It
is shown as it is, in red (a list row with a red tint, the detail with *"OUT OF SPEC · PICK A NEW
VALUE"*), and the first tap on −/+ brings it into range.

---

## 4a. Quirks from the spec — and what merakiplus does about them

| # | Quirk (PARITY) | Consequence in merakiplus |
|---|---|---|
| 1 | Hot water has no temperature setting; the display is word 40 | sensor row (§4.5) |
| 2 | `brewMode` vestigial | removed |
| 3 | `sleepMode`/`sleepModeSetting` without an editor, timing hard-coded | removed |
| 4 | word112 = `(switch<<8)\|pressure`, word113 = `(time<<8)\|pause`, word114 = `headTemper` in whole °C (MCU ×10) | `pack112`/`pack113` match exactly — tested for all combinations + 5 byte vectors (§10) |
| 5 | MCU 0x1E10 only handles pressures 3 and 4; other values are ignored | range 3..4; the frame policy rejects word112 with any other pressure |
| 6 | word13 = 60 (brew time limit, s) and word15 = 60 at boot; the controller does not change them (0x1E10 writes its pre-infusion targets to RAM, not to these words — PARITY §4) | merakiplus sends word13/15 = 60 as observed; only BREW MODE = TIME puts a backstop of 3..60 in word 13 for one brew (§30). The policy accepts 3..60 in words 5 and 13, only 60 in word 15 |
| 7 | `breakTime` is overwritten by the MCU | locked (§4.5). Before BREW, word113 is only compared on the **high byte**, otherwise the mirror (e.g. `0606` after a brew) would trigger an unnecessary re-sync every time |
| 8 | A boot push exists: `fuart_thread` sends `sub1 len30` + `sub112 len3` | the reload semantics are in §5 |
| 9 | Trigger words 3/6/9/26/27/30 must be 0 in normal blocks; word30 = 1 reboots the MCU | §7a |
| 10 | Steam does not require the physical wand switch: display steam starts 0.22 s after the write with the wand switch = 0 (live test). The wand switch alone gives a *flush* without auto-stop | *"STARTING STEAM…"*, then *STEAM·AUTO*; the wand alone = *STEAM·WAND* without a STOP button |
| 11 | Picker navigation is anomalous → number of options unknown | SF_EST + a visible hint (§4.4) |
| 12 | Volume: slider + discrete selector | hint (§4.4) |

**Two findings beyond the spec** (both verifiable in the stock display program `demo_v9`):
* **`timemode`: 1 = 24 h, 0 = 12 h.** `model_data_init` stores `timemode != 0` in model+0x59, and `update_time` [0xD5944] XORs that byte with 1
  (0xD5970) before the test: `timemode = 1` → `"%02d:%02d"`, `0` → `A.M./P.M.`. The stock switch is labelled
  "24-Hour Format" and is ON for 1. The factory config has 1 = a 24-hour clock. See [time-scheduling.md](time-scheduling.md).
* **`sumtime` is daylight saving time**, not "timer display" as the spec's label guesses: the accessor
  is called `getSumerTimeSwitchValue` [0xd2804]. v6's label DAYLIGHT SAVING (SOMMERTID) is kept.

---

## 18. Manual STOP (v6.13)

**Why:** hot water could not be stopped from the Meraki+ screen (user report). Only steam had a
STOP button; grind, brew and water only stopped at the target weight. All four activities now have a
STOP button. Auto-stop is unchanged — STOP is an addition.

### 18.1 Stop frames — byte for byte, with evidence

All three stop words were found in the MCU firmware (MEM03 V5.14, not in this repository) and cross-checked against the stock UI's
own stop calls (`demo_v9`, symbols preserved). The pattern is the same for all three: **the MCU's own auto-stop
writes exactly that word to 0**, and a manual write of the same word therefore hits exactly the same
code path.

| Activity | Stop frame (cmd6, CRC-16/MODBUS LE) | MCU firmware: what controls the activity | The MCU's own auto-stop | The stock UI's stop call | Bits cleared |
|---|---|---|---|---|---|
| **WATER** (auto, merakiplus's start) | `aa 55 06 10 01 00 00 c0 0f` — sub16 len1, word 16 = 0 | hot water ctl `0x1B8C`: `active = (word19 \| word16) != 0`, recomputed every round (`0x1C44..0x1C4E`); active → `work_sta \|= 0x20A` (`0x1C8A`) | weight stop `0x1C80`: writes word 16 = 0 | `hotWaterStartStop` `0x11468C`: mirror word 16 = 0, `usart_send(6,16,1)` | bit 3 always (`0x1C9A`); bits 1+9 when the boiler refill is idle (`[0x2000002B] == 9`, `0x1CA2`) |
| WATER (manual mode) | `aa 55 06 13 01 00 00 c0 4b` — sub19 len1, word 19 = 0 | the same (`word19 \| word16`) | — | `hotWaterStartStop` `0x114720`: `usart_send(6,19,1)` | as above |
| **BREW** | `aa 55 06 16 01 00 00 c0 87` — sub22 len1, word 22 = 0 | brew ctl `0x1E9C`: on every **change** of word 22, `running = (word22 != 0)` (`0x1F94..0x1FC6`) | weight stop `0x1F92`: writes word 22 = 0 | home `onClick` `0x109694`: mirror word 22 flipped to 0, `usart_send(6,5,18)` (the whole block) | bits 2+12 in the 1st round (`0x20C4`, `& 0xEFFB`), valve pulse on bit 2 after 10 rounds (`0x20D2`); bits 1+9 when the refill is idle (`0x20F0`) |
| **GRIND** | `aa 55 06 06 01 00 00 c4 47` — sub6 len1, word 6 = 0 | grind ctl `0x19C6`: the grinder runs while word 6 ≠ 0 (`0x1AA2`: `work_sta \|= 0x40`, otherwise `&= ~0x40`) | weight `0x1A68`, timeout `0x1A72`, error `0x1A3E`/`0x1A8C`: all `word 6 = 0` | home `onClick` `0x10928C`: mirror word 6 = 0, `usart_send(6,6,1)` (the start branch `0x109278` sends `sub3 len4`) | bit 6 |
| **STEAM** | `aa 55 06 18 08 00 00 8a 02 00 … 00 0c f7` — sub24 len8, word 24 = 0 | steam ctl `0x210E` | word 48 ≥ word 25 | — | bits 5+14 |

**Brew — why only word 22 and not the stock UI's whole block?** The stock UI sends `sub5 len18` with
the mirror's words 5..22, where only word 22 has changed; the other 17 words are the MCU's own polled
values. cmd6 is `memcpy` + ACK (`0x99C6`, no sub-specific logic), so for the MCU the only thing that
happens is that word 22 goes 1 → 0 — exactly what merakiplus's `sub22 len1` does. The narrow frame cannot
overwrite a recipe value with a stale mirror.

**Words 9 and 3 are not stop words.** Word 9 (brew/water) and word 3 (grind) are tare triggers that
the MCU consumes and resets within 10 ms of the start (`0x1ED2`, `0x19F2`). Writing them to 0 during
an activity does nothing. *([registermap.md](registermap.md) §2.2 calls word 6 "tare" and word 7 "run". The byte offsets
`6` = word 3 and `0xC` = word 6 (relative to word 0) show that word 3 is the tare trigger and word 6 the run
flag.)*

**Safe in the middle of a run?** Yes, for all three. The stock UI offers the same stop (the water,
brew and grind buttons are toggles), and the MCU runs the same stop path as at the target weight. For
brewing this also means the valve pulse afterwards (pressure relief).

**Known exception (not observed):** a brew started by the physical "e" switch (PA.15, the `0x1F52`
branch) runs with word 22 = 0. There, word 22 = 0 cannot stop the brew. merakiplus reports this honestly
as *"STOP NOT CONFIRMED · TRY AGAIN"* after 5 s. This path has never been seen on the machine.

### 18.2 The UI

* **The button** is in the same place and has the same style as STOP STEAM: the red pill in the action
  row. Pill 216 × 46 px at y 322, inside the gauge's inner ring (r 188.5), so nothing behind it shows through; touch area
  232 px wide, bright red with white text (≥ 4.5 : 1; the red is 4.0 : 1 against the background). The texts
  are *STOP WATER / STOP BREW / STOP GRIND* and *STOP VAND / STOP BRYG / STOP KVÆRN*. The button is
  shown while the activity's work_sta bits are set (`phase_main`). It is gone in the DONE view, and the
  valve pulse after a brew (`0105`) gives no button.
* **Two buttons:** if a main activity runs at the same time as latched steam (e.g. `5327` + word 24 =
  1), there are two buttons side by side: left = the main activity, right = STOP STEAM. Each has a
  touch area of 160 × 60 px and a pill of 145 × 46 px in F_S, 12 px apart. The wand/flush still has no STOP button.
* **HOLD·STEAM during a brew:** while a brew runs and no steam does, the right-hand slot is **HOLD·STEAM**
  (*HOLD·DAMP*; same size as the two STOP slots, outlined in the steam colour, filled while held). Holding it 650 ms starts
  latched steam on top of the brew (the same frame as the steam icon); a tap only explains. Once the controller latches,
  the slot is STOP STEAM. Dimmed when steam cannot start (error, a write in transit). See
  [concurrent-brew-steam.md §12](concurrent-brew-steam.md#12-implementation-v620).
* **Feedback:** a tap (activated on release, like all buttons) immediately shows the toast *"STOPPING
  WATER…"*. When the MCU has cleared the bits, *"WATER STOPPED"* (green) follows. If there is no ACK,
  not even after a retransmit, *"STOP: NO REPLY · TRY AGAIN"* (red) is shown. If the bits have not
  been cleared after 5 s, *"STOP NOT CONFIRMED · TRY AGAIN"* (yellow) is shown. An ACK alone does not
  count as confirmation. A new tap while the stop frame is waiting for an ACK does not queue another
  frame.
* **The sub-line** is the auto-stop expectation: *"STOPS AT 40.0 G"*; a brew adds the ratio, *"STOPS AT 36.0 G · 1:1.9"*.
* **Frame policy:** stop frames only contain zeros and go through the same gate and write queue as
  everything else (CRC + ACK wait + one retransmit). They require no intent and cannot start anything.
  `MERAKIPLUS_READONLY=1` sends nothing, and the toast says why.
* **SIM:** the state JSON has `stop: {btns, pending, last, req, ok, fail}`. The ctrl actions
  `grind_stop` / `brew_stop` / `water_stop` (and `steam_stop`) and the layout names
  `grind_stop` / `brew_stop` / `water_stop` / `steam_stop` are available in the SIM.

### 18.3 Verification

Locally: self-test checks, previews and spec alignment, mutation probes, SIM and E2E (quick).

**On-device:** no run is recorded in this repository. The procedure is test plan S in [dev/UI_v6.md](dev/UI_v6.md) §11.

## 19. The power button (v6.14)

> On the tested hardware the power button behaves as a hardware power switch: see
> [power.md](power.md). The section below describes the software implementation (which mirrors the
> stock UI byte for byte).

**The bug:** the physical power button did nothing while Meraki+ was running. merakiplus only opened the
touch node (`/dev/input/event0`, TECHWIN_TS). The button sits on a different input node:
`/dev/input/event1` = **k62091** (the GPIO key driver `k62091.ko`, "Handlers=kbd event1", EV=3 = SYN +
KEY, one key). merakiplus never read that node.

### 19.1 The stock semantics — reverse-engineered, with evidence

| What | The stock UI does | Evidence (address) | merakiplus |
|---|---|---|---|
| Which node | `open("/dev/input/event1", O_RDWR)` in its own thread — **no EVIOCGRAB**. For every `EV_KEY` (the code is not checked) `value` is stored (1 = down, 0 = released) | `app_powerKey_thread` 0x140AB4 (string 0x17BCEC); stored in app+0x15A8 | the k62091 node, read-only, **without a grab**. Selection: `MERAKIPLUS_KBD` → a node whose name contains `k62091` → the first node with EV_KEY and without EV_ABS → `/dev/input/event1`. All EV_KEY codes count as the button |
| When it powers off | `SleepRefresh` (lv_timer 100 ms): only when the second changes, e60 is incremented while the button is down. `dealPowerState(1)` powers off when e60 > 1 — i.e. the button held across **two second boundaries = 1.0–2.0 s**. A short press only wakes the stock UI's screensaver | `SleepRefresh` 0x149268 (timer 100 ms at 0x1354A8), e60 = 0x1E0E60, `dealPowerState` 0x14911C | **HOLD 1.5 s** (in the middle of the stock UI's window). Short press: wakes the screensaver (issue #53), as in the stock UI; otherwise nothing (counted on DIAGNOSTICS) |
| Blocking | While `isExtractionOrSteamSwitchOn()` is true, it does not count and does not power off: work_sta bit 12 (brew) or bit 14 (steam), mirror word 22 (brew active), 24 (steam) or 6 (grind). **Hot water does not block.** The stock UI NEVER stops an activity on power-off | `isExtractionOrSteamSwitchOn` 0x1481E0 (`GetMaichinState(0x1000/0x4000)`, words 22/24/6) | The same predicate (+ merakiplus's own start in progress for the three). Toast *STOP THE ACTIVITY FIRST · THEN OFF*. When the activity has ended, a **new full hold** powers off (the counter stands still, like e60). Hot water: power-off is sent, no stop frame |
| No connection | Only powers off if mirror word 0 ≠ 0 | 0x149210 | Only if the link is up and the controller has replied with word 0 ≠ 0. Otherwise toast *NO CONNECTION · CANNOT TURN OFF* — the button may be what just woke a sleeping controller. READ-ONLY: nothing |
| Power-off frames | `powerOff`: mirror word 0 = 0 → `performSleepActions` → `powerOffSend(0,0,0)` = **cmd8** (15 bytes) → `usleep(80000)` → `usart_send(6,0,2)` = **cmd6 sub0 len2 [word 0 = 0, word 1 = the mirror]** | `powerOff` 0x149074, `performSleepActions` 0x148324 (0x148F50, 0x14905C), `powerOffSend` 0x14700C, buffer `powerSendBuf` 0x1A6030 | Exactly that: `aa 55 08 <year lo> <year hi> <month 1-12> <day> <h> <m> <s> 00 00 00 <crc>` (example 2026-11-18 16:35:28: `aa 55 08 ea 07 0b 12 10 23 1c 00 00 00 cc df`), **≥ 80 ms** later `aa 55 06 00 02 00 00 00 00 56 94` (word 1 = 0 = awake, as merakiplus's keep-awake keeps it). The frame policy requires `I_POWEROFF`. Only this cmd6 can retry for [up to five seconds](time-scheduling.md). Activity cancels pending retries |
| cmd8's contents | year (u16), month (+1), day, hour, minute, second, alarm day/hour/minute = the next scheduled pre-heat (`performSleepActions`); no schedule = alarm 0/0/0 | 0x14703C–0x147148 (CRC_GetModbus16 over 13 bytes) | stock's local time (UTC + zone + DST) + the next pre-heat occurrence, or 0/0/0 without a schedule ([time-scheduling.md](time-scheduling.md)). The MCU's 0x88 acknowledgement is only counted for DIAGNOSTICS — the stock UI does not wait for it either |
| The MCU | The status task sees word 0 = 0 (every 500 ms) and starts `sleep`. It deletes `boiler_heat`, `head_heat`, **`status`** (RX parser + replies) and `run`, sets work_sta = 0 and resets the outputs. It only wakes on a **hold of the button** (its own GPIO PC.8, 8 × 100 ms low after a release) or the alarm → `reset muc` (CPU reset) | MEM03 0x29D4/0x29D8, sleep task 0x2F52 (0x2E1E deletes tasks; 0x2F0C outputs 0), alarm comparison 0x2FE2–0x3036, reset 0x326 (SYS IPRST) | merakiplus sends nothing more: keep-awake stands still, and polls are not answered (the link goes down — expected). The cmd8 parser 0x9C88 stores the 10 bytes in 0x20000E18 |
| Screen | Backlight off (`blpwm_set_enable(2,0)` + duty 0), off page. 1.5 s later: fb closed, `killall dispinit`, GPIOs released, **`echo mem > /sys/power/state`** (SoC suspend). After resume: mirror word 0 = 1, `killall demo_v9` → the watchdog restarts the stock UI → `PowerOn` | 0x1490C0–0x1490FC, 0x149494–0x14952C, `uikit_os_back_light_off` 0xC2278 | TURNING OFF… immediately, OFF after the write echo or a fresh OFF status. The backlight switches off after confirmation and at least 1.5 s from the request: duty 99 (dimmest) and then `pwm2/enable = 0` (merakiplus does not write the stock UI's duty 0 — with "polarity inversed" that is the brightest light if the enable did not take effect). **No SoC suspend and no killall** (a deliberate deviation: the network guard and telnet stay alive; merakiplus is not a restartable app behind a watchdog in run.sh mode) |
| Power on | The SoC wakes from the same button press; the stock UI restarts and sends `PowerOn` (word 0 = 1) at startup. The MCU wakes by itself (reset; word 0 starts as 1) | `app_init` 0xD9170 → `PowerOn` 0x146EF8 | A button press in OFF → backlight on, *TURNING ON… · KEEP HOLDING THE BUTTON A MOMENT*. When the controller has replied with word 0 = 1 for 0.6 s → PowerOn `aa 55 06 00 01 01 00 c5 5f` + awake `aa 55 06 01 01 00 00 c5 33` (the same two frames as at startup) → HOME, toast *MACHINE IS ON*, keep-awake runs again. Without a reply within 10 s: back to OFF. If the controller replies by itself with word 0 = 1 while merakiplus is in OFF (alarm, or the button was held without merakiplus seeing it), it powers on the same way. After the MCU reset the controller is on its startup values — **merakiplus's re-push** (the 0x89 round) puts the config's values back |
| Touch while off | (the SoC sleeps — touch does nothing) | — | Touches are swallowed (no navigation, no frames). The OFF page is shown for 8 s; then the backlight goes off again. Touch cannot switch the machine on: the controller cannot receive anything while it sleeps |

### 19.2 The UI
* **TURNING OFF… / OFF / TURNING ON…** is a black page with a power symbol (ring + line; crema during
  TURNING OFF and TURNING ON, dimmed during OFF). During OFF: *HOLD THE POWER BUTTON TO TURN ON* and
  *THE SCREEN TURNS OFF · TOUCH TO SHOW*. An open detail is closed without SAVE (brightness and
  language previews are reverted); after POWER ON Meraki+ is on HOME, like the stock UI
  (`navigator_popToHome`).
* **DIAGNOSTICS → POWER BUTTON** (a block between RAW COUNTERS and ABOUT): state, *POWER · WORD 0*
  (the controller's reply or *NO REPLY*), *PRESS · OFF · ON*, *LAST KEY* (`code = value · age`), node
  (`/dev/input/event1 · k62091` or *NO BUTTON NODE FOUND*).

### 19.3 Limits
* Only the backlight is switched off; the SoC keeps running (power consumption: the display still
  draws 10 frames/s in black). That is the only deliberate deviation from the stock UI.
* A button press while the stock UI is running (slot A) is handled by the stock UI as before. In
  run.sh mode the stock UI is SIGSTOPped; its own queue on event1 receives the same presses and reads
  them after SIGCONT — the last value is "released", so the stock UI does not power off because of it.
* `mcu_sim.py` does not yet model the MCU's sleep (silence on word 0 = 0, reset on the button). The SIM
  has a ctrl action `{"cmd":"key","value":1|0}` and `power` in the state JSON.

### 19.4 Verification
Locally all green. On-device: the hardware run and its findings are documented in [power.md](power.md); the
procedure is test plan T in [dev/UI_v6.md](dev/UI_v6.md) §11.

## 20. Sound (v6.18)

The full description — the reversed stock audio path with addresses, the rules and the helper — is in
[audio.md](audio.md). In short:

* **What plays:** a **start jingle** once per power-on (a marimba + bell arpeggio), then **one tone per boiler** as its
  controller heat stage (word 62 brew/extract, word 63 steam) goes from below 100 to 100 — a low marimba double note
  for the brew boiler, a glockenspiel triple pip for the steam boiler. At power-on / wake a boiler that is **already** at
  stage 100 plays nothing; only the jingle plays. A boiler is re-armed only after real cooling (stage ≤ 30 or
  15 °C below its ready point).
  Silent while OFF / asleep; a tone that comes due during an activity is skipped (logged *suppressed*).
* **Where to set it:** *SYSTEM › DISPLAY · SOUND* — SOUND (OFF / ON / STOCK SOUNDS), READY TONE (OFF / BREW BOILER /
  STEAM BOILER / BOTH BOILERS), VOLUME (config `volume`, 0 = mute, capped at 70). SAVE of any of them plays a short
  test tone (when the machine is on).
* **Where to see it:** *DIAGNOSTICS › SOUND* — `SOUND · VOLUME` (*ON · 31*, *OFF*, amber *VOLUME 0* / *NO PLAYER*) and
  `LAST SOUND` (*JINGLE · PLAYED*, *STEAM · PLAYED*, *BREW · SKIPPED*, *BREW · MUTED*, …). On the device every event is
  also a line in `/tmp/merakiplus_snd.log`.

## 21. Hot water: dosing gate + manual water (v6.22)

Background, evidence and decisions: [water-dosing-compat.md](water-dosing-compat.md) §10–§11.

* **The rule (stock, copied):** hot water by weight (AUTO) only when the controller's firmware string in words 80..87
  (copy in 88..95, both in the sub56 len56 poll) parses as a version **> 5.1.2** and the copy matches and there is no
  scale fault (word 35 & 0x1400). Everything else — not polled yet, empty, garbage, copy mismatch, ≤ 5.1.2, scale
  fault — is **MANUAL ONLY**. No owner override. `config.json` is never written by the gate.
* **WATER page, manual only:** no rows (HOT WATER and WATER MODE are hidden, their config values untouched); three
  centred lines — *MANUAL HOT WATER* (F_S), *RUNS UNTIL YOU TAP STOP*, and why: *CONTROLLER < 5.1.3: NO WEIGHT STOP* /
  *CONTROLLER VERSION UNKNOWN* / *SCALE FAULT: NO WEIGHT STOP* (amber). START as on every feature page.
* **Frames:** manual start `aa 55 06 13 01 01 00 c1 db` (sub19 len1, word 19 = 1), manual stop `aa 55 06 13 01 00 00 c0 4b`
  (word 19 = 0) — the stock legacy water page (`set_manual_hot_water_switch` 0x105118, `usart_send(6,19,1)`). On a
  controller not known to be > 5.1.2 the stop is word 19 = 0 **only**; word 16 is never written to it.
  `frame_policy` rejects word 16 = 1 unless dosing, and word 19 = 1 without the manual-water intent.
* **WATER MODE = MANUAL on a dosing controller** starts manual water too.
* **HOME:** the water icon's target reads *MAN.* when the next start is manual; the hold sub-line *HOLD · HOT WATER ·
  MANUAL*; while running *MANUAL · RUNS UNTIL STOP*, no target mark, the ring fills over 300 g; STOP WATER as always.
  **No time limit and no display-side weight stop** (maintainer decision 2; the stock UI has none either).
* **Manual water weight:** put the cup on the brew scale before starting. If the controller still reports its
  weight during the pour, HOME subtracts the last recent idle reading from the live weight, curve and result.
  If the controller zeroes the scale at or just after the start, HOME uses that zero. The live RAW GRAPH retains the
  controller readings, and AUTO continues to dose using the controller's own scale. **Only on controllers ≤ 5.1.2 or an
  unreported version:** > 5.1.2 tares the brew scale on every water start, so HOME never subtracts anything there (the same
  version gate as AUTO).
* **Scale fault while AUTO runs:** on the rising edge, a pending water start is dropped and — if the controller still
  reports word 16 ≠ 0 — word 16 = 0 is sent once with the toast *SCALE FAULT · WATER STOPPED* (stock `hotWaterUpdate`
  0x115B80..0x115BD8). The controller clears word 16 itself on the same bits, so usually nothing has to be sent.
  A manual run is not stopped. HOME's error text: *SCALE FAULT* (code E2). Starts stay blocked while the error is
  active (as for every error word).
* **DIAGNOSTICS › CONTROLLER** (above ABOUT): *FIRMWARE* = the string as reported (upper case; *NOT REPORTED*,
  amber *COPY DIFFERS*, amber when unparsable) · *HOT WATER* = *AUTO + MANUAL* (green) / *MANUAL ONLY* /
  *MANUAL (SCALE)* (amber).
* **Strings (EN / DA):** `TX_W_MAN_T` MANUAL HOT WATER / MANUELT VARMT VAND, `TX_W_MAN_RUN` RUNS UNTIL YOU TAP STOP / LØBER
  TIL DU TRYKKER STOP, `TX_W_WHY_*`, `TX_H_HOLD_WATER_MAN`, `TX_H_WATER_MAN`, `TX_A_WATER_MAN` MAN., `TX_T_WATER_SCALE`,
  `TX_ER_E2_SCALE`, `TX_DG_MCUCAP` CONTROLLER / STYRING, `TX_DL_MCU_*`, `TX_DV_MCU_*`, `TX_DV_WD_*` (one block; the full
  table is the `TX_*` list in `src/merakiplus.c`). All fit their pixel budgets
  in both languages (selftest).

## 22. Water tank messages (v6.24, issue #1)

Without a text for them, removing the water tank shows *ERROR · UNKNOWN FAULT*: the controller reports the tank through error
bits. The bits below have a text. Evidence: static analysis of the Gen 1 controller firmware
(5.1.4) and the stock display UI. Meraki+ runs on Gen 2 (the issue was reported there), but
**these specific bits are not yet confirmed on Gen 2** — issue #1 awaits the Gen 2 values.

| Bit | What the controller means (Gen 1) | Stock UI | Meraki+ HOME sub-line (EN / DA) | Code |
|---|---|---|---|---|
| word 36 `0x8000` | tank switches read "none" — **tank removed** | icon `lackWaterTank` | *WATER TANK MISSING* / *VANDTANKEN MANGLER* | E3 |
| word 36 `0x0001` | tank switches read "low" | icon `lack_water` + *Water tank is low, please refill water* | *WATER TANK LOW · PLEASE REFILL* / *LAVT VANDNIVEAU · FYLD TANKEN* | E3 |
| word 35 `0x8000` | the pump ran but the flow meter stood still (latched; cleared when the tank is taken out) | icon `lackWater` | *NO WATER FLOW · CHECK THE TANK* / *INTET VANDFLOW · TJEK TANKEN* | E2 |

* **Where it comes from:** the controller's tank check (MCU `0xB268`, every 10th status tick) adds two debounced
  tank-switch inputs: 0 → word 36 bit 15 set (bit 0 cleared, word 35 bit 15 cleared), 1 → both word-36 bits cleared
  (normal), 2 → word 36 bit 0 set (bit 15 cleared). The dry-pump check (MCU `0xB218`) sets word 35 bit 15 when the
  pump has run with no flow-meter pulses for more than 60 checks. The controller's own hot-water control also cancels
  on word 35 / word 36 `& 0x8001` ([water-dosing-compat.md §1.1](water-dosing-compat.md#11-hot-water-control-0x1b8c-called-every-10-ms-cycle)). The stock display (`dealLackWaterAndBar`
  `0x10F6EC`) shows these as water-tank icons and is not part of its error-code pop-up list (`error_tip_deale`
  `0x10EB14`); the `LackWater.mp3` sound is only played by the factory test page.
* **Priority:** boiler / sensor / mains / scale faults keep their place in front; then tank missing, tank low, no
  flow. Every other unmapped bit still reads *UNKNOWN FAULT* (code `?`) — DIAGNOSTICS shows the raw E1 / E2 / E3
  values in any case.
* **Display only:** the phase is still ERROR while any of words 34/35/36 ≠ 0, so starts stay blocked (*ERROR ACTIVE ·
  START BLOCKED*; the one exception is the milk sensor, §36); no frame, frame-policy rule or guard changes for this. Unlike the stock UI, which only
  shows an icon, Meraki+ therefore also blocks starts while the tank is low.
* **Tests:** UI self-test section *v6.24 water tank messages* (14 bit combinations × EN/DA, guards unchanged, clear →
  READY, text widths); SIM scenario `fault_water_tank` (SIM state `err.id` / `err.code`).

## 23. Bean container message (v6.25, work_sta bit 8)

Bit 8 of work_sta (word 33) is the bean-container switch: when the bean container (hopper) is lifted off the
machine, the bit reads clear, and the phase shows **BEAN**. The stock UI shows
`lackBeenTank.png` for exactly that bit (see the evidence comment at §22). The same work_sta value `0x0001`
also occurs in the drain/sleep task (word 1 = 1), which is why the bit alone is ambiguous: word 1 and word 0
disambiguate it. The phase therefore checks sleep first (word 1 = 1, or word 0 = 0 = the MCU sleep task), no link
stays *OFFLINE*, and only then reads bit 8 clear as the **BEAN** phase.

| State (link up) | Phase | HOME chip (EN / DA) | HOME sub-line (EN / DA) |
|---|---|---|---|
| word 33 bit 8 clear, word 0 = 1, word 1 = 0 | BEAN | *MISSING* / *MANGLER* (amber) | *BEAN CONTAINER MISSING · FIT IT* / *BØNNEBEHOLDER MANGLER · SÆT DEN I* |
| word 1 = 1 (drain/sleep) | SLEEP | *ASLEEP* / *SOVER* | *WAKING UP…* / *VÅGNER…* |
| word 0 = 0 (power off, MCU sleep task) | SLEEP | *ASLEEP* / *SOVER* | *WAKING UP…* / *VÅGNER…* |
| no link | OFFLINE | *OFFLINE* | *NO RESPONSE…* |

* **Display only.** The four start guards block starts; the guard text is *FIT THE BEAN CONTAINER* /
  *SÆT BØNNEBEHOLDEREN I* (also HOME's hint line). No frame-policy
  rule, no control write and no calibration change. A running activity (grind/brew/water/steam) and real error words
  keep priority over the container state.
* **Evidence:** Gen 1 hardware, 2026-11-26, controller 5.1.4: lifting the container cleared bit 8 with
  word 0 = 1 / word 1 = 0 and E1/E2/E3 = 0; putting it back returns READY. SIM: `bean_tank` switch event in `sim/mcu_sim.py` (idle work_sta recomputed from
  it), scenario `bean_container_missing`, UI self-test section `st_bean` (EN + DA). Gen 2: not verified yet.

## 24. Persistent shot result (v6.26, issue #15)

The DONE view after a shot used to last 8 s. Now **every activity** (grind, brew, hot water, steam) is **captured when it ends** and HOME keeps showing its result
until you close it. The hero number and the stats follow the activity: a shot shows yield · time · dose · ratio ·
drops · brew temp; a grind and hot water show the weight and the time; steam shows the milk temperature and the time.

**What is shown** (HOME's own layout, frozen; the four icons with their targets and SYSTEM's handle are unchanged):

| Element | Shot result | Grind result | Hot-water result | Steam result |
|---|---|---|---|---|
| Chip | *DONE · 16:34* / *FÆRDIG · 16:34* (local time of the end; 12 h drops A.M./P.M. if it does not fit) + a round ✕ | same, in grind's colour | same, in water's colour | same, in steam's colour |
| Label · hero | *TIME* / *TID* · the shot's duration (S; issue #37 — the yield is the first stat) | *DOSE* / *DOSIS* · the weight on the grind scale (word 38, g) | *IN THE CUP* · the dispensed weight (g) | *MILK · TARGET 65.0°* (wand: *MILK PROBE*) · the milk temperature |
| Sub-line | *DOSE 18.0 G · 1:2.0* / *DOSIS 18.0 G · 1:2.0* (dose, yield : dose; empty without a dose) | *DONE IN 9.5 S* | *DONE IN 9.0 S* | *DONE IN 30.2 S* (auto-stop: *· RISES ≈4° MORE* while it still rises) |
| Chart | the shot's own flow area + weight line over the shot's duration, with the pre-infusion tick | the weight + the target line | the flow area + weight line | the milk temperature + the target line |
| Stats | *WEIGHT · DROPS · BREW TEMP* (*VÆGT · DRÅBER · BRYGTEMP*) | *TIME · TARGET · SIZE* (*TID · MÅL · GRAD*) | *TIME · TARGET · BOILER* (manual run: *MAN.*) | *TIME · BOILER · LEVEL* |
| Ring | yield vs. the brew target (marker = target) | weight vs. the grind target | weight vs. the water target (manual: no marker) | milk vs. target |

* **Captured at the end, not live.** Time = the brew's own duration (pre-infusion + extraction). DROPS = the time from
  the brew start to the first 0.3 g that stays in the cup for 0.5 s (*--* if none came). BREW TEMP = the brew setpoint
  (word 11). DOSE = the grind measured since the previous shot (≤ 30 min old), otherwise the grind dose setting. The
  yield follows the post-drip until the scale is steady, 5 to 15 s after the stop (the weight stop is predictive, the
  cup keeps gaining a little). A hand that presses on the cup does not count: a jump of more than 0.5 g has to hold for
  1 s (two readings in the first second, while the flow still runs out). When the cup is lifted, the last weight before that
  stays. The MQTT shot record and dial-in take the same weight. A grind's weight follows the settling grounds the same way
  (this is also the measured dose of the next shot), hot water's weight the post-drip. The steam result's milk temperature
  follows as a running maximum for 12 s (it keeps rising ~4 °C after an auto-stop). Grind size (word 37) and the boiler temperature
  are taken at the end. The curve is copied out of the history ring at the end (the live chart keeps only 40 s). A
  grind / brew / water phase shorter than 0.6 s is a status glitch: it neither clears nor captures anything.
* **Persistent** — no timeout. It goes away when you tap **✕**, when a **grind or a brew starts**, or when the machine
  **sleeps** (word 1 = 1 / word 0 = 0, incl. auto off and the power button).
* **Steam and hot water add a line to a shot, never replace it.** While they run, the normal live view + STOP takes over.
  When they end, the shot result returns with *STEAM 41.3 S* (purple) or *WATER 9.0 S* / *VAND 9.0 S* (blue) in the
  third stat field (the latest one wins). Steam that ends during the brew (latched steam on top of a brew) is attached
  when the shot is captured. A wand run shorter than 5 s is a purge and changes nothing.
* **Everything else gets its own result.** A grind, hot water or steam that ends while **no shot result** exists
  (none, or a grind / water / steam result) gets its own persistent result when it ends, replacing the previous one
  (a grind already cleared it at its start; a wand purge < 5 s leaves it alone). A lone wand purge still shows the 8 s DONE.
* While an error, OFFLINE or the bean-container message is active, HOME shows that as usual; the result comes back
  when it clears. A pending start (*STARTING …*) shows the live view; holding an icon shows its *HOLD · …* hint in the
  result's sub-line.
* **Touch:** the ✕ is a 44 px circle right of the chip. The four icons stay usable (tap = page, hold = start).
* **Display only.** No frame, no config write, no frame-policy or MCU change. SIM state `result` {on, shown, kind
  (shot / grind / water / steam), time_ms, yield, target, dose, dose_measured, brew_t, bar, milk, milk_target, line,
  line_ms, clock, weight, size, manual, boiler, settle, curve_n, curve_ms, captures, shots, lines, dismissed, cleared,
  last_clear}; layout target `result_close`; scenarios `shot_result_persistent`, `shot_result_steam_line`,
  `shot_result_water_line`, `shot_result_dismiss`, `shot_result_next_clears`, `shot_result_grind`,
  `shot_result_water`, `shot_result_steam_alone`; UI self-test section *issue #15 persistent result*.

## 25. Updates on the display (v6.26, OTA phase 3)

*SYSTEM › UPDATES* (the row below DIAGNOSTICS; its value is the installed version, or *NEW* / *READY* with the release
number, or *42 %*). **Nothing is contacted until you tap CHECK NOW.** Details and the security design: [ota-plan.md](ota-plan.md)
"Phase 3 — implemented".

| View | Contents |
|---|---|
| UPDATES | title, the SYSTEM line (version · TRIAL / FAILED / FALLBACK), hero = the installed version / *CHECKING* / *UP TO DATE* / *NEW* with the release number, *LAST CHECK 14:32 · …*, the consent note *ONLY WHEN YOU TAP · DOWNLOADS NOTHING*, BACK + **CHECK NOW** (*SHOW* once a release is known), and under them **CHANGELOG** (also when the view is locked) |
| install view | *V6.26 AVAILABLE* · *INSTALLED V6.25* · the release's ultrashort notes (CHANGELOG `### On the machine`: up to 4 lines, or three lines and *+9 MORE · CHANGELOG* when the release has up to 12 notes; a tap opens the CHANGELOG) · *DOWNLOADS ONLY AFTER YOUR CHOICE* / *DOWNLOADING 42 %* / *DOWNLOADED · STARTS AT NEXT START* · **AT NEXT START** / **INSTALL NOW**; the chevron or a swipe = no |
| locks | only BACK + the reason: *UPDATER MISSING · USE A COMPUTER*, *NEEDS AN INSTALL FROM A COMPUTER* (launcher unknown or too old), *THIS VERSION IS ON TRIAL · TRY LATER* |

Toasts: *V6.26 AVAILABLE*, *UP TO DATE*, *NO SIGNED RELEASE FOUND*, *NO CONNECTION TO GITHUB*, *SECURE CONNECTION
FAILED*, *UPDATE REJECTED: SIGNATURE*, *OLDER VERSION REFUSED*, *DOWNLOAD DAMAGED · TRY AGAIN*, *NOT ENOUGH SPACE*,
*NOT WHILE THE MACHINE IS BUSY*, *V6.26 STARTS AT NEXT START*, *STARTING V6.26*. INSTALL NOW returns to HOME and the
new version starts as soon as the machine is idle; AT NEXT START at the next power-on.

**CHANGELOG.** *SYSTEM › UPDATES › CHANGELOG* is a scrollable page with the `### On the machine` notes of every
release, newest first, each under its version and date (e.g. *V6.27 · 9 DEC 2026*). Every build carries its own notes and those of every release
before it (built in from `CHANGELOG.md`; releases from v6.26 on), so nothing is downloaded. The release that runs is marked
*RUNNING NOW*, every other release that is on the machine (a directory in `rel/`, e.g. the one a failed update rolls back
to) *INSTALLED*; an installed release this build has no notes for — older than v6.26, or newer than the one that runs —
is listed with *NO NOTES ON THIS MACHINE*. A release CHECK NOW found comes first, *AVAILABLE* (or *STARTS AT NEXT START*
once downloaded), with all of its signed notes. The chevron or a swipe right goes back to the view it was opened from.
Display only: the page reads `rel/` when it opens and writes nothing.

## 26. CoffeeSense tags (v6.26)

Machines with the NFC reader (an RC522-compatible reader on the display board) read the **CoffeeSense tags** made for the
original UI — vendor and roaster tags, and tags written with the generators described in
[stock-coffeesense-nfc.md](stock-coffeesense-nfc.md). Tapping a tag only reads it; Meraki+ writes to a tag only when
you ask it to — a roast date (SAVE TO TAG, below) or a whole recipe from PRESETS (§26.1). Details and the key handling:
[nfc-plan.md](nfc-plan.md) §5, §6, §13 and §14; [presets-spec.md](presets-spec.md).

* **Tap a tag** (machine idle): dose, brew temperature and yield are set like the original UI sets them, and the
  **bean card** opens — name, roaster, origin, flavours, the recipe (*18.8 G → 36 G · 93°* — the tag's temperature is the
  number BREW TEMP then shows, as on stock; up to v6.27 the card added *(SET 88.0°)*), the grinder ruler with the bean's range, the roast date,
  **CLEAR** (leave the bean) and **DONE**. It closes by itself 8 s after the dial is in range; while the dial is outside the
  range it stays open. A tag without a grind number has the plain card (with elevation · process · type · roast). A value the
  BREW / GRIND editor could not set is **skipped, not clamped** (*TEMP 85° · OUT OF RANGE, NOT SET*).
* **Once per tap:** a tag left on the reader is not applied again, so your later edits stay. Lift it and tap again to
  re-apply. During a shot (or while an editor is open) the reader is not polled; a tap that arrives anyway gives
  *BUSY · TAP THE TAG AGAIN*. After a restart, the stored recipe's tag still lying on the reader does nothing; the
  first real tap after a restart shows the card as usual.
* **Your stock settings are not changed:** the tag's values are Meraki+'s *tag recipe*, kept in its own file and
  restored after a restart. Saving DOSE, BREW TEMP or YIELD yourself replaces that one value as before.
* **SYSTEM › COFFEESENSE** (shown when a reader answers): **NFC TAGS** = *APPLY ON TAP* (default, like stock) /
  *ASK FIRST* (the card opens with APPLY; nothing is set before you tap it) / *OFF* (the reader is not used).
  **BEAN CARD** shows the active tag recipe with **CLEAR** (back to your own values).
* **HOME with a bean:** the picture the tag names (the stock UI's own image on the machine) fills the background, a
  little darker in the middle; the text has a dark edge so that it can be read on any picture. A pill in the chart area carries the bean's name: **tap it** for the card, **tap its ✕** to leave the bean
  (the same as CLEAR). The pill gives way to a live curve or a result.
* **Set the grinder on the card:** the GRIND page's ruler. The tab above the scale is the dial now, the green tab
  below it (*TAG 12*) is the size the tag recommends, the green window is the range for the beans' age. And what to do: *2 FINER →*,
  *← 3 COARSER*, *IN RANGE ✓*. Turn the dial on the bean container; the marker follows. The grinder is only read, never
  changed. Tab and window are on the GRIND page too while the bean is active.
* **The range** starts from the tag's recommended size and depends on the age of the beans: a little coarser while they are
  fresh, finer and wider as they get older; without a roast date the tag's size ± 2. It is a rule of thumb, not a
  calibration: adjust by taste.
* **Roast date:** the button under the ruler opens three wheels (day, month, year). They start on today when there is no date
  yet; a date in the future becomes the last one that fits (on 2 December, day 20 = 20 November). **SAVE TO TAG**
  keeps it on the machine and writes it to the tag. **ONLY NOW** keeps it on the machine only, until you leave the bean or tap
  another one; the tag, and a date already on it, stay as they are (and count again at the next tap). Closing without either
  stores nothing. SAVE TO TAG writes if the tag is on the reader or comes back within a minute (*HOLD THE TAG TO THE READER* →
  *ROAST DATE SAVED ON THE TAG*). A tag whose spare block is already used by something else, or is write-protected, is
  left alone (*ROAST DATE SAVED HERE, NOT ON TAG*). A new bag on a rewritten tag starts without a date.
* Messages: *TAG NOT READABLE* (a MIFARE tag without a CoffeeSense recipe, or a read error), *UNSUPPORTED TAG* (other
  tags, bank cards), *NO TAG KEY · SEE DIAGNOSTICS*, *TAG NOT APPLIED* (the controller did not confirm; nothing changed).
* **DIAGNOSTICS › NFC · COFFEESENSE:** the reader (*READY · 0x92*, *NO READER*, *GPIO0 OFF*, *STOCK UI ACTIVE*), the tag
  key's source and state (*STOCK · FOUND*, *… · OK* after the first good tag — never the key itself), the last tag,
  counters and the active recipe.

### 26.1 PRESETS — your recipes, and writing tags (v6.29)

**PRESETS** is one tap from HOME at rest: the *PRESETS* pill under the clock, or — next to an active bean's pill or the
cleaning reminder — the round list button left of it (also *SYSTEM › COFFEESENSE › PRESETS*). It is a library of bean
recipes. Every tag you tap is kept there once; you can make your own, change them, apply them without a tag and write
them to a tag that works on any Meraki, the original UI included.

* **The list:** **+ NEW** on top makes a preset from the machine's current dose, temperature, yield and grinder, and
  opens the keyboard on its name (selected, so the first key replaces it). The presets follow, newest first, each with
  its picture, name, roaster and a short recipe (*20.0 → 42 G*), and a state word only when it says something: *ACTIVE*
  (green edge; a small tag before it when it is also on a tag), *ON TAG*, *EDITED*. Up to 32 presets; when full,
  scanned ones you never touched make room first.
* **A preset's page:** tap the name or roaster to type (the on-screen keyboard: 48 px keys, *123* for digits and signs,
  ⌫ held repeats, DONE saves, the chevron cancels), tap the details box for **DETAILS** (type, origin, elevation,
  process, roast, flavours, picture — each a list to pick from, or *TYPE YOUR OWN …*; the flavours in the stock
  wheel's order with a family colour bar), tap a tile (DOSE, YIELD, TEMP, GRIND, values in amber) to change the number
  (the rim shows the value in its range). Every change is saved at once, and only the preset changes — never the
  machine. *TAG SPACE* appears from 80 % (*TAG ALMOST FULL* in amber from 90 %). **APPLY** sets the recipe exactly like
  tapping its tag (*APPLY EDIT* after you changed the active one). **MORE:** *UPDATE FROM MACHINE* (shows the machine's
  numbers; tap twice, grey when nothing would change), *MAKE A COPY*, *DELETE* (tap twice; your tags stay as they are).
* No empty rim gauge: the outer ring is drawn on these screens only when it shows something (a number in its range,
  the hold, the write).
* **WRITE TAG** (a name and a flavour are needed): when one is missing the button says so (*+ FLAVOUR*) and a tap
  opens it. The reader sits under the printed NFC mark on the machine (a bean in rings), and the write view draws that
  mark: *PLACE A TAG ON THE MARK*, with the recipe the tag gets.
  * A blank tag, or one this machine wrote, is written at once: *DON'T MOVE THE TAG*, *WRITING 35 %* with the progress
    on the rim, then *WRITTEN AND CHECKED* — every block is read back.
  * A tag with **another recipe** is never overwritten by accident: *REPLACE THIS RECIPE?* shows both recipes and that
    the one on the tag stays in PRESETS (it is saved first). Only **HOLD TO REPLACE** for 1.5 s writes it (the button
    and the rim fill red, *LET GO TO STOP*); *DON'T REPLACE* is the default, and with no answer it closes after 20 s.
    If the tag is swapped or changed meanwhile, nothing is written. After a replace, **UNDO** puts the old recipe back
    (the tag must still be in place).
  * Tags with other data, locked tags and other tag types are refused in amber (*NOT A COFFEE TAG*, …; nothing was
    written); the view keeps listening for another tag. A write cut off by lifting the tag leaves it unreadable, never
    wrong: *NOT FINISHED* — place the same tag again to finish (later the page says *NOT FINISHED · WRITE THE TAG
    AGAIN*).
* A tag written here, tapped later, is applied like any tag. The page's top line says whether your tag still matches
  (*ON TAG … · IN SYNC*) or the preset changed since (*TAG … DIFFERS*).

## 27. Boiler readiness (v6.27)

Each start that needs a boiler waits for it — the owner's call; the stock UI only reports readiness:

| Button | Boiler | Ready when (stock parity) |
|---|---|---|
| GRIND | none | always |
| BREW, WATER | brew boiler (word 40) | word 40 ≥ word 11 − 2.0 °C (word 11 = the BREW TEMP value − 5.0 °C, §4.1) — the same test that turns the state from *HEATING UP* to *READY* |
| STEAM | steam boiler (word 47) | the controller's steam heat stage word 63 = 100 (steam boiler ≥ steam target − 10 °C; target by STEAM LEVEL 120/125/130/135 °C) |

**HOME at rest.** The gauge is gone: no arc, no marker. Each icon has a ring on its edge (r 23–26 px — 7 px clear of the
text under it and 8 px of its neighbour). Ready: the ring is full in the feature's colour and the icon's target is underneath —
GRIND, which needs no boiler, always shows it full. While a start is blocked for another reason (e.g. the wand is steaming) the
full rings are dimmed.
Heating: an amber arc clockwise from 12 o'clock, (boiler − 20 °C) / (ready point − 20 °C), the icon and its target dimmed —
each boiler temperature is shown once, in the stats. The chart field still shows an
error, offline or config reason.

**Why the boiler reads ~99.5 °C at BREW TEMP 92.0 °C.** BREW TEMP 92.0 is word 11 = 870 (§4.1), and the controller heats the
brew boiler to word 11 + 12.5 °C (the offset it picks for the build string Meraki+ reports,
[water-dosing-compat.md §1.5](water-dosing-compat.md)): the water cools on its way to the group. The sub-line says it:
*HEATING TO 99.5° · BREWS AT 92.0°* while heating, *BREWS AT 92.0°* once ready. The machine is ready when the boiler passes
85.0 °C (word 11 − 2.0 °C), like stock — it keeps heating after that.

**READY and HEATING UP = a standby face.** The hero is the clock with the date above it (the small clock at the top steps aside;
12-hour format adds *A.M.*/*P.M.*); without a set clock the wordmark. There is no phase chip: each icon's ring carries its boiler's
readiness and the sub-line says where the brew boiler heats to, so a *READY* / *HEATING UP* chip repeated them. The face keeps its
layout when the boiler gets ready. (A CRC warning still shows its chip line.) Asleep, error, missing bean container and offline keep the boiler temperature.

**Something on the scale.** At rest the face follows the brew scale (word 39, conditioned + dead band): 2.0 g or more from its zero, up or
down, for 0.4 s → the hero is the weight under *ON THE SCALE* (*PÅ VÆGTEN*), with no clock on the screen, for as long as the weight is
there; about 0 g (< 1.0 g) for 5 s → back to the clock. A
short bump does not switch. A shot's result still has priority; dismissing it with the cup on the scale shows the cup's weight.

**Tare (issue #65).** With something on it, the scale never tares by itself at rest. A tap on the weight (label, number and sub-line are one target; the
sub-line says *TAP TO TARE* in place of the brew temperature) makes the reading the zero. The zero is kept while the clock shows. So: jar
on, tap (0.0), lift the jar (*−250.4*), fill it and put it back (*18.0*, it stays), lift it (*−250.4*). An empty scale does not stay
negative. If you leave the jar off for a minute, the clock returns by itself and the tare is gone, so the next cup shows its whole
weight. To clear it sooner, tap the weight; the clock returns 5 s later. If you scoop beans out of a jar that is still on the scale, the weight also reads
negative, and that stays. When a brew or water starts, the controller zeroes its scale with the cup on, which drops your tare. When you
lift that cup afterwards, HOME shows the clock at once, also when you close a result after lifting the cup. A restart of Meraki+ also drops the tare.
The tare is on the display only. Nothing is sent to the controller: the brew tare trigger (word 9) is also its start word. The grinder's scale has no tare; the controller zeroes it at every grind start.

The stats under it are the three temperatures at rest: GROUP · BREW (brew boiler) · STEAM. WEIGHT is not shown at rest
(it is the hero during a grind and hot water, and the first stat field during a brew).

**No chart at rest.** The chart field between the sub-line and the stats is empty at rest: no dashed baseline and no ticks for
the controller's maintenance pulses. It still carries an error / offline / config hint or the planned pre-heat, and the chart
comes back while something runs (and for 40 s after a brew or hot water, when the result has been dismissed).

**Blocked start.** A hold on BREW, WATER or STEAM (or a tap on START, or a hold on HOLD·STEAM during a brew) while its boiler heats sends
nothing and shows *BREW BOILER HEATING* / *STEAM BOILER HEATING* (*BRYGKEDLEN VARMER OP* / *DAMPKEDLEN VARMER OP*). On the feature
page the live line keeps its temperatures, in amber, and START is an amber bar that fills with the boiler (*HEATING · 63 %*).

**No hold progress.** There is no ring filling around a held icon, and HOLD·STEAM does not fill — the finger
covers them. The sub-line still says what a hold will do (*HOLD · BREW 36.0 G*); the switch to the STOP button confirms the start.

The gauge is unchanged while something runs (weight / target during a brew, grind and water, milk temperature
during steam) and on the persistent result.

## 28. Cleaning cycle (v6.27, issue #25)

*SYSTEM › CLEANING* (the last row of SYSTEM, below UPDATES; value *BACK-FLUSH*, the age of the last run, or *DUE*) runs the controller's own back-flush
program — the one the stock UI reaches through its cleaning tutorial. Frames, the controller's behaviour and the evidence:
[protocol.md §5.3](protocol.md). **Read from the stock display program and the controller firmware; not yet run from
Meraki+ on a machine** ([safety.md §4](safety.md)).

**What Meraki+ sends.** Two frames, both the stock UI's own: word 20 = 1 (arm; only from START / AGAIN in this view, intent
`I_CLEAN`) and word 20 = 0 (disarm). Arming does not run the pump. The **extraction lever** (word 45) starts the program
while word 20 is set; the controller then pulses the pump four times (3 s on, 3 s off), rests 8 s and clears word 20
itself — 29 s in all. The lever going back ends it at any point.

The view's title carries the cleaning icon (two sparkles, `IC_CLEAN`), in the accent colour — a green check once the cycle is
*DONE*.

**The pictures.** Each state is led by a line drawing of the machine (200 × 130 px, under the title), under it what to
do (F_S) and one line of context (F_XS). The pictures are drawn after the manual's drawings and photos of the machine, in one
camera (3/4 from the front-left, a little above), from one set of parts: the brew head with its tilted display, the top band
with the extract lever (at rest front-left; ON = pulled across the front to the right), the dark column with its LED dots and
the polished steel collar; a 58 mm portafilter (straight-walled cup, two lugs, a long handle, the bridge spout) and the blind
basket (its solid floor shown lit). Crema = what you move, cyan = water — as everywhere in the UI. They animate (the sequences
cross-fade every 3 s, the motions loop); the sources are small vector files in `src/illus/` (§28.1).

| State | Picture · what to do · the line under it | Buttons |
|---|---|---|
| **Prepare** | three steps in turn, each with its number in a ring and step dots: the blind basket drops into the portafilter · *FIT THE BLIND BASKET* · *THE BASKET WITHOUT HOLES*; a teaspoon tips detergent into it · *ADD 1 TSP OF DETERGENT* · *RUN IT TWICE · NO DETERGENT THE 2ND TIME*; the handle turns from front-left to straight forward under the group · *LOCK IN THE PORTAFILTER* · *THEN START AND MOVE THE LEVER* | BACK · **START** |
| **Armed** | the brew head, the lever moving to the right along an arrow (every 1.6 s) · *MOVE THE LEVER* · *TO THE RIGHT · THE CYCLE STARTS*; footer *CANCELS BY ITSELF IN 15 S* (counting down; the ring drains) · *LEVER BACK = STOP* | **CANCEL** (one button) |
| **Running** | a cut-away of the group, beside it the seconds left and four dots — one per pump pulse: filled when it has run, a halo while it pumps. Pump on: the water goes down into the blind basket; pump off: back up through the screen · *PUMP ON · PULSE 2 OF 4* / *PAUSE BETWEEN PULSES* / *FINISHING* · *MOVE THE LEVER BACK TO STOP*; the ring fills over 29 s | **STOP** (one button, the same red as on HOME — v6.27: crema) |
| **Done** | lever still on: the lever going back · *MOVE THE LEVER BACK* (amber) · *THEN ONCE MORE WITHOUT DETERGENT*. Then two steps in turn: the portafilter under the group, water rinsing the basket · *RINSE THE BLIND BASKET* · *THEN ONCE MORE WITHOUT DETERGENT*; a brush scrubbing the shower screen · *BRUSH THE SHOWER SCREEN* · *WIPE OFF ANY RESIDUE*. Footer *LAST RUN · TODAY* | CLOSE · **AGAIN** |
| **Stopped** | the cut-away, dimmed (lever still on: the lever going back) · *STOPPED* · *THE CYCLE DID NOT FINISH* | CLOSE · **AGAIN** |

**Rules.**

- **START / AGAIN is refused, with nothing sent,** in read-only mode, without a link, while an error is shown (words 34–36),
  while the machine sleeps, while anything runs or is about to start, and while the lever is already on (*MOVE THE LEVER
  BACK FIRST*) — armed with the lever on, the pump would start at once.
- **Disarm (word 20 = 0)** after 15 s without the lever (the stock UI's own timeout; *CANCELLED · LEVER NOT MOVED*), on
  CANCEL, on STOP, when the view is left (chevron, swipe, any other way), when the arm is not confirmed within 3.5 s, when
  a cycle outlasts 40 s, and — at most every 3 s — whenever the controller reports word 20 set while the view is not
  showing a cycle (a leftover from the stock UI, or from a restart of Meraki+). At exit Meraki+ sends one best-effort disarm.
- **While armed or running** every other start, SAVE, the switch to the stock UI, the power button and auto off are held
  (*BUSY*), and the boot push waits. The controller itself holds brew, steam, hot water and the boiler refill.
- **The pump pulses are not a brew.** The controller sets the brew's pump bits during a pulse; HOME, the chart, the result
  and the STOP button ignore them while word 20 is set (and for 0.4 s after: the controller answers a poll before it runs
  its cleaning routine, so one reply after a stop can carry word 20 = 0 with the pump bits still set).
- **STOP is extra.** The stock running page has no stop button; the lever is the stop there. STOP writes the same word the
  stock UI writes when it leaves its cleaning pages.

**The reminder (Meraki+'s own; the stock UI has none).** Meraki+ keeps the day of the last cycle that ran to *DONE* in its
own file `/new_customer/merakiplus/clean` (`remind=0|1`, `last=<day>`, `since=<day>`; days since 1970-01-01, local date;
written atomically; never `config.json`, no frame). **30 days** after it — the stock tutorial's own advice is monthly —
a cycle is *due*:

- **HOME at rest** shows a pill in the hint field — the sparkle icon, *CLEANING IS DUE* and a chevron (a planned pre-heat
  keeps its line under it; a blocked start's reason or an error hint goes first; with an active bean, whose pill is in
  that place, it is a plain line under that pill). A tap opens the cleaning view straight from HOME; closing it returns to HOME.
- **The CLEANING row's value** is the sparkle and *DUE* (amber); otherwise the age of the last run — *TODAY*, *YESTERDAY*, *12 DAYS AGO* —
  or *BACK-FLUSH* while none is known. The prepare screen's second footer says *LAST RUN · 12 DAYS AGO* instead of
  *RECOMMENDED EVERY MONTH*.
- **Without a record** the count starts the first day Meraki+ runs with a set clock (`since`), so a fresh install is
  reminded a month later, not at once. A cycle that was stopped, and one run from the stock UI, is not recorded.
- **Without a set clock** nothing is due. A record dated after today (the clock was wrong when it was written) restarts
  the count.
- ***SYSTEM › SCHEDULE › CLEANING REMINDER*** (OFF / ON, default ON) turns the line and the *DUE* value off; the last run
  is still recorded and shown.

The stock UI's config flag `clearTip` is **not** a reminder: it is its cleaning tutorial's "don't show next time" box. Its row
under STOCK UI is therefore called *HIDE CLEAN GUIDE*, so the name is not confused with the reminder.

**Not included:** a counter of shots since the last cleaning, and other intervals than a month.

Self-test section *cleaning cycle* (policy, full cycle, AGAIN, arm timeout, lever back, STOP, chevron, view left, reply
order, a stale arm, the refusals, no ACK, layout in both languages — every step of the sequences) and *cleaning reminder* (the file, 29 / 30 days, the
HOME line and its tap, DONE records and STOPPED does not, the clock cases, OFF, layout); scenarios `backflush_clean`,
`backflush_stop` and `backflush_reminder`.

### 28.1 The illustrations' format

Each picture is a text file in `src/illus/` (`basket`, `detergent`, `lock`, `lever`, `flush`, `rinse`, `brush`; the splash's
`machine`), one drawing operation per line: `box 200 130` (the splash's machine: `box 240 190`, shown at scale 1.3); `f ROLE ALPHA PATH` (fill) and `s ROLE WIDTH ALPHA PATH` (round-capped stroke); `g N PX PY`
starts animation group N with its pivot. Paths use `M`/`L`/`Q`/`C`/`Z` and elliptical arcs `E`/`e` (`cx,cy,rx,ry,a0,a1`).
Parts that turn in depth are not flat paths: `x ID OX OY K TH0` draws part ID from a small 3D model of the set, seen from the
pictures' one camera (30° to the right, 21° down), at `TH0` + its group's rotation (and with its group's alpha) — 1 the
portafilter's handle, 2 its spout, 3/4 its lugs, 5 the extraction lever, 6 the teaspoon, 7 the detergent in it. So the handle
stays the same length as it swings under the group and the spoon stays straight as it tips.
Roles are the UI's colours (`ink`, `ink2`, `surf`, `surf2`, `shade`, `acc`, `water`, `bg` = the screen's own background, …).
The UI draws them with its own anti-aliasing (`ill_draw`) and poses each group per frame (alpha, offset, rotation —
`clean_pose`). `tools/gen_illus_h.py` turns the files into `src/merakiplus_illus.h` (`--check` verifies it is current); a
preview build reads the files from `$MERAKIPLUS_ILL_DIR` instead, to iterate on a picture without rebuilding.

## 29. Remote access (v6.28)

*SYSTEM › REMOTE ACCESS* (below CLEANING, above WI-FI) controls the display's root telnet server on port 23.
While Meraki+ runs, the server is **closed**: Meraki+ stops the vendor's telnetd, though never while a session is
connected. OPEN starts it for 15 minutes. Why, how, and what it does not cover: [remote-access.md](remote-access.md).
Verified on a Gen 1 machine (2026-12-13).

The row's value is *CLOSED*, *OPEN 12 MIN* (amber, the minutes left), *IN USE* (amber) or *AS STOCK* (grey, cannot be
opened).

| State | Screen | Buttons |
|---|---|---|
| **Closed** | *CLOSED* · *NO ONE CAN CONNECT FROM THE NETWORK* · *FOR THE INSTALLER ON A COMPUTER*; footer *CLOSED WHILE MERAKI+ RUNS* · *15 MIN AT A TIME* | BACK · **OPEN** |
| **Open** | *OPEN* (amber) · *CLOSES IN 14:32*, or with a session *1 CONNECTED · 14:32 LEFT* · *ANYONE ON YOUR NETWORK HAS FULL ACCESS*; footer *OPEN WHILE A SESSION RUNS* · *THE INSTALLER CLOSES IT* | BACK · **CLOSE NOW** |
| **In use** | *OPEN* (amber) · *IN USE · CLOSES WHEN THE SESSION ENDS*. The vendor's telnetd is still held by a session, usually the installer that started this build. | BACK · **CLOSE NOW** |
| **As stock** | *NOT MANAGED* · *READ-ONLY MODE · TELNET IS LEFT ALONE* (read-only mode, a test root, `MERAKIPLUS_NOREMOTE=1`) | BACK |

**Rules.**

- **OPEN** starts `telnetd -F -l /bin/sh` (busybox, a clean environment) and shows the toast *REMOTE ACCESS OPEN ·
  15 MIN*. If another telnetd is still held by a session, nothing is started, and the view shows *IN USE*.
- **At the deadline**, the server is stopped. If a session is connected then, one more minute is added at a time, up to
  1 hour after OPEN.
- **CLOSE NOW** stops every telnetd at once, including any session in progress.
- **The installer** leaves `/tmp/merakiplus_remote.close` behind after an install. The window then closes as soon as no
  session is connected.
- **The window survives** a reload into a new release and a restart (`/tmp/merakiplus_remote`). It does not survive a
  power cycle; after one, telnet is closed again.
- **When Meraki+ exits in order**, it starts the vendor's `telnetd -l sh` again if none is running. The launcher does
  the same before it starts the stock UI.

Self-test section *remote access*: the start-up stop and the late `/etc/profile` copy, a held session, the row and the
view, OPEN, the deadline, the extension and the cap, the close request, a reload, CLOSE NOW, IN USE, the restore, and
*AS STOCK*, with the layout checked in both languages.

## 30. Stop by time (GRIND MODE / BREW MODE = TIME, v6.29)

A grind or a brew can stop at a set time instead of a weight. **GRIND MODE** is the stock setting (word 2; TIME was
blocked up to v6.28 with *GRIND = TIME · USE STOCK UI*); **BREW MODE** is Meraki+'s own, since the stock UI has no brew
by time. In TIME mode GRIND TIME and BREW TIME take the row of GRIND DOSE and BREW WEIGHT, which then stop nothing (the
grind is still weighed, so the shot's dose and ratio stay measured). All three are kept in Meraki+'s own file
`/new_customer/merakiplus/timing` (`grind_time=<0.1 s>`, `brew_mode=weight|time`, `brew_time=<0.1 s>`); SAVE writes no
frame (*SAVED · MERAKI+ ONLY*).

**Who stops it.** The controller's own time limits only tick once a second, from an arbitrary point in that second, so a
9 s limit fires after 8–9 s. Meraki+ therefore times the run itself, from when the grind / brew bits come up (the same
clock as HOME's hero), and sends the proven STOP frame (§18: word 6 = 0 / word 22 = 0) at the set time — to 0.1 s, once.
This applies to every grind / brew while the mode is TIME, also one started on the machine.

**The backstop.** The start frame carries the controller's own limit, set just past the time:

| | Word | Stock | TIME mode | MCU |
|---|---|---|---|---|
| Grind | 5 (grind over_time, s) | 60 | ceil(GRIND TIME) + 1 | grind-ctl `0x1A6A`: stop when the counter ≥ word 5; word 2 = 2 only drops the weight stop (`0x1A30`) |
| Brew | 13 (brew time limit, s) | 60 | ceil(BREW TIME) + 1 − PRE-INF. TIME (when on) | brew-ctl `0x1FD4`: stop when the counter ≥ word 13 + word 113 lo (the pre-infusion time) |
| Brew | 23 (brew weight) | BREW WEIGHT | the highest BREW WEIGHT (99 g) | so the time decides |

Both counters tick on the RTC (`0x8DDC` → `0x17EE`), so *ceil + 1* never fires before the set time; that is why both times end at 59.0 s (ceil + 1 ≤ 60, the most the policy allows). If the display hangs,
the run stops about a second late instead of after a minute. **After the run** Meraki+ puts words 5 / 13 back to 60 and
word 23 to BREW WEIGHT, so a grind or brew started on the machine or by the stock UI meets stock's values.

**HOME** in TIME mode: the icon's target is the time (*8.5 S*), the hold line *HOLD · GRIND 8.5 S*, the running sub-line
*STOPS AT 8.5 S*, and the ring fills with time / set time.

Self-test section *stop by time*: the start frames, the policy, a brew and a grind stopped by time (10.0..10.1 s and
8.5..8.6 s after the bits), the words put back, WEIGHT mode and read-only sending nothing, the rows, and the timing file.

## 31. Wi-Fi (issue #52)

*SYSTEM › WI-FI* (the last row of SYSTEM, below REMOTE ACCESS) sets the network the machine joins, so a machine whose
network changed can be put back online without the stock UI — the installer, updates and REMOTE ACCESS need it. The
row's value is the network's name, *NOT SET*, *OFF*, *CONNECTING* or *OFFLINE* (amber).

| Screen | What it says | Buttons |
|---|---|---|
| **WI-FI** | the saved name; the state (*CONNECTED · 192.168.1.100* in green, *CONNECTING …*, *STARTING WI-FI …*, *NOT CONNECTED*, *WI-FI IS OFF*, *NO NETWORK SAVED*) and the reason under it; footer *WI-FI MODULE · WLAN0 OK* (or *NO WLAN0*) · *PASSWORD SAVED* / *OPEN NETWORK · NO PASSWORD* | BACK · **CHANGE** (*SET UP* when no network is saved) |
| **NETWORKS** (a page) | the networks in range, strongest first: the name (green with ✓: the saved one), a padlock when it has a password, four signal bars; WEP, WPA3-only and 802.1X networks greyed with *NOT SUPPORTED*; last, **OTHER NETWORK** for a hidden network. Under the title: *STARTING WI-FI …* (no supplicant yet, see below), *SEARCHING …*, *7 NETWORKS FOUND* (amber while a scan runs), *NO NETWORKS FOUND*; in amber *NO WI-FI MODULE · NO WLAN0*, *WI-FI DID NOT START · TRYING AGAIN*, or *WI-FI CANNOT BE STARTED* (the network guard is off) | a row: a secured network → PASSWORD, an open one → CONNECT TO, a greyed one → toast *ONLY WPA/WPA2 OR OPEN NETWORKS*; OTHER NETWORK → HIDDEN NETWORK; the chevron → WI-FI |
| **HIDDEN NETWORK** | only for OTHER NETWORK, each time: *WORKS ONLY WITH* MERAKI+ · *THE STOCK UI DOES NOT RECONNECT* · *USE A VISIBLE NETWORK IF YOU NEED BOTH* | BACK (→ NETWORKS) · **CONTINUE** → NETWORK NAME |
| **Keyboard: NETWORK NAME** | only for OTHER NETWORK: the name in plain text, exactly as the router has it (upper and lower case count), 1–32 characters | as PASSWORD below, without the eye · **DONE** → PASSWORD |
| **Keyboard: PASSWORD** | a password field: one `*` per character typed, until the eye at the field's right end is tapped (struck through: hidden; open: shown, lower case as typed; a second tap hides it; hidden again each time the keyboard opens; the SIM's state always shows `*`, plus `reveal`); always empty at first — the saved password is never shown; 8–63 characters, or none for an open network (*8 TO 63 CHARACTERS · OR NONE* otherwise) | ⇧ capitals (below) · *123* digits and signs · *#+=* more signs · SPACE · **DONE** |
| **CONNECT TO** | the name and *PASSWORD · 11 CHARACTERS* / *OPEN NETWORK · NO PASSWORD* · *REPLACES THE NETWORK SAVED NOW*; footer *SAVED ON THE MACHINE* · *THE STOCK UI USES IT TOO* (a typed name: *STOCK UI DOES NOT USE IT*) | BACK · **CONNECT** |

BACK on the keyboard or on CONNECT TO returns to the list; with a typed name it returns to the name first, which is kept
(the password is not). After CONNECT the view is over SYSTEM again (its BACK goes to
SYSTEM, not to the list).

**A hidden network** (one that does not broadcast its name) is not in the list; OTHER NETWORK says what to expect of the stock UI (below), then takes its name. A hidden name
with characters outside printable ASCII cannot be typed. No password means an open network. `wpa_supplicant` only finds a
hidden network when it asks for it by name, so for a network entered through OTHER NETWORK, and only for that one, Meraki+
writes `scan_ssid=1` into the conf. With that line the machine sends the network's name each time it scans, where anyone
nearby can read it; a visible network does not need it. The name is kept in Meraki+'s own file
`/new_customer/merakiplus/wifi-hidden` and counts only while it is the name of the saved network. Without the file the
network is not hidden; picking a network from the list deletes it.
**The stock UI does not reconnect to a hidden network** (seen on a Gen 2: it shows the name as remembered but stays
offline). It adds its network block without `scan_ssid` (seen in a trace of it). A machine that starts in the original UI is therefore off the
network until Meraki+ runs. When Meraki+ then finds a supplicant that was already running and has not joined 8 s after the
start, and the saved network is a hidden one, it writes its own conf and sends one `RECONFIGURE`.

The keyboard's Wi-Fi layout types all 95 printable ASCII characters and keeps spaces as typed (no
trimming). Names keep lower case, with a dotted zero so `0` and `O` differ; a character the font lacks shows as one `?`
(the name keeps its bytes, e.g. UTF-8: *Café* is shown as *Caf?* and saved as `Café`).

**⇧** works as on a phone: one tap makes the next letter a capital (an amber ring around the key), then lower case again; a
digit, a sign or a space does not use it up. A second tap within half a second keeps capitals on (the key is filled amber,
with a bar under the arrow) until ⇧ is tapped again. A slower second tap turns the single capital off.

**The reasons** under the state line: *THE NETWORK REFUSED THE PASSWORD* (the supplicant's handshake starts and never
completes), *NETWORK NOT FOUND · CHECK THE NAME* (only scanning for 15 s), *NO WI-FI MODULE · WLAN0 DID NOT APPEAR*
(the vendor's init script ran and made no `wlan0`; DIAGNOSTICS' NET line says *NO WLAN0* too), *WI-FI DID NOT START ·
TRYING AGAIN*, *JOINED · WAITING FOR AN ADDRESS* (only once the password was accepted: `wpa_state=COMPLETED`; the link
is up before that), and from the config itself *THE SAVED PASSWORD IS NOT VALID* /
*THE SETTINGS FILE CANNOT BE READ*. While connected: *THE STOCK UI USES THE SAME NETWORK*.

**Rules.**

- **CONNECT** writes `ssid`, `password` and `wifionoff` = 1 to `config.json` in **one** write through the settings save
  path (backups, tmp → verify → rename, `config_writes.log`, RESTART_NEEDED). Every other byte is kept; the strings are
  escaped as cJSON escapes them. A config without the keys (rebuilt after the stock UI's factory reset) gets them as the
  last top-level keys, in cJSON's layout. A config with the key twice is refused and left untouched.
- **The config write log never holds the password or the name** — only their lengths (`wifi ssid(9 bytes) password(11 bytes)
  wifionoff 1->1`). The network guard's own log in `/tmp` (RAM, lost at power-off) names the network it joins, as it
  did before, never the password. The typed copy of the password is wiped from memory once it is saved or abandoned.
- **Then the network guard applies it at once:** `wpa_supplicant.conf` is written from the new values and the running
  `wpa_supplicant` is told to `RECONFIGURE` over its control socket (`/tmp/wifi/run/wpa_supplicant/wlan0`) — never
  killed, never signalled. The old address is replaced by `udhcpc` once the new network is joined. With Wi-Fi off or no
  supplicant running, the bring-up starts at once instead of at the 30 s recheck. RECONFIGURE waits up to 1 s for its
  answer; a supplicant that does not answer is left alone (logged) and asked again every 3 s, five times in all; after
  that the new network applies at the next start. Every command is sent without blocking from its own client socket, so a
  hung supplicant can never stall the screen or the controller link.
- **No frame goes to the controller.** Read-only mode shows the view with BACK only and *READ-ONLY MODE*.
- **The list** asks the same control socket: `SCAN_RESULTS` at once (the supplicant's cache), `SCAN`, then
  `SCAN_RESULTS` once a second until the scan has reported (6 s), and a new `SCAN` every 15 s — only while the list is
  on screen. One row per name (the strongest access point); nameless entries (hidden networks) are left out; the SSID column's escapes
  (`\xNN`, `\"`, `\\`) are undone. Rows keep their place once shown (a network seen later is added at the end, before
  OTHER NETWORK), and the list is not updated while a finger is on the screen, so it never moves under one. A scan while connected interrupts the connection for a moment; that is the
  supplicant's own scan.
- **No supplicant, no list:** on a Meraki+ boot the network guard starts `wpa_supplicant` only for a valid saved network
  with Wi-Fi on. When none is running, opening the list asks for one at once: with a saved network the normal bring-up
  (its retry wait skipped); with none saved (after the stock UI's factory reset), Wi-Fi off or an unusable password, a
  **scan-only start** — the same steps as stock's `MI_WLAN_Init` / `MI_WLAN_Open` (the init script if `wlan0` is
  missing, `ifconfig wlan0 up`, `wpa_supplicant`) with a `wpa_supplicant.conf` that has the global lines and **no
  network**, and no `udhcpc`. Nothing is joined and `config.json` is not touched; the supplicant is left running when
  the list is closed (it is idle without a network). CONNECT then writes the network into the conf and `RECONFIGURE`s
  that same supplicant. Nothing is started while the list is not open.
- **Only WPA/WPA2-PSK and open networks can be saved:** the conf file holds `key_mgmt=WPA-PSK` or `NONE`, as stock's.
  A WPA2/WPA3 transition network is WPA2-PSK and is offered.
- A name with bytes outside printable ASCII goes into `wpa_supplicant.conf` in hex (`ssid=436166c3a9…`), as
  `wpa_config_write_string` writes it.
- The view polls the supplicant's `STATUS` once a second while it is open, and only then.

Self-test sections *SYSTEM > WI-FI* (the writer, the log, the rules, RECONFIGURE on a healthy stack, the bring-up with
Wi-Fi off, each reason) and *SYSTEM > WI-FI on screen* (the row, the view, the list: cache, scan, order, one row per
name, hidden and unsupported networks, rescans, BACK; the password keyboard: every printable character, the `*` field;
CONNECT from the list with an open and a UTF-8 network, the limit, no supplicant, read-only), the scan-only start (no
network saved; Wi-Fi off) and CONNECT on it; scenarios `wifi_setup`, `wifi_hidden`, `wifi_first_setup` (a cold boot after a
factory reset) and `wifi_wrong_password`. Tested on a Gen 2 (controller V5.1.4): the list, CONNECT with the right and with a wrong
password, joining a hidden network, rejoining it after a power cut (BOOT UI = MERAKI+) and after a switch from the stock UI,
⇧. Not yet confirmed on a machine: the start with no network saved, the HIDDEN NETWORK notice.

## 32. Dial-in (v6.30)

The rules are in [dial-in.md](dial-in.md); this is where they show. Dial-in never gets a screen of its own in the way
of a shot: it speaks on the result that is already there, and everything else is one tap further.

**The journey.**

1. **Pull a shot.** Nothing to set up; DIAL-IN MODE is ASK FIRST out of the box.
2. **The result says it** (§24). The small TIME label over the shot time becomes a pill with the verdict and the one
   thing to do: *FAST · 2 FINER ›*, *SLOW · DOSE −0.2 G ›*, *FAST · TASTE? ›* or *SLOW · TASTE? ›* (a first,
   middling miss: rate it and one shot is enough, dial-in.md §3), *PULL ONE MORE ›* (the first shot
   after a grinder change), *ON TARGET · TASTE? ›*. Amber when something should change,
   green when on target. The sub-line (*DOSE 18.5 G · 1:2.0*) and everything else stay as they are. A shot that does
   not count says *NOT COUNTED* on the pill (the card says why); a brew by time shows the plain result.
3. **A tap on the pill or the time opens the dial-in card** (below). Tapping nothing is fine too: the advice is
   remembered.
4. **Turn the grinder.** While the dial is not where the hint says, HOME at rest shows *SET GRINDER TO 13 ›* (in the
   bean pill's place without a bean, as a line under it with one), the GRIND page's ruler carries the tab *DIAL-IN 13*
   instead of the tag's *TRY 10–14*, and the bean card says how many steps. All of them follow the dial live and go
   away when it is there.
5. **Next shot** — and so on, until GOOD.

**The card** (SYSTEM view `dial`; back chevron on top, also BREW › DIAL-IN):

| y | What |
|---|---|
| 72 | *DIAL-IN · <bean>* (*NO PRESET* without one) |
| 92 | the advice, big: *1 FINER →*, *DOSE +0.2 G*, *WEIGHT +2 G*, *TEMP +1°*, *ON TARGET*, *DIALLED IN*, *PULL ONE MORE*, *NOT COUNTED*. The arrow points the way the ruler's marker has to move (FINE is right, as on the hopper) |
| 124 | *23.9 S · TARGET 28.0 S* |
| 150–215 | **the time ruler**: target ± 10 s, a tick per second, the green band = on target, the green line = the target, dots = the bean's earlier shots (green = tasted GOOD), the tab = this shot (amber outside the band) |
| 234 | *HOW DID IT TASTE?* — or what the answer means: *SOUR: MORE WATER CONTACT*, *BITTER: LESS WATER CONTACT*. On a shot more than 4 s off its time whose dose trim ends, *GET THE TIME RIGHT FIRST*: both answers leave the advice as it is |
| 249 | **SOUR · GOOD · BITTER**. One can be lit; tapping it again takes it back. Dim on a shot that does not count |
| 302 | what changes, as from > to: *DOSE 18.5 > 18.7 G · TAP APPLY* (amber), *· DONE* (green) once applied, *DOSE BACK TO 18.5 G* when the dial moves and a dose trim ends (dial-in.md §2, 4), *GRINDER 16 > 15*, or a note (*GET THE TIME RIGHT FIRST*, *THE GRINDER IS AT ITS END*, *THIS SHOT IS THE TARGET NOW*) |
| 317 | **APPLY** (amber, only when something waits), then **UNDO · DONE**; **TO PRESET** when the bean is dialled in and its preset differs (dial-in.md §6); otherwise **DONE** |
| 377 | *RESET DIAL-IN* — two taps (*TAP AGAIN TO RESET*): the bean's trims, target and shots are forgotten |

**ASK FIRST and AUTO** differ in one thing: in AUTO a dose, weight or temperature change is already applied when the
card opens (UNDO · DONE), and the pill on the result says what was done. So AUTO only saves the APPLY tap: the advice is
the same, the grinder is a hint you follow by hand in both, and you still answer SOUR · GOOD · BITTER.

**Rows.** BREW gets three rows after HEAD TEMP: DIAL-IN (opens the card; second line: the bean's state — *NO SHOTS
YET*, *LAST SHOT 23.9 S*, *SET GRINDER TO 13*, *DIALLED IN*), DIAL-IN MODE and TARGET TIME.

**Why it is laid out this way.** The verdict belongs next to the number it judges, so it sits on the shot time
instead of in a new place. The card answers three questions top to bottom: what happened (ruler), what did you think
(taste), what now (change + button). The ruler is the same idiom as the grind size ruler (§26), so *finer* points the
same way everywhere.

Self-test section *dial-in*: the advice table, the levers' turn order and limits, the layer and its frames, ASK FIRST
vs AUTO, UNDO, a row saved by the user, the bean switch, TO PRESET, RESET, the file (round trip, bad values), the
rows, the pills and the hit targets. Scenarios: `dial_in_hint`, `dial_in_auto_dose`, `dial_in_taste`,
`dial_in_taste_early`, `dial_in_preset`.

## 33. Manual and automatic pre-infusion (PRE-INFUSION = MANUAL, AUTO)

**Verified on a Gen 2 machine (controller V5.1.4):** END PRE-INFUSION ends pre-infusion early, as
[PARITY §4](dev/PARITY.md#4-mcu-side-interpretation-of-pre-infusion) predicts; without a tap, extraction starts after 30 s; with steam
running, the shot stops by itself and the milk goes on to its temperature, where the steam turns off.

PRE-INFUSION is OFF, TIMED (the stock UI's *on*: PRE-INF. TIME) or **MANUAL**: pre-infusion runs until you tap **END PRE-INFUSION**
(in the chart's place, 248 × 40 px at y 230, touch area 248 × 52), then the same shot goes on to extraction. MANUAL hides PRE-INF. TIME, which it does not use. The stock
UI's switch only knows 0/1, so MANUAL is saved as *on* plus the line `preinf=manual` in Meraki+'s file `timing` (§30);
the stock UI then runs its own timed pre-infusion.

| | Frame | Controller |
|---|---|---|
| SAVE, and before a brew if the mirror differs | word 113 high byte = **30** (sub112 len2 / len3) | the recipe setup copies it to the low byte at the start: pre-infusion lasts 30 s at most |
| END PRE-INFUSION | sub113 len1, low byte = the whole seconds run so far − 1 (0..30) | brew-ctl compares its timer with the low byte on every pass (`0x2000`): the time is up, extraction starts |

* **If nobody taps END,** or the display hangs or loses the link, the controller itself goes on to extraction after 30 s. The
  weight stop and the brew time limit still apply.
* **Confirmation:** the button goes away and the chip says EXTRACTION only when the controller reports it (work_sta bit 9). No
  reply, or still in pre-infusion after 5 s: *PRE-INFUSION NOT ENDED · TRY AGAIN*.
* **The brew time limit** is word 13 + word 113 low byte, so END lowers it too. That is why END sends the time run and not
  0, and why BREW MODE = TIME does not subtract the pre-infusion from word 13 in MANUAL: its backstop can come up to 30 s
  late, never early. BREW TIME still counts from the start of the brew, pre-infusion included.
* **Steam:** STOP BREW and HOLD·STEAM / STOP STEAM stay where they are, so steam can be started, stopped or left running. The controller
  does not heat the steam boiler during pre-infusion ([concurrent-brew-steam.md §3.4](concurrent-brew-steam.md)), so a long
  one draws the steam from what the boiler holds.
* **Controllers below 5.0** never report the end of pre-infusion, so MANUAL and AUTO cannot be saved there (*NEEDS CONTROLLER 5.0+*).
* **Dial-in** does not judge a shot in MANUAL or AUTO: the shot time includes a pre-infusion that differs every time.

### AUTO: until PRE-INF. WEIGHT is in the cup

**Tried on a Gen 2 machine (controller V5.1.4) with 1 g; other weights in the simulator only.** AUTO is MANUAL with Meraki+ tapping END PRE-INFUSION: the same 30 s, the same
frame, the same confirmation, saved as `preinf=auto`. HOME says *UNTIL 1.0 G IS IN THE CUP*; the button stays, so you can end it earlier.

* **PRE-INF. WEIGHT** (0.5 to 4 g in 0.5 g steps, default 1.0) takes the place of PRE-INF. TIME. It is Meraki+'s own: `preinf_w=` in `timing`.
* **The trigger** is PRE-INF. WEIGHT more on the brew scale (word 39) than at the start of the brew, held for 0.5 s. The start is not the controller's
  zero but the mean of the 2nd second of the brew: in the UART recordings the scale rests as low as −0.9 g during pre-infusion and wobbles
  by up to ± 0.6 g. With that wobble neither 0.5 g nor 1 g ends a shot without coffee; if it were
  twice as strong, 0.5 g would in about 1 of 11 shots (calculated), 1 g would not. That is why there is no smaller choice.
* **The delay:** at 0.3 g/s END goes out about 4 s after the first drop, at about 1.3 g, with 0.5 g after about 2.7 s, at 0.8 g (calculated from the recorded wobble; nobody has
  recorded a pre-infusion with coffee in it).
* **A cup that is put down, moved or lifted** changes the reading by 3 g or more from one reading to the next (about 0.15 s). That is not
  coffee: AUTO takes a new zero, which takes 2 s. Leaning on the cup with 1 to 3 g for half a second does end pre-infusion.
* **No coffee, no weight reading, no display:** the controller goes on to extraction after 30 s, as in MANUAL. If END is not confirmed, AUTO
  sends it again after the 5 s message.
* **DROPS** keeps its own rule (0.3 g from the controller's zero), so it can differ a little from the moment AUTO reacts to.

SIM: ctrl `action preinf_end`, state `stop.preinf_end` / `preinf_ok` / `preinf_fail`, layout name `preinf_end`; scenarios
`manual_preinfusion`, `manual_preinfusion_limit`, `manual_preinfusion_steam`, `auto_preinfusion` and `auto_preinfusion_no_coffee` (`mcu_sim` event
`pre_weight`). Self-test sections *PRE-INFUSION = MANUAL* and *= AUTO*.

## 34. Remove Meraki+ (issue #52, v6.30)

*SYSTEM › STOCK UI › REMOVE MERAKI+* does without a computer what `./revert.sh --purge` does with one: the machine gets its
original files back and the stock UI starts. How it works underneath: [boot.md](boot.md) §5.4.

| View | What it says | Buttons |
|---|---|---|
| **REMOVE MERAKI+** | the machine goes back to ORIGINAL; presets, schedule and backups are deleted; the machine's settings and Wi-Fi are kept | CANCEL · CONTINUE |
| **REMOVE MERAKI+?** | keep the machine switched on; only a computer can put Meraki+ back | CANCEL · REMOVE NOW |
| *REMOVING MERAKI+* | the last picture, until the stock UI draws (a few seconds) | – |
| **LOCKED** | the reason, and *NOTHING HAS BEEN CHANGED* | BACK |

- **Asked twice.** The two amber buttons are in the same place, so REMOVE NOW ignores a tap in its first second: a double
  tap answers only the first question. CANCEL, the chevron and a swipe leave without a change.
- **Kept:** everything in the stock UI's own files, so settings saved in Meraki+ stay in effect, and the Wi-Fi network.
- **Deleted:** all of `/new_customer/merakiplus`: presets, schedule, dial-in, sounds, language, the settings backups.
- **Refused, with the reason**, when something needed to undo the install is missing or damaged (the backup of
  `demo.sh` or of slot B's program, the stock UI itself, slot B not mounted), when a copy does not pass its check, in
  read-only mode and in run.sh mode. Nothing has been changed then; `./revert.sh` from a computer says more
  (open *REMOTE ACCESS* first).
- **Blocked with a toast** while the machine does anything, a SAVE or a tag's recipe is being written, or an update runs.
- **If the stock UI does not start**, Meraki+ takes the screen back, says so and deletes nothing. The original files are
  already in place: the same button tries again, and a restart starts the original UI.

Self-test section *REMOVE MERAKI+*; scenario `remove_merakiplus`; `tests/test_installer.py` compares the files it leaves
with those of `revert --purge` after a real install on the mock display. Tested on a Gen 2 (2026-12-23): removed twice, every original file back, the switcher
stopped, a restart afterwards starts the stock UI. A power cut during the removal was only simulated.

## 35. MQTT and Home Assistant

Meraki+ can send what the machine does to an MQTT broker on your own network: temperatures, readiness, faults, counters, and a
record of every shot. Home Assistant then shows the machine as a device by itself. **It is off until you set it up, it only
sends, and nothing on the network can control the machine through it.** Topics and records: [integrations.md](integrations.md)
§5 and §6. Tested in the simulator with a real Mosquitto broker and Home Assistant 2026.12.3. The set-up on the display has not yet been run
on a machine.

**Set it up on the machine.** You need an MQTT broker on your network. With Home Assistant that is its Mosquitto app (Settings ›
Apps, formerly Add-ons) plus the MQTT integration. Then:

1. *SYSTEM › MQTT › SET UP*. The machine asks your network, for at most 3 s, whether an MQTT broker or Home Assistant is there, and
   tries port 1883 at the address Home Assistant answers from. It never tries other addresses.
2. What you do next depends on what it finds:

   | It shows | You do |
   |---|---|
   | FOUND, a name and an address | USE THIS, or OTHER BROKER |
   | a list | tap yours (at most four are listed) |
   | FOUND, but NO MQTT BROKER ANSWERS THERE | HOW TO ADD ONE lists the steps in Home Assistant. For a broker on another port or device: OTHER BROKER |
   | YOUR BROKER? NO BROKER ANNOUNCED ITSELF | TYPE ADDRESS. This is normal: most brokers without Home Assistant do not announce themselves. Your router's device list shows the address; the first part is filled in on most home networks. Another port than 1883 goes behind it, as `:1884` |

3. Type the user name (*merakiplus* is filled in) and the password. A broker without a login skips this.
4. CONNECTED: the machine has logged in once and only now saved the settings. In Home Assistant the device *Meraki* appears under
   Settings › Devices & services › MQTT. For other programs the screen shows the topic to read.

NOT CONNECTED says what went wrong: the login, the address, the port, or an address outside your network. Nothing is saved then, and
a broker that was already set up stays in use.

**Which login.** With Home Assistant, add a separate user for the machine (Settings › People › Users) and **do not make it an
administrator**. Mosquitto accepts Home Assistant's users, so there is nothing more to set up. The catch: such a user can also sign in to
Home Assistant, and by default read and write every topic on the broker. The stricter way is a login of the broker's own, in the Mosquitto
app's configuration under *Logins*: it does not open Home Assistant. On any Mosquitto, access rules can also limit it to its own topics:

```
user merakiplus
topic write merakiplus/#
topic write homeassistant/device/merakiplus_<id>/config
```

The `<id>` is on the CONNECTED screen, behind `merakiplus/`, if Home Assistant was not found, and in `mqtt --show` (below).

**CHANGE BROKER**, under the on/off button, goes through the same steps; the old broker stays in use until the new one has accepted the
login. **FORGET** (two taps) removes the address, the user name and the password. The machine's random id and its counters stay, so after a new
set-up Home Assistant sees the same device. The old broker keeps the last records, with the machine marked offline
([how to remove them](integrations.md#10-security-review)).

**From a computer instead.** The command does the same and has a few more options. A display that was set up with it needs nothing new after an
update. Open *SYSTEM › REMOTE ACCESS*, then run:

```sh
python3 tools/merakiplus.py mqtt --ip <display-ip> --host <broker-address> --user merakiplus
```

It asks for the password, shows neither it nor its length, and prints the access rules with your `<id>`. Use the broker's IP address:
names ending in `.local` usually do not work there. `--broker-port` sets another port, `--show` prints the settings without the password,
`--disable` switches MQTT off, `--no-live` leaves out the values sent twice a second during an activity, `--no-discovery` leaves out Home
Assistant's own document.

**Other programs.** openHAB with its Home Assistant binding (5.2 or newer) can find the machine by itself. In Node-RED you read the topics with an
*mqtt in* node. ioBroker makes a state for each topic; the values are inside its JSON. This is from their documentation, not tried here.

**SYSTEM › MQTT** is one row; its value is the state. The view has TURN ON or TURN OFF, and CHANGE BROKER below it.

| Row | View | Meaning |
|---|---|---|
| NOT SET UP | NO BROKER SAVED | SET UP |
| OFF | NOTHING IS SENT | the settings are kept |
| CONNECTING | the same | |
| CONNECTED | CONNECTED · SENT 3 S AGO | |
| OFFLINE | NO CONTACT WITH THE BROKER | it tries again, at most a minute apart |
| CHECK | the reason | the broker refused the login, its address is not on your own network, the settings are not valid, or the helper is missing or keeps stopping |

* **A shot** is what HOME calls a brew; a cleaning cycle is not one. The record is sent when the weight in the cup has settled, at most 15 s after
  the stop. A brew under 15 s or 2 g is kept as `short`.
* **The dose** is the weighed one if the grind ended at most 5 min before the brew. Otherwise the target is sent, marked as such. HOME
  accepts a grind up to 30 min old, so the two can differ after a long pause.
* **The live values** (power, cup weight and flow, off by default in Home Assistant) are *unknown* while nothing runs.
* **The counters** (shots, grinds, coffee, hot water, steam time) start at the first use and count only while MQTT is on.
* **When the broker is away**, brewing goes on as usual. Up to 32 events are kept and sent later; of the shot records only the newest.
* **The password** is stored on the display and crosses your network unencrypted, so do not reuse one. The display never shows it after it is saved. `./revert.sh` and
  *REMOVE MERAKI+* delete it.

**Try it without the machine:** `./build.sh host`, then `python3 tools/mqtt_demo.py --host <broker-address>` plays a grind, a shot, steam and a tank fault
through the real helper as the device `demo0001`.

Self-test sections *MQTT*; `tests/test_mqtt.py`; scenarios `mqtt_shot`, `mqtt_broker_outage`, `mqtt_off_default`, `mqtt_stop_brew`, `mqtt_toggle`, `mqtt_setup_typed`,
`mqtt_setup_found`, `mqtt_change_fails` and `mqtt_change_broker`.

## 36. Milk sensor fault (issue #88)

The controller reports a broken milk temperature sensor as word 35 bit 4 (`0x0010`, code E2). When that is the **only**
error bit, the machine stays usable:

| | With only the milk sensor fault |
|---|---|
| Grind, brew, hot water, cleaning cycle | start as usual |
| Steam from the display (HOME, the STEAM page, HOLD STEAM during a brew) | refused: it stops at the milk temperature, which is not known. The screen already says *MILK SENSOR FAULT*, so a pop-up says it only where the screen does not (HOLD STEAM, or a shot result on HOME) |
| Steam with the lever | not controlled by Meraki+, unchanged; the screen and the result show *ERR* instead of the milk temperature, with an empty ring and a flat curve |
| HOME | *READY* / *HEATING UP* as usual, with *MILK SENSOR FAULT* in amber in the sub-line (a shot result, an activity or a weight on the scale takes that line while it is shown); DIAGNOSTICS shows E2 |

* **Any other bit** in words 34 / 35 / 36, alone or together with this one, is still ERROR and blocks every start.
* **Evidence:** issue #88, an owner's machine with this fault: the stock UI brews and grinds and blocks only automatic
  steam, and the extraction lever still brews in Meraki+. For hot water, the controller's own error masks do not include
  the bit ([water-dosing-compat.md §1.1](water-dosing-compat.md#11-hot-water-control-0x1b8c-called-every-10-ms-cycle)).
  Not yet run with this change on a machine with that fault.
* **Tests:** UI self-test section *milk sensor fault*; scenarios `fault_milk_sensor` and `fault_e2`.
