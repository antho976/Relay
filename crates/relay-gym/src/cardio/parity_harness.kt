// The Kotlin side of `cardio/parity.rs` (Avex RS stage 5). Not built by Cargo.
//
// To run it (2026-12-01; kotlin-compiler-embeddable 2.4.21 from ~/.gradle/caches, JDK 27):
//   1. Copy, unchanged, into target/kparity-cardio/src (same relative paths) from
//      apps/avex/forge-android/app/src/main/java/com/forge/app/:
//        domain/cardio/{CardioPace,CardioRecords,CardioWeekAggregate,CardioPaceTrend,CardioCompare,
//                       CardioReadings,CardioCondition,WearableCardio}.kt,
//        domain/engine/{ConditioningLoad,ConditioningProfile,ConditioningPlanner,AerobicBase}.kt,
//        domain/schedule/{WeekPlan,WeeklySchedule}.kt, domain/units/{WeightFormatter,DecimalInput,DistanceFormatter}.kt,
//        and what TodayDirective needs, as week/parity_harness.kt lists it: domain/adapt/{AdaptationSnapshot,
//        AdaptThresholds,DeloadAdvisor,E1rm,EffortModel,ProgressionAdvisor,ReadinessAdvisor,Recommendation}.kt,
//        domain/coach/{AutoCoachPlanner,BlockPlanner,LifeEvents,OutcomeWatcher,WeeklyReview,WeightPhase,
//        TodayDirective,CoachGenBias}.kt, core/time/WeekMath.kt, data/db/entities/{Session,LoggedSet,
//        LoggedExercise,CardioEntry,MoodEntry,BodyweightEntry,CheckinEntry,InjuryRestriction,CoachPass,
//        TrainingBlock}.kt, data/db/types/EffortRating.kt, domain/session/SessionType.kt, domain/mood/Mood.kt,
//        program/{Types,BodyParts,Program,ExerciseLibrary}.kt
//   2. Stubs: androidx.room's annotations; CardioType's codes and names without its Compose icons;
//      CustomExerciseRegistry.plan returning null.
//   3. kotlinc (K2JVMCompiler) all of it with this file, run `CardioParityKt`, and compare its stdout
//      with the lines `cardio/parity.rs` writes to $RELAY_GYM_CARDIO_PARITY_OUT: they must be identical.
//
// The cases are drawn from the same LCG as the Rust, draw for draw; any change here is made there too.

import com.forge.app.core.time.mondayStartMs
import com.forge.app.data.db.entities.CardioEntry
import com.forge.app.domain.adapt.RestingHrSample
import com.forge.app.domain.cardio.*
import com.forge.app.domain.coach.BlockPhase
import com.forge.app.domain.coach.LifeEvents
import com.forge.app.domain.coach.TodayDirective
import com.forge.app.domain.engine.*
import com.forge.app.domain.schedule.WeekPlan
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
const val BASE = 1_767_571_200_000L

val TYPES = listOf("run", "walk", "treadmill", "cycle", "swim", "row", "hike", "elliptical", "hiit", "yoga", "rest", "other", "custom_ruck")
val EFFORTS = listOf(null, "easy", "moderate", "hard")
val REASONS = listOf(null, "planned", "sore", "sick", "busy")
val ZONES = listOf(null, null, null, "1", "2", "3", "4", "5", "7", "x")
val CONDS = listOf(null, null, null, "hot", "rain,wind", " ", "")
val PHASES = listOf(null, BlockPhase.ACCUMULATE, BlockPhase.INTENSIFY, BlockPhase.PEAK, BlockPhase.DELOAD)
val KINDS = listOf(TodayDirective.Kind.TRAIN, TodayDirective.Kind.REST, TodayDirective.Kind.CARDIO, TodayDirective.Kind.LEARN)

fun hx(d: Double) = java.lang.Long.toHexString(java.lang.Double.doubleToRawLongBits(d))
fun hxn(d: Double?) = d?.let { hx(it) } ?: "null"
fun rx(p: ConditioningPlanner.Prescription?) = if (p == null) "null" else
    "${p.minutes}/${p.zone}/${p.zoneBand?.let { "${it.first}-${it.last}" }}/${p.effortWord}/${p.structure}/${p.reason}/${p.serves}/${p.warmUpMinutes}/${p.coolDownMinutes}/${p.intervals}/${p.lessonId}"

