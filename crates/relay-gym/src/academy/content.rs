//! The 18 Kotlin lessons (`domain/academy/AcademyTraining.kt`, `AcademyPractice.kt`,
//! `AcademyCoachLessons.kt`), ported word for word by a script, then corrected where Avex RS does
//! otherwise (each correction is listed in RS_STORE.md, "As built: stage 6"). Example weights
//! (`{w:kg|lb}`) are the pound figure, as the spec says (section 5: weights in lessons are pounds).

use super::Block::*;
use super::{Lesson, Source, Track, Unlock};

pub(super) const TRAINING_GETTING_STRONGER: Lesson = Lesson {
    id: "training.getting_stronger",
    track: Track::Training,
    title: "How you get stronger",
    summary: "Repeat the same lifts and ask for a little more each time. Reps first, then weight.",
    unlock: Unlock { label: "Open your first program day", detail: "Available as soon as there is a plan to open.", by_you: true },
    blocks: &[
        P("Your body adapts to demands it keeps meeting. Lift the same weight for the same reps forever and there is nothing left to adapt to, so you stay where you are. Ask for slightly more, again and again, and it has to keep catching up."),
        P("That only works if the lifts come back. A program is a set of days you repeat, so this week's squat can be compared with last week's. Change everything every session and you are exercising, which is fine, but you are not training."),
        Figure("fig.repeat_vs_random", "Repeated lifts make progress visible. Random sessions leave nothing to compare."),
        H("Reps first, then weight"),
        P("The simplest way to ask for more is called double progression. Pick a rep range, say 8 to 10. Add reps each session at the same weight. When every set hits 10, add the smallest jump your weights allow and drop back to 8."),
        Bullets(&[
            "Week 1: 6 plates for 8, 8, 8",
            "Week 3: 6 plates for 10, 10, 9",
            "Week 4: 6 plates for 10, 10, 10, so the weight goes up",
            "Week 5: 7 plates for 8, 8, 8, and the climb starts again",
        ]),
        P("Every jump in weight is earned by reps you already did, never guessed. When progress slows, add a set before you add a new exercise."),
        H("It slows down, and that is normal"),
        P("Early on you can add weight almost every session, because your nervous system is still learning the lift. After a year or two the same climb takes weeks, and later months. Nothing is wrong when that happens. Keep adding reps before weight, and expect the jumps to come further apart."),
        Figure("fig.slowing_gains", "Illustrative: the same climb takes longer every year you train."),
        H("What the coach does"),
        P("It runs this for you. It watches each lift's rep range and only moves the weight once you own the top of it. On a dumbbell lift with no pair a small step up, it widens the range instead. It needs two sessions of the same lift before it will suggest anything."),
        Callout("Repeatable beats optimal. A plan you follow beats a better one you don't."),
    ],
    sources: &[],
};

pub(super) const TRAINING_EFFORT: Lesson = Lesson {
    id: "training.effort",
    track: Track::Training,
    title: "How hard a set should be",
    summary: "Stop most sets 1 to 3 reps short of failure. Any rep range from 5 to 30 builds muscle that way.",
    unlock: Unlock { label: "Log a set", detail: "Start any session and log one working set.", by_you: true },
    blocks: &[
        P("A set only builds muscle if it gets hard. What makes it hard is not the weight or the rep count, it is how close you finish to the rep you could not do. That distance is called reps in reserve, and it is the most useful number in lifting."),
        H("Reps in reserve"),
        Bullets(&[
            "3 left: working, but comfortable",
            "2 left: the usual target for working sets",
            "1 left: the bar is slowing down",
            "0 left: failure, the next rep would not move",
        ]),
        P("The app logs this as RPE, the same scale counted the other way. RPE 8 means 2 reps left. RPE 10 means none."),
        Figure("ix.rir", "Drag across the drawing to see each number of reps in reserve."),
        H("Failure is optional"),
        P("When the total work is equal, sets stopped 1 to 3 reps short grow muscle about as well as sets taken to failure. Stop 5 or more short and growth does fall off. The last rep is the most expensive one: it costs the most recovery and adds the least."),
        Figure("fig.cost_vs_stimulus", "Illustrative: each rep closer to failure adds less growth and costs more recovery."),
        P("Save true failure for the last set of an isolation move, like a curl or a lateral raise. On a heavy squat or deadlift it buys little and costs a lot."),
        H("Any rep range works"),
        P("Muscle grows anywhere from about 5 to 30 reps, as long as the set ends close to failure. Strength is fussier: it follows the heavy weights you practise with. So use heavier sets on the lifts you want strong, and whatever range you enjoy for the rest."),
        P("Most people underestimate what they have left, and the error runs one way: sets you are sure are 2 short are often 4. Taking a set to real failure now and then, on a safe exercise, teaches you where the line is."),
        Callout("Go to failure to learn where it is, not to live there."),
    ],
    sources: &[
        Source { authors: "Refalo M, Helms E, Trexler E, Hamilton D, Fyfe J", title: "Influence of resistance training proximity-to-failure on skeletal muscle hypertrophy: a systematic review with meta-analysis", journal: Some("Sports Medicine"), year: 2023 },
        Source { authors: "Robinson Z, Pelland J, Remmert J, et al.", title: "Exploring the dose-response relationship between estimated resistance training proximity to failure, strength gain, and muscle hypertrophy", journal: Some("Sports Medicine"), year: 2024 },
        Source { authors: "Zourdos M, Klemp A, Dolan C, et al.", title: "Novel resistance training-specific rating of perceived exertion scale measuring repetitions in reserve", journal: Some("Journal of Strength and Conditioning Research"), year: 2016 },
        Source { authors: "Schoenfeld B, Grgic J, Van Every D, Plotkin D", title: "Loading recommendations for muscle strength, hypertrophy, and local endurance: a re-examination of the repetition continuum", journal: Some("Sports"), year: 2021 },
    ],
};

