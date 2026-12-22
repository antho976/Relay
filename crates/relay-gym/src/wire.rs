//! The watch's wire: the Wear Data Layer protocol the Kotlin watch app speaks, in Rust (Avex RS
//! stage 4, apps/avex/docs/RS_PLAN.md). A port of `forge-android/shared/.../protocol/`
//! (`WearProtocol.kt`, `WearDtos.kt`, `WearCodec.kt`) and `shared/weight/WeightSteps.kt`.
//!
//! Every payload is JSON as kotlinx-serialization writes it with the codec's settings
//! (`encodeDefaults`, `ignoreUnknownKeys`, `coerceInputValues`, not lenient): fields in declaration
//! order, defaults written, nulls written, doubles as Java's `Double.toString`. Decoding follows the
//! same rules: unknown keys skipped, a `null` or an unknown enum name on a field with a default reads
//! as the default, a missing field without a default or a value of the wrong type fails the payload,
//! and a payload stamped with a newer `v` than [`VERSION`] is [`Decoded::NewerVersion`]. The bytes
//! are held to the real Kotlin codec by `wire/parity.rs`.
//!
//! Pure: no store, no clock. Compiles with every feature off.

use std::collections::BTreeMap;

/// `WearProtocol.VERSION`: bumped only when an existing payload changes shape incompatibly.
pub const VERSION: i32 = 1;

// Phone → watch DataItems (state).
pub const PATH_SESSION_LIVE: &str = "/session/live";
pub const PATH_TIMER_STATE: &str = "/timer/state";
pub const PATH_CONFIG: &str = "/config";
pub const PATH_HR_ACK: &str = "/hr/ack";
pub const PATH_GLANCE_TODAY: &str = "/glance/today";
/// The prefix of every ack: each lands at [`ack_path`], never at the bare path.
pub const PATH_CMD_ACK: &str = "/cmd/ack";
pub const HR_SEND_BATCH_SIZE: usize = 64;
pub const HR_MAX_RECEIVE_BATCH_SIZE: usize = 240;

// Watch → phone Messages (commands).
pub const PATH_CMD_LOG_SET: &str = "/cmd/log-set";
pub const PATH_CMD_TIMER: &str = "/cmd/timer";
pub const PATH_CMD_UNDO_SET: &str = "/cmd/undo-set";
pub const PATH_CMD_SET_RPE: &str = "/cmd/set-rpe";
pub const PATH_HR_BATCH: &str = "/hr/batch";
pub const PATH_HAPTIC_ACK: &str = "/haptic/ack";

/// The capability the wear app declares (its `res/values/wear.xml`).
pub const CAPABILITY_WEAR_APP: &str = "avex_wear_app";

/// Where one command's ack lives.
pub fn ack_path(command_id: &str) -> String {
    format!("{PATH_CMD_ACK}/{command_id}")
}

/// `ProtocolWeightUnit`, with its fixed wire names.
#[derive(Clone, Copy, Debug, PartialEq, Eq, Default)]
pub enum Unit {
    #[default]
    Lb,
    Kg,
    St,
}

impl Unit {
    pub fn name(self) -> &'static str {
        match self {
            Unit::Lb => "LB",
            Unit::Kg => "KG",
            Unit::St => "ST",
        }
    }
    pub fn from_name(s: &str) -> Option<Unit> {
        [Unit::Lb, Unit::Kg, Unit::St].into_iter().find(|u| u.name() == s)
    }
}

/// `WeightSteps.PLATE_STEP`.
pub const PLATE_STEP: f64 = 0.5;

/// `WeightSteps.weightStep`: the Kotlin table (half a plate, 2.5 kg, half a stone, 5 lb). Avex RS
/// sends the owner's own steps instead (`avex::watch`); this is kept for the parity of the port.
pub fn weight_step(unit: Unit, is_plates: bool) -> f64 {
    match (is_plates, unit) {
        (true, _) => PLATE_STEP,
        (false, Unit::Kg) => 2.5,
        (false, Unit::St) => 0.5,
        (false, Unit::Lb) => 5.0,
    }
}

/// `SessionLiveDto` (`/session/live`). No item: no workout.
#[derive(Clone, Debug, PartialEq)]
pub struct SessionLive {
    pub v: i32,
    pub session_id: i64,
    pub day_title: String,
    pub exercise_id: Option<String>,
    pub exercise_name: Option<String>,
    pub exercise_index: i32,
    pub exercise_count: i32,
    pub set_index: i32,
    pub set_total: i32,
    pub target_weight_text: Option<String>,
    pub target_reps_text: Option<String>,
    pub logged_sets: i32,
    pub last_set_was_pr: bool,
    pub started_at_ms: i64,
    pub unit: Unit,
    pub weight_step: f64,
    pub is_plates: bool,
    pub is_bodyweight: bool,
}

