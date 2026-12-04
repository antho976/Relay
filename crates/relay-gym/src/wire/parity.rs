// ── Parity with the Kotlin codec ──────────────────────────────────────────────
//
// The cases: every payload of the protocol drawn from the LCG below (strings with quotes,
// backslashes, controls, accents and emoji; doubles from 1e-6 to 1e12, negative and zero; nulls and
// defaults), each encoded here; and decode probes made from them and by hand: a field dropped,
// nulled or quoted, an unknown key, `v` 0, 2 and 99, an unknown enum name, `1.0` and `1e2` for a
// number, a duplicated key, whitespace, a top-level array, malformed UTF-8, cut-short text.
//
// `wire/parity_harness.kt` (its header says how it was run) reads the same cases from the file
// this test writes to $RELAY_GYM_WIRE_PARITY_CASES (one per line: the type, a tab, the bytes in
// hex), decodes each with the real `WearCodec` and prints one line: the case, the type, `OK` and
// the payload encoded again by `WearCodec.encode` (or `NEWER`, `INVALID`), then `probeVersion` and
// `probeCommandId`. The Rust lines below come from `decode`, `encode` and the probes here. For an
// encoding case Rust also asserts the bytes read back are the bytes it wrote, so Kotlin writing the
// same line means the Kotlin codec writes exactly Rust's bytes for that value.
//
// 2026-12-01, kotlin-compiler-embeddable 2.4.21 with the serialization plugin 2.4.21,
// kotlinx-serialization 1.11.0, JDK 27: the 2,241 Kotlin lines and the Rust lines were identical.
// The output is held by its FNV-1a hash and a few lines.

use super::*;

struct R(i64);
impl R {
    fn n(&mut self, k: usize) -> usize {
        self.0 = self.0.wrapping_mul(6364136223846793005).wrapping_add(1442695040888963407);
        ((self.0 as u64 >> 33) % k as u64) as usize
    }
    fn b(&mut self) -> bool {
        self.n(2) == 1
    }
    fn long(&mut self) -> i64 {
        match self.n(5) {
            0 => 0,
            1 => self.n(1000) as i64,
            2 => 1_700_000_000_000 + self.n(100_000_000) as i64 * 1000 + self.n(1000) as i64,
            3 => -(self.n(100_000) as i64),
            _ => (self.n(1 << 30) as i64) << 20 | self.n(1 << 20) as i64,
        }
    }
    fn int(&mut self) -> i32 {
        match self.n(4) {
            0 => 0,
            1 => self.n(20) as i32,
            2 => self.n(100_000) as i32 - 50_000,
            _ => i32::MAX - self.n(3) as i32,
        }
    }
    fn double(&mut self) -> f64 {
        const D: [f64; 14] = [0.0, 5.0, 2.5, 0.5, 187.5, 6.5, 10.0, 1e7, 1.5e7, 123456.789, 0.001, 0.0005, -42.25, 1e12];
        match self.n(3) {
            0 => D[self.n(D.len())],
            1 => self.n(4000) as f64 / 8.0,
            _ => (self.n(1_000_000) as f64 + 1.0) / (self.n(997) as f64 + 3.0) * 10f64.powi(self.n(14) as i32 - 6),
        }
    }
    fn string(&mut self) -> String {
        const P: [&str; 16] = ["Upper A", "DB Bench Press", "db-curl", "", " ", "185 lb", "3 plates", "8-12", "quote \" in",
            "back\\slash", "tab\there", "line\nbreak", "ctl\u{1}\u{1f}\u{7f}", "Épaulé café", "rest 💪 day", "/cmd/ack"];
        let mut s = String::new();
        for _ in 0..=self.n(2) {
            s.push_str(P[self.n(P.len())]);
        }
        s
    }
    fn opt_string(&mut self) -> Option<String> {
        self.b().then(|| self.string())
    }
    fn unit(&mut self) -> Unit {
        [Unit::Lb, Unit::Kg, Unit::St][self.n(3)]
    }
    fn id(&mut self) -> String {
        format!("{:08x}-{:04x}-4{:03x}-a{:03x}-{:012x}", self.n(1 << 30), self.n(1 << 16), self.n(4096), self.n(4096), self.n(1 << 30))
    }
}