pub(super) const TRAINING_VOLUME: Lesson = Lesson {
    id: "training.volume",
    track: Track::Training,
    title: "How much work a muscle needs",
    summary: "About 10 hard sets per muscle a week gets most of the growth. Past 20, extra sets mostly buy fatigue.",
    unlock: Unlock { label: "When the coach first caps a muscle's weekly sets", detail: "It starts from typical numbers and adjusts them as your log shows what you recover from.", by_you: false },
    blocks: &[
        P("Volume means hard sets per muscle per week. It is the closest thing lifting has to a dial: turn it up and you grow more, up to a point."),
        H("The shape of the curve"),
        P("Growth rises with weekly sets, but each extra set adds less than the one before. Around 10 hard sets per muscle a week already gets you most of what is on offer. Between 10 and 20 you still gain, just more slowly. Past about 20, most people are paying in fatigue for very little."),
        Figure("ix.volume", "Illustrative curves. Drag to see where a week of training lands."),
        Bullets(&[
            "Under 5: enough to hold on to what you have",
            "About 10: most of the growth, for a sensible cost",
            "10 to 20: more growth, if you recover from it",
            "Over 20: rarely worth it, and hard to sustain",
        ]),
        P("Count only hard sets, the ones that end a few reps from failure. Warm-ups do not count. A set of rows counts fully for your back and half for your biceps."),
        Figure("fig.counting_sets", "Compound lifts count fully for the main muscle, half for the ones assisting."),
        H("Start low, add when you stall"),
        P("If you are starting out, 6 to 10 hard sets per muscle a week is plenty, because everything is new to your body. Add sets when progress stalls and you are recovering well, two at a time, never by doubling."),
        H("Keep opposites even"),
        P("Pushing and pulling, quads and hamstrings. When one side of a pair gets far more sets than the other for months, the weaker side ends up capping the stronger one. The fix is cheap: a couple of extra sets a week for the side that is behind."),
        H("What the coach does"),
        P("It gives each muscle a floor and a ceiling. They start at typical values, then move with your log: if a muscle got more work and you came out stronger, its ceiling rises. If not, it comes down. It also flags a pair that has drifted apart."),
        Callout("The right volume is the most you can recover from, not the most you can survive."),
    ],
    sources: &[
        Source { authors: "Schoenfeld B, Ogborn D, Krieger J", title: "Dose-response relationship between weekly resistance training volume and increases in muscle mass: a systematic review and meta-analysis", journal: Some("Journal of Sports Sciences"), year: 2017 },
        Source { authors: "Baz-Valle E, Balsalobre-Fernandez C, Alix-Fages C, Santos-Concejero J", title: "A systematic review of the effects of different resistance training volumes on muscle hypertrophy", journal: Some("Journal of Human Kinetics"), year: 2022 },
        Source { authors: "Heaselgrave S, Blacker J, Smeuninx B, McKendry J, Breen L", title: "Dose-response relationship of weekly resistance-training volume and frequency on muscular adaptations in trained men", journal: Some("International Journal of Sports Physiology and Performance"), year: 2019 },
    ],
};

pub(super) const TRAINING_FORM: Lesson = Lesson {
    id: "training.form",
    track: Track::Training,
    title: "Form, range and warming up",
    summary: "Weight only counts for the muscle that moved it. Warm up by ramping into the lift, never by tiring yourself out.",
    unlock: Unlock { label: "Start a session with its warm-up", detail: "Warm-up sets lead a session unless you hold the start button to skip them.", by_you: true },
    blocks: &[
        P("The weight is a tool, not the score. If you add plates by cutting the range short or letting other muscles help, the muscle you meant to train gets no more work. You just get a bigger number in the log."),
        Bullets(&[
            "Lower the weight under control instead of dropping into it",
            "Use the full range you can control, especially the stretched part",
            "Keep the working muscle working, rather than bouncing or swinging",
            "If your form has to change to finish a rep, that rep was past your limit",
        ]),
        P("The stretched end of a movement matters most. The bottom of a squat, the stretch at the top of a pulldown. Cutting it off is the most common way people train less than they think."),
        Figure("fig.range", "Growth is best at the stretched end. A half rep skips it."),
        H("Warm up by ramping"),
        P("The best warm-up for a lift is the lift itself, getting heavier. It warms the muscle and rehearses the movement, so your first working set is a real one."),
        Bullets(&[
            "The empty bar, or a light weight, for 8 to 10 easy reps",
            "About half your working weight for 5",
            "About 70 percent for 3",
            "About 85 percent for 1 or 2, then your first working set",
        ]),
        Figure("ix.warmup", "Drag to set your working weight on the stack. Every load rounds to whole plates."),
        P("Keep warm-up reps low and far from failure. Only the first lift of the day needs the full ramp. Later lifts need 1 or 2 sets at most."),
        H("What the coach does"),
        P("Warm-up sets lead each session, and the coach never counts them when it judges progress."),
        Callout("If your warm-up made you tired, it was training, and it will cost you."),
    ],
    sources: &[],
};