impl SessionLive {
    /// The required fields, every other at its Kotlin default.
    pub fn new(session_id: i64, day_title: &str, started_at_ms: i64) -> Self {
        SessionLive {
            v: VERSION, session_id, day_title: day_title.into(), exercise_id: None, exercise_name: None,
            exercise_index: 0, exercise_count: 0, set_index: 0, set_total: 0, target_weight_text: None,
            target_reps_text: None, logged_sets: 0, last_set_was_pr: false, started_at_ms, unit: Unit::Lb,
            weight_step: 5.0, is_plates: false, is_bodyweight: false,
        }
    }
}

/// `TimerStateDto` (`/timer/state`). No item: no rest.
#[derive(Clone, Debug, PartialEq)]
pub struct TimerState {
    pub v: i32,
    /// When the countdown reaches zero, on the phone's wall clock.
    pub end_at_ms: i64,
    pub total_seconds: i32,
    pub paused: bool,
    pub paused_remaining_seconds: i32,
    /// The phone's wall clock when published (0: not carried).
    pub published_at_ms: i64,
}

/// `ConfigDto` (`/config`).
#[derive(Clone, Debug, PartialEq)]
pub struct Config {
    pub v: i32,
    pub accent_hex: String,
    pub accent_enabled: bool,
    pub unit: Unit,
    pub supports_hr_acknowledgements: bool,
}

impl Default for Config {
    fn default() -> Self {
        Config { v: VERSION, accent_hex: String::new(), accent_enabled: true, unit: Unit::Lb, supports_hr_acknowledgements: false }
    }
}

/// `GlanceTodayDto` (`/glance/today`): the idle screen, the tiles and the complications.
#[derive(Clone, Debug, PartialEq)]
pub struct GlanceToday {
    pub v: i32,
    pub readiness_percent: Option<i32>,
    pub load_adjustment_percent: Option<i32>,
    pub next_day_title: Option<String>,
    pub directive_headline: Option<String>,
    pub directive_reason: Option<String>,
    pub week_sessions_done: i32,
    pub week_sessions_planned: Option<i32>,
    pub week_volume_text: Option<String>,
    pub computed_at_ms: i64,
}

impl GlanceToday {
    pub fn new(computed_at_ms: i64) -> Self {
        GlanceToday {
            v: VERSION, readiness_percent: None, load_adjustment_percent: None, next_day_title: None,
            directive_headline: None, directive_reason: None, week_sessions_done: 0, week_sessions_planned: None,
            week_volume_text: None, computed_at_ms,
        }
    }

    /// `GlanceTodayDto.loadAdjustment`: the new field, else the legacy one, within -5..5.
    pub fn load_adjustment(&self) -> Option<i32> {
        self.load_adjustment_percent.or(self.readiness_percent).filter(|v| (-5..=5).contains(v))
    }
}

/// `loadAdjustmentText`.
pub fn load_adjustment_text(value: Option<i32>) -> String {
    match value {
        None => "–".into(),
        Some(v) if v > 0 => format!("+{v}%"),
        Some(v) => format!("{v}%"),
    }
}

/// `LogSetCommand` (`/cmd/log-set`).
#[derive(Clone, Debug, PartialEq)]
pub struct LogSetCommand {
    pub v: i32,
    pub command_id: String,
    pub session_id: i64,
    pub exercise_id: Option<String>,
    /// The weight the wrist showed, in the display unit (a plate count on a plate lift).
    pub weight_text: Option<String>,
    pub reps: Option<i32>,
    pub confirmed_jump: bool,
}

/// `TimerCommand.Action`.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum TimerAction {
    Skip,
    Add30,
    Start,
}

impl TimerAction {
    pub fn name(self) -> &'static str {
        match self {
            TimerAction::Skip => "SKIP",
            TimerAction::Add30 => "ADD_30",
            TimerAction::Start => "START",
        }
    }
    fn from_name(s: &str) -> Option<Self> {
        [TimerAction::Skip, TimerAction::Add30, TimerAction::Start].into_iter().find(|a| a.name() == s)
    }
}

/// `TimerCommand` (`/cmd/timer`).
#[derive(Clone, Debug, PartialEq)]
pub struct TimerCommand {
    pub v: i32,
    pub command_id: String,
    pub action: TimerAction,
}

/// `UndoSetCommand` (`/cmd/undo-set`).
#[derive(Clone, Debug, PartialEq)]
pub struct UndoSetCommand {
    pub v: i32,
    pub command_id: String,
    pub session_id: i64,
    pub set_id: Option<i64>,
}

/// `SetRpeCommand` (`/cmd/set-rpe`).
#[derive(Clone, Debug, PartialEq)]
pub struct SetRpeCommand {
    pub v: i32,
    pub command_id: String,
    pub set_id: i64,
    pub rpe: f64,
}

