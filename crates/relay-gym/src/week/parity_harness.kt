// The Kotlin side of `week/parity.rs` (Avex RS stage 3, second half). Not built by Cargo.
//
// To run it (2026-12-01; kotlin-compiler-embeddable 2.4.21 from ~/.gradle/caches, JDK 27):
//   1. Copy, unchanged, into target/kparity/src (same relative paths) from
//      apps/avex/forge-android/app/src/main/java/com/forge/app/:
//        domain/adapt/{AdaptationSnapshot,AdaptThresholds,DeloadAdvisor,E1rm,EffortModel,ProgressionAdvisor,
//                      ReadinessAdvisor,Recommendation}.kt
//        domain/coach/{AutoCoachPlanner,BlockPlanner,LifeEvents,OutcomeWatcher,WeeklyReview,WeightPhase,
//                      TodayDirective,CoachGenBias}.kt
//        domain/engine/{ConditioningLoad,ConditioningProfile}.kt, core/time/WeekMath.kt,
//        data/db/entities/{Session,LoggedSet,LoggedExercise,CardioEntry,MoodEntry,BodyweightEntry,CheckinEntry,
//                          InjuryRestriction,CoachPass,TrainingBlock}.kt, data/db/types/EffortRating.kt,
//        domain/session/SessionType.kt, domain/mood/Mood.kt, domain/units/{WeightFormatter,DecimalInput}.kt,
//        program/{Types,BodyParts,Program,ExerciseLibrary}.kt
//   2. Stubs (target/kparity/stubs): androidx.room's annotations; ConditioningPlanner's `Structure` and
//      `Prescription` (copied as they are; TodayDirective names them); CardioType's codes without its
//      Compose icons; CustomExerciseRegistry.plan returning null (the real one reads org.json).
//   3. kotlinc (K2JVMCompiler) all of it with this file, run `ParityKt`, and compare its stdout with
//      the lines `week/parity.rs` writes to $RELAY_GYM_WEEK_PARITY_OUT: they must be identical.
//
// The cases are drawn from the same LCG as the Rust, draw for draw; any change here is made there too.

import com.forge.app.core.time.mondayStartMs
import com.forge.app.data.db.entities.*
import com.forge.app.data.db.types.EffortRating
import com.forge.app.domain.adapt.*
import com.forge.app.domain.coach.*
import com.forge.app.program.BodyParts
import com.forge.app.program.ExerciseUnit
import com.forge.app.program.MuscleGroup
import java.time.Instant
import java.time.ZoneId
import java.time.ZoneOffset

class R(var s: Long) {
    fun n(k: Int): Int {
        s = s * 6364136223846793005L + 1442695040888963407L
        return ((s ushr 33) % k.toLong()).toInt()
    }
}

const val DAY = 86_400_000L
const val HOUR = 3_600_000L
const val BASE = 1_767_571_200_000L // 2026-01-05T00:00Z, a Monday

data class Lift(val id: String, val name: String, val muscle: MuscleGroup, val unit: ExerciseUnit)