pub(super) const TRAINING_RECOVERY: Lesson = Lesson {
    id: "training.recovery",
    track: Track::Training,
    title: "Rest is where you grow",
    summary: "Training is the signal. The growth happens in the 2 or 3 days after, mostly while you sleep.",
    unlock: Unlock { label: "Use a rest timer", detail: "It starts on its own the moment you log a set in a session.", by_you: true },
    blocks: &[
        P("A hard session leaves you weaker for a while. Given time, your body rebuilds past where you started, and that overshoot is the progress. Train again too early and you start from a hole. Wait too long and the overshoot fades."),
        H("Between sets"),
        P("On heavy compound lifts, rest 2 to 3 minutes. Cut it to 1 minute and your later sets lose reps. It feels harder, but it is less training. On small isolation moves, 60 to 90 seconds is plenty."),
        Figure("fig.rest_between_sets", "Illustrative: the same weight for three sets, with two different rests."),
        H("Between sessions"),
        P("A muscle usually needs 48 to 72 hours before it performs at its best again. That is why training each muscle about twice a week works so well: it fits two recoveries into seven days. Heavier, longer sessions and a physical job push the number up."),
        Figure("fig.twice_a_week", "Twice a week fits two full recoveries for each muscle."),
        P("Recovered means you can match or beat what you did last time, not that you feel no soreness at all. A muscle can be a little sore and still ready."),
        H("Sleep"),
        P("Sleep is the cheapest recovery tool you have. After a short night, strength and the number of reps you can do both drop, and a run of short nights slows muscle gain. On a diet, short sleep makes more of the weight you lose come from muscle instead of fat."),
        Bullets(&[
            "Aim for 7 to 9 hours, at roughly the same times each day",
            "One bad night: train, maybe a little lighter",
            "Several bad nights: cut a set per exercise until your sleep recovers",
        ]),
        H("What the coach does"),
        P("It spaces sessions for the same muscle, and it learns your own spacing from how your lifts hold up at different gaps. A rest day is part of the plan, not a day you missed."),
        Callout("You do not grow in the gym. You grow in the days after it."),
    ],
    sources: &[
        Source { authors: "Craven J, McCartney D, Desbrow B, et al.", title: "Effects of acute sleep loss on physical performance: a systematic and meta-analytical review", journal: Some("Sports Medicine"), year: 2022 },
        Source { authors: "Knowles O, Drinkwater E, Urwin C, Lamon S, Aisbett B", title: "Inadequate sleep and muscle strength: implications for resistance training", journal: Some("Journal of Science and Medicine in Sport"), year: 2018 },
        Source { authors: "Nedeltcheva A, Kilkus J, Imperial J, Schoeller D, Penev P", title: "Insufficient sleep undermines dietary efforts to reduce adiposity", journal: Some("Annals of Internal Medicine"), year: 2010 },
        Source { authors: "Schoenfeld B, Grgic J, Krieger J", title: "How many times per week should a muscle be trained to maximize muscle hypertrophy? A systematic review and meta-analysis of studies examining the effects of resistance training frequency", journal: Some("Journal of Sports Sciences"), year: 2019 },
    ],
};

pub(super) const TRAINING_SORENESS: Lesson = Lesson {
    id: "training.soreness",
    track: Track::Training,
    title: "Soreness or injury",
    summary: "Soreness is dull, spread out and fades as you warm up. Injury is sharp, in one spot, and worse under load.",
    unlock: Unlock { label: "Flag soreness or illness", detail: "From the daily check-in, or by logging a rest day as sick.", by_you: true },
    blocks: &[
        P("Soreness peaks a day or two after training, then fades over the next few days. It feels dull, spreads across the whole muscle, turns up evenly on both sides and eases once you get moving."),
        P("An injury feels different. Sharp instead of dull, in one spot, often near a joint, and worse the more load you put on it. It does not fade on the usual schedule."),
        Figure("fig.pain_check", "When in doubt, start with how it feels."),
        H("What to do"),
        Bullets(&[
            "Sore: train it lighter, or train something else, and it settles",
            "Sharp, or right on a joint: stop loading it and flag it",
            "Pain that lasts more than a week or two, or wakes you up: see a professional",
        ]),
        H("Soreness is not a score"),
        P("Being sore does not prove a session worked, and not being sore does not mean it failed. You get less sore on movements you repeat, even while you keep progressing. This is called the repeated bout effect. New exercises and deep stretched positions make you the most sore."),
        Figure("fig.repeated_bout", "Illustrative: the same workout leaves you less sore each time you repeat it."),
        H("What the coach does"),
        P("Flag a muscle as sore and the coach eases its work for a day or two. Flag an injury and it routes around the movement entirely until you clear it."),
        Callout("Soreness is information, not a grade."),
    ],
    sources: &[],
};