/// `HrBatchDto.Sample`.
#[derive(Clone, Copy, Debug, PartialEq)]
pub struct HrSample {
    pub at_ms: i64,
    pub bpm: i32,
}

/// `HrBatchDto` (`/hr/batch`).
#[derive(Clone, Debug, PartialEq)]
pub struct HrBatch {
    pub v: i32,
    pub session_id: i64,
    pub samples: Vec<HrSample>,
    pub total_kcal: Option<f64>,
    /// The watch's wall clock when sent (0: an older watch).
    pub sent_at_ms: i64,
    pub batch_id: Option<String>,
}

/// `HrBatchAckDto` (`/hr/ack`).
#[derive(Clone, Debug, PartialEq)]
pub struct HrBatchAck {
    pub v: i32,
    pub session_id: i64,
    pub batch_id: String,
}

/// `CmdAckDto` (at [`ack_path`]).
#[derive(Clone, Debug, PartialEq)]
pub struct CmdAck {
    pub v: i32,
    pub command_id: String,
    pub ok: bool,
    pub reason: Option<String>,
    pub pr: bool,
    pub needs_confirm: bool,
    pub set_id: Option<i64>,
    pub at_ms: i64,
    /// One of the `KIND_*` constants; "" from an older phone.
    pub kind: String,
}

impl CmdAck {
    pub const KIND_LOG_SET: &'static str = "log-set";
    pub const KIND_SET_RPE: &'static str = "set-rpe";
    pub const KIND_UNDO_SET: &'static str = "undo-set";
    pub const KIND_TIMER: &'static str = "timer";

    /// An ack with only the required fields set: refused, no reason, no kind.
    pub fn new(command_id: &str, ok: bool, at_ms: i64) -> Self {
        CmdAck { v: VERSION, command_id: command_id.into(), ok, reason: None, pr: false, needs_confirm: false, set_id: None, at_ms, kind: String::new() }
    }
}

/// `HapticAckDto` (`/haptic/ack`).
#[derive(Clone, Debug, PartialEq)]
pub struct HapticAck {
    pub v: i32,
    /// The `endAtMs` of the timer that buzzed.
    pub timer_end_at_ms: i64,
    pub at_ms: i64,
}

/// `WearCodec.DecodeResult`.
#[derive(Clone, Debug, PartialEq)]
pub enum Decoded<T> {
    Ok(T),
    /// The other side speaks a newer protocol: "update the other app".
    NewerVersion,
    /// Corrupt or the wrong shape: dropped.
    Invalid,
}

impl<T> Decoded<T> {
    pub fn ok(self) -> Option<T> {
        match self {
            Decoded::Ok(t) => Some(t),
            _ => None,
        }
    }
}

/// A payload of the protocol: its JSON, and its decoding from a parsed object.
pub trait Wire: Sized {
    /// The JSON kotlinx writes for it.
    fn to_json(&self) -> String;
    /// From a parsed object, as kotlinx reads it; `None` where kotlinx throws.
    fn from_obj(o: &Obj) -> Option<Self>;
    fn encode(&self) -> Vec<u8> {
        self.to_json().into_bytes()
    }
}

/// `WearCodec.decode`: the version probe first, then the shape.
pub fn decode<T: Wire>(bytes: &[u8]) -> Decoded<T> {
    // Kotlin's `decodeToString` replaces malformed UTF-8 rather than failing.
    let text = String::from_utf8_lossy(bytes);
    let Some(version) = probe_version(&text) else { return Decoded::Invalid };
    if version > VERSION {
        return Decoded::NewerVersion;
    }
    match parse(&text) {
        Some(Json::Obj(o)) => T::from_obj(&o).map_or(Decoded::Invalid, Decoded::Ok),
        _ => Decoded::Invalid,
    }
}

/// `WearCodec.probeVersion`: the `v` of any object payload, when above zero.
pub fn probe_version(text: &str) -> Option<i32> {
    let Some(Json::Obj(o)) = parse(text) else { return None };
    let v = o.int("v", Some(0))?;
    (v > 0).then_some(v)
}

/// `WearCodec.probeCommandId`: the `commandId` of a payload this build cannot otherwise decode.
pub fn probe_command_id(bytes: &[u8]) -> Option<String> {
    let text = String::from_utf8_lossy(bytes);
    let Some(Json::Obj(o)) = parse(&text) else { return None };
    let id = o.string("commandId", Some(""))?;
    (!id.trim().is_empty()).then_some(id)
}

// ── Writing ───────────────────────────────────────────────────────────────────

