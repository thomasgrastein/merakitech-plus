# Dialling in CoffeeSense recipes on the machine — design proposal

As a Meraki owner, I set my dial-in goal to 20 g of ground coffee, 40 g in the cup and a total brew time
of 25–30 seconds. I tap the CoffeeSense tag on my bag and review how its recipe matches my goals. My first
shot at 20 g in and 40 g out takes 15 seconds and tastes very sour. Meraki+ explains why it suggests three
steps finer and 1 °C hotter. I confirm the complete trial recipe, turn the dial and compare the next shot.
If it tastes better, I choose **Save recipe to tag**, review the changes and tap the same bag again. I can use the updated recipe in either UI after compatibility has been
verified for that firmware. If I skip the rating, Meraki+ still proposes a recipe based on the measurements
it has, keeping the temperature when the elapsed time is the only signal.

**Status:** proposal for review, based on Meraki+ v6.26. Taste feedback is optional. The proposed writer can
update a writable roaster tag the user owns after confirmation for that individual write. The feature runs
locally. An account, network connection or phone is unnecessary.

## 1. Summary and scope

| Step | Meraki+ v6.26 | Proposed work |
|---|---|---|
| Read the CoffeeSense tag | Existing MIFARE Classic reader and bean card | Keep an identity and the unmodified recipe for the session |
| Apply a recipe | Existing tag recipe layer, confirmation mode and controller write checks | Bind the acknowledged settings to the shot when it starts |
| Pull a shot and review it | Persistent HOME result with dose, time, yield, ratio and curve | Give the result an immutable shot snapshot after the existing yield-settling window |
| Choose the next recipe | Grind ruler and age-based range on the bean card | Optional ratings and a complete recipe with individually justified changes |
| Save the recipe | Only the roast date can be written to a tag | Add a separate, explicitly armed, verified recipe update |

