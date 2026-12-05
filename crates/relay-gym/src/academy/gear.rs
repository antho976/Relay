//! The three lessons for the owner's gear (RS_SPEC section 5, new in Avex RS). Every number that is
//! a rule is a token ([`super::Rules::text`]): `{outgrown}` is `GearThresholds::outgrown_reps`,
//! `{band1}` its first band, `{rpe_easy}` `AdaptThresholds::rpe_easy_max`, and so on. Numbers that
//! are examples or research (three seconds, eight seconds) are written out.

use super::Block::*;
use super::{Lesson, Source, Track, Unlock, GEAR_BUY, GEAR_FIXED, GEAR_LIGHT};

const SCHOENFELD_2021: Source = Source {
    authors: "Schoenfeld B, Grgic J, Van Every D, Plotkin D",
    title: "Loading recommendations for muscle strength, hypertrophy, and local endurance: a re-examination of the repetition continuum",
    journal: Some("Sports"),
    year: 2021,
};

const NOT_UNLOCKED: Unlock = Unlock {
    label: "Open from the start",
    detail: "Written for the dumbbells and the stack you own.",
    by_you: true,
};

pub(super) const LIGHT: Lesson = Lesson {
    id: GEAR_LIGHT,
    track: Track::Gear,
    title: "Training with light dumbbells",
    summary: "{Heaviest_words} pounds is enough for more than you think, and less than you would like.",
    unlock: NOT_UNLOCKED,
    blocks: &[
        H("Reps do the work weight cannot"),
        P("A set builds muscle when it ends close to failure. Whether that takes {band_low} reps or {outgrown} matters far less than getting there."),
        Bullets(&[
            "Keep one to three reps in hand on most sets.",
            "Add reps before anything else.",
            "When {outgrown} comes easily, the movement changes, not the plan.",
        ]),
        H("The range widens instead of the weight"),
        P("Between two pairs far apart there is no small step up. So when you reach the top of a range with reps to spare, the coach moves the range, not the weight: {band1} reps, then {band2}, then {band3}."),
        P("A lift moves up to the next weight, a pair or a plate, when your reps at the lighter one, with the reps you had left counted in, predict at least {jump} with it. It starts there on that number, even under the range, and builds back up a rep a workout."),
        P("Some steps are too big to predict across: ten pounds to twenty doubles the load. For those the coach has you try the heavier weight on your first set once you reach {try_at} reps, for as many clean reps as you can. Hold it for {hold} and the next workout gives it a second set, then every set. Miss it and you go back to the lighter one for more reps, with nothing lost."),
        H("How hard, in reps left"),
        P("A higher range only works if the sets still end hard. Fifteen reps with five left in hand is a warm-up that took a long time. Log how many you had left, as RPE, and the coach reads it: RPE {rpe_easy} or under, {rir_easy} or more left, means the range still has room."),
        P("Most people guess they have fewer reps left than they do, and more so on long sets, where the burn arrives well before the muscle gives out. Take a set of a safe lift to real failure now and then to learn where the line is."),
        H("One side at a time"),
        P("A lift that runs out of room with both hands can start again with one. A one-arm row or a split squat puts all of the load through one side, so the same pair counts for more. The next lesson has the rest of the ways to make a fixed weight harder."),
        H("Where it stops"),
        P("Small lifts, like a lateral raise, may never need more than the light pair. Big ones, like a squat or a row, can outgrow the heaviest pair in months. When {lifts_words} of them have, slower reps and harder movements are no longer enough, and the coach says which pair to buy."),
        Callout("Past about {outgrown} reps a set ends because you are out of breath, not because the muscle is done."),
    ],
    sources: &[
        SCHOENFELD_2021,
        Source {
            authors: "Lopez P, Radaelli R, Taaffe D, et al.",
            title: "Resistance training load effects on muscle hypertrophy and strength gain: systematic review and network meta-analysis",
            journal: Some("Medicine and Science in Sports and Exercise"),
            year: 2021,
        },
        Source {
            authors: "Refalo M, Helms E, Trexler E, Hamilton D, Fyfe J",
            title: "Influence of resistance training proximity-to-failure on skeletal muscle hypertrophy: a systematic review with meta-analysis",
            journal: Some("Sports Medicine"),
            year: 2023,
        },
    ],
};