/// Java's `Double.toString` (JDK 19 on: the shortest digits that read back), which kotlinx writes.
/// Not finite: kotlinx refuses to write it; written as `null` here, which no reader takes as a number.
pub fn java_double(d: f64) -> String {
    if !d.is_finite() {
        return "null".into();
    }
    if d == 0.0 {
        return if d.is_sign_negative() { "-0.0".into() } else { "0.0".into() };
    }
    let a = d.abs();
    if (1e-3..1e7).contains(&a) {
        let s = format!("{d}");
        return if s.contains('.') { s } else { format!("{s}.0") };
    }
    // Computerized scientific notation: one digit, a point, at least one digit, `E`, the exponent.
    let s = format!("{d:e}");
    let (m, e) = s.split_once('e').unwrap_or((&s, "0"));
    let m = if m.contains('.') { m.to_string() } else { format!("{m}.0") };
    format!("{m}E{e}")
}

struct W(String);

impl W {
    fn new() -> W {
        W(String::from("{"))
    }
    fn key(&mut self, k: &str) {
        if self.0.len() > 1 {
            self.0.push(',');
        }
        self.0.push('"');
        self.0.push_str(k);
        self.0.push_str("\":");
    }
    fn int(mut self, k: &str, v: i64) -> W {
        self.key(k);
        self.0.push_str(&v.to_string());
        self
    }
    fn boolean(mut self, k: &str, v: bool) -> W {
        self.key(k);
        self.0.push_str(if v { "true" } else { "false" });
        self
    }
    fn double(mut self, k: &str, v: f64) -> W {
        self.key(k);
        self.0.push_str(&java_double(v));
        self
    }
    fn str(mut self, k: &str, v: &str) -> W {
        self.key(k);
        self.0.push_str(&quote(v));
        self
    }
    fn opt_str(self, k: &str, v: &Option<String>) -> W {
        match v {
            Some(s) => self.str(k, s),
            None => self.null(k),
        }
    }
    fn opt_int(self, k: &str, v: Option<i64>) -> W {
        match v {
            Some(n) => self.int(k, n),
            None => self.null(k),
        }
    }
    fn null(mut self, k: &str) -> W {
        self.key(k);
        self.0.push_str("null");
        self
    }
    fn raw(mut self, k: &str, json: &str) -> W {
        self.key(k);
        self.0.push_str(json);
        self
    }
    fn end(mut self) -> String {
        self.0.push('}');
        self.0
    }
}

/// A JSON string as kotlinx's `printQuoted` writes it: `"` `\` and the controls escaped (`\b \t \n
/// \f \r` short, the others `\u00xx` in lower case), everything else as is.
fn quote(s: &str) -> String {
    let mut out = String::with_capacity(s.len() + 2);
    out.push('"');
    for c in s.chars() {
        match c {
            '"' => out.push_str("\\\""),
            '\\' => out.push_str("\\\\"),
            '\t' => out.push_str("\\t"),
            '\u{8}' => out.push_str("\\b"),
            '\n' => out.push_str("\\n"),
            '\r' => out.push_str("\\r"),
            '\u{c}' => out.push_str("\\f"),
            c if (c as u32) < 0x20 => out.push_str(&format!("\\u{:04x}", c as u32)),
            c => out.push(c),
        }
    }
    out.push('"');
    out
}

impl Wire for SessionLive {
    fn to_json(&self) -> String {
        W::new().int("v", self.v as i64).int("sessionId", self.session_id).str("dayTitle", &self.day_title)
            .opt_str("exerciseId", &self.exercise_id).opt_str("exerciseName", &self.exercise_name)
            .int("exerciseIndex", self.exercise_index as i64).int("exerciseCount", self.exercise_count as i64)
            .int("setIndex", self.set_index as i64).int("setTotal", self.set_total as i64)
            .opt_str("targetWeightText", &self.target_weight_text).opt_str("targetRepsText", &self.target_reps_text)
            .int("loggedSets", self.logged_sets as i64).boolean("lastSetWasPr", self.last_set_was_pr)
            .int("startedAtMs", self.started_at_ms).str("unit", self.unit.name()).double("weightStep", self.weight_step)
            .boolean("isPlates", self.is_plates).boolean("isBodyweight", self.is_bodyweight).end()
    }
    fn from_obj(o: &Obj) -> Option<Self> {
        Some(SessionLive {
            v: o.int("v", Some(VERSION))?,
            session_id: o.long("sessionId", None)?,
            day_title: o.string("dayTitle", None)?,
            exercise_id: o.opt_string("exerciseId")?,
            exercise_name: o.opt_string("exerciseName")?,
            exercise_index: o.int("exerciseIndex", Some(0))?,
            exercise_count: o.int("exerciseCount", Some(0))?,
            set_index: o.int("setIndex", Some(0))?,
            set_total: o.int("setTotal", Some(0))?,
            target_weight_text: o.opt_string("targetWeightText")?,
            target_reps_text: o.opt_string("targetRepsText")?,
            logged_sets: o.int("loggedSets", Some(0))?,
            last_set_was_pr: o.boolean("lastSetWasPr", Some(false))?,
            started_at_ms: o.long("startedAtMs", None)?,
            unit: o.unit("unit")?,
            weight_step: o.double("weightStep", Some(5.0))?,
            is_plates: o.boolean("isPlates", Some(false))?,
            is_bodyweight: o.boolean("isBodyweight", Some(false))?,
        })
    }
}

