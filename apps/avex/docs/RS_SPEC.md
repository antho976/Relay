# Avex RS: what is in it and how it works

Written 2026-12-01 for the design step that follows (section 10 records what that step settled).
**Changed 2026-12-28: `RS_HANDS_OFF.md` says what the app now decides alone and what left it (cardio,
the check-in, the effort rating, the Coach page), and wins where the two disagree.**
`RS_PLAN.md` says in what order it is built;
this says what each part is, how it behaves, and what the Kotlin app has that Avex RS leaves out.
Numbers quoted as "today" are the Kotlin app's, read from its code on that day, with the file they
live in. Things marked **new** do not exist in the Kotlin app.

The owner: one person, a Galaxy S21 Ultra, a Galaxy Watch 6 Classic, the PC, the server. The gear:
the MWM-989 home gym (a plate stack, a high and a low pulley, a press arm, a leg developer), a flat
bench, and two pairs of dumbbells, 10 lb and 20 lb.

## 1. The coach

The coach is rules, not a language model. Every call comes from the owner's own logged sets, and
every call can show the reading it came from. There is one mode: it decides, it tells you, you can
undo. It works in four loops, from slowest to fastest.

### 1.1 Building the program (once, and again at each deload)

Today (`program/ProgramGenerator.kt`, `SplitTemplates.kt`, `VolumeModel.kt`):

- **The split follows the days per week.** 1 to 3 days: full body (A, B, C). 4 days: Upper A, Lower
  A, Upper B, Lower B. 5: push, pull, legs, upper, lower. 6: push, pull, legs twice. 7: the same
  plus a core and calves day.
- **A day is a list of slots**, each a muscle and a job: the heavy lift (6 to 10 reps, 3 sets), a
  second lift (8 to 12 reps, 3 sets), or a pump accessory (12 to 15 reps, 2 sets).
- **Sets are capped.** A slot holds 2 to 5 sets. Each muscle has a weekly ceiling of direct sets
  (chest 18, back 20, quads 18, hamstrings 16, calves 14, core 12, shoulders and glutes 10, biceps,
  triceps and rear delts 8). A day holds at most 24 sets. Past a ceiling, accessories lose sets
  first and the heavy lift last.
- **A session length can be set** ("about 45 minutes"): accessory sets are shaved first, then whole
  accessory slots, never the heavy lift, never below two slots.
- **Each slot's movement is drawn from the pool by weight, not at random.** Disliked movements are
  out; liked ones count three times; one used last time counts a quarter; one already used this
  week counts 0.15; a second movement of the same pattern in a day (two hinges) is pushed down
  hard. The heavy slot wants a two-sided compound that can be loaded. An isolation never takes the
  heavy slot unless nothing else exists.
- **Light dumbbells already change the pick.** When the heaviest dumbbell is under 50 lb, heavy
  slots prefer the machine's stack over a dumbbell lift (`LIGHT_DB_LB`). With 20 lb dumbbells this
  is always on: the heavy lifts are the machine's, the dumbbells do the second and accessory work.
- **A deload week is the same program made again at 55% of the sets**, with one set allowed per slot.

Avex RS keeps all of this. What changes: the pool is the owner's 58 movements and nothing else, the
choices the Kotlin app asks a stranger for (goal, experience, days, session length, a muscle to
focus on) are asked once on the first run and live on one settings page, and there is no way to
build a program by hand.

### 1.2 During a workout (every set)

Today (`domain/adapt/ProgressionAdvisor.kt`, `EffortModel.kt`, `RestAdvisor.kt`):

- **Double progression.** Each lift shows a target for today from the last time you did it. If
  every set at the top weight reached the top of the rep range and the effort left room (RPE 8 or
  under), the weight goes up one step. If the last time was brutal (RPE 9.5 or over, or sets to
  failure), it steps down. Otherwise it says: keep this weight and reach the top of the range on
  every set first.
- **How hard it was** is read in this order: a set marked to failure (or a drop, myo-rep,
  rest-pause or negative set), then the set's RPE, then an easy or hard tag, then the rating of the
  whole exercise. Warm-up sets say nothing.
- **Rest** starts from a standard time for a compound or an isolation, adds 30 seconds after a
  brutal set, caps a light feeler set at 60 seconds, and after 8 real rests bends up to 40% toward
  how long you actually rest, in 15 second steps.
- **Today's adjustment.** A readiness reading (1.4) and the block's phase (1.3) scale the target,
  together never below 80% or above 110% of the plain target.

What changes in Avex RS, because of the gear:

- **A dumbbell target is always 10 or 20 lb** (or whatever is on the owned list). Today the step is
  2.5 lb and the only limit is one "heaviest dumbbell" number, so the Kotlin coach asks for 12.5,
  15 and 17.5 lb.