pub(super) const TRAINING_PROTEIN: Lesson = Lesson {
    id: "training.protein",
    track: Track::Training,
    title: "Eating for muscle",
    summary: "Protein scales with bodyweight, and the daily total matters more than the timing. On a diet, aim a little higher.",
    unlock: Unlock { label: "When a lift holds while you are losing weight", detail: "The coach explains why it refuses to call that a plateau.", by_you: false },
    blocks: &[
        P("Training tells your body to build. Protein is what it builds with. Eat too little and you leave growth on the table however well you train."),
        H("How much"),
        P("The benefit rises until about 0.7 g per lb of bodyweight a day, then flattens. At 175 lb, that is about 130 g. Going up to 1 g per lb is a sensible margin, and more than that is not harmful, just not useful."),
        Bullets(&[
            "Split it over 3 or 4 meals of roughly 30 to 40 g each",
            "The total for the day matters far more than the timing",
            "Food is enough. Powder is a convenience, not a requirement",
        ]),
        Figure("ix.protein", "Drag to set your bodyweight. Your daily target, split over four meals."),
        H("On a diet"),
        P("When you eat less than you burn, protein protects muscle. Aim toward the top of the range, around 0.9 g per lb, and keep lifting heavy."),
        P("Expect your lifts to slip a little while you lose weight. There is less fuel to train on and less to recover with. So a lift that holds steady while your weight drops is a win: you are moving the same load with less of you."),
        Figure("fig.cut_hold", "On a diet, a lift that holds flat is beating the usual slide."),
        H("What the coach does"),
        P("It reads your weigh-ins as a trend. While the trend is down, it stops treating a flat lift as a stall. It still speaks up if a lift actually drops, and the normal rules come back when your weight levels out."),
        Callout("While you are dieting, judge a lift by what it holds, not by what it adds."),
    ],
    sources: &[
        Source { authors: "Morton R, Murphy K, McKellar S, et al.", title: "A systematic review, meta-analysis and meta-regression of the effect of protein supplementation on resistance training-induced gains in muscle mass and strength in healthy adults", journal: Some("British Journal of Sports Medicine"), year: 2018 },
        Source { authors: "Tagawa R, Watanabe D, Ito K, et al.", title: "Dose-response relationship between protein intake and muscle mass increase: a systematic review and meta-analysis of randomized controlled trials", journal: Some("Nutrition Reviews"), year: 2021 },
        Source { authors: "Helms E, Zinn C, Rowlands D, Brown S", title: "A systematic review of dietary protein during caloric restriction in resistance trained lean athletes: a case for higher intakes", journal: Some("International Journal of Sport Nutrition and Exercise Metabolism"), year: 2014 },
        Source { authors: "Schoenfeld B, Aragon A", title: "How much protein can the body use in a single meal for muscle-building", journal: Some("Journal of the International Society of Sports Nutrition"), year: 2018 },
    ],
};

pub(super) const TRAINING_SWAPS: Lesson = Lesson {
    id: "training.swaps",
    track: Track::Training,
    title: "Swapping one lift for another",
    summary: "Two lifts are interchangeable when they train the same muscle through the same kind of movement. Swap for a reason, then stay put.",
    unlock: Unlock { label: "Swap a lift", detail: "Use Swap on any exercise in a session.", by_you: true },
    blocks: &[
        P("No single exercise is required. A muscle responds to being loaded hard through a long range, and several movements can do that. What matters is knowing which swaps keep the session's job intact and which quietly change it."),
        H("What makes two lifts interchangeable"),
        Bullets(&[
            "The same main muscle. A row and a pulldown both train your back.",
            "The same kind of movement. A press replaces a press, a squat replaces a squat, a curl replaces a curl.",
            "The same role in the day. A heavy compound replaces a heavy compound. A fly cannot stand in for a bench press.",
        ]),
        P("Match all three and you can swap freely: a dumbbell press for a barbell press, a leg press for a squat on a day your back is tired. Match only the muscle and you have changed what the slot is for."),
        H("How often to change"),
        P("Less often than it feels like. In one eight-week trial, trained men whose exercises were shuffled at random every session gained about as much size and strength as men who kept the same lifts, and reported more motivation to train. But a review of eight studies found that constant, random variation may hold gains back, while a little planned variation helps. Both were in young men, so treat the detail as a guide."),
        P("The practical reading: you can only add reps to a lift you repeat. Keep a movement for at least several weeks, long enough to see it climb, and change it when you have a reason."),
        H("Good reasons to swap"),
        Bullets(&[
            "It hurts in a joint, not just a muscle.",
            "The equipment is taken or you are training somewhere else.",
            "It has stalled for weeks and a close variation gives you somewhere new to climb.",
            "You dread it enough that you skip it.",
        ]),
        H("What the coach does"),
        P("The swap list for a slot only offers movements for the same muscle, and puts the ones of the same kind first. Your history follows the lift you actually did, so a swap starts its own record instead of muddying the old one."),
        Callout("Swap for a reason, then stay with it long enough to see it move."),
    ],
    sources: &[
        Source { authors: "Baz-Valle E, Schoenfeld B, Torres-Unda J, et al.", title: "The effects of exercise variation in muscle thickness, maximal strength and motivation in resistance trained men", journal: Some("PLoS ONE"), year: 2019 },
        Source { authors: "Kassiano W, Nunes J, Costa B, et al.", title: "Does varying resistance exercises promote superior muscle hypertrophy and strength gains? A systematic review", journal: Some("Journal of Strength and Conditioning Research"), year: 2022 },
    ],
};

pub(super) const TRAINING_PLATEAUS: Lesson = Lesson {
    id: "training.plateaus",
    track: Track::Training,
    title: "When a lift stops moving",
    summary: "One flat session is noise. Three is a stall, and the fix depends on how hard those sessions were.",
    unlock: Unlock { label: "When a lift stalls", detail: "The coach flags a lift that has not moved across several sessions.", by_you: false },
    blocks: &[
        P("Progress is never a straight line. A bad night, a long day or a missed meal can cost you a rep, and it comes back next time. A stall is something else: the same weight for the same reps, session after session, with nothing in your week to explain it."),
        H("First, is it really stalled"),
        Bullets(&[
            "Fewer than three sessions flat is not a stall yet.",
            "Losing weight on purpose changes the question. Holding a lift while you get lighter is progress.",
            "A lift you do last in a long session is being measured tired. Compare it with itself, not with the first lift of the day.",
        ]),
        H("Then, how hard was it"),
        P("The same flat line means two opposite things, and effort is what tells them apart."),
        Bullets(&[
            "Flat and easy: you had reps in hand. You are not stuck, you are coasting. Push the next sets closer to your limit.",
            "Flat and hard: every set was near its limit. Pushing harder is what you have been doing. Take about 10 percent off, build back up through the rep range, and you will usually pass the old mark.",
        ]),
        P("This is why the effort question after your last set matters. Without it the coach cannot tell coasting from grinding."),
        H("If backing off does not do it"),
        Bullets(&[
            "Check sleep and food before anything in the gym. Most long stalls start outside it.",
            "Add a set to the lift, not a new exercise.",
            "Move it earlier in the session.",
            "Swap to a close variation and climb that for a few weeks.",
            "If several lifts stall together, that is fatigue, and the answer is an easier week.",
        ]),
        H("What the coach does"),
        P("It runs this ladder for you. It waits for a real stall, reads your effort, and then makes the smallest change that fits: a reset, a rep range, a swap. On a dumbbell that cannot go up a little, the steps are a wider range, a harder movement, slower reps, and then advice on heavier dumbbells. When several lifts stall at once it reads that as fatigue and calls a deload instead. Then it watches for two weeks to see whether the change worked."),
        Callout("A stall at easy effort needs a push. A stall at hard effort needs a step back."),
    ],
    sources: &[],
};