impl Wire for TimerState {
    fn to_json(&self) -> String {
        W::new().int("v", self.v as i64).int("endAtMs", self.end_at_ms).int("totalSeconds", self.total_seconds as i64)
            .boolean("paused", self.paused).int("pausedRemainingSeconds", self.paused_remaining_seconds as i64)
            .int("publishedAtMs", self.published_at_ms).end()
    }
    fn from_obj(o: &Obj) -> Option<Self> {
        Some(TimerState {
            v: o.int("v", Some(VERSION))?,
            end_at_ms: o.long("endAtMs", None)?,
            total_seconds: o.int("totalSeconds", None)?,
            paused: o.boolean("paused", Some(false))?,
            paused_remaining_seconds: o.int("pausedRemainingSeconds", Some(0))?,
            published_at_ms: o.long("publishedAtMs", Some(0))?,
        })
    }
}

impl Wire for Config {
    fn to_json(&self) -> String {
        W::new().int("v", self.v as i64).str("accentHex", &self.accent_hex).boolean("accentEnabled", self.accent_enabled)
            .str("unit", self.unit.name()).boolean("supportsHrAcknowledgements", self.supports_hr_acknowledgements).end()
    }
    fn from_obj(o: &Obj) -> Option<Self> {
        Some(Config {
            v: o.int("v", Some(VERSION))?,
            accent_hex: o.string("accentHex", Some(""))?,
            accent_enabled: o.boolean("accentEnabled", Some(true))?,
            unit: o.unit("unit")?,
            supports_hr_acknowledgements: o.boolean("supportsHrAcknowledgements", Some(false))?,
        })
    }
}

impl Wire for GlanceToday {
    fn to_json(&self) -> String {
        W::new().int("v", self.v as i64).opt_int("readinessPercent", self.readiness_percent.map(i64::from))
            .opt_int("loadAdjustmentPercent", self.load_adjustment_percent.map(i64::from))
            .opt_str("nextDayTitle", &self.next_day_title).opt_str("directiveHeadline", &self.directive_headline)
            .opt_str("directiveReason", &self.directive_reason).int("weekSessionsDone", self.week_sessions_done as i64)
            .opt_int("weekSessionsPlanned", self.week_sessions_planned.map(i64::from))
            .opt_str("weekVolumeText", &self.week_volume_text).int("computedAtMs", self.computed_at_ms).end()
    }
    fn from_obj(o: &Obj) -> Option<Self> {
        Some(GlanceToday {
            v: o.int("v", Some(VERSION))?,
            readiness_percent: o.opt_int("readinessPercent")?,
            load_adjustment_percent: o.opt_int("loadAdjustmentPercent")?,
            next_day_title: o.opt_string("nextDayTitle")?,
            directive_headline: o.opt_string("directiveHeadline")?,
            directive_reason: o.opt_string("directiveReason")?,
            week_sessions_done: o.int("weekSessionsDone", Some(0))?,
            week_sessions_planned: o.opt_int("weekSessionsPlanned")?,
            week_volume_text: o.opt_string("weekVolumeText")?,
            computed_at_ms: o.long("computedAtMs", None)?,
        })
    }
}

impl Wire for LogSetCommand {
    fn to_json(&self) -> String {
        W::new().int("v", self.v as i64).str("commandId", &self.command_id).int("sessionId", self.session_id)
            .opt_str("exerciseId", &self.exercise_id).opt_str("weightText", &self.weight_text)
            .opt_int("reps", self.reps.map(i64::from)).boolean("confirmedJump", self.confirmed_jump).end()
    }
    fn from_obj(o: &Obj) -> Option<Self> {
        Some(LogSetCommand {
            v: o.int("v", Some(VERSION))?,
            command_id: o.string("commandId", None)?,
            session_id: o.long("sessionId", None)?,
            exercise_id: o.opt_string("exerciseId")?,
            weight_text: o.opt_string("weightText")?,
            reps: o.opt_int("reps")?,
            confirmed_jump: o.boolean("confirmedJump", Some(false))?,
        })
    }
}

impl Wire for TimerCommand {
    fn to_json(&self) -> String {
        W::new().int("v", self.v as i64).str("commandId", &self.command_id).str("action", self.action.name()).end()
    }
    fn from_obj(o: &Obj) -> Option<Self> {
        // `action` has no default, so an unknown name is not coerced: the payload fails.
        let action = match o.get("action") {
            Some(Json::Str(s)) => TimerAction::from_name(s)?,
            _ => return None,
        };
        Some(TimerCommand { v: o.int("v", Some(VERSION))?, command_id: o.string("commandId", None)?, action })
    }
}