val LIFTS = listOf(
    Lift("db-bench-press", "DB Bench Press", MuscleGroup.CHEST, ExerciseUnit.DUMBBELL),
    Lift("mwm-seated-bench-press", "Seated Bench Press", MuscleGroup.CHEST, ExerciseUnit.PLATES),
    Lift("db-fly", "DB Fly", MuscleGroup.CHEST, ExerciseUnit.DUMBBELL),
    Lift("mwm-wide-lat-pulldown", "Wide Lat Pulldown", MuscleGroup.BACK, ExerciseUnit.PLATES),
    Lift("db-row", "DB Row (1-arm)", MuscleGroup.BACK, ExerciseUnit.DUMBBELL),
    Lift("db-lateral-raise", "DB Lateral Raise", MuscleGroup.SHOULDERS, ExerciseUnit.DUMBBELL),
    Lift("db-overhead-press", "DB Overhead Press", MuscleGroup.SHOULDERS, ExerciseUnit.DUMBBELL),
    Lift("db-curl", "DB Curl", MuscleGroup.BICEPS, ExerciseUnit.DUMBBELL),
    Lift("mwm-tricep-pushdown", "Tricep Pushdown", MuscleGroup.TRICEPS, ExerciseUnit.PLATES),
    Lift("goblet-squat", "Goblet Squat", MuscleGroup.QUADS, ExerciseUnit.DUMBBELL),
    Lift("leg-extension", "Leg Extension", MuscleGroup.QUADS, ExerciseUnit.PLATES),
    Lift("db-romanian-deadlift", "DB Romanian Deadlift", MuscleGroup.HAMSTRINGS, ExerciseUnit.DUMBBELL),
    Lift("leg-curl", "Leg Curl", MuscleGroup.HAMSTRINGS, ExerciseUnit.PLATES),
    Lift("push-up", "Push-Up", MuscleGroup.CHEST, ExerciseUnit.BODYWEIGHT),
    Lift("db-rear-delt-fly", "Rear Delt DB Fly", MuscleGroup.REAR_DELTS, ExerciseUnit.DUMBBELL),
    Lift("standing-calf-raise", "Standing Calf Raise", MuscleGroup.CALVES, ExerciseUnit.DUMBBELL),
)
val REPS = listOf("8-12", "6-10", "12-15", "10/leg", "8-10", "AMRAP")
val TYPES = listOf("normal", "normal", "normal", "normal", "normal", "normal", "normal", "normal", "deload", "test", "technique", "first_back")
val EFFORTS = listOf(null, EffortRating.EASY, EffortRating.JUST_RIGHT, EffortRating.HARD, EffortRating.BRUTAL)
val RPES = listOf(null, null, null, 7.0, 8.0, 8.5, 9.0, 9.5, 10.0)
val MOODS = listOf("drained", "off", "fine", "good", "strong")
val PHASES = listOf(null, null, BlockPhase.ACCUMULATE, BlockPhase.INTENSIFY, BlockPhase.PEAK, BlockPhase.DELOAD)
val KINDS = listOf("swap", "rep_shift", "volume_up", "volume_down", "deload")

fun hx(d: Double) = java.lang.Long.toHexString(java.lang.Double.doubleToRawLongBits(d))
fun step(u: ExerciseUnit) = if (u == ExerciseUnit.PLATES) 15.0 else 2.5

class World(
    val zone: ZoneId, val program: List<ProgramDaySnap>, val sessions: List<Session>,
    val bouts: List<Pair<String, ExerciseBout>>, val cardio: List<CardioEntry>, val checkins: List<CheckinEntry>,
    val weighIns: List<BodyweightEntry>, val moods: List<MoodEntry>, val health: HealthSnap, val injuries: List<InjuryRestriction>,
    val lastDeload: Long?, val maxDb: Double?, val held: Set<MuscleGroup>, val weeks: Int
)

