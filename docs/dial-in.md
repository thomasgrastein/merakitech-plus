# Dial-in — the shot adjusts itself (specification)

Status: **implemented; ASK FIRST and AUTO checked on one Gen 2 (§9).** The rules are covered by the
selftest (`st_dial`) and five simulator scenarios (`dial_in_*`). The numbers in §3 are rules of thumb to start from,
not measurements of this machine. The idea of a dial-in that belongs to a CoffeeSense bean was first proposed in [pull
request #29](https://github.com/thomasgrastein/merakitech-plus/pull/29) (a design proposal by matzex); this builds on
it. How it looks is in [ui-guide.md](ui-guide.md) §32.

**Dial-in looks at every shot, says what to change for the next one, and changes what the machine can change by
itself.** The taste sets the target; the numbers steer towards it.

## 1. What the machine can measure and what it can move

| | Read | Write | Role |
|---|---|---|---|
| Shot time (brew bits up → down) | yes, 0.1 s | — | the signal |
| Yield (brew scale) | yes, 0.1 g | — | says whether the shot counts |
| Dose (grind scale) | yes, 0.1 g | word 4 `S_GRINDW`, 0.1 g | fine control of the time |
| Grinder dial | word 37, read-only | **no** (mechanical) | coarse control of the time: a hint |
| Brew weight | — | word 23 `S_BREWW`, 1 g | taste |
| Brew temperature | — | word 11 `S_BREWT`, 1 °C | taste |
| Taste | the person | — | the target |

There is no pressure or flow sensor good enough to judge a shot by (the ≈BAR estimate was removed in v6.29), and the
display cannot turn the grinder. So:

* **The grinder dial is a hint**, shown where the dial already is: on the result, the dial-in card, HOME and the GRIND
  page's ruler.
* **Dose, brew weight and temperature can be set**, with frames the stock UI also sends, inside the same intervals as
  the setting rows (frame policy unchanged).
* **Time is the signal, not the goal.** A shot at 28 s can still taste sour. Only the person can say so; three buttons
  (SOUR · GOOD · BITTER) are the whole taste input.

## 2. The principles

1. **Taste decides.** GOOD makes this shot's time the bean's target, whatever the TARGET TIME row says. SOUR means
   under-extracted (more contact with the water), BITTER over-extracted (less).
2. **Time first, taste second, but never against the taste.** A shot more than 4 s off its time says little about the
   recipe, so SOUR / BITTER on it only adds a note (*GET THE TIME RIGHT FIRST*); the advice stays the grinder. From 2.5
   to 4 s off, the taste counts on the first shot: when it fits the time (fast and sour, slow and bitter) the dose moves
   right away, when it goes against it (fast and bitter, slow and sour) the time gives way and becomes the target
   ([issue #82](https://github.com/thomasgrastein/merakitech-plus/issues/82)).
3. **One change at a time.** Every shot gives one piece of advice. Mixed changes cannot be told apart afterwards, so
   a taste answer never adds a second recipe change on top of the time advice: it confirms it or replaces it.
4. **The smallest lever that is big enough.** A small error is a dose trim (0.2 g), a large one a dial step. The dose
   returns to the recipe whenever the dial moves, so trims do not pile up.
5. **One shot is not a trend.** Home espresso scatters by a couple of seconds from shot to shot, so the on-target
   window is wide (± 2.5 s) and a middling miss that nobody rated only moves the dose when the shot before it missed
   the same way. A big miss is answered at once. (Machines that correct on every shot are known to send their owners back and forth; the
   commercial ones average several shots — §10.)
6. **The first shot after a dial change is not trusted fully** (grounds of the old setting are still in the chute): it
   gets 1.5 s more slack, and a middling miss is answered with *PULL ONE MORE* instead of a change.
7. **Bounded.** Every trim has a hard limit (§3). When the limits are reached the card says so and suggests another
   recipe or fresh beans instead of pushing further.
8. **Nothing behind your back.** The default mode ASK FIRST changes nothing without APPLY. AUTO applies by itself and
   shows what it did; UNDO takes it back. Saving a row yourself drops dial-in's trim on that row — your value wins.

## 3. The advice (`di_eval`)

A pure function of the bean's state before the shot, the shot, the shot before it, the taste and the limits.
`e = target − shot time` (positive: too fast).

| Shot | Verdict | Advice |
|---|---|---|
| under 10 s, or under 85 % of the brew weight | NOT COUNTED | none; the shot is not stored |
| brew by time (BREW MODE = TIME), or PRE-INFUSION = MANUAL or AUTO | — | not judged at all |
| \|e\| ≤ 2.5 s | ON TARGET | none; the result asks *TASTE?* |
| 2.5 s < \|e\| ≤ 4.0 s, and the taste fits (fast and SOUR, slow and BITTER), or not rated and the shot before missed the same way | FAST / SLOW | dose ± 0.2 g (more coffee = a slower shot); at the dose limit: 1 dial step |
| same, but the taste goes against it (fast and BITTER, slow and SOUR) | FAST / SLOW | the dose stays, `target = this shot's time`, brew weight ∓ 2 g (see *Taste*) |
| same, not rated, and the first miss (no shot before, it was on target, or it missed the other way) | PULL ONE MORE | none; *ONE MORE LIKE THIS MOVES THE DOSE* |
| same, first shot after a dial change | PULL ONE MORE | none, whatever the taste: one more shot |
| \|e\| > 4.0 s (5.5 s on the first shot after a dial change) | FAST / SLOW | grinder, at once: `round(|e| / s-per-step)` steps, 1..4, finer when fast; the dose trim goes back to 0 |
| the dial is at the end of its range | — | *THE GRINDER IS AT ITS END* |

*Seconds per dial step* starts at **3.0 s** and is learned per bean: when two shots in a row have the same recipe and a
different dial position, the measured value (1..8 s per step) is averaged in (kept within 1.5..6 s). With GRIND MODE =
TIME the dose cannot be trimmed by weight, so the dose rows are skipped: beyond 2.5 s the grinder moves, unless the
taste goes against it.

**Taste** (on every shot that counts):

* **GOOD** — the bean is *DIALLED IN*: `target = this shot's time` (15..45 s), locked. Later shots are held against
  it. With a preset, the button becomes TO PRESET (§6).
* **SOUR / BITTER** — one lever per answer, in turn, skipping one that has no room left:
  1. **Brew weight ± 2 g** (max ± 4 g, ratio kept within 1:1.5..1:3). Sour: more.
  2. **Target time ± 3 s** (15..45 s) with the grinder hint that goes with it. Sour: longer, so finer.
  3. **Brew temperature ± 1 °C** (max ± 2 °C). Sour: hotter.

  When none has room: *TRY ANOTHER RECIPE OR FRESHER BEANS*. Tapping the same answer again takes it back.

That is SOUR / BITTER on target. Off target they work like this:

* **2.5 to 4 s off, the taste fits:** the dose advice from the table, on the first such shot. At the dose limit it is
  one dial step, which goes the way the taste asks. A bean that is dialled in keeps its target.
* **2.5 to 4 s off, the taste goes against it:** this shot's time becomes the target (15..45 s), so lever 2 has been used,
  and the brew weight moves 2 g. Without room for that it is the temperature, then *TRY ANOTHER RECIPE OR FRESHER
  BEANS*. The dose stays and the dial is never moved. The next answer's turn starts after the lever used here. The bean
  is not *DIALLED IN*; only GOOD does that.
* **More than 4 s off (5.5 s after a dial change), or the first shot after a dial change:** the time advice stays as it
  is, with *GET THE TIME RIGHT FIRST*.

A new answer replaces the one before: the advice is worked out again from the bean as it was before the shot. The target
moves with the answer, as GOOD does; the dose, weight and temperature follow in AUTO or after APPLY. UNDO takes back
those three, tapping the answer again takes back all of it.

Limits: dose trim ± 0.4 g in 0.2 g steps, brew weight trim ± 4 g, temperature trim ± 2 °C — always inside the
setting rows' own intervals (10–30.9 g, 80–91 °C raw, 10–99 g).

## 4. The trims are a layer

A trim is never written into the recipe underneath. Like a tag's recipe (presets-spec §4.6), it lies on top:

```
controller value = config.json value → tag / preset layer → + dial-in trim
```

* `di_layer()` puts `under + trim` into the three rows (`SET[].val`); the boot push, a re-push and every start carry
  it. `di_sync()` tells the controller one word at a time through the ordinary frame policy (`setting_mcu_push`), only
  while nothing else is being sent, three tries.
* Before a tag or preset is applied the trims are stripped, so the layer's base stays clean; afterwards the new
  bean's own trims are laid on.
* **config.json is never written** by dial-in.
* SAVE on GRIND DOSE, BREW WEIGHT or BREW TEMP yourself: that row's trim is dropped (`di_user_saved`).
* DIAL-IN MODE = OFF: the trims are taken off the controller again; the file keeps them.

## 5. Per bean, tied to the preset

Dial-in state is kept per **bean**: the preset (library id) the active recipe came from, or `-` for "no preset" (the
machine's own settings). Sixteen beans are kept; the one unused longest goes first. A bean holds its target, whether
it is locked, the grinder hint, the learned seconds per step, which taste lever is next, the three trims and its last
six counted shots.

Tapping a tag or applying a preset switches the bean: its trims come with it, and its grinder hint takes the place of
the tag's printed grind range on the bean card, HOME and the GRIND page (*DIAL-IN 13* instead of *TRY 10–14*) — the
range on the tag is the roaster's guess for every grinder, the hint is what this grinder needed.

## 6. TO PRESET

When a bean with a preset is dialled in (GOOD) and its recipe now differs from the preset — a trim, or another dial
position — the card's button is **TO PRESET**. It does exactly *UPDATE FROM THE MACHINE* (presets-spec §7): dose, brew
weight, temperature and the dial as it stands go into the library entry, the trims become zero, and no frame is sent
(the controller already has the values). A tag is not written; that stays WRITE TAG on the preset's page.

## 7. The file

`/new_customer/merakiplus/dialin` (override: `MERAKIPLUS_DIALFILE`), text, written atomically (temp file, read back,
rename, directory sync) after every judged shot and every tap:

```
mode=ask                 off | ask | auto
target=28                TARGET TIME, s (20..40)
[bean]
id=-                     the preset's library id, or - without one
p=0,0,13,30,0,2,0,0,7    target 0.1 s (0 = TARGET TIME), locked, dial hint (0 = none), 0.1 s per step, next lever,
                         dose trim (0.1 g), temp trim (0.1 °C), weight trim (0.1 g), use counter
s=259,366,185,14,0       up to 6 shots: time 0.1 s, yield 0.1 g, dose 0.1 g, dial, taste (0 none 1 sour 2 good 3 bitter)
```

A value outside its range is dropped on load (0 / the default). A missing or unreadable file means the defaults: ASK
FIRST, 28 s, no beans.

## 8. Settings

BREW page: **DIAL-IN** (opens the card; the row's second line is the bean's state), **DIAL-IN MODE** (OFF · ASK FIRST ·
AUTO, default ASK FIRST) and **TARGET TIME** (20..40 s, default 28 s; a bean that is dialled in keeps its own). Both
are Meraki+'s own (*SAVED · MERAKI+ ONLY*); no frame.

**What AUTO is for:** it saves the APPLY tap, nothing more. The advice is the same in both modes:

| | ASK FIRST | AUTO |
|---|---|---|
| Dose, brew weight, brew temperature | suggested; changed when you tap APPLY | changed at once for the next shot; UNDO takes it back |
| Grinder | a hint; you turn the dial | the same: the display cannot turn it |
| Taste (SOUR · GOOD · BITTER) | you answer | the same |

AUTO suits someone who accepts the advice anyway. ASK FIRST is the default so that a recipe never changes unnoticed.

## 9. Hardware checks

**Checked on one Gen 2** (controller `V5.1.4`, a development build, 2026-12-23, by an owner), in ASK FIRST unless noted:

* The grinder hint shows after a fast shot, follows the dial and goes away at the hinted number; the number on the screen
  matches the dial.
* SOUR on a shot on target offers *WEIGHT +2 G*. After APPLY and switching the machine off and on, the next shot stopped
  about 2 g heavier.
* RESET DIAL-IN brings the recipe's own values back.
* AUTO works as described in §8 (which of the three values it changed was not reported).

**Not verified:**

* **On a machine:** a taste answer on a shot 2.5 to 4 s off its time (simulator only); the dose and
  temperature trims; whether word 37 at the end of a grind is the position the dose was ground at; that SWITCH TO ORIGINAL shows the trimmed values in the stock UI and nothing else.
* **3 s per dial step, and 0.2 g of coffee moving a shot by about 0.8 s, are starting points.** The first is
  learned per bean; the second is not, and is only used for errors of 2.5–4 s, where being wrong costs one more shot.
* **The windows (± 2.5 s on target, 4 s for the grinder) are a judgement**, set wider than a first draft (± 1.5 s /
  2.5 s) after comparing with other machines (§10). They are constants (`DI_BAND`, `DI_WIN`).
* **The simulator's grind model** (`grind_model`, sim/CONTRACT.md) is the same rule of thumb, so the scenarios prove
  the bookkeeping and the frames, not that espresso behaves this way.
* Shot time is measured from the brew bits, pre-infusion included; a recipe with a long pre-infusion wants a longer
  TARGET TIME.

## 10. How other machines do it

Looked up in manuals, patents and reviews in December 2026 (public sources only; none of this is from a teardown).
What they have in common: the shot is judged by the time a fixed volume takes, the dose is a separate loop, and the
grinder is a recommendation. None of them asks about taste after a shot.

| Machine | Dose | Grind | Notes |
|---|---|---|---|
| Breville Barista Express Impress | learned: tamp depth rescales the grind time for the next dose | none | controls puck volume, lags one cycle (patent WO2022133538A1) |
| Breville Barista Touch Impress | same | "too fast / too slow", direction only | reviewers report under 20 s / over 30 s |
| Breville Oracle Jet | fixed | recommends a setting; the user turns the dial | |
| Breville Oracle Dual Boiler | volumetric | motorised, adjusts after each shot | reviewers report a fixed step of about 3 of 45 and no purge after a change, so the next reading is polluted by retained grounds |
| Ninja Luxe Café | by weight, fixed per basket | recommends a setting from the last shot's grind and time against stored curves (patent US12575692B2); the user turns the dial | the step is not clamped; owners report large jumps and recommendations that go back and forth |
| De'Longhi Bean Adapt | per bean profile | recommendation from bean type, roast and fast / slow | waits 3–5 drinks between grinder changes |
| Commercial (WMF, Eversys, Mahlkönig Sync, Dalla Corte) | re-timed after every grind move | motorised | never act on one shot (averages of about five, or several misses in a row); a dead band around the target (WMF: ± 20 %) |

What dial-in takes from this: clamped steps (1..4), slack for the first shot after a dial change, a message instead
of "finer" at the end of the dial, a wide on-target window, and no dose change on a single miss that nobody
rated. What it does that none of them do: the taste answer moves the target.