pub(super) const TRAINING_COMING_BACK: Lesson = Lesson {
    id: "training.coming_back",
    track: Track::Training,
    title: "Coming back after time off",
    summary: "You lose less than you fear and regain it faster than you built it. Start lighter and let it come back.",
    unlock: Unlock { label: "When you return from a break", detail: "Opens the first session back after a gap in training.", by_you: false },
    blocks: &[
        P("A week or two away costs almost nothing. Longer breaks do cost something, and how much depends on how long: a review of 103 studies found strength falls further the longer training stops, and falls more in older people. The useful part is what happens next."),
        H("It comes back faster than it came"),
        P("In one six-month study, men who trained for six weeks, stopped for three, and repeated that cycle ended with about the same muscle and strength as men who never stopped. They lost a little in each break and regained it quickly once they were back. It was a small study, 14 young men, so the exact numbers will not be yours, but the pattern is a common one: rebuilding is quicker than building."),
        H("The first week back"),
        Bullets(&[
            "Start around 10 percent under where you left off. More if the break was months.",
            "Keep the same lifts. This is not the week to change the plan.",
            "Stop a rep or two earlier than usual. You will be sorer than the weights suggest.",
            "Expect to be back at your old numbers within a few weeks, not a few sessions.",
        ]),
        P("The mistake is loading the bar to where it was on your first day back. The strength returns before your joints and tendons are ready to be asked for it."),
        H("One lift, not the whole plan"),
        P("The same applies to a single lift you have not done in weeks, even if you never stopped training: a movement that rotated out, or a body part you had skipped. It starts a little under where you left it."),
        H("What the coach does"),
        P("It notices the gap. Your first sessions back open about 10 percent easier, and it says why on the day. On your dumbbells and the stack, which cannot go a little lighter, the ease comes off the reps: a rep or two fewer a set. A lift you have not trained in three weeks or more gets the same ease on its own, and nothing counts against your record while you ramp."),
        Callout("Start lighter than your pride wants. It comes back faster than it came."),
    ],
    sources: &[
        Source { authors: "Bosquet L, Berryman N, Dupuy O, et al.", title: "Effect of training cessation on muscular performance: a meta-analysis", journal: Some("Scandinavian Journal of Medicine and Science in Sports"), year: 2013 },
        Source { authors: "Ogasawara R, Yasuda T, Ishii N, Abe T", title: "Comparison of muscle hypertrophy following 6-month of continuous and periodic strength training", journal: Some("European Journal of Applied Physiology"), year: 2013 },
    ],
};

pub(super) const TRAINING_LOSING_WEIGHT: Lesson = Lesson {
    id: "training.losing_weight",
    track: Track::Training,
    title: "Lifting while you lose weight",
    summary: "Keep the weight on the bar and lose slowly. Holding your lifts while you get lighter is the win.",
    unlock: Unlock { label: "When your weight trends down", detail: "Opens once your logged bodyweight has been falling for a few weeks.", by_you: false },
    blocks: &[
        P("Eating less than you burn makes muscle harder to build and easier to lose. Lifting is what tells your body which tissue to keep. So the job while losing weight changes: you are no longer trying to add, you are trying to hold."),
        H("What a deficit costs"),
        P("A review of the trials found that people lifting in a calorie deficit gained less lean mass than people eating enough, while their strength gains were about the same. A deficit of roughly 500 calories a day was enough to stop lean mass from increasing. Most of those studies were in people new to lifting, who gain strength quickly whatever they eat, so the picture for experienced lifters is less settled."),
        H("How fast to lose"),
        P("Slower keeps more. In a study of athletes who all kept lifting four times a week, those losing about 0.7 percent of their bodyweight a week kept and even added lean mass, and those losing faster did not. At a bodyweight of 180 lb that is around 1.3 lb a week."),
        H("What to keep and what to cut"),
        Bullets(&[
            "Keep the weight on the bar. Heavy sets are the signal to hold muscle.",
            "If something has to give, give up a set, not the load.",
            "Keep protein high. The eating lesson has the number.",
            "Expect your reps to dip late in a cut. That is the deficit, not a failing plan.",
        ]),
        H("What the coach does"),
        P("When your logged bodyweight has been falling, it stops treating a flat lift as a stall and holds its plateau calls. A lift that stays put while you get lighter is doing its job, and it will say so instead of asking for more."),
        Callout("While you lose weight, a lift that holds is a lift that won."),
    ],
    sources: &[
        Source { authors: "Murphy C, Koehler K", title: "Energy deficiency impairs resistance training gains in lean mass but not strength: a meta-analysis and meta-regression", journal: Some("Scandinavian Journal of Medicine and Science in Sports"), year: 2022 },
        Source { authors: "Garthe I, Raastad T, Refsnes P, et al.", title: "Effect of two different weight-loss rates on body composition and strength and power-related performance in elite athletes", journal: Some("International Journal of Sport Nutrition and Exercise Metabolism"), year: 2011 },
    ],
};