fun gen(i: Int): World {
    val r = R(3_000_000L + i)
    val zone = ZoneOffset.ofHours(listOf(0, -5, 9)[r.n(3)])
    val ndays = 1 + r.n(3)
    val program = (0 until ndays).map { d ->
        val nslots = 2 + r.n(4)
        ProgramDaySnap("d$d", "Day $d", (0 until nslots).map {
            val li = r.n(LIFTS.size)
            val l = LIFTS[li]
            val sets = 2 + r.n(4)
            val reps = REPS[r.n(REPS.size)]
            val ncand = r.n(3)
            val cands = listOf((li + 1) % LIFTS.size, (li + 5) % LIFTS.size, (li + 9) % LIFTS.size).take(ncand).map { LIFTS[it].id }
            ProgramSlotSnap(l.id, l.name, l.muscle, l.unit, emptyList(), sets, reps, cands)
        })
    }
    val weeks = 8 + r.n(10)
    val weight = DoubleArray(LIFTS.size) { li -> if (LIFTS[li].unit == ExerciseUnit.PLATES) 15.0 * (1 + r.n(6)) else 10.0 + 2.5 * r.n(12) }
    val trend = IntArray(LIFTS.size) { r.n(4) }
    val gapAt = if (r.n(4) == 0) 2 + r.n(weeks - 2) else -1
    val gapLen = 2 + r.n(2)
    val sessions = mutableListOf<Session>()
    val bouts = mutableListOf<Pair<String, ExerciseBout>>()
    val moods = mutableListOf<MoodEntry>()
    for (w in 0 until weeks) {
        if (gapAt >= 0 && w >= gapAt && w < gapAt + gapLen) continue
        val ns = r.n(ndays + 2)
        for (j in 0 until ns) {
            val day = program[j % ndays]
            val at = BASE + w * 7 * DAY + (j * 2 + r.n(2)) * DAY + (6 + r.n(14)) * HOUR
            val type = TYPES[r.n(TYPES.size)]
            val marked = r.n(30) == 0
            var volume = 0.0
            for (slot in day.slots) {
                val li = LIFTS.indexOfFirst { it.id == slot.exerciseId }
                val skipped = r.n(12) == 0
                val effort = EFFORTS[r.n(EFFORTS.size)]
                val perf = when (r.n(15)) { 0 -> LIFTS[(li + 3) % LIFTS.size].id; 1 -> slot.exerciseId; else -> null }
                val nset = 1 + r.n(4)
                val sets = (0 until nset).map { k ->
                    val wt = if (slot.unit == ExerciseUnit.BODYWEIGHT) null else weight[li]
                    val reps = 5 + r.n(10)
                    val rpe = RPES[r.n(RPES.size)]
                    val fail = r.n(15) == 0
                    val warm = r.n(20) == 0
                    LoggedSet(loggedExerciseId = 0, setIndex = k, weightText = "", weightLb = wt, reps = reps, completedAt = at,
                        rpe = rpe, toFailure = fail, setType = if (warm) "warmup" else null)
                }
                if (!skipped) volume += sets.sumOf { (it.weightLb ?: 0.0) * it.reps }
                bouts += slot.exerciseId to ExerciseBout(at, effort, false, skipped, null, if (skipped) emptyList() else sets, perf, type)
                when (trend[li]) {
                    0 -> if (r.n(2) == 0) weight[li] += step(slot.unit)
                    2 -> if (r.n(3) == 0) weight[li] = maxOf(step(slot.unit), weight[li] - step(slot.unit))
                    3 -> weight[li] = maxOf(step(slot.unit), weight[li] + step(slot.unit) * (r.n(3) - 1))
                    else -> {}
                }
            }
            sessions += Session(id = sessions.size + 1L, dayKey = day.dayKey, startedAt = at, finishedAt = at + HOUR,
                totalVolumeLb = volume, deloadMarkedHere = marked, sessionType = type)
            if (r.n(3) == 0) moods += MoodEntry(sessionId = sessions.size.toLong(), dayKey = day.dayKey, mood = MOODS[r.n(MOODS.size)], recordedAt = at + HOUR)
        }
    }
    val cardio = mutableListOf<CardioEntry>()
    val checkins = mutableListOf<CheckinEntry>()
    for (w in 0 until weeks + 4) {
        repeat(r.n(3)) {
            val date = BASE + w * 7 * DAY + r.n(7) * DAY + 18 * HOUR
            val type = listOf("run", "walk", "rest")[r.n(3)]
            val reason = if (type == "rest") listOf(null, "sick", "sore")[r.n(3)] else null
            val dur = if (type == "rest") 0 else 10 + r.n(60)
            val effort = listOf("easy", "moderate", "hard", null)[r.n(4)]
            val zoneS = listOf(null, null, "2", "4")[r.n(4)]
            cardio += CardioEntry(date = date, type = type, durationMin = dur, effort = effort, restReason = reason, hrZone = zoneS)
        }
        repeat(r.n(3)) {
            val at = BASE + w * 7 * DAY + r.n(7) * DAY + 7 * HOUR
            fun opt(): Int? { val v = r.n(6); return if (v == 0) null else v }
            val sleep = opt(); val sore = opt(); val stress = opt(); val mot = opt()
            val sick = r.n(10) == 0
            val muscles = if (r.n(4) == 0) "chest,quads" else ""
            val skipped = r.n(15) == 0
            checkins += CheckinEntry(dateKey = "k$w-$it", sleepQuality = sleep, soreness = sore, stress = stress, motivation = mot,
                sick = sick, soreMuscles = muscles, skipped = skipped, recordedAt = at)
        }
    }
    val weighIns = mutableListOf<BodyweightEntry>()
    if (r.n(2) == 0) {
        val slope = listOf(-1.0, 0.0, 0.8)[r.n(3)]
        for (w in 0 until weeks) for (k in 0 until 2) {
            val at = BASE + w * 7 * DAY + k * 3 * DAY + 7 * HOUR
            weighIns += BodyweightEntry(dateKey = "w$w-$k", weightLb = 180.0 + slope * w + r.n(3) * 0.2, recordedAt = at)
        }
    }
    var health = HealthSnap()
    if (r.n(3) == 0) {
        val sleep = mutableListOf<SleepNight>(); val hr = mutableListOf<RestingHrSample>(); val hrv = mutableListOf<HrvSample>(); val steps = mutableListOf<DailySteps>()
        for (d in 0 until (weeks + 4) * 7) {
            val day = BASE + d * DAY
            sleep += SleepNight(day + 7 * HOUR, 300 + r.n(240))
            hr += RestingHrSample(day + 8 * HOUR, 50 + r.n(15))
            hrv += HrvSample(day + 8 * HOUR, 40.0 + r.n(40))
            steps += DailySteps(day - zone.totalSeconds * 1000L, 4000 + r.n(16000))
        }
        health = HealthSnap(sleep, hr, hrv, steps)
    }
    val injuries = if (r.n(5) == 0) listOf(InjuryRestriction(scope = "muscle", targetKey = "chest", startedAt = BASE)) else emptyList()
    val lastDeload = if (r.n(4) == 0) BASE + r.n(weeks) * 7 * DAY + 2 * DAY else null
    val maxDb = listOf(null, 25.0, 50.0)[r.n(3)]
    val held = if (r.n(6) == 0) setOf(MuscleGroup.BACK) else emptySet()
    return World(zone, program, sessions, bouts, cardio, checkins, weighIns, moods, health, injuries, lastDeload, maxDb, held, weeks)
}

