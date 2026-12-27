# Dial-in — the shot adjusts itself (specification)

Status: **implemented; ASK FIRST and AUTO checked on one Gen 2 (§9).** The rules are covered by the
selftest (`st_dial`) and four simulator scenarios (`dial_in_*`). The numbers in §3 are rules of thumb to start from,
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
2. **Time first, taste second.** A shot far off its time says little about the recipe, so SOUR / BITTER on such a shot
   only adds a note (*GET THE TIME RIGHT FIRST*); the advice stays the grinder.
3. **One change at a time.** Every shot gives one piece of advice. Mixed changes cannot be told apart afterwards, so
   a taste answer on a shot that is off its time does not add a second change on top of the time advice.
4. **The smallest lever that is big enough.** A small error is a dose trim (0.2 g), a large one a dial step. The dose
   returns to the recipe whenever the dial moves, so trims do not pile up.
5. **One shot is not a trend.** Home espresso scatters by a couple of seconds from shot to shot, so the on-target
   window is wide (± 2.5 s) and a middling miss only moves the dose when the shot before it missed the same way. A big
   miss is answered at once. (Machines that correct on every shot are known to send their owners back and forth; the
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
| 2.5 s < \|e\| ≤ 4.0 s, and the shot before missed the same way | FAST / SLOW | dose ± 0.2 g (more coffee = a slower shot); at the dose limit: 1 dial step |
| same, but the first miss (no shot before, it was on target, or it missed the other way) | PULL ONE MORE | none; *ONE MORE LIKE THIS MOVES THE DOSE* |
| same, first shot after a dial change | PULL ONE MORE | none: one more shot |
| \|e\| > 4.0 s (5.5 s on the first shot after a dial change) | FAST / SLOW | grinder, at once: `round(|e| / s-per-step)` steps, 1..4, finer when fast; the dose trim goes back to 0 |
| the dial is at the end of its range | — | *THE GRINDER IS AT ITS END* |

*Seconds per dial step* starts at **3.0 s** and is learned per bean: when two shots in a row have the same recipe and a
different dial position, the measured value (1..8 s per step) is averaged in (kept within 1.5..6 s). With GRIND MODE =
TIME the dose cannot be trimmed by weight, so the dose rows are skipped: beyond 2.5 s the grinder moves.

**Taste** (only on a shot that counts and is on target, i.e. inside the 2.5 s window; on any other shot SOUR /
BITTER leave the time advice as it is and add *GET THE TIME RIGHT FIRST*):

* **GOOD** — the bean is *DIALLED IN*: `target = this shot's time` (15..45 s), locked. Later shots are held against
  it. With a preset, the button becomes TO PRESET (§6).
* **SOUR / BITTER** — one lever per answer, in turn, skipping one that has no room left:
  1. **Brew weight ± 2 g** (max ± 4 g, ratio kept within 1:1.5..1:3). Sour: more.
  2. **Target time ± 3 s** (15..45 s) with the grinder hint that goes with it. Sour: longer, so finer.
  3. **Brew temperature ± 1 °C** (max ± 2 °C). Sour: hotter.

  When none has room: *TRY ANOTHER RECIPE OR FRESHER BEANS*. Tapping the same answer again takes it back.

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
  If APPLY RECIPE stored a complete recipe separately, any successful SAVE of these three settings
  clears that override for the next preset application. Other active settings stay in effect until then.
  The library preset and shot history are unchanged.
* DIAL-IN MODE = OFF: the trims are taken off the controller again; the file keeps them.

## 5. Per bean, tied to the preset

Each preset has one active bag. Switching coffees leaves the other coffee's bag open. START BAG archives
a used bag and clears learned advice. Dates alone do not count as use. Starting again before the first
shot reuses the same bag ID and display number, even with a full archive.

The recipe stays with the coffee across a restart or a switch to another preset. For example, a 37 g
preset with a +2 g correction still gives 39 g. APPLY RECIPE stores the difference from the preset
after the controller acknowledges the settings. When the difference exceeds a dial-in limit, a field
is missing from the preset or dial-in is off, store the chosen targets separately for this exact preset.
This leaves the automatic adjustment limits, library and NFC tag unchanged. RESET DIAL-IN clears the
active shots, advice and recipe corrections, keeping the bag ID, dates and archive.

* Keep up to 32 preset histories plus space for the unlinked dial (`-`, six shots). If the table fills,
  reuse a deleted preset's slot first, then the least recently used entry.
* Keep up to 25 counted shots per bag, 75 per coffee and 750 across the machine, including the unlinked dial.
  Each preset has one active bag and up to three archived bags.
  A fourth archived bag displaces the oldest. Every bag keeps a machine-wide ID independent of its dates
  and position. The display numbers bags separately for each preset, starting at B1 in English or P1
  in German and Danish. Its current number is `older_bags + archived + 1`. Subtract the archive slot
  (1 for the most recent previous bag) to find a retained bag's number. When a full archive rolls over,
  only that preset's `older_bags` increases. Editing dates or resetting dial-in leaves the number unchanged.
* At the per-coffee limit, remove the oldest archived shot of that coffee first. At the machine limit,
  remove archived shots by day, falling back to the opening date. Break ties by least recently used
  coffee and then archive order. Only when no archived shots remain, trim active bags to a minimum
  of six shots each. Bag dates, IDs and the daily GOOD summaries remain available until the bag rolls
  out of the archive. Apply these limits after loading and before writing the file.
* The shot number counts from the beginning of that bag. After shot 26 the earliest possible point is shot 2.
  Swiping right on the graph moves six shots back and swiping left moves forward. Tap the arrows for
  the same actions. A swipe outside the graph retains the normal navigation behavior.
* CHOOSE SHOT lets you compare any two retained shots under this preset. Archives and manual comparisons
  are read-only. Only the latest GOOD shot in the active history can supply a recipe for APPLY RECIPE.

Tapping a tag or applying a preset switches the bean: its trims come with it, and its grinder hint takes the place of
the tag's printed grind range on the bean card, HOME and the GRIND page (*DIAL-IN 13* instead of *TRY 10–14*) — the
range on the tag is the roaster's guess for every grinder, the hint is what this grinder needed.

### Starting grind from previous bags

When the roast date is known, NEW BAG previews the recommendation that START BAG would produce.
The preview includes the outgoing bag and up to two older ones, leaving the archive unchanged until START.
The bean card and GRIND ruler use the same recommendation after that. An active dial-in hint or lock
takes precedence. OFF disables the learned recommendation. The dial is always set by hand.

* Each archived bag of this preset contributes at most one GOOD dial, from the day closest to the
  current roast age within three days either way. The later day wins a tie. Invalid dates, readings before
  opening, future readings and dial sizes outside the current grinder scale are ignored.
* Two bags must agree within two dial steps. Use their rounded mean (half up). With three readings,
  use the median, excluding a lone outlier more than two steps away from both others. If no pair
  agrees, or if the roast age is unknown or over 99 days, the original ruler remains in effect.
* Shots are dated when captured. For a given day, keep the latest GOOD with a usable dial.
  The latest result remains editable under the usual dial-in rules. A GOOD is folded into
  the profile when it leaves the retained history or the bag is archived. This keeps withdrawn ratings out of the
  profile. Store up to 16 distinct days per bag and use the local day to recalculate age after date edits.
  Older undated shots can supply a last-good fallback but cannot teach a roast-age preference.

## 6. TO PRESET

When a bean with a preset is dialled in (GOOD) and its recipe now differs from the preset — a trim, or another dial
position — the card's button is **TO PRESET**. It does exactly *UPDATE FROM THE MACHINE* (presets-spec §7): dose, brew
weight, temperature and the dial as it stands go into the library entry, the trims become zero, and no frame is sent
(the controller already has the values). A tag is not written; that stays WRITE TAG on the preset's page.

## 7. The file

The base path is `/new_customer/merakiplus/dialin` (override via `MERAKIPLUS_DIALFILE`).
After a judged shot or a saved change, write two text files. Browsing and comparisons do not write.

* `dialin` stays under 8192 bytes for v6.30. It holds the mode, target, up to 16 profiles (active
  first, then most recently used) and the newest six active shots per profile in five-field form.
* `dialin.bags` holds the full history, including profiles outside that selection. Back up both files
  together. v6.30 cannot display archives or the extra recipe fields.

Both files start with the same snapshot number. Write and verify the full history as
`dialin.bags.next` first. The atomic rename of the compact file commits the pair. On startup,
a matching pending history takes precedence over `dialin.bags`. An uncommitted pending file is ignored.

A save in v6.30 removes the snapshot line. On return, import its settings and match the last shots
by time, yield, dose and grind, preserving recipes and dates on matching shots. Import new shots
without dates or recipe targets. Identical repeated measurements can be ambiguous. A missing profile
may have rolled out of the v6.30 list, so its history is retained. The usual shot limits still apply.

Full file example

```
snapshot=00000001
mode=ask                 off | ask | auto
target=28                TARGET TIME, s (20..40)
lots=4                   last allocated machine-wide lot ID
[bean]
id=469fe0cb              the preset's library id, or - without one
p=0,0,13,30,0,2,0,0,7    target 0.1 s (0 = TARGET TIME), locked, dial hint (0 = none), 0.1 s per step, next lever,
                         dose trim (0.1 g), temp trim (0.1 °C), weight trim (0.1 g), use counter
bag=20750,20764,0,4,0    roast day, opening day, last evicted GOOD dial, bag ID, evicted shot count
s=259,366,185,14,0,185,880,370,20768
                         time 0.1 s, yield 0.1 g, dose 0.1 g, dial, taste (0 none 1 sour 2 good 3 bitter)
                         optional dose setting 0.1 g, temperature word 11, target weight 0.1 g, optional local day
past=20736,20749,13,3,0  archived bag, newest first, last GOOD dial includes retained shots
g=20750,13               optional GOOD day and dial for the preceding bag or past row, up to 16 rows
a=281,368,185,13,2,185,880,370,20750
                         archived shot for the preceding past row, same fields as s
```

The optional `older_bags` line in a bean section counts discarded archive entries. It is omitted at zero.
Files without it start at 1 for the oldest retained bag of each coffee. Earlier discarded bags cannot be
reconstructed from global IDs. An optional `restored` row holds the preset key in hexadecimal followed
by dose, temperature and weight in the preset's native units when adjustment alone cannot restore a recipe.

On upgrade, the loader streams the previous file and retains the newest shots within these limits.
Missing IDs are allocated locally and stored on the next save, which also makes any trimming permanent. Old s rows always belong to
the active bag, even when they follow a past row. Metadata-only archives remain visible with zero shots.

Day numbers use the same local calendar as the roast date wheels. Five- and eight-field shots remain readable. Only a
GOOD shot with all three valid settings can be applied. The comparison uses the measured yield. The restore action
uses the target weight and the existing preset apply path, including controller acknowledgement and rollback.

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

* **On a machine:** the dose and temperature trims; whether word 37 at the end of a grind is the position the dose was
  ground at; that SWITCH TO ORIGINAL shows the trimmed values in the stock UI and nothing else.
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
of "finer" at the end of the dial, a wide on-target window, and no dose change on a single miss. What it does that
none of them do: the taste answer moves the target.