pub(super) const TRAINING_BODY_PARTS: Lesson = Lesson {
    id: "training.body_parts",
    track: Track::Training,
    title: "Skipping, holding or bringing up a body part",
    summary: "Skip takes a muscle out. Light holds it with very little. Focus brings it up by giving it more and everything else less.",
    unlock: Unlock { label: "Set a body part's level", detail: "Settings, Program, Body parts.", by_you: true },
    blocks: &[
        P("A plan does not have to train everything equally. An injury, a sport, or simply what you want from training are all good reasons to leave a part out, keep it ticking over, or put it first for a while."),
        H("Skip: what it costs"),
        P("A muscle you stop training gets smaller and weaker, slowly at first and then steadily. That is the whole cost, and it is a fair trade if you have decided on it. It comes back faster than it was built when you return to it."),
        H("Light: holding takes very little"),
        P("Keeping what you have needs far less than building it. In a study of 70 adults, younger people who cut their training to as little as one ninth of what built their muscle kept its size for 32 weeks. Older adults needed more to hold size, though their strength held. A later review put the floor for younger people at about one session a week with one set per exercise, as long as the set stays heavy."),
        P("So Light is one slot a week at two sets. Keep the weight where it was. The effort is what holds it, not the volume."),
        H("Focus: more for one means less for the rest"),
        Bullets(&[
            "The muscle is trained more often, up to three times a week.",
            "It goes first in its sessions, while you are fresh.",
            "Everything else gives up a little, so the week does not get longer.",
            "Two muscles at most. Focus on five things and you have focused on none.",
            "It runs six weeks, then the plan goes back to normal. A muscle cannot be pushed harder than the rest forever.",
        ]),
        H("What the coach does"),
        P("A skipped muscle leaves the plan and stays out through every rebuild and rotation. The coach stops proposing work for it and stops counting it in any balance check: you will not be told you are neglecting something you chose to leave. A skip with an end date brings the muscle back on that day, with lighter loads first."),
        Callout("Building takes a lot. Holding takes very little. Use the difference."),
    ],
    sources: &[
        Source { authors: "Bickel C, Cross J, Bamman M", title: "Exercise dosing to retain resistance training adaptations in young and older adults", journal: Some("Medicine and Science in Sports and Exercise"), year: 2011 },
        Source { authors: "Spiering B, Mujika I, Sharp M, Foulis S", title: "Maintaining physical performance: the minimal dose of exercise needed to preserve endurance and strength over time", journal: Some("Journal of Strength and Conditioning Research"), year: 2021 },
    ],
};

pub(super) const COACH_HOW_IT_DECIDES: Lesson = Lesson {
    id: "coach.how_it_decides",
    track: Track::Coach,
    title: "How the coach decides",
    summary: "It reads your log, makes a change, and checks two weeks later whether it worked. You can undo anything.",
    unlock: Unlock { label: "When your first week brief lands", detail: "The coach writes one after a week with training in it.", by_you: false },
    blocks: &[
        P("Every Monday the coach runs the same loop. It reads what you logged, makes at most two changes, tells you what each one is and why, and two weeks later judges whether each change worked."),
        Bullets(&[
            "Nothing changes without a reason you can read",
            "Any change can be undone in one tap",
            "Every applied change gets a verdict after its two-week watch",
            "When it has too little to go on, it says nothing rather than guess",
        ]),
        Figure("fig.one_change", "The life of one change, from the day it is made to its verdict."),
        H("It runs on your log"),
        P("The coach cannot see you lift. Everything it believes comes from the weight, the reps and the effort you logged. A rep you did not really finish becomes a target you cannot hit. An effort rating lower than the truth makes the next jump too big."),
        P("Rating effort takes practice, and early guesses are fine. Guess the same way every time and the trend is still useful."),
        H("Two changes a week"),
        P("It makes at most two changes a week, so each one can be judged on its own in its two weeks. Every change applies itself, and every change can be undone. A change that did not work is put back by the coach itself."),
        Figure("fig.trust", "Illustrative records. Each kind of change keeps its own record."),
        H("Taking it back"),
        Bullets(&[
            "One change: undo it from the Coach page",
            "A change that did not work: the coach puts it back itself after its watch",
            "A lift you swap and keep: the coach leaves that slot alone",
        ]),
        Callout("The point is that you could do all of this yourself. The coach saves you the time."),
    ],
    sources: &[],
};