impl Wire for UndoSetCommand {
    fn to_json(&self) -> String {
        W::new().int("v", self.v as i64).str("commandId", &self.command_id).int("sessionId", self.session_id)
            .opt_int("setId", self.set_id).end()
    }
    fn from_obj(o: &Obj) -> Option<Self> {
        Some(UndoSetCommand {
            v: o.int("v", Some(VERSION))?,
            command_id: o.string("commandId", None)?,
            session_id: o.long("sessionId", None)?,
            set_id: o.opt_long("setId")?,
        })
    }
}

impl Wire for SetRpeCommand {
    fn to_json(&self) -> String {
        W::new().int("v", self.v as i64).str("commandId", &self.command_id).int("setId", self.set_id).double("rpe", self.rpe).end()
    }
    fn from_obj(o: &Obj) -> Option<Self> {
        Some(SetRpeCommand {
            v: o.int("v", Some(VERSION))?,
            command_id: o.string("commandId", None)?,
            set_id: o.long("setId", None)?,
            rpe: o.double("rpe", None)?,
        })
    }
}

impl Wire for HrBatch {
    fn to_json(&self) -> String {
        let samples: Vec<String> = self.samples.iter()
            .map(|s| W::new().int("atMs", s.at_ms).int("bpm", s.bpm as i64).end()).collect();
        let w = W::new().int("v", self.v as i64).int("sessionId", self.session_id).raw("samples", &format!("[{}]", samples.join(",")));
        let w = match self.total_kcal {
            Some(k) => w.double("totalKcal", k),
            None => w.null("totalKcal"),
        };
        w.int("sentAtMs", self.sent_at_ms).opt_str("batchId", &self.batch_id).end()
    }
    fn from_obj(o: &Obj) -> Option<Self> {
        let samples = match o.get("samples") {
            Some(Json::Arr(items)) => items.iter().map(|j| match j {
                Json::Obj(s) => Some(HrSample { at_ms: s.long("atMs", None)?, bpm: s.int("bpm", None)? }),
                _ => None,
            }).collect::<Option<Vec<_>>>()?,
            _ => return None,
        };
        Some(HrBatch {
            v: o.int("v", Some(VERSION))?,
            session_id: o.long("sessionId", None)?,
            samples,
            total_kcal: o.opt_double("totalKcal")?,
            sent_at_ms: o.long("sentAtMs", Some(0))?,
            batch_id: o.opt_string("batchId")?,
        })
    }
}

impl Wire for HrBatchAck {
    fn to_json(&self) -> String {
        W::new().int("v", self.v as i64).int("sessionId", self.session_id).str("batchId", &self.batch_id).end()
    }
    fn from_obj(o: &Obj) -> Option<Self> {
        Some(HrBatchAck { v: o.int("v", Some(VERSION))?, session_id: o.long("sessionId", None)?, batch_id: o.string("batchId", None)? })
    }
}

impl Wire for CmdAck {
    fn to_json(&self) -> String {
        W::new().int("v", self.v as i64).str("commandId", &self.command_id).boolean("ok", self.ok)
            .opt_str("reason", &self.reason).boolean("pr", self.pr).boolean("needsConfirm", self.needs_confirm)
            .opt_int("setId", self.set_id).int("atMs", self.at_ms).str("kind", &self.kind).end()
    }
    fn from_obj(o: &Obj) -> Option<Self> {
        Some(CmdAck {
            v: o.int("v", Some(VERSION))?,
            command_id: o.string("commandId", None)?,
            ok: o.boolean("ok", None)?,
            reason: o.opt_string("reason")?,
            pr: o.boolean("pr", Some(false))?,
            needs_confirm: o.boolean("needsConfirm", Some(false))?,
            set_id: o.opt_long("setId")?,
            at_ms: o.long("atMs", None)?,
            kind: o.string("kind", Some(""))?,
        })
    }
}

impl Wire for HapticAck {
    fn to_json(&self) -> String {
        W::new().int("v", self.v as i64).int("timerEndAtMs", self.timer_end_at_ms).int("atMs", self.at_ms).end()
    }
    fn from_obj(o: &Obj) -> Option<Self> {
        Some(HapticAck { v: o.int("v", Some(VERSION))?, timer_end_at_ms: o.long("timerEndAtMs", None)?, at_ms: o.long("atMs", None)? })
    }
}

// ── Reading ───────────────────────────────────────────────────────────────────

/// A parsed JSON value. Numbers and literals keep their text, because kotlinx reads a field by
/// its type from the text (an `Int` takes `1e2` and refuses `1.0`).
#[derive(Clone, Debug, PartialEq)]
pub enum Json {
    Null,
    /// `true` / `false`, and a number, as written.
    Lit(String),
    Str(String),
    Arr(Vec<Json>),
    Obj(Obj),
}

