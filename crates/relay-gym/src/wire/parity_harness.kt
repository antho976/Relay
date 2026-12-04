// The Kotlin side of `wire/parity.rs` (Avex RS stage 4). Not built by Cargo.
//
// To run it (2026-12-01; JDK 27, everything from ~/.gradle/caches):
//   1. RELAY_GYM_WIRE_PARITY_CASES=<cases> RELAY_GYM_WIRE_PARITY_OUT=<rust> \
//        cargo test -p relay-gym --lib wire::parity   (writes the cases and the Rust lines)
//   2. Copy, unchanged, into target/kwire/src from apps/avex/forge-android/shared/src/main/kotlin/:
//        com/forge/shared/protocol/{WearProtocol,WearDtos,WearCodec}.kt, com/forge/shared/weight/WeightSteps.kt
//   3. kotlinc (org.jetbrains.kotlin.cli.jvm.K2JVMCompiler from kotlin-compiler-embeddable 2.4.21,
//      with kotlin-stdlib, kotlin-script-runtime, kotlin-reflect, kotlin-daemon-embeddable,
//      trove4j and kotlinx-coroutines-core-jvm on its classpath) those four files and this one,
//      `-Xplugin=` kotlin-serialization-compiler-plugin-embeddable-2.4.21.jar, `-cp` kotlin-stdlib,
//      kotlinx-serialization-core-jvm-1.11.0 and kotlinx-serialization-json-jvm-1.11.0 (the versions
//      forge-android's catalog names).
//   4. java -cp <out>:<those jars> WireParityKt <cases> > <kotlin>, and compare: identical.

import com.forge.shared.protocol.*
import java.io.File

private fun hex(s: String): ByteArray = ByteArray(s.length / 2) { s.substring(2 * it, 2 * it + 2).toInt(16).toByte() }

private inline fun <reified T> result(bytes: ByteArray): String = when (val d = WearCodec.decode<T>(bytes)) {
    is WearCodec.DecodeResult.Ok -> "OK " + WearCodec.encode(d.value).decodeToString()
    WearCodec.DecodeResult.NewerVersion -> "NEWER"
    WearCodec.DecodeResult.Invalid -> "INVALID"
}

/** A string as kotlinx writes it, for the command id. */
private fun quoted(s: String): String = WearCodec.json.encodeToString(kotlinx.serialization.serializer<String>(), s)

fun main(args: Array<String>) {
    val out = StringBuilder()
    File(args[0]).readLines().forEachIndexed { i, line ->
        val (kind, h) = line.split('\t')
        val bytes = hex(h)
        val res = when (kind) {
            "SessionLive" -> result<SessionLiveDto>(bytes)
            "TimerState" -> result<TimerStateDto>(bytes)
            "Config" -> result<ConfigDto>(bytes)
            "GlanceToday" -> result<GlanceTodayDto>(bytes)
            "LogSet" -> result<LogSetCommand>(bytes)
            "Timer" -> result<TimerCommand>(bytes)
            "UndoSet" -> result<UndoSetCommand>(bytes)
            "SetRpe" -> result<SetRpeCommand>(bytes)
            "HrBatch" -> result<HrBatchDto>(bytes)
            "HrBatchAck" -> result<HrBatchAckDto>(bytes)
            "CmdAck" -> result<CmdAckDto>(bytes)
            else -> result<HapticAckDto>(bytes)
        }
        val v = WearCodec.probeVersion(bytes.decodeToString())?.toString() ?: "null"
        val id = WearCodec.probeCommandId(bytes) ?: "null"
        out.append("$i $kind $res v=$v id=${quoted(id)}\n")
    }
    print(out)
}