/// The payload types, by the name the harness dispatches on.
const KINDS: [&str; 12] = ["SessionLive", "TimerState", "Config", "GlanceToday", "LogSet", "Timer", "UndoSet", "SetRpe", "HrBatch", "HrBatchAck", "CmdAck", "HapticAck"];

fn draw(r: &mut R, kind: &str) -> String {
    match kind {
        "SessionLive" => SessionLive {
            v: VERSION, session_id: r.long(), day_title: r.string(), exercise_id: r.opt_string(), exercise_name: r.opt_string(),
            exercise_index: r.int(), exercise_count: r.int(), set_index: r.int(), set_total: r.int(),
            target_weight_text: r.opt_string(), target_reps_text: r.opt_string(), logged_sets: r.int(), last_set_was_pr: r.b(),
            started_at_ms: r.long(), unit: r.unit(), weight_step: r.double(), is_plates: r.b(), is_bodyweight: r.b(),
        }.to_json(),
        "TimerState" => TimerState { v: VERSION, end_at_ms: r.long(), total_seconds: r.int(), paused: r.b(), paused_remaining_seconds: r.int(), published_at_ms: r.long() }.to_json(),
        "Config" => Config { v: VERSION, accent_hex: if r.b() { format!("#{:06X}", r.n(1 << 24)) } else { r.string() }, accent_enabled: r.b(), unit: r.unit(), supports_hr_acknowledgements: r.b() }.to_json(),
        "GlanceToday" => GlanceToday {
            v: VERSION, readiness_percent: r.b().then(|| r.n(11) as i32 - 5), load_adjustment_percent: r.b().then(|| r.int()),
            next_day_title: r.opt_string(), directive_headline: r.opt_string(), directive_reason: r.opt_string(), week_sessions_done: r.int(),
            week_sessions_planned: r.b().then(|| r.int()), week_volume_text: r.opt_string(), computed_at_ms: r.long(),
        }.to_json(),
        "LogSet" => LogSetCommand { v: VERSION, command_id: r.id(), session_id: r.long(), exercise_id: r.opt_string(), weight_text: r.opt_string(), reps: r.b().then(|| r.int()), confirmed_jump: r.b() }.to_json(),
        "Timer" => TimerCommand { v: VERSION, command_id: r.id(), action: [TimerAction::Skip, TimerAction::Add30, TimerAction::Start][r.n(3)] }.to_json(),
        "UndoSet" => UndoSetCommand { v: VERSION, command_id: r.id(), session_id: r.long(), set_id: r.b().then(|| r.long()) }.to_json(),
        "SetRpe" => SetRpeCommand { v: VERSION, command_id: r.id(), set_id: r.long(), rpe: if r.b() { 6.0 + r.n(9) as f64 * 0.5 } else { r.double() } }.to_json(),
        "HrBatch" => {
            let n = r.n(6);
            HrBatch {
                v: VERSION, session_id: r.long(), samples: (0..n).map(|_| HrSample { at_ms: r.long(), bpm: r.int() }).collect(),
                total_kcal: r.b().then(|| r.double()), sent_at_ms: r.long(), batch_id: r.b().then(|| r.id()),
            }.to_json()
        }
        "HrBatchAck" => HrBatchAck { v: VERSION, session_id: r.long(), batch_id: r.id() }.to_json(),
        "CmdAck" => CmdAck {
            v: VERSION, command_id: r.id(), ok: r.b(), reason: r.opt_string(), pr: r.b(), needs_confirm: r.b(), set_id: r.b().then(|| r.long()), at_ms: r.long(),
            kind: [CmdAck::KIND_LOG_SET, CmdAck::KIND_SET_RPE, CmdAck::KIND_UNDO_SET, CmdAck::KIND_TIMER, ""][r.n(5)].into(),
        }.to_json(),
        _ => HapticAck { v: VERSION, timer_end_at_ms: r.long(), at_ms: r.long() }.to_json(),
    }
}