fun main() {
    val out = StringBuilder()
    for (i in 0 until 500) {
        val r = R(i.toLong() * 7919 + 3)
        val zone: ZoneId = ZoneOffset.ofHours(listOf(0, -5, 9)[r.n(3)])
        val now = BASE + r.n(400) * DAY + r.n(24) * HOUR + r.n(60) * 60_000L
        val n = r.n(40)
        val entries = (0 until n).map { k ->
            val date = now - (r.n(2880).toLong() - 2) * HOUR
            val type = TYPES[r.n(13)]
            val dur = if (type == "rest") 0 else if (r.n(5) == 0) r.n(3) else 5 + r.n(90)
            val km: Double? = if (r.n(4) == 0) null else if (r.n(6) == 0) 0.0 else (1 + r.n(200)) / 10.0 * (if (r.n(2) == 0) 1.0 else 1.609344)
            val effort = EFFORTS[r.n(4)]
            val reason = if (type == "rest") REASONS[r.n(5)] else if (r.n(10) == 0) "sore" else null
            CardioEntry(id = k + 1L, date = date, type = type, durationMin = dur, distanceKm = km, effort = effort, restReason = reason,
                hrZone = ZONES[r.n(10)], conditions = CONDS[r.n(7)])
        }
        val tag = "$i"
        val today = Instant.ofEpochMilli(now).atZone(zone).toLocalDate()
        val monday = mondayStartMs(now, zone)
        // K, C: each entry's pace, speed and standing.
        for (e in entries) {
            val c = compareCardioSession(e, entries)
            out.append("K$tag ${e.id} ${paceSecPerUnit(e.durationMin, e.distanceKm, true)} ${paceSecPerUnit(e.durationMin, e.distanceKm, false)} " +
                "${hxn(speedPerHour(e.durationMin, e.distanceKm, true))} ${pacePerUnit(e.durationMin, e.distanceKm, true)} " +
                "${CardioCondition.encode(CardioCondition.decode(e.conditions))}|" +
                (if (c == null) "null" else "${c.bestPaceEntry?.id} ${c.isPaceBest} ${hxn(c.bestOtherDistanceKm)} ${c.isDistanceBest} ${c.previous?.id}") + "\n")
        }
        // R: records.
        out.append("R$tag ").append(cardioActivityRecords(entries).joinToString(";") { "${it.typeCode},${it.sessions},${it.longestEntry.id},${it.fastestEntry.id}" }).append('\n')
        // A: this week and last rolled up.
        for (w in listOf(monday, monday - 7 * DAY)) {
            val a = cardioWeekAggregate(entries, w, zone)
            out.append("A$tag ${a.days} ${a.sessions} ${a.minutes} ${hx(a.distanceKm)} ${a.pacedMinutes} ${a.perDayMinutes} " +
                "${a.minutesByType.joinToString(",") { "${it.first.code}:${it.second}" }}\n")
        }
        // S: pace series and their windows.
        val todayStart = today.atStartOfDay(zone).toInstant().toEpochMilli()
        for (s in cardioPaceSeries(entries)) {
            val wnd = cardioPaceWindow(s, todayStart, true, 12)
            out.append("S$tag ${s.typeCode} ${s.points.joinToString(",") { "${it.dateMs}/${it.durationMin}/${hx(it.distanceKm)}" }}|" +
                (if (wnd == null) "null" else "${wnd.allTime} ${wnd.speed} ${wnd.startMs} ${wnd.endMs} ${wnd.points.joinToString(",") { "${it.first}/${hx(it.second)}" }}") + "\n")
        }
        // T: the readings.
        out.append("T$tag ${cardioWeekStreak(entries, zone, today)} ${hx(lastWeekToDateKm(entries, zone, today))} ${recentCardioTypes(entries)}")
        for (code in listOf("run", "walk", "treadmill", "cycle", "swim")) {
            val b = cardioBests(entries, code, zone)
            out.append(" $code:" + (if (b == null) "null" else "${b.fastest?.id},${b.longest?.id},${hx(b.bestWeekKm)},${b.bestWeekStartMs}"))
        }
        out.append('\n')
        // L: the load.
        out.append("L$tag ${hx(ConditioningLoad.weekly(entries, now))} ${hxn(ConditioningLoad.rampRate(entries, now))} ${ConditioningLoad.describeWeek(entries, now)} " +
            "${ConditioningLoad.interferencePenalty(entries, now, zone)} ${entries.map { ConditioningLoad.zoneOf(it) }}\n")
        // B: the aerobic base.
        val rhr = (0 until r.n(30)).map { RestingHrSample(now - r.n(50) * DAY, 45 + r.n(20)) }
        val base = AerobicBase.assess(entries, rhr, now)
        out.append("B$tag ${base.trend} ${base.reading} ${base.confident} ${AerobicBase.paceTrend(entries, now)} ${AerobicBase.restingHrTrend(rhr, now)}\n")
        // Z: the zones.
        val profile = ConditioningProfile(maxHrOverride = listOf(null, null, 180, 195)[r.n(4)], ageYears = listOf(null, 30, 45, 62)[r.n(4)],
            restingHr = listOf(null, 50, 62)[r.n(3)])
        val bpm = 80 + r.n(120)
        val refined = profile.refinedWith(150 + r.n(100), r.n(60))
        out.append("Z$tag ${profile.maxHr} ${profile.zoneFor(bpm)} ${(1..6).map { z -> profile.bandFor(z)?.let { "${it.first}-${it.last}" } }} ${refined.maxHr}\n")
        // P: the planner.
        val target = listOf(0, 60, 150, 200, 300)[r.n(5)]
        val ahead = r.n(6)
        val weekday = r.n(2) == 0
        val phase = PHASES[r.n(5)]
        val life = LifeEvents.State.NONE.copy(sick = r.n(6) == 0)
        val logged = entries.filter { it.date >= monday }
        out.append("P$tag ").append(ConditioningPlanner.planWeek(profile, target, logged, now, ahead, weekday, phase, life).joinToString(";") { rx(it) })
            .append(" ${ConditioningPlanner.weekTarget(target, phase)} ${ConditioningPlanner.healthFloorMinutes(entries, r.n(200), now)}\n")
        // W: the week laid out, and each day's minutes.
        val keys = listOf("a", "b", "c", "d", "gone")
        val schedule = (0 until 7).map { if (r.n(3) == 0) keys[r.n(5)] else "" }
        val bits = r.n(16)
        val lower = listOf("a", "b", "c", "d").filterIndexed { k, _ -> (bits shr k) and 1 == 1 }.toSet()
        val wt = listOf(0, 10, 30, 60, 100, 150, 200, 300)[r.n(8)]
        val week = WeekPlan.layout(WeekPlan.Inputs(schedule, setOf("a", "b", "c", "d"), lower, wt, r.n(2) == 0))
        out.append("W$tag ${week.joinToString(",") { "${it.weekday}/${it.kind}/${it.dayKey}/${it.cardioMinutes}/${it.hard}" }}|")
            .append((0 until 7).map { t -> WeekPlan.minutesToday(week, t, wt, r.n(200), r.n(4) == 0) }).append('\n')
        // D: withWeek.
        for (k in 0 until 4) {
            val b = TodayDirective.Directive(kind = KINDS[r.n(4)], headline = "H$k", reason = "R$k", dayKey = if (r.n(2) == 0) "d$k" else null,
                secondary = if (r.n(3) == 0) "S$k" else null, lessonId = if (r.n(3) == 0) "l$k" else null,
                restFromLifting = r.n(2) == 0, routine = r.n(2) == 0, liftingDone = r.n(4) == 0)
            val planned = when (r.n(4)) {
                0 -> null
                1 -> ConditioningPlanner.steady(profile, 10 + r.n(50), phase)
                2 -> ConditioningPlanner.intervals(profile, r.n(2) == 0)
                else -> ConditioningPlanner.finisher(profile, 10 + r.n(6))
            }
            val session = r.n(2) == 0
            val dbd = if (r.n(2) == 0) null else TodayDirective.DayByDay(r.n(2) == 0, r.n(2) == 0,
                if (r.n(2) == 0) null else ConditioningPlanner.steady(profile, 15 + r.n(40), phase), if (r.n(2) == 0) null else "N$k")
            val d = TodayDirective.withWeek(b, planned, session, dbd)
            out.append("D$tag ${d.kind}|${d.headline}|${d.reason}|${d.dayKey}|${d.secondary}|${d.lessonId}|${d.restFromLifting} ${d.routine} ${d.liftingDone}|${rx(d.cardio)}\n")
        }
    }
    print(out)
}
