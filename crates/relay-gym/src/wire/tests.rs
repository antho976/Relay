// `WearCodecTest`, `LoadAdjustmentTest` and `WeightStepsTest` (shared/src/test), ported.

use super::*;

fn session() -> SessionLive {
    SessionLive {
        exercise_id: Some("row_barbell".into()), exercise_name: Some("Barbell Row".into()), exercise_index: 2, exercise_count: 5,
        set_index: 3, set_total: 4, target_weight_text: Some("185 lb".into()), target_reps_text: Some("8-12".into()), logged_sets: 2,
        last_set_was_pr: true, unit: Unit::Kg, weight_step: 2.5,
        ..SessionLive::new(42, "Pull B", 1_000_000)
    }
}

fn round_trip<T: Wire + PartialEq + Clone + std::fmt::Debug>(t: &T) {
    assert_eq!(decode::<T>(&t.encode()), Decoded::Ok(t.clone()));
}

#[test]
fn every_dto_round_trips() {
    round_trip(&session());
    round_trip(&TimerState { v: VERSION, end_at_ms: 99_000, total_seconds: 150, paused: true, paused_remaining_seconds: 42, published_at_ms: 0 });
    round_trip(&Config { accent_hex: "#3D4F73".into(), accent_enabled: false, unit: Unit::St, ..Config::default() });
    round_trip(&GlanceToday { readiness_percent: Some(82), next_day_title: Some("Push A".into()), week_sessions_done: 2, week_sessions_planned: Some(4), week_volume_text: Some("12.4k lb".into()), ..GlanceToday::new(5) });
    round_trip(&LogSetCommand { v: VERSION, command_id: "c-1".into(), session_id: 42, exercise_id: Some("row_barbell".into()), weight_text: Some("187.5".into()), reps: Some(9), confirmed_jump: false });
    round_trip(&TimerCommand { v: VERSION, command_id: "c-2".into(), action: TimerAction::Add30 });
    round_trip(&UndoSetCommand { v: VERSION, command_id: "c-3".into(), session_id: 42, set_id: None });
    round_trip(&HrBatch { v: VERSION, session_id: 42, samples: vec![HrSample { at_ms: 1, bpm: 120 }, HrSample { at_ms: 6, bpm: 131 }], total_kcal: None, sent_at_ms: 0, batch_id: None });
    round_trip(&CmdAck { reason: Some("stale session".into()), ..CmdAck::new("c-1", false, 9) });
    round_trip(&HapticAck { v: VERSION, timer_end_at_ms: 99_000, at_ms: 10 });
}

#[test]
fn enum_constants_have_fixed_wire_strings() {
    assert_eq!(TimerCommand { v: VERSION, command_id: "c-2".into(), action: TimerAction::Add30 }.to_json(), r##"{"v":1,"commandId":"c-2","action":"ADD_30"}"##);
    assert_eq!(
        Config { accent_hex: "#3D4F73".into(), accent_enabled: false, unit: Unit::St, ..Config::default() }.to_json(),
        r##"{"v":1,"accentHex":"#3D4F73","accentEnabled":false,"unit":"ST","supportsHrAcknowledgements":false}"##
    );
}

#[test]
fn an_unknown_enum_constant_falls_back_to_the_field_default() {
    let payload = r##"{"v":1,"sessionId":7,"dayTitle":"Push","exerciseName":"Bench","startedAtMs":1000,"unit":"G"}"##;
    assert_eq!(decode::<SessionLive>(payload.as_bytes()).ok().unwrap().unit, Unit::Lb);
}

#[test]
fn a_command_id_is_readable_from_a_newer_body() {
    let newer = r##"{"v":99,"commandId":"c-9","sessionId":1,"reps":5,"somethingNew":true}"##;
    assert_eq!(probe_command_id(newer.as_bytes()).as_deref(), Some("c-9"));
    assert_eq!(decode::<LogSetCommand>(newer.as_bytes()), Decoded::NewerVersion);
}

#[test]
fn a_newer_version_is_newer_not_invalid() {
    let s = SessionLive { v: VERSION + 1, ..session() };
    assert_eq!(decode::<SessionLive>(&s.encode()), Decoded::NewerVersion);
}

#[test]
fn unknown_extra_fields_are_ignored() {
    let with_extra = r##"{"v":1,"commandId":"c-9","sessionId":7,"futureField":"x"}"##;
    assert_eq!(decode::<UndoSetCommand>(with_extra.as_bytes()), Decoded::Ok(UndoSetCommand { v: 1, command_id: "c-9".into(), session_id: 7, set_id: None }));
}

#[test]
fn corrupt_and_wrong_shape_payloads_are_invalid() {
    assert_eq!(decode::<SessionLive>(b"not json"), Decoded::Invalid);
    assert_eq!(decode::<SessionLive>(br##"{"no":"stamp"}"##), Decoded::Invalid);
    assert_eq!(decode::<SessionLive>(&[0, 0xFF, 4]), Decoded::Invalid);
    let timer = TimerState { v: VERSION, end_at_ms: 1, total_seconds: 60, paused: false, paused_remaining_seconds: 0, published_at_ms: 0 };
    assert_eq!(decode::<LogSetCommand>(&timer.encode()), Decoded::Invalid);
}

#[test]
fn an_ack_without_kind_decodes_with_a_blank_kind() {
    let legacy = r##"{"v":1,"commandId":"c-1","ok":true,"pr":false,"needsConfirm":false,"setId":77,"atMs":5}"##;
    let ack = decode::<CmdAck>(legacy.as_bytes()).ok().unwrap();
    assert_eq!((ack.kind.as_str(), ack.set_id), ("", Some(77)));
    let future = r##"{"v":1,"commandId":"c-3","ok":true,"atMs":9,"kind":"log-set","somethingNew":"x"}"##;
    assert_eq!(decode::<CmdAck>(future.as_bytes()).ok().unwrap().kind, CmdAck::KIND_LOG_SET);
}

#[test]
fn load_adjustment_reads_the_new_field_then_the_legacy_one_within_five() {
    let g = |legacy, new| GlanceToday { readiness_percent: legacy, load_adjustment_percent: new, ..GlanceToday::new(1) };
    assert_eq!(g(Some(3), None).load_adjustment(), Some(3));
    assert_eq!(g(Some(3), Some(-2)).load_adjustment(), Some(-2));
    assert_eq!(g(Some(82), None).load_adjustment(), None);
    assert_eq!(load_adjustment_text(None), "–");
    assert_eq!(load_adjustment_text(Some(2)), "+2%");
    assert_eq!(load_adjustment_text(Some(-3)), "-3%");
    assert_eq!(load_adjustment_text(Some(0)), "0%");
}

#[test]
fn the_kotlin_step_table() {
    assert_eq!(weight_step(Unit::Lb, false), 5.0);
    assert_eq!(weight_step(Unit::Kg, false), 2.5);
    assert_eq!(weight_step(Unit::St, false), 0.5);
    assert_eq!(weight_step(Unit::Kg, true), 0.5);
}

#[test]
fn doubles_as_java_writes_them() {
    for (d, s) in [(5.0, "5.0"), (187.5, "187.5"), (0.001, "0.001"), (0.0005, "5.0E-4"), (1e7, "1.0E7"), (1.5e7, "1.5E7"), (-42.25, "-42.25"), (-0.0, "-0.0"), (123456.789, "123456.789"), (1e12, "1.0E12")] {
        assert_eq!(java_double(d), s);
    }
}

#[test]
fn ack_paths_are_per_command() {
    assert_eq!(ack_path("abc"), "/cmd/ack/abc");
}