/// An object's members; a key given twice keeps its last value, as kotlinx's decoder does.
#[derive(Clone, Debug, PartialEq, Default)]
pub struct Obj(BTreeMap<String, Json>);

/// Kotlin's `Long` from a numeric literal (kotlinx `consumeNumericLiteral`): an optional sign,
/// digits, an optional exponent that leaves a whole number; no fraction.
fn long_literal(s: &str) -> Option<i64> {
    let (mant, exp) = match s.find(['e', 'E']) {
        Some(i) => (&s[..i], Some(&s[i + 1..])),
        None => (s, None),
    };
    let digits = mant.strip_prefix('-').unwrap_or(mant);
    if digits.is_empty() || !digits.bytes().all(|b| b.is_ascii_digit()) {
        return None;
    }
    match exp {
        None => mant.parse::<i64>().ok(),
        Some(e) => {
            let e: i32 = e.strip_prefix('+').unwrap_or(e).parse().ok()?;
            let v = mant.parse::<f64>().ok()? * 10f64.powi(e);
            (v.fract() == 0.0 && v.abs() <= i64::MAX as f64).then_some(v as i64)
        }
    }
}

impl Obj {
    pub fn get(&self, k: &str) -> Option<&Json> {
        self.0.get(k)
    }

    /// A field kotlinx reads with a default (`Some(d)`) or without (`None`). Absent: the default
    /// or a failure. `null`: the default under `coerceInputValues`, else a failure.
    fn field<T>(&self, k: &str, default: Option<T>, read: impl Fn(&Json) -> Option<T>) -> Option<T> {
        match self.0.get(k) {
            None | Some(Json::Null) => default,
            Some(j) => read(j),
        }
    }

    /// A nullable field (its default is null): absent or `null` is `None`; a failure is `None`
    /// outside.
    fn nullable<T>(&self, k: &str, read: impl Fn(&Json) -> Option<T>) -> Option<Option<T>> {
        match self.0.get(k) {
            None | Some(Json::Null) => Some(None),
            Some(j) => read(j).map(Some),
        }
    }

    fn long(&self, k: &str, default: Option<i64>) -> Option<i64> {
        self.field(k, default, read_long)
    }
    fn int(&self, k: &str, default: Option<i32>) -> Option<i32> {
        self.field(k, default, read_int)
    }
    fn boolean(&self, k: &str, default: Option<bool>) -> Option<bool> {
        self.field(k, default, read_bool)
    }
    fn double(&self, k: &str, default: Option<f64>) -> Option<f64> {
        self.field(k, default, read_double)
    }
    fn string(&self, k: &str, default: Option<&str>) -> Option<String> {
        self.field(k, default.map(String::from), read_string)
    }
    fn opt_string(&self, k: &str) -> Option<Option<String>> {
        self.nullable(k, read_string)
    }
    fn opt_int(&self, k: &str) -> Option<Option<i32>> {
        self.nullable(k, read_int)
    }
    fn opt_long(&self, k: &str) -> Option<Option<i64>> {
        self.nullable(k, read_long)
    }
    fn opt_double(&self, k: &str) -> Option<Option<f64>> {
        self.nullable(k, read_double)
    }
    /// `unit`, defaulting to LB: an unknown name is coerced to the default, as is `null`. Any
    /// other token (a number) fails.
    fn unit(&self, k: &str) -> Option<Unit> {
        match self.0.get(k) {
            None | Some(Json::Null) => Some(Unit::Lb),
            Some(Json::Str(s)) => Some(Unit::from_name(s).unwrap_or(Unit::Lb)),
            Some(_) => None,
        }
    }
}

fn read_long(j: &Json) -> Option<i64> {
    match j {
        Json::Lit(s) | Json::Str(s) => long_literal(s),
        _ => None,
    }
}

fn read_int(j: &Json) -> Option<i32> {
    read_long(j).and_then(|v| i32::try_from(v).ok())
}

/// kotlinx takes a boolean quoted or not, in any case.
fn read_bool(j: &Json) -> Option<bool> {
    match j {
        Json::Lit(s) | Json::Str(s) if s.eq_ignore_ascii_case("true") => Some(true),
        Json::Lit(s) | Json::Str(s) if s.eq_ignore_ascii_case("false") => Some(false),
        _ => None,
    }
}

/// kotlinx reads a `Double` as the literal's text (quoted or not) through `toDouble`, then
/// refuses one that is not finite.
fn read_double(j: &Json) -> Option<f64> {
    let s = match j {
        Json::Lit(s) | Json::Str(s) => s,
        _ => return None,
    };
    if s.eq_ignore_ascii_case("true") || s.eq_ignore_ascii_case("false") {
        return None;
    }
    // Java's `parseDouble` trims and takes `8.`, `.5` and `1e5` as Rust's parser does; its `1d`,
    // `1f` and hex forms are not taken here (no watch writes them).
    let v: f64 = s.trim().parse().ok()?;
    v.is_finite().then_some(v)
}