fun snapshot(w: World, now: Long): AdaptationSnapshot {
    val sessions = w.sessions.filter { (it.finishedAt ?: Long.MAX_VALUE) <= now }
    val starts = sessions.map { it.startedAt }.toSet()
    val history = java.util.TreeMap<String, MutableList<ExerciseBout>>()
    for ((k, b) in w.bouts) if (b.sessionStartedAt in starts) history.getOrPut(k) { mutableListOf() } += b
    return AdaptationSnapshot(
        nowMs = now, zoneId = w.zone, program = w.program, sessions = sessions, exerciseHistory = history,
        moods = w.moods.filter { it.recordedAt <= now }.sortedByDescending { it.recordedAt },
        cardio = w.cardio.filter { it.date <= now }.sortedByDescending { it.date },
        bodyweight = w.weighIns.filter { it.recordedAt <= now }.sortedByDescending { it.recordedAt },
        prefs = PrefsSnap(plateLb = 15.0, maxDbLb = w.maxDb, lastDeloadAppliedMs = w.lastDeload?.takeIf { it <= now },
            bodyParts = BodyParts.NONE.let { bp -> if (w.held.isEmpty()) bp else heldParts(w.held) }),
        health = HealthSnap(
            w.health.sleepNights.filter { it.endedAtMs <= now }, w.health.restingHr.filter { it.timeMs <= now },
            w.health.hrv.filter { it.timeMs <= now }, w.health.dailySteps.filter { it.dayStartMs <= now }
        )
    )
}

fun dec(d: ShadowDecision) = "${d.type}^${d.targetKey}^${d.targetName}^${d.summary}^${d.reason}^${d.dayKey}^${d.payload}"
fun sorted(ms: Set<MuscleGroup>) = ms.sortedBy { it.ordinal }.joinToString(",") { it.code }