- **The stack moves one plate at a time** (15 lb by Avex's setting), but a plate is a step like a
  pair of dumbbells, not a free move (changed 2026-12-04; Kotlin added a plate at the top of the
  range whatever it weighed, and took it back at the first hard set).
- **Easing is done with reps, not weight.** Nothing the owner has can go 5% lighter. On a low day
  or a deload week the weight stays and the target drops a rep or two per set, stopping further
  from failure. Today that is the fallback for light loads only; in Avex RS it is the rule for
  dumbbells and the stack. An eased day never steps a load up.
- **Between two steps the range widens instead of the weight moving.** Top of the range reached
  with room to spare: the range moves up a band (8 to 12, then 12 to 15, then 15 to 20). The lift
  moves to the next pair or plate when last time's sets, reps in hand counted, predict at least 5
  reps there (changed 2026-12-04 from 8, which a 15 lb plate or the 10 lb gap put out of reach).
  It lands on the predicted reps, under the range if need be, and builds back a rep a workout.
- **A step too big to predict across is tried** (new 2026-12-04): at the top of a band of 15 or
  20 reps, set 1 goes to the next load for as many clean reps as it gives and the other sets go
  on as before. Three reps or more and the next workout gives it one more set, until every set
  is there; fewer, and the lift goes back for more reps before the next try.
- **A hard session keeps the load.** A set inside the range gives a rep back; one at the bottom
  or under it is matched. Only a load that gives fewer than 3 reps steps down.
- **A lift's first time is a starting guess that says so** (changed 2026-12-04 from the lightest
  owned load): 3 plates or 20 lb for a compound lift, 2 plates or 10 lb for an isolation one.

### 1.3 Every Monday (the weekly pass)

Today (`domain/coach/AutoCoachPlanner.kt`, `OutcomeWatcher.kt`, `BlockPlanner.kt`,
`domain/adapt/DeloadAdvisor.kt`):

1. **It waits for a baseline.** Under 4 finished workouts it changes nothing and says how many are
   logged. After 14 days away it changes nothing for the first week back.
2. **It judges its own earlier changes.** Each applied change is watched for 14 days. A swapped-in
   movement skipped twice has failed. A rep-range change after which the lift's estimated max sits
   more than 3% under where it was has failed. An added set after which fatigue crossed the deload
   line has failed. A window spent ill or away is "not followed" and counts for nothing. A failed change
   is put back.
3. **It reads fatigue.** A score over the last 14 days, each part named and shown:

   | Reading | Points | Fires when |
   |---|---|---|
   | Effort rising at flat volume | 2 | half or more of rated lifts hard or brutal (6 or more rated) and volume not up on the 14 days before |
   | Reps fading inside a workout | 1 | reps drop 30% from first to last set on average (6 or more lifts) |
   | Strength down | 2 | 2 or more lifts whose best estimated max is under 95% of the month before |
   | Sick or sore flagged on a rest day | 2 or 1 | any in the window |
   | Sleep debt | 2 | 6.5 hours or less a night on average over 5 or more nights |
   | Resting heart rate up | 2 | 5 bpm or more over the month before |
   | HRV down | 2 | 12% or more under the month before |
   | Workouts felt drained or off | 1 | half or more of 4 or more rated workouts |
   | High daily steps | 1 | 14,000 or more a day over 7 days |
   | No deload in 8 weeks | 1 | |
   | 3 or more stalled lifts | 1 | |

   A score of 5 calls a deload week (7 is a confident call). A score of 3 or 4 with nothing else to
   change makes it a consolidation week: hold the weights, fill the ranges, sleep. It needs 8
   workouts and 14 days of history, and stays quiet for 10 days after a deload.
4. **It runs the block.** Five weeks: build, build, heavier, test, deload. Build weeks may add a
   set; the heavier week holds the sets; the test week takes one set off the biggest slot and
   changes nothing else, so the test measures what was built; the deload week is served by itself.
   Fatigue at 5 pulls the deload forward, never before week 3. A week with no workout holds the
   block where it is; two empty weeks in a row start it again.
5. **It looks for stalled lifts.** A stall is counted in workouts since the lift's estimated max
   (weight × (1 + reps / 30)) last rose by more than half a percent. At 4 workouts: a small
   increase if the effort has been low, or a drop of about 10% to build back up if it has been
   high. At 6: a different rep range. At 8: a different movement for the same muscle, the same
   pattern first. The count starts again after a swap and after a layoff. While body weight is
   falling, a flat lift is not a stall.
6. **It tunes volume by one set.** One set more for one muscle, the slowest climbing among those
   still progressing, only when fatigue is under 3, last week hit its workout count, and that
   muscle is not already 2 sets over where the program started. One set less for a movement
   skipped 3 of its last 4 times.