The existing NFC design expressly excludes writing CoffeeSense recipe data and using the vendor key to encrypt.
The recipe writer in §7 is a change to that project decision and needs maintainer review before implementation.
The local recommendation and trial-shot phases work with the existing read path. [Current NFC design](nfc-plan.md#6-key-handling)
[NFC and result screens](ui-guide.md#26-coffeesense-tags-v626)

The proposal updates a previously read CoffeeSense tag. Blank-tag provisioning, arbitrary NFC data, automated
grinder movement, copying changes to the stock configuration, and a network requirement are outside this scope.

## 2. User flow

1. **Tap and apply.** Use the CoffeeSense card and its configured **Apply on tap** or **Ask first** mode.
   Create the session after a successful apply. The card's **Dial-in goals** row lets the user review
   personal goals or edit them for this coffee before brewing. If the tag's dose or yield differs, show
   both values and ask which recipe to try. An unrecognised tag or a rejected apply creates no session.
2. **Prepare and pull.** Use the existing grind ruler and the normal grind and brew controls. Meraki+ records
   the actual dial position when available and captures the recipe in force at brew start. The user starts
   each activity as usual.
3. **Review the result.** Add a **Dial in** action to the settled shot result on HOME. Show elapsed brew time,
   settled yield, and dose with its provenance. Show the previous comparable shot if this is a trial. The
   user can close the result without rating or changing anything.
4. **Taste, optionally.** Offer **Skip** and an optional **Rate shot** view. Use separate scales for sourness,
   bitterness, sweetness, body and balance (1–5) and an overall rating (1–10). An unset control is empty.
   Include a quick **Uneven flow** choice for a problem the user actually saw. Keep these controls off the
   main HOME screen.
5. **Preview the next recipe.** Show all four CoffeeSense settings and explain each change using the
   available measurements and ratings. **Try next shot** stages the complete recipe as one trial. A grind
   change shows the suggested position and physical direction. A dose, temperature or yield change uses
   the existing checked recipe-layer apply path. Grind and temperature can change together. **Keep recipe**
   closes the proposal and keeps the existing recipe.
6. **Compare and save.** Compare against the last recipe the user preferred in this session. Show both
   results and ratings, with **Use this recipe**, **Keep previous** and **Dial in again**. A time closer to
   the target does not select the winner. If the user prefers the trial, **Save recipe to tag** is offered
   for that tested recipe, including the confirmed physical grind. A suggestion that has yet to be tried
   can be staged for the next shot.
7. **Confirm the overwrite.** The confirmation names the bean and roaster where available, shows the exact
   old and new values, and states that this changes the recipe stored on this tag. It has equal **Cancel**
   and **Confirm overwrite** actions. The user then removes and re-taps the same tag. Success is shown only
   after a read-back. The active trial remains usable locally if the tag refuses the write.

On the round display, use one decision per view, existing hit targets and EN/DA strings. Keep the existing
STOP controls in charge while an activity runs. A new recommendation is advisory. It never starts an activity.

### 2.1 Personal dial-in goals

**SYSTEM › COFFEESENSE › DIAL-IN GOALS** stores the user's defaults. The bean card can override them for
the current coffee session. Initial defaults are **20.0 g dry dose**, **40.0 g beverage yield** and
**25–30 s total brew time including pre-infusion**. These are the contributor's starting values for this
proposal. They are editable and are not a pass/fail definition of good espresso.

| Goal | Editor and behaviour |
|---|---|
| Dry dose | Grams of ground coffee. Use the existing dose editor's units and limits. |
| Yield | Grams of finished espresso measured in the cup. Use the current brew-weight editor's range and increments. |
| Brew time | Allow a point target, an inclusive interval with a lower and upper bound, or no time target. Reject reversed bounds and non-positive values. Store milliseconds and label the timing basis. |
| Dose/yield flexibility | Each has **Keep fixed** or **Allow suggestions**. Start at **Keep fixed**. A fixed goal is kept when the user asks for a recipe that uses their goals. **Allow suggestions** lets the evaluator propose a variation after a valid trial. Accepting a trial does not change the stored goal. |

Keep defaults in Meraki+'s own configuration. Session overrides and recorded time targets never change the
stock configuration or go into a CoffeeSense payload. At apply time, show **Use tag recipe** and **Use my
goals** if a dose or yield differs. **Use tag recipe** keeps the tag's dose and yield as this session's active
goals while retaining the user's flexibility choices and time goal. **Use my goals** applies the displayed
personal dose and yield through the normal recipe layer after confirmation, even when the previous recipe
was rated highly. Use the next shot as the new baseline. The time target is advisory.
The tap may apply the tag as usual in **Apply on tap** mode. Adopting different personal dose or yield goals
requires a separate confirmation.

The shot snapshot records both the chosen goals and the settings actually used. Test eligibility compares
the settled cup weight with the **applied** yield target, so a valid 36 g tag shot is not recorded as a
failed 40 g shot. If the shot was run at 36 g and the user wants a 40 g recipe, propose a baseline shot
at the new yield before applying time-based or taste-based changes inferred from the 36 g result. The same
holds when switching the dose. Respect the user's choice to dial in the tag's settings for this session.
When the user changes a goal, freeze that change as part of the next trial's input rather than rewriting the
past shot. [Weighted-baseline guidance](https://www.merakitech.com/blogs/espresso-brewing/how-to-dial-in-a-new-bag-of-coffee-a-repeatable-6-shot-method)

## 3. Shot data and when it is usable

Reuse the existing v6.26 activity result. Capture settings at brew start and freeze observations after the
existing 5-second yield follow-up, or after a cup lift ends that window. Measure brew time on the monotonic
clock using the observed brew start and stop. It includes pre-infusion and excludes the yield follow-up.
The user enters **Total time incl. pre-infusion**. Changes to the target apply to the next shot. A time
imported from another app can be compared only if its start and stop conventions are known.
[Persistent result](ui-guide.md#24-persistent-shot-result-v626-issue-15)
[Proposed shot schema](integrations.md#56-shot--one-record-per-finished-brew-retained-also-stored-in-the-journal)

| Data | Source and interpretation |
|---|---|
| Shot and session | `client_shot_id`, active recipe revision and local comparison session. Capture goals and locks, applied settings, `bean`, `context` and timing convention at brew start. Keep the tag identity in the local association. |
| Completion | `complete` describes capture of the brew interval. Record a verified target stop, user stop, fault, timeout or unknown in `completion_reason`. Use `yield_settled` separately for the cup reading. |
| Timing and yield | Observed brew phase start and stop, elapsed milliseconds, settled beverage weight in grams, and weight target at start. Use pre-infusion and drip timings only when measured independently. |
| Dose | Measured grind for this attempt, explicit user-entered actual dose, or configured target. Retain the source. v6.26 can fall back to a dose setpoint or use a recent measured grind. Require the grind to belong to this session and to have been consumed only once before treating it as this shot's measured dose. |
| Grind | Store the actual position and source in `grind_workflow`. Use `observed` for a dial reading during grinding and `user_confirmed` for a confirmed position, including on an external grinder. Preserve the recommended position with the recipe and the brew-start position in `grind_setting`. |
| Temperature | Controller brew setpoint, optional measured temperature when available, and CoffeeSense temperature in separate fields. For the documented stock mapping, the tag's temperature is 5 °C above the corresponding controller setpoint. Convert once at the tag boundary. |
| Taste | Optional user scores, strength and uneven-flow observation in `tasting`. Absent or null values stay unknown. |
| Context | Coffee and batch, roast date when known, basket and grinder IDs, and steam overlap. Derive roast age only with a valid clock and a non-future roast date. A declared change of coffee, batch or equipment starts a new comparison session. |
| Diagnostics | Optional curves and raw signals can be kept for comparison. v1 makes no calibrated pressure, channeling, TDS or extraction-yield inference from these signals. Beverage mass and extraction yield are different quantities. |

**Eligible for an actionable recommendation in v1:** a completed espresso identified as an automatic stop at its
target, no recorded fault or link loss, valid duration and stable settled yield, with a measured or user-confirmed
dose. A `short` duration label by itself does not rule out a confirmed espresso. The observed beverage must be
within `max(2 g, 5% of target)` of the selected target. A shot outside these
conditions can still show its measurements and explain how to get a comparable shot. Manual stops, short rinses,
unknown completion, and missing data remain viewable without a recipe change. A verified fast shot that reached
its target is distinct from a short rinse. This eligibility policy is proposed and should be tested on hardware.

For comparison, require both shots to belong to the same coffee session and use the same time basis. Flag
changes in the basket, temperature, pre-infusion or concurrent steam that make a timing comparison unreliable.
Mark the **dose setpoint** separately from the **dose used**. A physical dose variation is an observation to
report. Keep the last user-preferred recipe as the comparison baseline until the user accepts another.
Missing ratings are unknown, even when a time target was met.

## 4. Recommendation rules and evidence

The evaluator uses the completed shot, its effective recipe, the user's goals and any available taste
feedback to propose the next recipe. It checks which signals can support a change, evaluates the fields
individually and combines the supported candidates. The table explains which signal drives each type of
recommendation. [Rule order, thresholds and examples](#5-selecting-the-best-available-recipe-for-the-next-shot)

| Evidence | What Meraki+ can recommend |
|---|---|
| The user rates the shot highly | Keep the current recipe even when brew time differs from the target. |
| A comparable shot runs fast or slow | Try a finer or coarser grind. The size of the move depends on the timing error, the available dial range and any comparable shots that bracket the goal. |
| Strong sourness or bitterness with compatible timing | Try a small temperature change. This can accompany a grind change when both signals support it. |
| The user reports weak body, or describes the cup as too weak or too strong | Consider adjusting yield when the user has left it adjustable. A user-selected dose adjustment is an alternative for low body. |
| Uneven flow, conflicting taste, or unreliable shot data | Explain the uncertainty and suggest a repeat before changing the recipe. A recently roasted coffee may merit a rest hint. |
| Taste was skipped | Use valid timing and grind evidence where available. Keep temperature, dose and yield. |

The recipe preview shows every proposed value and the reason for each change. Experimental research informs
which variables are worth comparing. The numeric thresholds and suggested increments in §5 are starting
rules to validate on the machine. The user decides whether the next shot tastes better.

## 5. Selecting the best available recipe for the next shot

Start from the effective recipe used for the shot. Return a complete recipe containing grind, dose,
temperature and target yield. Use the strongest available evidence for each field. Where a field lacks
reliable evidence, keep its baseline value. If only a relative grind direction is known, show it as
guidance and keep the last known recipe setting until the user can confirm an actual position. The
suggestion is the best supported next trial for this shot and coffee. Taste after the trial establishes
whether it is an improvement.

### 5.1 Checks before changing a recipe

Apply these checks in order. If a check returns an outcome, show the current recipe and its reason.

| Priority | Condition | Result |
|---|---|---|
| 1 | Ineligible shot, missing trusted measurements or stale context | Show the reason and suggest a repeat. |
| 2 | Overall ≥9/10, or overall ≥8/10 with sweetness and balance both ≥4/5 | Keep the current recipe. The user's positive rating takes priority over an unusual time. |
| 3 | User flagged uneven flow, both sourness and bitterness ≥4/5, or clear mismatch between taste and pace (sour plus slow or bitter plus fast) | Check puck preparation and repeat. The hint does not diagnose channeling. |
| 4 | Known roast age under 5 days | Show a rest-and-retest hint. The user can choose **Dial in now** to evaluate the same shot with a freshness note. Unknown age bypasses this check. |

### 5.2 Calculate temperature, yield and dose

Take the effective shot recipe as the baseline `(g0, d0, T0, y0)`: the confirmed grind position, dry dose
target in grams, controller temperature setpoint in °C, and cup-weight target in grams. Use the actual dose
and cup weight for measurement checks. A 39.5 g measured yield does not replace a 40 g recipe target.
If a check in §5.1 stops evaluation, return the baseline with zero deltas and its reason.

After the checks, evaluate each field from the same frozen inputs. Define `fast`, `in_range` and `slow`
using §5.3. Missing ratings do not satisfy numeric tests. The following constants are proposed first-version
increments. For each delta, use the first matching case. The magnitude of a reported sourness, bitterness
or body score does not multiply an increment.

```text
sour      = sourness is known and sourness >= 4
bitter    = bitterness is known and bitterness >= 4
low_body  = body is known and body <= 2

warm = sour   and (fast or (explicit_time_goal and in_range))
cool = bitter and (slow or (explicit_time_goal and in_range))

DeltaT = +1 C if warm
         -1 C if cool
          0 C otherwise

dose_option = dose is adjustable and low_body and dose alternative selected
              and not too_strong
DeltaD = +0.5 g if dose_option
          0.0 g otherwise

body_yield = low_body and dose alternative was not selected

DeltaY =  0 g if yield is fixed or (too_strong and too_weak)
          0 g if too_strong and body_yield
         +3 g if too_strong
         -2 g if too_weak
         -1 g if body_yield
          0 g otherwise
```

The conflict check in §5.1 means `warm` and `cool` cannot both apply. Near-target temperature advice needs
a point target or user interval. Without an explicit goal, the time fallback can support a temperature
change only when it classifies the shot as fast or slow and the taste agrees. A difference in time alone
never changes temperature, dose or yield. If body and strength call for a lower yield, the explicit
**Too weak** delta takes priority over the body delta. A dose increase and yield reduction are two alternatives
for low body. A separate strength rating can justify a yield change alongside an explicitly chosen dose
change, subject to the ratio and conflict checks in §5.5. If the selected dose change is rejected, the evaluator
does not silently substitute the low-body yield change.

The preliminary candidates are `T0 + DeltaT`, `d0 + DeltaD` and `y0 + DeltaY`. Evaluate the grind candidate
using §5.3 and §5.4. A very fast, very sour shot can produce a grind change and a 1 °C increase together.
Show both reasons. The next shot tests the combined recipe.

### 5.3 Calculate grind from the timing error

Classify time `t` from the measured brew duration, including pre-infusion. All timing values in the formulas
below are in seconds. Use integer milliseconds for comparison and scaling in the implementation so the exact
boundaries do not depend on floating-point rounding.

| Timing goal | Inclusive interval `[L, H]` | Error `E` when outside |
|---|---|---|
| Point `P` | `[P - 5 s, P + 5 s]` | Absolute difference `abs(t - P)` |
| User interval | Its lower and upper bounds | `max(L - t, t - H)` |
| No explicit goal | `[20 s, 35 s]` when settled beverage weight divided by actual dose is 1.4–2.8 | `5 s + max(L - t, t - H)` |

If no explicit goal and the measured ratio is outside the fallback range, report timing as unclassified and
skip the time-based rules. Otherwise `fast = (t < L)`, `slow = (t > H)` and `in_range = (L <= t <= H)`.
Use ordinal dial positions `k` ordered from finest to coarsest, independent of the labels printed on a
particular model. Map the verified position used to grind the shot to `k0`.

```text
steps(E) = 0                         if in_range
           1                         if outside and E < 8 s
           2                         if 8 s <= E < 10 s
           3 + floor((E - 10 s)/3 s)  if E >= 10 s

direction = -1 if fast, +1 if slow, 0 if in_range
k_next = clamp(k0 + direction * steps(E), finest_position, coarsest_position)
g_next = dial label at k_next
```

The scale imposes the physical limit. Report both the requested and achievable move when they differ.
If already at the limit, keep the current position. If the position or direction is unknown, show a relative
guidance message and withhold the numeric grind candidate. The rule sets no fixed maximum number of steps.

A 15 s shot against the default 25–30 s interval is 10 s below its lower edge, so propose **three steps finer**.
Against a point target of 28 s, it is 13 s fast, so propose **four**. These thresholds need hardware validation
on the supported grinder scales.

### 5.4 Use a measured response when two shots bracket the target

The timing rule is a starting point for a bag and grinder. When the current shot is outside the chosen
time goal and two comparable shots straddle its reference time, use the measured times and dial positions
to suggest the next setting. Use the point target or the midpoint of the user's interval as the reference.
This is a local interpolation for a next trial. It does not claim that seconds per step are constant
across the dial.

Use the current shot and the most recent qualifying prior shot. Require the same coffee session, basket,
time basis, dose and yield targets, brew setpoint, pre-infusion settings and concurrent-steam condition.
Both shots must have trusted actual doses and settled yields that agree within the comparison tolerances.
Use 0.3 g dose and 1 g yield as provisional tolerances. The dial positions must be known, distinct and
measured at grinding. Require at least 3 s between the measured times. If the finer position produced a
shorter shot in an otherwise comparable grind-only trial, show **Repeat and check preparation** before
suggesting another large move. If a pair cannot be compared or does not straddle the target, use §5.3.

When the pair passes these checks, use its measured response instead of the default step count. Let
`(ka, ta)` and `(kb, tb)` be the verified dial positions in the fine-to-coarse ordering and their brew times.
Let `t_ref` be the point target or `(L + H) / 2` for a time interval.

```text
k_estimate = ka + (kb - ka) * (t_ref - ta) / (tb - ta)
k_next     = nearest supported dial position to k_estimate inside the tested bracket
```

Both tested endpoints are eligible. Break a tie toward the user's preferred tested endpoint, then toward
the coarser position if neither endpoint is preferred. If the user already liked an endpoint within the time
band, present its measured result for reuse. Do not extrapolate beyond the pair. A trial that changed
multiple settings can be compared for taste. It cannot establish the response to grind alone. A justified
temperature change can still accompany the interpolated position.

Example on a lower-is-finer scale. Setting 14 gave 15 s and setting 10 gave 33 s with the other variables
held steady. At a 28 s target the interpolated position is approximately 11.1, so suggest 11.
[Manufacturer’s espresso guide](https://www.merakitech.com/blogs/espresso-brewing/how-to-dial-in-a-new-bag-of-coffee-a-repeatable-6-shot-method)
[Cameron et al., 2020](https://doi.org/10.1016/j.matt.2019.12.019)

### 5.5 Validate and explain the complete recipe

Return the baseline, complete proposed recipe and per-field decisions. Record a stable rule ID, before and
after values, units, evidence and a reason key for translation. For grind, distinguish measured interpolation
from the time-target and time-band heuristics. For temperature, name the reported taste and whether timing
used a target or the fallback band. These labels indicate available evidence rather than a probability of
improvement. Keep the rule version, observations, recommendation and user's acceptance distinct.

Validate the candidate fields in this order.

1. For temperature, dose and yield, the sum of the baseline and its delta must be representable in the
   machine's existing editor units and increments. Compare in integer tenths of a gram or tenths of a degree
   Celsius. A fixed goal or an invalid candidate retains that field's baseline value. Round the interpolated
   grind position as described in §5.4. Never silently round or clamp a dose, yield or temperature delta.
2. Check any non-zero dose or yield candidate against the unchanged counterpart. For positive dose
   `d` and yield `y`, the proposal's ratio limit is `1.4 * d <= y <= 2.8 * d`. In integer tenths of a
   gram, check `14 * d10 <= 10 * y10 <= 28 * d10`. A user-entered baseline outside that band stays
   valid when neither field is being adjusted.
3. If both mass deltas pass separately, repeat the ratio check on the combined pair. If it fails, keep
   the explicitly selected dose adjustment if present. Otherwise keep the valid yield change. Restore the
   other field to baseline and report why it was withheld. An invalid mass or temperature adjustment does
   not discard a valid grind or other independent change.

The full output is `(g_next, d_final, T_final, y_final)`. If dose is hand-weighed, show `d_final` as a
user instruction until the dose used has been confirmed. Convert to CoffeeSense units only when preparing
the tag. On the documented stock mapping, `bt = T_final + 5 °C`. In the opposite direction the controller
receives `10 * (bt - 5)` in tenths of a degree. Check that the encoded value decodes back to the tested
setpoint. [Stock field definitions](stock-coffeesense-nfc.md#json-fields-and-encoding)

**Worked example.** For 20 g in, 40 g out, 15 s against 25–30 s, grind 14 on a lower-is-finer dial,
controller setpoint 88 °C and sourness 4/5, the timing error is `25 - 15 = 10 s`. Move three steps finer
to 11. Temperature becomes `88 + 1 = 89 °C`, so the tag's `bt` changes from 93 to 94. Dose and yield
have zero deltas. The result is grind 11, 20 g, 89 °C controller setpoint and 40 g target yield.

### Why these constraints

- **Compare changes transparently.** The manufacturer's espresso guide uses a weighed baseline and changes one
  variable per shot to isolate cause and effect. Schmieder et al. measured how brew ratio, flow, grind
  and temperature influence compounds in the cup. When several changes are supported, show them separately
  and compare the result without attributing the outcome to any one change.
  [Manufacturer’s espresso guide](https://www.merakitech.com/blogs/espresso-brewing/how-to-dial-in-a-new-bag-of-coffee-a-repeatable-6-shot-method)
  [Schmieder et al., 2023](https://doi.org/10.3390/foods12152871)
- **Finer is a trial direction.** Cameron et al. measured reduced extraction and poorer reproducibility at
  both grind extremes in their setup. A large timing error can justify a larger trial move. The study
  does not validate our step formula or an optimum for a particular bag. Withhold a grind move when the
  user saw uneven flow and compare a new shot after any large change.
  [Cameron et al., 2020](https://doi.org/10.1016/j.matt.2019.12.019)
- **Temperature is a sensory trial.** Andueza et al. found that the temperature linked to the best result
  varied across the coffees they tested. Treat the proposed 1 °C step as a small experiment. If the next shot
  used a different grind and temperature, its taste cannot identify which change helped.
  [Andueza et al., 2003](https://doi.org/10.1002/jsfa.1304)
- **Freshness is context.** Measured degassing varies with roast and preparation. The five-day threshold
  and the time and ratio bands are proposed tuning heuristics.
  [Smrke et al., 2018](https://doi.org/10.1021/acs.jafc.7b03310)

## 6. State, UI and machine integration

| State | Entry | Exit or invalidation |
|---|---|---|
| No session | Start, explicit clear, or after leaving CoffeeSense | Successful apply creates a session. |
| Recipe active | Accepted tag recipe and source identity snapshot | Brew start binds a shot. A different tag or clear ends the session. |
| Shot in progress | Existing brew-start transition | Existing result becomes settled, or the attempt ends as interrupted. No writer is armed. |
| Result ready | Immutable settled observation, with eligibility recorded | Rate, skip, review advice, dismiss, or start a new brew. |
| Trial prepared | User chooses **Try next shot** and the complete candidate is validated | All proposed controller settings are acknowledged and any proposed physical grind is reached or confirmed before the trial is eligible for saving. A partial apply, changed recipe or failed acknowledgement invalidates the trial. |
| Trial reviewed | The completed trial is bound to the exact candidate | **Save recipe to tag** opens confirmation. **Discard trial** restores the baseline. Another trial, a different tag applied as a recipe, a new brew, sleep, or an exit invalidates pending save intent. |
| Save armed / verifying | Explicit per-write confirmation and matching new tap within 60 s | Cancel, timeout, mismatch, success or recovery required. A restart always clears the arm. |

Hold one active session in memory with the last user-preferred snapshot, current result and the last
four eligible shot summaries. Capture the source recipe identity at apply time, the effective settings at each
brew start, and the trial actually used. Clear comparison observations when the user changes coffee or
basket, or when the session ends.
For a numeric grinder recommendation, require that position before the trial grind or get an explicit
confirmation for grounds prepared outside the machine. A stale position measured at brew end is insufficient.
Use the normal recipe-layer logic for previewed numeric controller changes and existing acknowledgement,
rollback and busy behaviour. Keep uncommitted trial values in a temporary layer over the saved tag recipe.
Do not persist them through the current tag layer as a side effect of testing. A trial stays active in the
current session until it is discarded or replaced. Discard restores the baseline through the same apply path.
A grinder move remains manual in either direction. A reboot restores the last committed settings and clears
the pending trial and its write arm. UI edits that make the preview stale require a fresh comparison.

Reserve reader access via the existing `merakiplus_nfc` helper. It continues to check that the original UI
has released the reader. A write requires Meraki+ idle, a stable link, no pending activity or settings write,
and an enabled NFC reader. While a write is armed, an unrelated tag must not be applied or retrigger the
roast-date save path. Keep file and reader I/O off the UI loop. Reserve the existing idle state for the short
write and verification transaction so another start or settings operation cannot race it. The helper aborts
if the idle or reader guard changes. Keep emergency stop handling available. The helper owns the reader
transaction and reports status to the UI. A successful update advances the session to the new tag recipe.

## 7. Updating the same CoffeeSense tag

This section specifies an opt-in interoperability change for an already provisioned, writable MIFARE Classic
1K tag the user owns, including a roaster tag. The owner confirms each overwrite with the preview open.
There is no general NFC writer in this workflow.

### 7.1 Prepare and preflight

- Bind the request to the shot ID, candidate, tag type, UID and a fingerprint of the original recipe bytes
  captured on the first read. Use UID plus recipe content to avoid a mix-up. A UID is not an authentication
  credential. Re-read the same tag in the write session. A different UID, changed payload, unavailable source
  data, or mismatched confirmed candidate cancels the arm.
- Use the original **17-field** CoffeeSense object before display sanitisation. Update the recipe fields
  shown in the confirmed change set (`gs`, `pw`, `bt` and/or `bw`). Preserve all other values and types,
  including names, origin, flavours and image code. Refuse an unsupported or ambiguous object. All resulting
  recipe values must match the recorded trial. If a separate local edit would make the saved recipe differ
  from the trial, explain the difference and require a new baseline. A roast-date record, manufacturer data,
  access settings and other tag contents stay outside the candidate.
- Generate and round-trip the candidate with the compatible codec in memory. Compare the parsed result and
  require the semantic differences to match exactly the confirmed change set. Keep keys local to the helper
  and outside the repository, logs, network records, fixtures and backups. Test with the project's synthetic key.
- Treat **320 Base64 bytes** as the analysed stock read window. The proposed first writer caps new payloads
  at **300 Base64 bytes** (223 compact UTF-8 bytes before padding). This leaves zero padding inside the read
  window. The exact-full 320-byte case is still a hardware check. If a candidate does not fit, offer to retain
  it for the current session. Preserve metadata when declining the write. [Stock format and capacity](stock-coffeesense-nfc.md#tag-layout-dump-format-and-stock-capacity)
- Read and authenticate the affected data sectors before the first write. Validate their access conditions
  for the authentication in use. Successful reading does not establish write access. Refuse ambiguous
  access conditions or more than one detected tag in the field. The different blocks in the proposed image
  must be writable and must belong to the 20 stock recipe data blocks. Preserve sector 0, every sector
  trailer and the data outside that window. Save the original in-window data for recovery.
  [NXP MIFARE Classic EV1 1K data sheet, §8.7](https://www.nxp.com/docs/en/data-sheet/MF1S50YYX_V1.pdf)

### 7.2 Write, verify and recover

1. Save a private recovery record **before** touching the tag. Store the target identity, source recipe
   revision, old and intended recipe blocks and a pending status. Flush the record and atomically publish
   it under Meraki+'s own state directory before writing the tag. Keep one record in the first version.
   An unresolved record blocks new writes until the user finishes recovery or explicitly discards it.
   No recovery record is transmitted.
2. While the confirmed tag remains present, write the changed allowed data blocks. Check acknowledged
   writes and stop on removal, error, timeout or loss of the activity guard. Keep the previous settings
   in memory; writing the tag sends no new controller command.
3. Read back the entire recipe window, match the expected bytes and decode the result. Persist the verified
   outcome, then advance the local recipe revision and show **Recipe saved**. Keep the recovery record for
   explicit undo. If power is lost between the write and the status update, a later read-only check can
   find the exact intended bytes. Offer **Confirm saved recipe** to reconcile the local state. If the
   exact original bytes are present, classify the attempt as unchanged. Neither check writes to the tag.
4. A multi-block write cannot be atomic. If it is interrupted, show **Write incomplete** rather than
   **Saved**. Offer **Restore original** as a separate confirmed action for the same tag. Other tags remain untouched. Verify the UID
   and the in-window block contents against the recorded original and intended images before restoring.
   If a torn block has unknown contents and the tag cannot be safely identified, stop and retain the
   recovery record for manual recovery. Never resume a write or restore automatically on a tap or reboot.
5. Report **Wrong tag**, **Tag changed**, **Write protected**, **Recipe too large**, **Write incomplete** and
   **Saved and verified** as distinct outcomes. In all failure cases the user's current trial can still
   be used on the machine. The display and original tag must not be described as updated until read-back
   succeeds.

A completed save stores the tested recipe, including a supported grind recommendation, whether the tag will
be used with Meraki+ or the original UI. Confirm that claim on physical hardware before enabling recipe writes
for a given supported combination. Leave the feature flag off until the maintainer accepts the policy change
and those tests pass. Current roast-date writes are an independent feature. [Current tag-write constraints](nfc-plan.md#143-when-it-is-written)

## 8. Optional shot history and export

The first version works offline. Where the local journal is enabled, keep the same `client_shot_id` in the
stored and exported `merakiplus.shot/1` object. A later rating belongs to the **same shot** through `tasting`.
Link decisions about recipe changes by shot ID so each brew appears once.
Keep original recipe, proposed change set, trial result, acceptance and tag-write outcome distinct. CoffeeSense
stores the recipe for next time. Ratings, measurements and previous revisions belong to the machine session
or the user's shot history.

Use the integration design's shot record as the basis for the local journal. A companion proposal describes
the shared JSON format for local files, MQTT and future HTTPS receivers. A local suggestion uses the journal
regardless of export settings. Export coffee or tag associations with user consent. Keep raw tag identifiers,
tag dumps, image files and key material out of exports.
[Integration design](integrations.md#5-data-model)

### 8.1 Suggest a starting recipe before brewing

When the user selects a coffee or taps its tag, show **Use previous recipe** if the local journal has a recent
accepted shot for the same coffee or batch and comparable basket, grinder, dose, yield and timing goals. Show
the measured result next to the recipe and identify when it was used if the clock was valid. Track the coffee
association locally, without adding the tag UID to portable records. Declaring a new bag or changing equipment
starts a new comparison context. An unknown association leaves the current or tag recipe as the starting point.

If two earlier shots meet the checks in §5.4 and bracket the current time target, offer the interpolated
grind as a trial. Keep the other settings from the comparable baseline. A preferred recipe remains available
even when its time is outside the target. Missing dose provenance, unstable yield, unknown timing and multiple
simultaneous changes rule a pair out for interpolation. If there is no qualifying pair or accepted recipe,
start with the current recipe or the tag and measure a fresh shot. Apply only after user confirmation.

For example, earlier shots on the same bag at 20 g in and 40 g out took 23 s at grind 14 and 32 s at grind 10,
with temperature and pre-infusion held steady. With a 25–30 s goal the midpoint is 27.5 s, giving grind 12 on
that dial as a possible starting point. The journal only needs the summaries for this calculation.
[Local journal and retention](integrations.md#8-local-shot-history-and-journal)

## 9. Development phases and acceptance tests

| Phase | Deliverable | Acceptance |
|---|---|---|
| 1. Capture and advice | Snapshot from the existing result, optional EN/DA taste controls, local recipe evaluator | Same shot values as HOME. Cases for exact ±5 s and grind scaling boundaries at 8, 10 and 13 s. Check the 20/35 s fallback, paired interpolation, rejection after a multi-field trial, combined grind and temperature, conflicting signals, individually valid mass changes that fail in combination, and incomplete shots. No controller or tag write from the evaluator. |
| 2. Try and compare | Checked full-recipe trial, manual grinder guidance, baseline/trial comparison | No partial or unacknowledged trial may be saved. Correct actual grind and 5 °C conversion. One explicit user start for every activity. Test both grinder directions, end stops and externally prepared doses. |
| 3. Simulated writer | Synthetic CoffeeSense tag round-trip, confirmation, bounded write access and recovery | Reject wrong tag, changed same tag, denied sector access, extra field, candidate overflow and still-resting tag. Prove only recipe blocks change. Test power loss before the write, during it, after the last block and before local commit. An exact completed write must reconcile without writing a block again. |
| 4. Interoperability trial | Maintainer-reviewed recipe writer on a supported test machine | Using a spare, user-owned writable tag, read the starting recipe in both UIs, test both one-field and multi-field writes, read each new recipe in both UIs and restore the old one. Compare before/after tag data on a trusted second reader. Repeat with user-owned roaster tags, including a protected tag that must be refused. Record machine generation, stock display build and controller firmware. Test the reference Gen 1 first. Record separate results for other hardware and stock builds. |

**Representative rule fixtures**

| Inputs | Expected result |
|---|---|
| 20 g → 40 g in 15 s, goal 25–30 s, sourness 4/5, grind 14 on a lower-is-finer scale, tag temperature 93 °C | Complete recipe with grind 11 and tag temperature 94 °C. Dose stays 20 g and yield target stays 40 g. |
| 18 g → 36 g in 15 s, point target 28 s, sourness 4/5, grind 14, tag temperature 93 °C | Complete recipe with grind 10 and tag temperature 94 °C on that scale. Dose stays 18 g and yield target stays 36 g. |
| Same 28 s point target and shot, taste skipped | Grind 10 and tag temperature stays 93 °C. |
| Default time interval 25–30 s, shot at exactly 25 or 30 s, taste skipped | In range. Keep the current recipe. |
| Tag recipe stops at 36 g and the user selects their 40 g goal | Record a valid 36 g shot. Offer a 40 g baseline at the existing grind and temperature. |
| 40 g goal fixed, low body | Keep 40 g and explain that the goal is fixed. An adjustable dose can still be chosen as a separate experiment. |
| 18 g → 36 g, 15 s, no recorded target and no rating, measured grind 14 | Time-based fallback, three steps finer, 14 → 11 on a lower-is-finer scale. |
| Same no-target shot with sourness 4/5 | Three steps finer and +1 °C, with lower confidence than with an explicit target. |
| 28 s target, shot 23 s, sourness 4/5 | +1 °C. Exactly −5 s is close, so grind stays unchanged. |
| 28 s target, shot 34 s, taste skipped | One step coarser. Temperature, dose and yield stay unchanged. |
| Grind 14 took 15 s, grind 10 took 33 s, same coffee and effective recipe apart from grind, 28 s target | Suggest grind 11 from the measured pair. Use the timing rule if temperature also changed between the shots. |
| 28 s target, shot 15 s, grind 2 and lower bound 1 on a lower-is-finer scale | Suggest grind 1 and show that the dial limit reduced the proposed move. |
| 28 s, sourness and bitterness both 4/5 | Check preparation and keep the current recipe. |
| 17 s, overall 9/10, otherwise valid | Keep the current recipe. |
| 28 s, body 2/5, adjustable target yield 36 g | Propose 35 g. An adjustable dose is a separate choice. |
| Low body, 20 g dose and 30 g yield, both adjustable, dose alternative chosen and cup rated too weak | The independent candidates of 20.5 g and 28 g each fit with the other original value. The combined ratio is below 1.4. Retain the selected dose increase and keep the 30 g yield. |
| Saturated temperature editor, sour and fast with valid grind move | Keep the current temperature. Return the valid grind adjustment. |
| 17 s, interrupted espresso or dose target only | Show the current recipe and explain what is missing. No candidate changes or tag write. |
| Confirmed combined grind and temperature trial, same UID with different recipe bytes on the second tap | Cancel overwrite. No tag changes. |


## 10. Open questions before enabling recipe writes

| Item | What needs verification |
|---|---|
| Q1. Candidate rules | Check the initial timing scale and dose/yield tolerances with repeat shots and more than one coffee on a reference Gen 1. Record failures as well as improvements before tuning. |
| Q2. Stop and grind evidence | Verify how the UI can distinguish a target stop from a manual or fault stop on each supported controller. Verify the dial convention and when its sample belongs to the grounds in the cup. |
| Q3. Tag writer scope | Maintainer decision on producing stock-compatible recipe payloads. Validate first on a spare tag. Publishing code that changes roaster tags remains conditional on this decision and the hardware tests in §9. |
| Q4. Cross-version behaviour | Confirm interchange between the original UI and Meraki+ by display and controller version. Stock build 1.1.1-70 remains unverified. |