fun main() {
    java.util.Locale.setDefault(java.util.Locale.US)
    val t = AdaptThresholds()
    val out = StringBuilder()
    for (i in 0 until 600) {
        val w = gen(i)
        val r = R(9_000_000L + i)
        for (e in 0 until 4) {
            val evalWeek = 3 + r.n(w.weeks + 1)
            val now = BASE + evalWeek * 7 * DAY + r.n(7) * DAY + r.n(24) * HOUR
            val s = snapshot(w, now)
            val tag = "$i.$e"
            // Fatigue.
            val f = DeloadAdvisor.fatigue(s, t)
            out.append("F$tag ").append(f?.let { a -> "${a.score}|${a.drivers.joinToString(";")}" } ?: "null").append('\n')
            out.append("C$tag ").append(DeloadAdvisor.checks(s, t).joinToString(";") { "${it.name}=${it.reading}/${it.points}/${it.fired}/${it.gated}/${it.driver}" }).append('\n')
            // The weekly pass.
            val slots = s.program.flatMap { it.slots }
            val locked = slots.filter { r.n(6) == 0 }.map { it.exerciseId }.toSet()
            val vlocked = MuscleGroup.entries.filter { r.n(10) == 0 }.toSet()
            val vnet = MuscleGroup.entries.mapNotNull { m -> if (r.n(8) == 0) m to (r.n(5) - 2) else null }.toMap()
            val reverts = if (r.n(4) == 0) listOf(ShadowDecision("revert", slots[0].exerciseId, slots[0].name, "Revert: x", "it didn't land", "d0", "7")) else emptyList()
            val declined = if (r.n(3) == 0 && slots[0].swapCandidateIds.isNotEmpty()) setOf("swap:${slots[0].exerciseId}:${slots[0].swapCandidateIds[0]}") else emptySet()
            val phase = PHASES[r.n(PHASES.size)]
            val inputs = CoachPassInputs(experience = listOf("beginner", "intermediate")[r.n(2)], sessionsTarget = r.n(5), lockedExerciseIds = locked,
                volumeLockedMuscles = vlocked, volumeNetByMuscle = vnet, revertProposals = reverts, declinedStructural = declined, blockPhase = phase)
            val p = AutoCoachPlanner.evaluate(s, inputs, t)
            out.append("P$tag ${p.status}|${p.holdReason}|").append(p.decisions.joinToString(" ; ") { dec(it) }).append('\n')
            // The week's report.
            val block = if (r.n(3) == 0) null else TrainingBlock(phase = BlockPhase.entries[r.n(4)].code, weekIndex = 1 + r.n(5), plannedWeeks = 5,
                startedAt = BASE, lastAdvancedWeek = "", endedAt = if (r.n(6) == 0) BASE else null)
            val rv = WeeklyReview.assemble(s, mondayStartMs(now, w.zone), inputs.sessionsTarget, r.n(5) == 0, block, w.zone, t)
            out.append("V$tag ${rv.sessionsLastWeek} ${rv.sessionsTarget} ${hx(rv.volumeLastWeekLb)} ${hx(rv.volumePriorWeekLb)} ${rv.prsLastWeek} ${rv.trackedLifts} " +
                "${rv.stalledLifts} ${rv.fatigueScore} ${rv.fatigueBand}|${rv.focusLine}|${rv.restingHrBpm} ${rv.usedHealthSignals} ${rv.cardioMinutesLastWeek} ${rv.volumeDeltaPct}\n")
            // The block.
            val b0 = TrainingBlock(phase = BlockPhase.entries[r.n(4)].code, weekIndex = 1 + r.n(5), plannedWeeks = 3 + r.n(4), startedAt = BASE,
                lastAdvancedWeek = BlockPlanner.weekIdOf(Instant.ofEpochMilli(BASE + r.n(w.weeks + 2) * 7 * DAY).atZone(w.zone).toLocalDate()),
                endedAt = if (r.n(8) == 0) BASE else null)
            val weekId = BlockPlanner.weekIdOf(Instant.ofEpochMilli(now).atZone(w.zone).toLocalDate())
            val trained = s.sessions.map { Instant.ofEpochMilli(it.startedAt).atZone(w.zone).toLocalDate().with(java.time.DayOfWeek.MONDAY) }.toSet()
            val b1 = BlockPlanner.advance(b0, weekId, now, r.n(8), t) { it in trained }
            out.append("B$tag $weekId ${b1.phase} ${b1.weekIndex} ${b1.plannedWeeks} ${b1.lastAdvancedWeek} ${b1.endedAt} ${BlockPlanner.entersDeload(b0, b1)} " +
                "${BlockPlanner.weeksToDeload(b1)}|${BlockPlanner.describe(b1)}\n")
            // The watcher.
            val life = LifeEvents.assess(s.sessions, w.checkins.filter { it.recordedAt <= now }, s.cardio, w.injuries, now, w.zone)
            val ds = (0 until r.n(4)).map { k ->
                val kind = KINDS[r.n(KINDS.size)]
                val sl = slots[r.n(slots.size)]
                val payload = when (kind) { "swap" -> if (r.n(2) == 0) LIFTS[(LIFTS.indexOfFirst { it.id == sl.exerciseId } + 3) % LIFTS.size].id else sl.exerciseId; "rep_shift" -> "12-15"; "deload" -> null; else -> "4" }
                CoachDecision(id = k + 1L, weekId = "x", type = kind, targetKey = sl.exerciseId, targetName = sl.name, summary = "s$k", reason = "r",
                    status = "applied", dayKey = "d0", payload = payload, appliedAt = now - r.n(30) * DAY, undoData = if (r.n(3) == 0) null else "x")
            }
            val vs = OutcomeWatcher.evaluate(ds, s, t, life)
            out.append("W$tag ").append(vs.joinToString(";") { "${it.decisionId}=${it.outcome}/${it.failReason}" }).append('|')
                .append(OutcomeWatcher.revertProposals(ds, vs).joinToString(";") { dec(it) }).append('\n')
            // Life.
            val l = life.layoff
            out.append("L$tag ${life.sick} ${l?.days} ${l?.away} ${l?.returning} ${l?.returnedAtMs} ${l?.gapStartMs} ${sorted(life.soreMuscles)} " +
                "${sorted(life.restrictedMuscles)} ${life.sickAtMs.size} ${WeightPhase.of(s.bodyweight)}|${LifeEvents.explain(life)}\n")
            // Readiness.
            val rd = ReadinessAdvisor.assess(s.sessions, s.cardio, now, w.zone, { false }, s.moods, w.checkins.filter { it.recordedAt <= now }, s.health, life, t)
            out.append("Y$tag ${rd.scale?.percent}|${rd.scale?.reason}|${sorted(rd.soreMuscles)}\n")
            // Today's directive.
            val nextUp = if (r.n(3) == 0) null else s.program[r.n(s.program.size)].dayKey
            val weekdayMode = r.n(2) == 0
            val target = if (r.n(3) == 0) null else 2 + r.n(3)
            val upcoming = if (nextUp == null && r.n(2) == 0) "d0" else null
            val upIn = 1 + r.n(5)
            val dir = TodayDirective.compute(s, rd.scale, life, nextUp, { "Day $it" }, TodayDirective.trainedToday(s), weekdayMode,
                TodayDirective.sessionsSince(s, mondayStartMs(now, w.zone)), target, false, upcoming, upIn, t)
            out.append("D$tag ${dir.kind}|${dir.headline}|${dir.reason}|${dir.dayKey}|${dir.secondary}|${sorted(dir.soreMuscles)}|${dir.lessonId}|" +
                "${dir.restFromLifting} ${dir.routine} ${dir.liftingDone}\n")
        }
    }
    print(out)
}

fun heldParts(held: Set<MuscleGroup>): BodyParts = BodyParts.NONE.copy(light = held)