7. **It makes at most two changes a week**, in this order: a deload (which replaces everything
   else), putting back failed changes, a swap, a rep-range change, a volume change. Two is what
   keeps each change judgeable in its 14 days.

Then it writes the week's report: workouts against target, volume against the week before, records,
lifts tracked and stalled, the fatigue reading, cardio minutes, and one line of focus for the week.

What changes in Avex RS:

- **Every change applies itself.** Today that is one of three modes, and the block is something the
  user starts. In Avex RS the block always runs and Monday's page is a report: what changed, the
  reading behind it, an undo, and the changes still being watched.
- **The stall ladder is rewritten for a fixed weight.** Today's rungs misfire on the owner's gear:
  "drop 10%" from 20 lb asks for 17.5 lb, and "change to 8 to 10 reps" makes no sense when the
  weight cannot rise. For a lift at a weight that cannot move, the rungs become: widen the range
  upward, then a harder movement from the pool (one arm or one leg at a time, a longer lever), then
  slower reps (a three second lowering, a pause), then gear advice.
- **The changes-per-week ladder goes.** Today a coach with a good record earns more changes a week
  and the right to apply some kinds itself. With one mode there is nothing to earn; the cap is two.
- **A movement you swap by hand in a workout is for that workout.** A "keep it" key makes it
  permanent, and the coach then leaves that slot's movement alone.

### 1.4 Every day (what do I do today)

Today (`domain/coach/TodayDirective.kt`, `domain/adapt/ReadinessAdvisor.kt`,
`domain/schedule/WeekPlan.kt`, `domain/coach/LifeEvents.kt`):

- **One answer:** train this day, rest, or do this cardio, always with its reason. Under the data
  gates it points at a lesson instead.
- **Readiness** is a small number, never more than 5% either way, built from named parts: unwell
  (−5), coming back from a layoff (−3), five or more days since the last workout (−3), fresh after
  rest days (+1), a heavy workout yesterday (−2), the morning check-in (sleep, soreness, stress,
  drive), last night's measured sleep (under 6 hours −2, 8 or more +1), resting heart rate up 5 bpm
  (−2), HRV down 12% (−1), how the last workout felt, recent cardio load, and a very long day on
  your feet (−1). At −3 or lower, today should not be a hard workout. It needs 3 workouts first.
- **The week holds lifting and cardio together.** Lifting days stay on their weekdays. One day
  stays fully off. Cardio goes on the free days, spread apart. At most one hard cardio session a
  week, never the day before a leg day. What does not fit becomes a short easy finisher after a
  lifting day, never after legs.
- **Life events.** A gap of 14 days is a layoff: the first week back runs at 90% and progress is
  measured from the return. A sick flag holds for 3 days. An injury marks a muscle or movement off
  limits until cleared, and the program routes round it.

Avex RS keeps this whole loop. Sleep, heart rate and HRV arrive late (plan stage 9); until then
readiness runs on the workouts and the check-in, as it does today for anyone without Health Connect.

### 1.5 What it learns about the owner over months

Today (`domain/coach/PersonalProfile.kt`, `domain/adapt/InsightEngine.kt`): after 8 weeks on a
muscle, its weekly set ceiling moves up to 35% either way from how that muscle answered to more and
fewer sets; the rest timer bends to real rests; and readings such as the best rep range per lift,
push against pull balance, and which muscle lags are worked out. Avex RS keeps the ones that feed a
decision and shows the rest in Profile.

## 2. Gear, and the advice to buy more (new)

**The gear page** (in Profile, and in Settings since 2026-12-04) lists what the owner has: each dumbbell pair by weight, the bench,
the stack's plate weight and how many plates it holds. It is the only place weights can come from.
Adding a pair is one key. It ends with the lifts hidden from swaps, each with Show again (as built,
2026-12-04: Kotlin had this under Settings › Exercise likes).

**Gear advice.** The Kotlin coach only ever says "you are at your heaviest dumbbell, add reps". It
never says the dumbbell has stopped being enough. Avex RS does, as a call like any other, with its
reading shown:

> Buy 30 lb dumbbells. Four lifts are past 20 reps at 20 lb with room to spare: DB bench press
> (20 lb, 24 reps), DB row (22), goblet squat (30), DB Romanian deadlift (26). With 30s they go
> back to 8 to 12 reps. Lateral raise and front raise would not change.

The rule proposed:

- A lift is **outgrown** when it is at the heaviest pair, every working set could have done 20
  reps (reps done plus reps left, as below) for two workouts in a row, and the harder movements in
  the pool for that muscle are already used or outgrown too. (Corrected 2026-12-01, stage 3: this
  said "reached 20 reps at RPE 8 or under", which the owner's rule below and its own example of 20
  reps to failure giving 25s contradict; `coach::standing` reads reps plus reps left.) Twenty is where this coach draws the line: sets of roughly 5 to
  30 reps build muscle when taken close to failure, but past about 20 a set is limited by breath
  and discomfort before the muscle, takes a long time, and builds little strength. The number is
  one setting.
- A lift is **between sizes** when it is past 20 reps at 10 lb and its estimated max predicts fewer
  than 6 reps at 20 lb. That is the case for a pair in between (15 lb), which the advice names.
- **Effort decides, not the rep count alone** (the owner's rule, 2026-12-01). Twenty reps taken to
  failure is not twenty reps with three left. Each set is read as the reps it could have gone to:
  reps done plus reps left (10 minus its RPE; a set to failure has none left). A set with no
  effort logged counts as taken to failure, so the advice is never made from a guess.
- **A size is only named if the owner could use it.** From those reps the lift's estimated max
  gives the reps expected at a heavier pair, and a size is offered only when that is 8 or more.
  Twenty reps to failure at 20 lb predicts about 3 reps at 30 lb and about 10 at 25 lb, so the
  advice says 25s, not 30s. Twenty reps with four left predicts about 6 at 30 lb: still 25s.
  Thirty with room predicts 8 or more: 30s.
- The advice is made when **3 or more lifts** are outgrown, or 3 or more are between sizes. It
  names the heaviest size sold that every one of those lifts could use for 8 reps, and it lists
  the lifts that would not change.
- The same rule covers the stack: a lift at the last plate, past 20 reps.
- It appears in Monday's report and stays on the gear page. "Bought them" adds the pair and the
  next workout's targets use it; "Not now" keeps it quiet for 8 weeks.

Until then the coach does what it can with what is there (1.2, 1.3): wider ranges, one side at a
time, slower reps.

## 3. Train (the first tab)

Train is today's Home and Coach tabs in one page, then the workout itself, which stays as it is.

### 3.1 The Train page

Drawn in Relay design 48, page "1 · Train". Three layouts were offered and the owner chose A, the
week and the coach (settled 2026-12-01). Items 1 to 6 below are that drawing; item 7 sits under
them and is not drawn yet.

**Changed on 2026-12-04 (Relay design 52, "Avex · old + new mix", page 1, frame A), the owner's
words: the coach section leaves Train for a notifications feed, the week strip stays exactly as
design 48 drew it, and "Different day" goes.** So items 4 and 5 below now live in the feed behind
a bell at the page's top right (as the Kotlin app had it: a count on the accent, never a bare dot,
nothing at zero), and item 2 has nothing under its key but "Log cardio" on a rest day. The old
app's red came back with it: the key is the accent with dark words, a red PR tag stands beside
Last workout when that workout set a record, and under it the last workouts' volumes are small
bars, the newest red and the others dim. The feed's groups, in order: Needs you (the check-in,
with its verb on a key), Coach · this week (each change with Undo, the days left or its outcome;
a held week's reason; the gear advice; the block and its deload with the meter; the way into the
Coach page), Cardio · planned (the week's sessions in the Cardio tab's words). The bell counts
the check-in while it is due and what the coach did since the feed was last opened; the block
and the planned cardio never count.

Top to bottom:

1. **Today's answer.** The day's name in the big serif ("Upper A", "Rest today", "20 min easy
   cardio"), one line of reason, and "6 exercises · 17 sets · ~50 min". On a lifting day with a
   cardio finisher: "Then 10 min easy cardio".
2. **One key.** Start workout (hold it to skip the warm-up), Resume, Log cardio, or Train anyway on
   a rest day. Under it, "Different day" trains another day of the plan today only.
3. **This week.** The count against the plan and seven marks: trained, today, rest, cardio.
4. **What the coach changed this week.** Each change is one row: what, the reading behind it, Undo.
   Changes still inside their 14 days say how long is left. A week with no change says why
   ("All 9 tracked lifts are progressing"). Gear advice appears here.
5. **The block.** "Week 2 of 5. Building volume. Deload in 3 weeks."
6. **Two readings** the owner picks from: last workout, this week's volume, body weight, and once
   stage 9 lands, sleep, resting heart rate, HRV and steps. Each with seven days of trend and
   whether today is usual for the owner.
7. **Recent.** The last three workouts and cardio sessions, and a way into History.

Behind the coach's row is the **record**: every week's report, every change with its outcome
(worked, put back, not followed), and the fatigue table of 1.3 with each reading live.

The morning **check-in** stays: four sliders (sleep, soreness, stress, drive), a sore-muscle
picker, an Unwell switch and an optional weigh-in, with a live line saying what it does to today's
targets. It is offered once a day, as the feed's first row under Needs you (until 2026-12-04 it
was a row on Train).