pub(super) const FIXED: Lesson = Lesson {
    id: GEAR_FIXED,
    track: Track::Gear,
    title: "Getting more from a fixed weight",
    summary: "One side at a time, slow lowering, pauses.",
    unlock: NOT_UNLOCKED,
    blocks: &[
        P("When the weight cannot go up, you can still make the same weight harder. Every way of doing it does one thing: the muscle works closer to its limit for each rep you do."),
        H("One side at a time"),
        P("A split squat puts your bodyweight and both dumbbells through one leg. A one-arm row lets you pull further and brace with the other hand. The weight in your hand is the same; the load on the working side is not."),
        H("A longer lever"),
        P("Hold the weight further from the joint that moves it and it gets heavier without changing. A fly is harder than a press with the same pair, a straight-arm raise harder than a bent one."),
        H("A slower lowering"),
        P("Lower the weight over about three seconds instead of one. Reps lasting from about half a second to eight seconds build muscle about equally, so slowing down costs you nothing and uses up reps a light weight would otherwise leave in hand. Much slower than that, growth falls off."),
        H("A pause"),
        P("Stop for a second at the stretched end: the bottom of a press, the bottom of a split squat. The pause takes the bounce away, so the muscle has to start the rep on its own."),
        H("What the coach does"),
        P("When a lift at your heaviest pair stops moving, the coach climbs a ladder instead of asking for weight you do not have."),
        Bullets(&[
            "First the range widens: {band1} reps, then {band2}, then {band3}.",
            "Then a harder movement for the same muscle from your list: one side at a time, or a longer lever.",
            "Then slower reps: the lift's card says {tempo}.",
            "Then, with none of that left, it says which dumbbells to buy.",
        ]),
        P("Each step is a change like any other. It is watched for {watch_days} days, and you can undo it."),
        Callout("A fixed weight is only fixed in pounds. How hard each rep is stays up to you."),
    ],
    sources: &[
        Source {
            authors: "Schoenfeld B, Ogborn D, Krieger J",
            title: "Effect of repetition duration during resistance training on muscle hypertrophy: a systematic review and meta-analysis",
            journal: Some("Sports Medicine"),
            year: 2015,
        },
        Source {
            authors: "Speirs D, Bennett M, Finn C, Turner A",
            title: "Unilateral vs. bilateral squat training for strength, sprints, and agility in academy rugby players",
            journal: Some("Journal of Strength and Conditioning Research"),
            year: 2016,
        },
    ],
};

pub(super) const BUY: Lesson = Lesson {
    id: GEAR_BUY,
    track: Track::Gear,
    title: "When to buy heavier",
    summary: "When {lifts} lifts have run out of room at your heaviest pair, the coach names a size, and only one you could use.",
    unlock: NOT_UNLOCKED,
    blocks: &[
        P("The coach does not tell you to buy dumbbells because a number went up once. It waits until the ones you have stop being enough for several lifts, and then it names one size."),
        H("Effort decides, not the rep count"),
        P("{Outgrown_words} reps taken to failure is not {outgrown_words} reps with three left. So every set is read as the reps it could have gone to: the reps you did plus the reps you had left. RPE 8 is two left, and a set to failure has none. A set with no effort logged counts as taken to failure, so the advice is never made from a guess."),
        H("When a lift has run out"),
        Bullets(&[
            "It is at your heaviest pair, or the last plate on the stack.",
            "Every working set could have gone to {outgrown} reps or more, {workouts} workouts in a row.",
            "The harder movements for that muscle are already used, or have run out too.",
        ]),
        P("Past about {outgrown} reps a set is limited by breath and discomfort before the muscle, takes a long time, and builds little strength. That is where this coach draws the line."),
        P("A lift is between sizes when it has run out at a lighter pair, yet your next pair up predicts fewer than {between} reps. That gap is what a pair in the middle is for, and the advice names it."),
        H("Which size it names"),
        P("From the reps you could do, the lift's estimated max gives the reps you would get with each heavier pair. A size is named only if every lift behind the advice would get {usable} reps or more with it. {size_example}"),
        P("It speaks when {lifts} lifts have run out, or {lifts} are between sizes. One lift past its weight is a reason for a harder movement, not for new gear. The advice also lists the lifts that would not change, like a lateral raise that is fine at the light pair."),
        H("Bought them, or not now"),
        P("Bought them adds the pair to your gear, and the next workout's targets use it. Not now keeps the advice quiet for {quiet} weeks."),
        Callout("Buy the next pair when the reps say so, and only a pair you can use."),
    ],
    sources: &[
        SCHOENFELD_2021,
        Source {
            authors: "Zourdos M, Klemp A, Dolan C, et al.",
            title: "Novel resistance training-specific rating of perceived exertion scale measuring repetitions in reserve",
            journal: Some("Journal of Strength and Conditioning Research"),
            year: 2016,
        },
    ],
};