pub(super) const COACH_READINESS: Lesson = Lesson {
    id: "coach.readiness",
    track: Track::Coach,
    title: "What readiness means",
    summary: "A small nudge to today's targets from your sleep, your check-in and your own normal. It never cancels a session.",
    unlock: Unlock { label: "When a readiness score first appears", detail: "Needs recovery data: a check-in answer, or sleep and resting heart rate from a watch.", by_you: false },
    blocks: &[
        P("Readiness answers one question: how much should today ask of you? It is a short list of readings, each worth a point or two, added up. The total is capped, so it can only move today's targets by a few percent."),
        Bullets(&[
            "Your morning check-in: sleep, soreness, stress and drive",
            "Last night's sleep, when a watch reports it",
            "Resting heart rate against your own normal",
            "Heart-rate variability, when a watch records it overnight",
            "Recent lifting and cardio, which draw on the same recovery",
            "Anything you flagged: illness, injury, time away",
        ]),
        Example { key: "readiness_today", label: "Today", fallback: "Log a few sessions with a check-in and today's number shows here" },
        Figure("fig.readiness_sum", "Illustrative: a handful of readings adding up to one small nudge."),
        H("Your normal, not an average"),
        P("Every reading is compared with your own recent baseline. A resting heart rate of 58 means nothing on its own. Five beats above your usual does."),
        P("Heart-rate variability jumps around from night to night. One low night is mostly noise, so the coach compares the last night or two with your last two weeks, and a real drop costs a single point."),
        Figure("fig.hrv_noise", "Illustrative: one low night is noise. A run of them is a signal."),
        H("Your answers count"),
        P("In the research, how you say you feel holds up at least as well as what a watch measures. You often know before your watch does. Without a watch, you are coached the same way."),
        Callout("A bad night is a reason to train a little lighter, not a reason to skip."),
    ],
    sources: &[
        Source { authors: "Saw A, Main L, Gastin P", title: "Monitoring the athlete training response: subjective self-reported measures trump commonly used objective measures: a systematic review", journal: Some("British Journal of Sports Medicine"), year: 2016 },
        Source { authors: "Plews D, Laursen P, Stanley J, Kilding A, Buchheit M", title: "Training adaptation and heart rate variability in elite endurance athletes: opening the door to effective monitoring", journal: Some("Sports Medicine"), year: 2013 },
    ],
};

pub(super) const COACH_BLOCKS: Lesson = Lesson {
    id: "coach.blocks",
    track: Track::Coach,
    title: "Blocks, deloads and one goal at a time",
    summary: "A few weeks aimed at one thing, then an easy week to cash it in. Goals that compete get taken in turn.",
    unlock: Unlock { label: "When your first block starts", detail: "The coach plans one once it can see far enough ahead to commit to a few weeks.", by_you: false },
    blocks: &[
        P("Going hard forever does not fail straight away. It fails slowly. Fatigue builds faster than fitness, so your numbers drift down while sessions feel harder. A block is the fix: a run of weeks that build up, then back off."),
        H("Five weeks"),
        Bullets(&[
            "Build, weeks 1 and 2: a set may be added at moderate effort, which is where most of the growth comes from",
            "Heavier, week 3: the sets hold and the weights climb",
            "Test, week 4: one set comes off the biggest slot and nothing else changes, so the test measures what was built",
            "Deload, week 5: an easy week before the next block starts higher",
        ]),
        Figure("fig.volume_vs_weight", "Across a block, sets and weight trade places, then both ease off."),
        H("Why the easy week works"),
        P("Fatigue clears faster than fitness fades. Cut the work for a week and the fatigue goes while the fitness stays, so what you built finally shows. The research on deload weeks as such is thin. What is well supported is that easing off before a test improves it."),
        P("The coach plans one deload per block, and pulls it forward if fatigue builds early."),
        H("One goal at a time"),
        P("Some goals sit together fine: a bench target, turning up three times a week, some easy cardio. Others fight. Losing fat and setting a new best both draw on the same recovery, so chasing both at once usually means doing neither well."),
        Figure("fig.goals_in_turn", "Two goals that share your recovery go better one after the other."),
        P("Avex RS asks for one goal, on the first run, and builds the program around it, so there is nothing for the coach to put in turn. The block always runs: after each deload the next one starts by itself."),
        Callout("Taking goals in turn is not giving one up. It is refusing to half-do both."),
    ],
    sources: &[
        Source { authors: "Bell L, Nolan D, Immonen V, et al.", title: "You can't shoot another bullet until you've reloaded the gun: coaches' perceptions, practices and experiences of deloading in strength and physique sports", journal: Some("Frontiers in Sports and Active Living"), year: 2022 },
        Source { authors: "Pritchard H, Keogh J, Barnes M, McGuigan M", title: "Effects and mechanisms of tapering in maximizing muscular strength", journal: Some("Strength and Conditioning Journal"), year: 2015 },
    ],
};

pub(super) const CARDIO_ZONE2: Lesson = Lesson {
    id: "cardio.zone2",
    track: Track::Cardio,
    title: "Easy cardio, and why lifters need it",
    summary: "Hold the hardest pace that still lets you talk in full sentences. It helps you recover between sets.",
    unlock: Unlock { label: "When the coach first prescribes cardio", detail: "Conditioning enters the plan once there is a lifting week to build it around.", by_you: false },
    blocks: &[
        P("Between sets, your body clears what the last set left behind and refuels for the next. That job runs on your aerobic system. The fitter it is, the more you have left for your third and fourth sets."),
        Bullets(&[
            "Faster recovery between sets, so later sets hold up",
            "Faster recovery between sessions, so you can handle more volume",
            "A lower resting heart rate, which is worth having anyway",
        ]),
        H("Zone 2 is the talk test"),
        P("Easy cardio, often called zone 2, is the pace you could hold for an hour while still talking in full sentences. If you can only get out a few words at a time, slow down. It feels too easy, and that is the point: it builds the base without costing the recovery your lifting needs."),
        Figure("fig.talk_test", "The talk test is accurate enough to train by. No watch needed."),
        P("Two or three sessions of 30 to 45 minutes a week is plenty. Walking uphill, cycling or rowing all count."),
        H("If you wear a heart-rate monitor"),
        P("Zones come from your own maximum and resting heart rate, not a chart on the gym wall. Heart rate creeping up while your pace stays the same is called drift, and it usually means heat, not enough fluid, or just time on your feet."),
        H("Signs it is working"),
        Bullets(&[
            "The same route at the same effort gets faster",
            "Your heart rate climbs less during a steady session",
            "Your resting heart rate trends down over weeks",
        ]),
        Figure("fig.base_building", "Illustrative: the same easy effort carries you further as your base improves."),
        Callout("Cardio is there to support your lifting. It should never take over your week."),
    ],
    sources: &[
        Source { authors: "Seiler S", title: "What is best practice for training intensity and duration distribution in endurance athletes?", journal: Some("International Journal of Sports Physiology and Performance"), year: 2010 },
    ],
};