/// A probe made from an encoding: one of its members changed.
fn mutate(r: &mut R, json: &str) -> Vec<u8> {
    let Some(Json::Obj(o)) = parse(json) else { unreachable!() };
    let keys: Vec<String> = o.0.keys().cloned().collect();
    let k = keys[r.n(keys.len())].clone();
    let at = |json: &str, k: &str| json.find(&format!("\"{k}\":")).unwrap() + k.len() + 3;
    // The member's value's text, found by the parser's own reading of where it ends.
    let start = at(json, &k);
    let mut p = P { b: json.as_bytes(), i: start, t: json };
    p.value(0).unwrap();
    let (before, value, after) = (&json[..start], &json[start..p.i], &json[p.i..]);
    let swap = |v: &str| format!("{before}{v}{after}");
    let s = match r.n(16) {
        0 => {
            // Drop it (and its comma).
            let head = &json[..start - k.len() - 3];
            let (head, after) = match head.strip_suffix(',') { Some(h) => (h, after), None => (head, after.strip_prefix(',').unwrap_or(after)) };
            format!("{head}{after}")
        }
        1 => swap("null"),
        2 => swap(&format!("\"{}\"", value.trim_matches('"'))),
        3 => swap("1.0"),
        4 => swap("1e2"),
        5 => swap("\"G\""),
        6 => swap("true"),
        7 => swap("[]"),
        8 => swap("{\"x\":1}"),
        9 => format!("{{\"futureField\":{{\"a\":[1,2,{{}}]}},{}", &json[1..]),
        10 => json.replacen("\"v\":1", "\"v\":2", 1),
        11 => json.replacen("\"v\":1", "\"v\":0", 1),
        12 => format!("{},\"{k}\":{}}}", &json[..json.len() - 1], value),
        13 => swap("-1"),
        14 => json.replace(',', " ,\n\t"),
        _ => swap("9223372036854775808"),
    };
    s.into_bytes()
}