### 3.2 The workout, as it is today

**Kept exactly as the Kotlin app has it** (`ui/gym/train`; the owner on 2026-12-01: "that one was
perfect"). Avex's own design map already marks this screen untouchable. It is redrawn, not
redesigned, on page "2 · Workout" of Relay design 48, from renders of the real `DayContent` kept in
`rs-workout-ref/` beside this file (made with a throwaway Roborazzi test on 2026-12-01, seeded with
the owner's lifts). The Rust screen is checked against those pictures.

How it reads, top to bottom:

- **Bar:** back, the day's name, the session note, and Finish (accent once every lift is done or
  skipped). Under it one line comparing with last time: "Beating last session · 2 of 4 sets".
- **One exercise open at a time:** "Exercise 02 / 06" over a six-cell rail, the name in the serif,
  the plan line ("4 × 8-12 · last 5 × 10", with the coach's cue in accent: "try 11 reps"), and the
  library's one-line note.
- **A strip** with the clock, this lift's volume and its sets done, and a small line against last
  session. It opens the lift's chart.
- **The set table:** Set, Plates (or Weight · lb), Reps, RPE, Last. A logged set is a bare row
  ("5 plates (75 lb)", "last 5 pl × 10", 11 reps, an RPE chip, "+1 rep" in green). The time rested
  sits between rows. Tap a row to edit it, swipe it away with Undo.
- **The next set** is a filled box with the target already in it, then steppers for the weight and
  the reps, "+ Set", "Done with this exercise", and the accent key "Log set 2". Holding it repeats
  the last set.
- **Rest** is one line under the set just logged ("Rest 1:24 / 2:00 · done"), from 120 seconds for
  a compound and 90 for an isolation, adjusted as in 1.2. Tapping it opens the controls: presets,
  ±30 seconds, pause, and "always rest this long on this lift". A round bubble floats bottom right
  only while that line is off screen. It keeps time with the phone locked, ticks at 10 seconds
  left, and buzzes at zero (on the watch instead, when the watch confirms it buzzed).
- **Effort:** the RPE chip on each row (6 to 10 in halves), and the one-tap "How many more could
  you have done?" row (0, 1, 2, 3, 4+), asked after a lift's last set by default, or after every
  set, or never.
- **Four quiet keys** under the card: Note, Video, Swap, Skip. Holding the card opens a short menu
  (warm-up sets, set a goal, swap, skip).
- **Up next** is one row that opens the list of what remains; **Done / skipped** lists finished
  lifts with their count ("4 / 4 · PR") and reopens one on a tap.
- **When a lift's target is met** the entry box gives way to "+ Add a set" and "Move to next", and
  on the last lift "Finish workout".
- **Warm-up first:** the day's prep drills as a ticked list, one accent key "Start lifting", and
  "Not today" / "Not this week". It has no ramp sets on it (the Kotlin app removed that section on
  2026-08-24); ramp sets for a lift are in its hold menu.
- **"Short on time?"** Say how many minutes there are and accessories are skipped first.
- **Units per lift:** dumbbell (pounds), plates (a count, with the pounds in brackets), bodyweight
  (no weight field), and timed holds (a stopwatch).
- **Swap:** a sheet with Today / Every week, the candidates for the muscle with the first pick lit
  and its reason, and one accent key naming the swap.
- **Records:** a set is a record when its weight beats every earlier set of the same or more reps.
  Bodyweight, timed and first-ever workouts on a lift never count.
- **Leaving and finishing:** Resume later, Discard or Keep going. The finish sheet shows the
  figures (new PRs, volume, time, sets, exercises), the body map lit by set count, a line per lift,
  the coach's read, one last effort question when a lift has none, and Complete.
- **History:** by month, searchable, filtered to gym, cardio or PRs, each row with its heaviest
  set and a bar per lift against its own last time. A workout's page shows its figures against last
  time, heart rate from the watch per exercise, and every lift's sets.

What changes, all in what the screen prints and none in how it looks:

- **The weight stepper moves between weights the owner has**: 10 and 20 on a dumbbell lift, one
  plate on the stack. Today it steps 5 lb.
- **Ramp sets (the hold menu's "Warm-up sets") use owned weights**: before 20 lb sets, a set with
  the 10s; before four plates, two then three.
- **The "big jump" warning is rewritten.** Today, more than 20% over the all-time best asks for a
  confirmation, which every move from 10 to 20 lb would trip. It stays for the stack (a jump of two
  plates or more) and for reps typed far outside anything logged.
- **The test week tests reps.** With fixed weights the block's fourth week asks for one all-out set
  at the working weight, not a heavy single.
- **Rep bands, slow reps and one-sided movements show in the plan line's cue** when the coach
  prescribes them ("3 second lowering").
- **The plate calculator goes.** It only works for a barbell, and there is none.

Changed in the build on 2026-12-04 (the owner's gym-day review and design 52):

- **Finishing short asks first.** "Done, finish workout" on the last lift used to end the workout
  on one tap; it now asks "Finish the workout?" with what is logged, since a finished workout
  cannot be reopened.
- **The warm-up's skips say what they skip:** "Skip warm-up today" and "Skip this week", where
  Kotlin's "Not today" and "Not this week" read as skipping the workout.
- **The finish sheet names the lifts** under "New PRs".
- **The keys wear the accent with dark words** (design 52), as Train's does.

## 4. Cardio (the second tab)

Kept (`domain/cardio`, `ui/cardio`):

- **Log a session:** type, minutes, distance, effort (easy, moderate, hard), a heart-rate zone,
  a note, conditions (hot, cold, rain, wind), and the field that fits the type (incline on a
  treadmill, laps for a swim, elevation outdoors, intervals for HIIT). Any past day can be picked.
  Delete has Undo.
- **Twelve types:** run, walk, treadmill, cycle, swim, row, hike, elliptical, HIIT, yoga, other,
  and a rest day with its reason (planned, sore, sick, busy), which the coach reads.
- **The week:** minutes against the goal (150 a week unless set), distance, active days, the seven
  day cells, day and week streaks.
- **Progress:** pace per type over time, records per type (longest, fastest), and each session
  against the best and the previous one of its type. As built (2026-12-04), a tap on a session opens
  its page first, each figure read against the type's usual and its longest (Kotlin's
  `CardioReadings`), with Edit and Delete under it; the standings strips are not ported.
- **Planned cardio.** The coach lays cardio into the week (1.4) as one of three sessions: steady
  (easy, zone 2), intervals (8 one-minute efforts in zone 4 with a warm-up and cool-down, only
  after two weeks holding 150 minutes, never in a deload, never the day before legs), or a short
  finisher after lifting. Week to week the minutes may rise 10% at most, and a deload halves them.
  Starting one from Train opens the log filled in. Since 2026-12-04 the week's plan is listed in
  the notifications feed, not on the Cardio tab.
- **Zones** come from age and resting heart rate, with the talk test in words for a day without
  the watch.

What changes:

- **Three finished pieces of the Kotlin engine are switched on.** They are written and tested but
  nothing calls them: the aerobic base trend ("covering the same ground faster at the same
  effort", from pace and resting heart rate), the week's cardio load in one line, and the zone
  coach that says "ease off" or "pick it up" after 45 seconds outside the band. The first two go in
  Monday's report. The zone coach needs live heart rate from the watch during cardio, which does
  not exist today, so it is a later addition.
- **Sessions the watch recorded** arrive through Health Connect, as today, so they wait for plan
  stage 9. Until then cardio is logged by hand.
- **Custom activity types go.** "Other" stays.

## 5. Academy (the third tab)

What exists (`domain/academy`, `ui/academy`). The feature list says 35 lessons; the code holds 18,
after an earlier set of 35 was merged down.

- **Training, 12 lessons.** Seven read in order as a course: how you get stronger, how hard a set
  should be, how much work a muscle needs, form and warming up, rest, soreness or injury, eating
  for muscle. Five stand alone: swapping a lift, when a lift stops moving, coming back after time
  off, lifting while losing weight, skipping or bringing up a body part.
- **Your coach, 3 lessons:** how the coach decides, what readiness means, blocks and deloads.
- **Cardio, 3 lessons:** easy cardio and why lifters need it, hard cardio without losing strength,
  how the week fits together.
- **A lesson** is headings, paragraphs, bullets, one callout, figures and its sources (author,
  title, journal, year). It opens on a drawing that assembles itself in about three seconds.
- **23 figures.** Four are instruments to play with: a reps-in-reserve explorer, a volume
  explorer, a warm-up calculator for the owner's working weight, a protein calculator for the
  owner's body weight. Nineteen are animated drawings that draw when scrolled to.
- **The reader** marks a lesson opened and, when the end scrolls into view, finished. It offers
  the next one.
- **Lessons come forward when they matter.** Every lesson is open from the start, but what the
  coach does marks one as "for you": a swap marks the swapping lesson, a stall the plateau lesson,
  a layoff the coming-back lesson, a first HRV reading the readiness lesson. Before there is
  enough data to coach, today's answer on Train is the next lesson of the course.

What changes, since the app's first job is to teach:

- **Every change in Monday's report links its lesson.** The coach's reasons already carry a lesson
  id; Avex RS shows it on the row, so "why did it do that" is one tap.
- **One live example becomes many.** Today a single lesson shows a live number (today's readiness).
  In Avex RS the lessons on effort, volume, stalls and deloads show the owner's own readings the
  same way: this week's sets per muscle, the lifts counted as stalled, the fatigue table.
- **Three new lessons for this gear:** training with light dumbbells (why 15 to 20 reps works and
  where it stops), getting more from a fixed weight (one side at a time, slow lowering, pauses),
  and when to buy heavier (what the gear advice reads). They are written with sources like the rest.
- **Weights in lessons are pounds.** The unit switch in the lesson text goes.
- **The drawings are drawn finished**, not assembled over three seconds.
- **The tab is the old app's hub** (design 52, 2026-12-04): one large drawing turning through up to
  four featured lessons, then each track's lessons as rows with a drawn thumbnail and a NEW tag.
  The course meter and track bars of design 48 are gone.

## 6. Profile (the fourth tab)

Profile takes in today's Stats tab. Today Profile has Overview, Body and Photos, and Stats has
Strength, Volume, Effort and Body. In Avex RS, one page with four parts:

- **Overview:** the cover and name, total weight lifted with the last 30 days, counts of workouts,
  sets and records, the lifetime curve, and the consistency month grid (trained, deload, missed),
  where a day opens that day's workout. As built: cardio days are lit too and open the session,
  and ‹ › step back to the month of the first thing logged. Current and longest streak are shown; the Kotlin app works
  them out and never draws them.
- **Progress:** each lift's estimated max over 4 weeks, 12 weeks, 6 months or all time, and a page
  per lift (its history, every top set, the coach's next target). Sets per muscle a week against
  the 10 to 20 band. Weekly volume. Fitness against fatigue. How close to failure sets are taken
  (easy, in range, all out).
- **Body:** weight as a 7-day average over 90 days with a Log key, body fat, and sizes (waist and
  four more). After stage 9: muscle mass, sleep, resting heart rate, HRV and steps against the
  period before.
- **Photos:** take or bring in a photo, a gallery by month, and "then and now" with a slider.

Behind two keys on Profile: **Gear** (section 2) and **Settings**. Planned as one page; built
(2026-12-04, design 52) as an index of categories, each its own page ending in a reset with Undo:
Training (name, week and weekdays, session length, goal and experience, holidays), In a workout
(when to ask for effort, rest times, the rest alert, the warm-up), Cardio (the weekly goal, age and
max heart rate), Gear, Appearance (the accent, Monochrome, AMOLED, the launcher icon), Phone (the
reminder's hour and quiet hours, Health Connect, notifications and alarms), Your server (the
link), Your data (exports, bringing in the old app's backup, a delete per kind, Erase everything).
Not built: a muscle to focus on, sore spots and injuries, liked movements, a haptics setting.
Disliked movements are Gear's Hidden list.

## 7. The watch

The watch app stays Kotlin and behaves as today (`forge-android/wear`). It answers one question,
"what now", and has no stats, history or settings.

- **Screens, one at a time on black:** the current set (the target weight big, reps beside it,
  changed with the bezel or ± keys, then Log set); the rest countdown in a ring with Skip and +30;
  the RPE picker after a log; Undo for 12 seconds after a log; one "Finished" beat; and an idle
  page with today's adjustment, the next day and the week's count.
- **A set logged on the wrist** is sent with its own id, written on the phone by the same code the
  phone's own Log key uses, and acknowledged. No answer in 4 seconds shows "Not logged ·
  reconnecting" and a second tap resends the same id, so nothing is logged twice. Away from the
  phone, sends are retried and the last state stays on screen with its age.
- **Rest:** the phone owns the timer and the watch counts down from what it was sent. At zero the
  wrist buzzes and tells the phone, which then stays silent.
- **Heart rate** runs during a workout as a strength exercise, sent in batches, and replaces the
  phone's calorie estimate at the finish.
- **Two tiles** (today, and the week) and **three complications** (today's adjustment, the next
  session, the rest countdown).

What changes: the wrist's ± keys move between owned weights, a record flashes on reps as well as
weight, and the app is rebuilt under Avex RS's package.

## 8. The PC, the server, and the phone around the app

- **Sync.** The phone, the PC and the server each hold the whole training store, the same code
  (`crates/relay-gym`) reading the same rows, kept in step both ways. A workout logged at the gym
  is on the PC when the phone next reaches it. The server's copy is the backup. Until that is built
  (plan stage 8), the app sends the same export file after each workout that Relay reads now.
- **On the PC** Relay's Avex pages (overview, workouts, lifts) and the thread agent keep working,
  first from the export, then from the live store. They stay read-only: workouts are logged on the
  phone and the wrist.
- **Notifications:** the ongoing workout with its clock and rest countdown; rest done; the daily
  reminder at the chosen hour, worded for the day ("Upper A is on today", silent on a rest day or
  after training); and Monday's report. Quiet hours hold all but the rest alert, which vibrates.
- **Health Connect** is read only, and late (plan stage 9): sleep, resting heart rate, HRV, steps,
  weight and body composition, and workouts the watch recorded. The Watch 6 Classic feeds it
  through Samsung Health. Avex RS writes nothing back.

## 9. What the Kotlin app has that Avex RS leaves out

**Left out because the app has one owner:**

| What | Why it existed |
|---|---|
| Onboarding, beyond one first-run page | unknown people, gear and goals |
| "I'll make my own" plan builder, the day editor, freestyle ("go with the flow") | the two ways of training the owner does not use |
| Coach modes Suggest and Earn auto-apply, the trust ladder and ledger, apply and skip keys | approving first |
| Equipment presets and the equipment picker (17 kinds of gear) | other gyms |
| The full exercise library beyond the owner's 58 movements, custom exercises | other gyms |
| Importing from Strong, Hevy, FitNotes and CSV | arriving from other apps |
| Kilograms and stones, distance and length units, clock formats | other countries |
| Themes (Pearl, AMOLED), accent colours, the accent switched off, the app-icon picker | taste. **Back since 2026-12-04** at the owner's word (Appearance, design 52 page 2) |
| App lock, the photo gallery lock, the privacy-mode flag, backup password | a shared or lost phone |
| Weekly backup ZIP, export to JSON, CSV and PDF, storage page, reset options | the phone being the only copy. **Partly back since 2026-12-04**: Your data exports the SQLite store, CSVs and the Relay JSON, and each Settings category has a reset; the weekly ZIP, PDF and storage page stay out |
| Writing workouts, calories and weight back to Health Connect | other health apps |
| TalkBack, 200% text, right-to-left, monochrome as requirements, and the tests that hold them | Play users |
| No-internet promise, privacy policy, Play release steps, baseline profile, What's new | publishing |

**Left out because it does not fit the gear:** the plate calculator (barbell only), the 5 lb weight
step, the 2.5 lb progression grid, barbell and rack movements.

**Trophies, XP and the 30 ranks stay out of this version** (settled 2026-12-01). A small badge
beside the owner's name on Profile may come later.

**Left out unless the owner asks:** monthly and yearly recaps; the share cards; goals set by hand (six kinds, pinned to Home); the home screen widget; custom cardio types; the guided photo camera (ghost overlay and
timer), photo albums, tags and the before/after share card; strength standards; the PR milestone
notification. (The notification bell and its feed were on this list until the owner asked for them
on 2026-12-04; they hold the coach's report now.)

**Not carried over because it is already dead in the Kotlin app.** These are written but nothing
on screen reaches them: set types in a workout (warm-up, AMRAP, failure, assisted, drop have fields
and no control); test and technique workout types; the pause key; mood and tags at the finish; the
Stats records page and five more Stats sections; "On this day" memories; the rank card. The coach
still reads a set marked to failure if one is ever logged, so Avex RS either gives that a control
or drops the reading; default: one "to failure" tick on the set row, since the coach's effort
reading ranks it first.

## 10. What the design step settled (2026-12-01)

1. **The look is Editorial**, today's Avex: warm near-black, serif figures, sans prose, mono
   labels, one red accent. Six looks of one page were offered in Relay design 47; the owner took
   the first.
2. **Every screen is in Relay design 48**, "Avex RS · screens (Editorial)", a page per tab (Train,
   Workout, Cardio, Academy, Profile and setup) and one for the watch.
3. **Train uses layout A** (the week and the coach). The two other layouts were removed.
4. **Cardio, Academy, Profile and setup stay as drawn.**
5. **The workout is the Kotlin screen unchanged** (3.2). History and a workout's page follow the
   Kotlin app's captures too.

Drawn later the same day, at the owner's request: Train on a rest day and its Recent rows, the
Coach's Record and Readings lenses, Progress's Volume and Effort lenses, the Photos tab, the
workout's rest controls, hold menu, session note, chart sheet and "Short on time?", and the watch's
five screens (page "6 · Watch"; the watch app stays the Kotlin one). The hold menu and the session
note are drawn from the Kotlin code, not from a render, so their dialog shape is the least certain
thing on the canvas.

Two places where the old workout screen breaks this project's own contrast rule and were kept as
they are, because the screen is kept: the accent set count on a done lift ("3 / 3", 4.0:1 on its
tile) and the white label on the accent keys Start lifting and Complete (4.2:1, large bold text).
The second no longer holds: since 2026-12-04 every accent key has dark words (4.7:1 on the red).