fn read_string(j: &Json) -> Option<String> {
    match j {
        Json::Str(s) => Some(s.clone()),
        _ => None,
    }
}

/// Parses one JSON value filling the whole text (whitespace around it allowed).
pub fn parse(text: &str) -> Option<Json> {
    let mut p = P { b: text.as_bytes(), i: 0, t: text };
    let v = p.value(0)?;
    p.ws();
    (p.i == p.b.len()).then_some(v)
}

struct P<'a> {
    b: &'a [u8],
    i: usize,
    t: &'a str,
}

impl P<'_> {
    fn ws(&mut self) {
        while self.i < self.b.len() && matches!(self.b[self.i], b' ' | b'\t' | b'\n' | b'\r') {
            self.i += 1;
        }
    }
    fn value(&mut self, depth: u32) -> Option<Json> {
        if depth > 64 {
            return None;
        }
        self.ws();
        match *self.b.get(self.i)? {
            b'{' => {
                self.i += 1;
                let mut m = BTreeMap::new();
                self.ws();
                if self.b.get(self.i) == Some(&b'}') {
                    self.i += 1;
                    return Some(Json::Obj(Obj(m)));
                }
                loop {
                    self.ws();
                    let Json::Str(k) = self.string()? else { return None };
                    self.ws();
                    if self.b.get(self.i) != Some(&b':') {
                        return None;
                    }
                    self.i += 1;
                    let v = self.value(depth + 1)?;
                    m.insert(k, v);
                    self.ws();
                    match self.b.get(self.i)? {
                        b',' => self.i += 1,
                        b'}' => {
                            self.i += 1;
                            return Some(Json::Obj(Obj(m)));
                        }
                        _ => return None,
                    }
                }
            }
            b'[' => {
                self.i += 1;
                let mut a = Vec::new();
                self.ws();
                if self.b.get(self.i) == Some(&b']') {
                    self.i += 1;
                    return Some(Json::Arr(a));
                }
                loop {
                    a.push(self.value(depth + 1)?);
                    self.ws();
                    match self.b.get(self.i)? {
                        b',' => self.i += 1,
                        b']' => {
                            self.i += 1;
                            return Some(Json::Arr(a));
                        }
                        _ => return None,
                    }
                }
            }
            b'"' => self.string(),
            _ => {
                let start = self.i;
                while self.i < self.b.len() && !matches!(self.b[self.i], b',' | b'}' | b']' | b':' | b' ' | b'\t' | b'\n' | b'\r' | b'"' | b'{' | b'[') {
                    self.i += 1;
                }
                // kotlinx's lexer takes any run of other characters as a literal; whether it is
                // a number, a boolean or nothing is decided when a field reads it, and an unknown
                // key's literal is skipped whatever it holds.
                let lit = &self.t[start..self.i];
                match lit {
                    "" => None,
                    "null" => Some(Json::Null),
                    _ => Some(Json::Lit(lit.into())),
                }
            }
        }
    }
    fn string(&mut self) -> Option<Json> {
        if self.b.get(self.i) != Some(&b'"') {
            return None;
        }
        self.i += 1;
        let mut out = String::new();
        let mut run = self.i;
        loop {
            match *self.b.get(self.i)? {
                b'"' => {
                    out.push_str(&self.t[run..self.i]);
                    self.i += 1;
                    return Some(Json::Str(out));
                }
                b'\\' => {
                    out.push_str(&self.t[run..self.i]);
                    self.i += 1;
                    let c = *self.b.get(self.i)?;
                    self.i += 1;
                    match c {
                        b'"' => out.push('"'),
                        b'\\' => out.push('\\'),
                        b'/' => out.push('/'),
                        b'b' => out.push('\u{8}'),
                        b'f' => out.push('\u{c}'),
                        b'n' => out.push('\n'),
                        b'r' => out.push('\r'),
                        b't' => out.push('\t'),
                        b'u' => {
                            let hex = self.t.get(self.i..self.i + 4)?;
                            let mut cp = u32::from_str_radix(hex, 16).ok()?;
                            self.i += 4;
                            if (0xD800..0xDC00).contains(&cp) && self.t.get(self.i..self.i + 2) == Some("\\u") {
                                let lo = u32::from_str_radix(self.t.get(self.i + 2..self.i + 6)?, 16).ok()?;
                                if (0xDC00..0xE000).contains(&lo) {
                                    cp = 0x10000 + ((cp - 0xD800) << 10) + (lo - 0xDC00);
                                    self.i += 6;
                                }
                            }
                            out.push(char::from_u32(cp).unwrap_or('\u{FFFD}'));
                        }
                        _ => return None,
                    }
                    run = self.i;
                }
                _ => self.i += 1,
            }
        }
    }
}

#[cfg(test)]
mod parity;
#[cfg(test)]
mod tests;