/// The hand-written probes, `(type, bytes)`.
fn edges() -> Vec<(&'static str, Vec<u8>)> {
    let t = |k: &'static str, s: &str| (k, s.as_bytes().to_vec());
    vec![
        t("SessionLive", r##"{"v":1,"sessionId":7,"dayTitle":"Push","exerciseName":"Bench","startedAtMs":1000,"unit":"G"}"##),
        t("SessionLive", r##"{"v":1,"sessionId":7,"dayTitle":"Push"}"##),
        t("SessionLive", r##"{"v":1,"sessionId":7,"dayTitle":null,"startedAtMs":1}"##),
        t("SessionLive", r##"{"v":1,"sessionId":"7","dayTitle":"Push","startedAtMs":1,"weightStep":"2.5"}"##),
        t("SessionLive", r##"{"v":1,"sessionId":7,"dayTitle":"Push","startedAtMs":1,"weightStep":10}"##),
        t("SessionLive", r##"{"v":1,"sessionId":7,"dayTitle":"Push","startedAtMs":1,"isPlates":"true"}"##),
        t("SessionLive", r##"{"v":1,"sessionId":7,"dayTitle":"Push","startedAtMs":1,"unit":5}"##),
        t("SessionLive", r##"{"v":1,"sessionId":7,"dayTitle":"Push","startedAtMs":1,"unit":null,"loggedSets":null}"##),
        t("SessionLive", r##"{"v":1,"sessionId":7,"dayTitle":"Pé 💪 \/","startedAtMs":1}"##),
        t("SessionLive", r##"{"v":1,"sessionId":7,"dayTitle":"Push","startedAtMs":1E+3}"##),
        t("SessionLive", r##"{"v":1,"sessionId":7,"dayTitle":"Push","startedAtMs":2.5e1}"##),
        t("SessionLive", r##"{"v":1,"sessionId":7,"dayTitle":"Push","startedAtMs":1,"exerciseIndex":2147483648}"##),
        t("SessionLive", r##"{"v":1,"sessionId":7,"dayTitle":"Push","startedAtMs":1,"exerciseIndex":-0}"##),
        t("Timer", r##"{"v":1,"commandId":"c-2","action":"ADD_30"}"##),
        t("Timer", r##"{"v":1,"commandId":"c-2","action":"ADD_60"}"##),
        t("Timer", r##"{"v":1,"commandId":"c-2","action":null}"##),
        t("Timer", r##"{"v":1,"commandId":"c-2"}"##),
        t("Timer", r##"{"v":99,"commandId":"c-9","action":"WARP"}"##),
        t("Config", r##"{"v":1,"accentHex":"#3D4F73","accentEnabled":false,"unit":"ST","supportsHrAcknowledgements":false}"##),
        t("Config", r##"{"v":1}"##),
        t("Config", r##"{}"##),
        t("Config", r##"{"v":-3}"##),
        t("Config", r##"{"v":"1"}"##),
        t("Config", r##"{"v":1.0}"##),
        t("Config", r##"{"v":null}"##),
        t("Config", r##"  {"v":1}  "##),
        t("Config", r##"{"v":1} x"##),
        t("Config", r##"[{"v":1}]"##),
        t("Config", r##"{"v":1,}"##),
        t("Config", r##"{"v":1,"accentHex":"#123456","accentHex":"#654321"}"##),
        t("UndoSet", r##"{"v":1,"commandId":"c-9","sessionId":7,"futureField":"x"}"##),
        t("UndoSet", r##"{"v":99,"commandId":"c-9","sessionId":1,"reps":5,"somethingNew":true}"##),
        t("UndoSet", r##"{"v":1,"commandId":"","sessionId":7}"##),
        t("UndoSet", r##"{"v":1,"commandId":"  ","sessionId":7}"##),
        t("UndoSet", r##"{"v":1,"commandId":12,"sessionId":7}"##),
        t("LogSet", r##"{"v":1,"commandId":"c-1","sessionId":42,"exerciseId":"row","weightText":"187.5","reps":9}"##),
        t("LogSet", r##"{"v":2,"commandId":"c-1","sessionId":42}"##),
        t("LogSet", r##"{"v":1,"commandId":"c-1","sessionId":42,"reps":"9"}"##),
        t("LogSet", r##"{"v":1,"commandId":"c-1","sessionId":42,"confirmedJump":null}"##),
        t("CmdAck", r##"{"v":1,"commandId":"c-1","ok":true,"pr":false,"needsConfirm":false,"setId":77,"atMs":5}"##),
        t("CmdAck", r##"{"v":1,"commandId":"c-3","ok":true,"atMs":9,"kind":"log-set","somethingNew":"x"}"##),
        t("CmdAck", r##"{"v":1,"commandId":"c-3","ok":null,"atMs":9}"##),
        t("SetRpe", r##"{"v":1,"commandId":"c-4","setId":7,"rpe":8}"##),
        t("SetRpe", r##"{"v":1,"commandId":"c-4","setId":7,"rpe":"8.5"}"##),
        t("SetRpe", r##"{"v":1,"commandId":"c-4","setId":7,"rpe":1e400}"##),
        t("SetRpe", r##"{"v":1,"commandId":"c-4","setId":7,"rpe":true}"##),
        t("HrBatch", r##"{"v":1,"sessionId":42,"samples":[{"atMs":1,"bpm":120},{"atMs":6,"bpm":131}]}"##),
        t("HrBatch", r##"{"v":1,"sessionId":42,"samples":[]}"##),
        t("HrBatch", r##"{"v":1,"sessionId":42}"##),
        t("HrBatch", r##"{"v":1,"sessionId":42,"samples":null}"##),
        t("HrBatch", r##"{"v":1,"sessionId":42,"samples":[{"atMs":1}]}"##),
        t("HrBatch", r##"{"v":1,"sessionId":42,"samples":[{"atMs":1,"bpm":90,"x":[]}],"totalKcal":12}"##),
        t("HrBatch", r##"{"v":1,"sessionId":42,"samples":[null]}"##),
        t("HapticAck", r##"{"v":1,"timerEndAtMs":99000,"atMs":10}"##),
        t("Config", r##"{"v":1,"accentEnabled":True}"##),
        t("Config", r##"{"v":1,"accentEnabled":"TRUE"}"##),
        t("Config", r##"{"v":1,"accentEnabled":"yes"}"##),
        t("Config", r##"{"v":1,"accentEnabled":1}"##),
        t("Config", r##"{"v":1,"accentHex":abc}"##),
        t("Config", r##"{"v":01}"##),
        t("Config", r##"{"v":+1}"##),
        t("Config", r##"{"v":1,"unit":"lb"}"##),
        t("Config", r##"{'v':1}"##),
        t("HapticAck", r##"{"v":1,"timerEndAtMs":"99000","atMs":" 10"}"##),
        t("HapticAck", r##"{"v":1,"timerEndAtMs":-9223372036854775808,"atMs":1}"##),
        t("SetRpe", r##"{"v":1,"commandId":"c-4","setId":7,"rpe":-0}"##),
        t("SetRpe", r##"{"v":1,"commandId":"c-4","setId":7,"rpe":"NaN"}"##),
        t("SetRpe", r##"{"v":1,"commandId":"c-4","setId":7,"rpe":8.}"##),
        t("SetRpe", r##"{"v":1,"commandId":"c-4","setId":7,"rpe":.5e1}"##),
        t("SetRpe", r##"{"v":1,"commandId":"c-4","setId":7,"rpe":Infinity}"##),
        t("Config", r##"{"v":1,"accentEnabled":fAlSe,"zz":-}"##),
        t("Config", r##"{"v":1,"accentEnabled":NULL}"##),
        t("Config", r##"{"v":1,"x":nul}"##),
        t("LogSet", r##"{"v":1,"commandId":"c-5","sessionId":42,"reps":0x10}"##),
        t("LogSet", r##"{"v":1,"commandId":"c-5","sessionId":42,"reps":12a}"##),
        t("HapticAck", "not json"),
        t("HapticAck", r##"{"no":"stamp"}"##),
        ("HapticAck", vec![0, 0xFF, 4]),
        ("CmdAck", b"{\"v\":1,\"commandId\":\"c-\xFF\",\"ok\":true,\"atMs\":1}".to_vec()),
        t("HapticAck", r##"{"v":1,"timerEndAtMs":99000,"##),
        t("LogSet", r##"{"v":1,"timerEndAtMs":1,"totalSeconds":60,"endAtMs":1}"##),
    ]
}

fn hex(b: &[u8]) -> String {
    b.iter().map(|x| format!("{x:02x}")).collect()
}

/// The cases, `(type, bytes)`, in order.
pub(super) fn cases() -> Vec<(&'static str, Vec<u8>)> {
    let mut r = R(20_261_201);
    let mut out = Vec::new();
    for round in 0..120 {
        for kind in KINDS {
            let json = draw(&mut r, kind);
            out.push((kind, json.clone().into_bytes()));
            if round % 2 == 0 {
                out.push((kind, mutate(&mut r, &json)));
            }
        }
    }
    out.extend(edges());
    out
}

fn result<T: Wire>(bytes: &[u8]) -> String {
    match decode::<T>(bytes) {
        Decoded::Ok(t) => format!("OK {}", t.to_json()),
        Decoded::NewerVersion => "NEWER".into(),
        Decoded::Invalid => "INVALID".into(),
    }
}

/// One line per case, as the harness prints them.
pub(super) fn lines() -> Vec<String> {
    cases().iter().enumerate().map(|(i, (kind, bytes))| {
        let res = match *kind {
            "SessionLive" => result::<SessionLive>(bytes),
            "TimerState" => result::<TimerState>(bytes),
            "Config" => result::<Config>(bytes),
            "GlanceToday" => result::<GlanceToday>(bytes),
            "LogSet" => result::<LogSetCommand>(bytes),
            "Timer" => result::<TimerCommand>(bytes),
            "UndoSet" => result::<UndoSetCommand>(bytes),
            "SetRpe" => result::<SetRpeCommand>(bytes),
            "HrBatch" => result::<HrBatch>(bytes),
            "HrBatchAck" => result::<HrBatchAck>(bytes),
            "CmdAck" => result::<CmdAck>(bytes),
            _ => result::<HapticAck>(bytes),
        };
        let text = String::from_utf8_lossy(bytes);
        let v = probe_version(&text).map_or("null".into(), |v| v.to_string());
        let id = probe_command_id(bytes).unwrap_or_else(|| "null".into());
        format!("{i} {kind} {res} v={v} id={}", quote(&id))
    }).collect()
}

fn fnv1a(bytes: &[u8]) -> u64 {
    bytes.iter().fold(0xcbf2_9ce4_8422_2325, |h, b| (h ^ *b as u64).wrapping_mul(0x0100_0000_01b3))
}

#[test]
fn every_payload_reads_and_writes_as_the_kotlin_codec_does() {
    let cases = cases();
    if let Ok(path) = std::env::var("RELAY_GYM_WIRE_PARITY_CASES") {
        let text: String = cases.iter().map(|(k, b)| format!("{k}\t{}\n", hex(b))).collect();
        std::fs::write(path, text).unwrap();
    }
    let lines = lines();
    if let Ok(path) = std::env::var("RELAY_GYM_WIRE_PARITY_OUT") {
        std::fs::write(path, lines.join("\n") + "\n").unwrap();
    }
    // Every encoding reads back to its own bytes.
    let mut r = R(20_261_201);
    for round in 0..120 {
        for kind in KINDS {
            let json = draw(&mut r, kind);
            let line = lines.iter().find(|l| l.split(' ').nth(1) == Some(kind) && l.contains(&format!("OK {json} "))).is_some();
            assert!(line, "{kind} does not read back: {json}");
            if round % 2 == 0 {
                mutate(&mut r, &json);
            }
        }
    }
    assert_eq!(lines.len(), CASES);
    let kotlin = KOTLIN;
    for k in kotlin {
        assert!(lines.iter().any(|l| l == k), "no Rust line equals Kotlin's: {k}");
    }
    assert_eq!(fnv1a((lines.join("\n") + "\n").as_bytes()), HASH);
}

/// 1,440 drawn encodings, 720 probes made from them, 81 by hand.
const CASES: usize = 2_241;
const HASH: u64 = 0x3845_816a_d93b_959b;
/// Lines the Kotlin harness printed.
const KOTLIN: [&str; 7] = [
    r##"57 CmdAck OK {"v":1,"commandId":"09e1c0d8-4ecf-4d92-ab64-00003b61398e","ok":true,"reason":null,"pr":true,"needsConfirm":false,"setId":557901679785508,"atMs":156034723252759,"kind":"set-rpe"} v=1 id="09e1c0d8-4ecf-4d92-ab64-00003b61398e""##,
    r##"72 SessionLive OK {"v":1,"sessionId":-3568,"dayTitle":"tab\there8-12","exerciseId":"DB Bench Press","exerciseName":"ctl\u0001\u001fctl\u0001\u001f","exerciseIndex":13,"exerciseCount":2147483646,"setIndex":2147483647,"setTotal":0,"targetWeightText":null,"targetRepsText":"3 plates","loggedSets":7,"lastSetWasPr":true,"startedAtMs":238,"unit":"KG","weightStep":1.5E7,"isPlates":true,"isBodyweight":false} v=1 id="null""##,
    r##"384 SessionLive OK {"v":1,"sessionId":35583837636218,"dayTitle":"DB Bench PressDB Bench Press","exerciseId":null,"exerciseName":"tab\thereÉpaulé café","exerciseIndex":0,"exerciseCount":2147483647,"setIndex":3,"setTotal":19,"targetWeightText":null,"targetRepsText":"quote \" inrest 💪 day","loggedSets":0,"lastSetWasPr":false,"startedAtMs":0,"unit":"ST","weightStep":8.633577235772357E-4,"isPlates":false,"isBodyweight":true} v=1 id="null""##,
    r##"16 HrBatch OK {"v":1,"sessionId":0,"samples":[{"atMs":488926022891979,"bpm":-33237},{"atMs":1759939625852,"bpm":0},{"atMs":0,"bpm":2147483646},{"atMs":-50020,"bpm":0}],"totalKcal":202534.61538461538,"sentAtMs":0,"batchId":"386109e0-d320-4937-a4cf-000037dae6c3"} v=1 id="null""##,
    r##"2165 SessionLive OK {"v":1,"sessionId":7,"dayTitle":"Push","exerciseId":null,"exerciseName":null,"exerciseIndex":0,"exerciseCount":0,"setIndex":0,"setTotal":0,"targetWeightText":null,"targetRepsText":null,"loggedSets":0,"lastSetWasPr":false,"startedAtMs":1,"unit":"LB","weightStep":5.0,"isPlates":true,"isBodyweight":false} v=1 id="null""##,
    r##"2215 Config OK {"v":1,"accentHex":"","accentEnabled":true,"unit":"LB","supportsHrAcknowledgements":false} v=1 id="null""##,
    r##"2227 SetRpe OK {"v":1,"commandId":"c-4","setId":7,"rpe":8.0} v=1 id="c-4""##,
];
