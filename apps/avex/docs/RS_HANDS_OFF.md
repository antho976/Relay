# Avex RS, hands off (2026-12-28)

What the owner asked: "I want the app to basically do all the thinking for me ... if it needs me it
needs to tell me", no cardio, good plans or premade ones, "a full redesign and relook, the only
thing that shouldn't change is the UI", and "less is more unless its truly needed". So the look and
its parts stay, and everything that made him decide was asked one question: can the app answer this
from what he logged? Where this page and `RS_SPEC.md` disagree, this page is newer.

## What the app does by itself

| When | What | Where |
|---|---|---|
| The app opens | A lighter week or a part left out for some days that is over is put back; two-week watches end; the week's pass runs; a missed day is the next workout | `Avex::catch_up` |
| During a workout | Each lift opens on its weight and reps. The last set of a lift asks for as many clean reps as he can, and says so | `coach.rs` (`read_all_out`), `LiftPlan::all_out` |
| A workout ends | Next time's targets; at most one fix to a stalled lift; the next day of the plan. The finish page says all three, and "Nothing needs you" or what does | `Avex::after_workout`, `summary.rs` |
| "It hurts" on the swap sheet | The lift leaves every day of the plan and one that spares those joints takes its place; with none, the day goes on without it | `Avex::replace_lift` |
| "I don't like it" | The same muscle, another lift, for good | the same |

It asks one thing: buying dumbbells, when several lifts have run out of room at 20 lb. That is the
only count on Train's bell.

## Restraint

- A bad day repeats the weight. Two in a row on a lift are accepted as his strength now.
- After a workout: one structural change at most, two in seven days, none on a lift still inside the
  two weeks its last change is watched. More sets come only from the weekly pass.
- The first guess of a weight can be far too light, so a last set four or more reps past the others
  jumps to the heaviest load that fits, once.
- Every change can be undone from the notifications until it has been trained.

## The plans (`crates/relay-gym/src/plans.rs`)

One written week for each number of days, 1 to 7, four by default. The old generator drew weeks at
random. Of 1000 drawn four-day weeks for his gear, 488 had no horizontal pull at all, 539 had rows
under half of the presses and 468 pressed more than they pulled, because the pool held one row (the
20 lb dumbbell). The low pulley's seated row was added: [Marcy](https://www.marcypro.com/blogs/articles/30-best-stack-weight-home-gym-workouts) lists it for this stack.

The four-day week, direct sets: chest 8, back 14, quads 10, hamstrings 9, rows 8 against presses 8,
six lifts and about 40 minutes a day. Each big muscle twice a week.

An older store moves to the written week once, when it opens: same weekdays, his hidden lifts and
left-out parts still out, history kept, Undo in the notifications (`adopt_written_plan`). Hand edits
to the old plan stay in the old plan.

## Weeks simulated (`avex/after/tests.rs`)

Twelve steady weeks: 48 workouts, the targets stay within 87 to 99% of what the simulated lifter can
do, and the plan changes about once a week. Also: missed days, a workout cut short (it comes again
when under half was done), one bad day, a two-week break (eased, then past the old level inside
three weeks), a lift that stops gaining, a lift that hurts, and an old store moved over.

## Evidence and ideas

- [ACSM's 2026 position stand](https://www.fisiologiadelejercicio.com/wp-content/uploads/2026/03/Resistance-Training-Prescription-for-Muscl.pdf): each big muscle about twice a week, and near-failure sets are enough;
  most sets need not reach it.
- [Coleman et al. 2024](https://peerj.com/articles/16777/): a planned week off did nothing for growth and cost a little strength.
  So the lighter week is the eighth, not the fifth, and still comes early when fatigue builds.
- [StrongLifts](https://support.stronglifts.com/article/71-progression) repeats the weight after a bad day and lowers it only on repeated misses. Taken.
- [Fitbod](https://help.fitbod.me/hc/en-us/articles/43489869175063) reads strength from an all-out set and eases loads after a break. Taken.
- [Hevy](https://www.hevyapp.com/features/workout-plan-generator/) raises the weight when every set reaches the top of the range; [RP](https://help.rpstrength.com/hc/en-us/articles/43864744488599) adds a rep where the next
  dumbbell is too big a jump. The coach did both already.
- Not taken from any of them: questions about pump, soreness, effort or readiness.

## Added, and why each is there

- Seated Low Row: the plan had no real row without it.
- "Last set: as many clean reps as you can": it replaces the effort question.
- "It hurts" and "I don't like it": one tap where he had to find a replacement himself.
- The line under Train's key and "Next time" on the finish page: how it tells him.

## Gone, and what does its job now

- Cardio: tab, log, pages, weekly goal, zones, export, its lessons. Stored sessions stay in the
  store, in sync and in the full backup; "Erase everything" removes them.
- The morning check-in: his reps show a bad day.
- The effort rating, during and after a workout: the last set answers it.
- "Hide this lift?" after a swap: "I don't like it".
- The Coach page (three lenses, the block's meter): the finish page and the notifications.
- Goal and experience in Settings: one written plan, and the loads come from his log.
- The count on the Academy tab: reading is not a task.
- History's Gym and Cardio lenses, Profile's Effort lens and the workout page's RPE column: empty
  without the things above.