pub(super) const CARDIO_INTERVALS: Lesson = Lesson {
    id: "cardio.intervals",
    track: Track::Cardio,
    title: "Hard cardio without losing strength",
    summary: "One interval session a week is enough. Keep it away from heavy leg days and your lifting barely notices.",
    unlock: Unlock { label: "When intervals are first prescribed", detail: "Added sparingly on top of your easy base, never by default.", by_you: false },
    blocks: &[
        P("Intervals, short hard efforts with rest in between, are the fastest way to raise your top-end fitness. They also cost real recovery, out of the same pot your lifting draws on."),
        H("The interference effect"),
        P("Hard endurance work alongside lifting can blunt strength and power gains. The detail that usually gets dropped is where it bites: explosive lifts, long runs and hard cardio right before heavy legs. Spaced sensibly, the cost is small."),
        Figure("fig.interference", "Illustrative: how much each kind of cardio costs your lifting."),
        Bullets(&[
            "One hard session a week, on top of an easy base you already have",
            "At least a day away from heavy squats or deadlifts",
            "Cycling gets in the way of leg strength less than running does",
            "Warm up and cool down: both are part of the session",
            "Drop intervals completely in a deload week",
        ]),
        P("Easy cardio costs almost nothing and can go almost anywhere in the week. Only the hard work needs placing."),
        H("What the coach does"),
        P("It places hard sessions away from heavy leg days, and counts yesterday's cardio once in today's readiness. If the two start competing, it moves a session."),
        Callout("Where you put it is most of the answer. You rarely have to pick one or the other."),
    ],
    sources: &[
        Source { authors: "Schumann M, Feuerbacher J, Sunkeler M, et al.", title: "Compatibility of concurrent aerobic and strength training for skeletal muscle size and function: an updated systematic review and meta-analysis", journal: Some("Sports Medicine"), year: 2022 },
        Source { authors: "Wilson J, Marin P, Rhea M, et al.", title: "Concurrent training: a meta-analysis examining interference of aerobic and resistance exercises", journal: Some("Journal of Strength and Conditioning Research"), year: 2012 },
    ],
};

pub(super) const CARDIO_YOUR_WEEK: Lesson = Lesson {
    id: "cardio.your_week",
    track: Track::Cardio,
    title: "How your week fits together",
    summary: "Lifting days stay put, cardio fills the free days, and one day stays fully off. Only the hard session needs placing.",
    unlock: Unlock { label: "When your week is laid out", detail: "Opens once Home shows cardio and rest days around your lifting days.", by_you: false },
    blocks: &[
        P("A week has seven days and three things to put in them: lifting, cardio and rest. They all draw on the same recovery, so where each one goes matters more than how much of each there is."),
        H("Lifting first"),
        P("Your lifting days are the fixed points. They are the sessions that have to be done fresh, and they are the ones you already built your week around. Everything else fits in the gaps."),
        H("One day fully off"),
        P("At least one day a week has nothing planned on it. However much cardio you ask for, it is never laid over your last free day. A day off is where the work of the other six lands."),
        H("Easy cardio goes almost anywhere"),
        P("Easy work, the pace you can talk at, costs your lifting close to nothing. So it goes on the free days that are left, spread apart rather than bunched. If the free days cannot hold all of it, the rest becomes a short easy finisher after an upper-body session. Never after legs: tired legs do not need more."),
        H("Hard cardio needs placing"),
        Bullets(&[
            "One hard session a week, at most.",
            "Never the day before a heavy leg day, and better not the day after one.",
            "Only once you have a few weeks of easy minutes behind you.",
            "None in a deload week, when the whole week is meant to ask less.",
        ]),
        P("The reviews of lifting and endurance training done together point the same way: the two get in each other's way mostly when hard endurance work sits close to heavy leg work, and running costs more than cycling. Spaced apart, the cost is small."),
        H("When a day is missed"),
        P("A missed lifting day is skipped, not chased: tomorrow is tomorrow's session. A missed cardio day is different, because cardio is counted in minutes over the week. Its minutes roll into the cardio days that are left, up to an hour a session, and stop once the week's target is met."),
        H("What the coach does"),
        P("It lays the week out from two numbers: how many days you lift and how many minutes of cardio you want. Train then gives one answer a day, a lifting day, a cardio session with its length and effort, or rest."),
        Callout("Lifting days stay put. Easy cardio fills the gaps. Only the hard session needs a careful place."),
    ],
    sources: &[
        Source { authors: "Schumann M, Feuerbacher J, Sunkeler M, et al.", title: "Compatibility of concurrent aerobic and strength training for skeletal muscle size and function: an updated systematic review and meta-analysis", journal: Some("Sports Medicine"), year: 2022 },
        Source { authors: "Wilson J, Marin P, Rhea M, et al.", title: "Concurrent training: a meta-analysis examining interference of aerobic and resistance exercises", journal: Some("Journal of Strength and Conditioning Research"), year: 2012 },
    ],
};

