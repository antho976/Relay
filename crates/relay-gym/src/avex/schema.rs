//! `avex.db`'s migrations (apps/avex/docs/RS_STORE.md, sections 2 and 4). Append only: an entry
//! is never edited once shipped, every earlier version must stay openable, and a new synced table
//! brings its own seq index and triggers in the same entry, written out as these are.

/// The tables sync carries row by row: each has `uid`, `updated_at`, `deleted`, `seq`, the two seq
/// triggers and the seq index. `settings` and `tombstones` are numbered too, keyed differently;
/// `workout_draft` is local and never synced.
pub const SYNCED_TABLES: [&str; 24] = [
    "program", "program_day", "program_slot", "warmup_item", "session", "session_segment", "logged_exercise", "logged_set",
    "rest_event", "hr_sample", "exercise_pref", "dumbbell", "bodyweight", "body_metric", "checkin", "rest_day", "injury",
    "vacation", "cardio", "coach_pass", "coach_change", "training_block", "photo", "lesson_event",
];

pub(crate) const MIGRATIONS: &[&str] = &[r#"
CREATE TABLE sync_counter (n INTEGER NOT NULL); INSERT INTO sync_counter (n) VALUES (0);
CREATE TABLE tombstones (tbl TEXT NOT NULL, uid TEXT NOT NULL, updated_at INTEGER NOT NULL, seq INTEGER NOT NULL DEFAULT 0, PRIMARY KEY (tbl, uid));
-- Key/value, the shape of money's settings after its migration 2; its seq triggers are keyed on `key`.
CREATE TABLE settings (key TEXT PRIMARY KEY, value TEXT NOT NULL, updated_at INTEGER NOT NULL DEFAULT 0, seq INTEGER NOT NULL DEFAULT 0);

-- The generated program. One row per generation; active = 1 on exactly one. Old ones are kept so a
-- deload regenerate or "revert forward" can go back. NEW (Kotlin kept inputs in DataStore).
CREATE TABLE program (
    id INTEGER PRIMARY KEY, uid TEXT NOT NULL UNIQUE,
    created_at INTEGER NOT NULL,          -- ms
    seed INTEGER NOT NULL,                -- program_generation_seed
    days_per_week INTEGER NOT NULL, goal TEXT NOT NULL, experience TEXT NOT NULL, emphasis TEXT NOT NULL,
    session_minutes INTEGER,              -- null = "Any"
    deload INTEGER NOT NULL DEFAULT 0,    -- made at 55% for a deload week
    params TEXT NOT NULL,                 -- JSON of generator::GenerationParams + Preferences used (problem areas, priority/skip/light muscles, pinned, avoid, volume_bias, personal_caps, liked, disliked, recent)
    active INTEGER NOT NULL DEFAULT 0,
    updated_at INTEGER NOT NULL, deleted INTEGER NOT NULL DEFAULT 0, seq INTEGER NOT NULL DEFAULT 0);
-- Room program_day. Kept: position, name, word, accent_hex, archetype. Room's text id becomes day_key.
CREATE TABLE program_day (
    id INTEGER PRIMARY KEY, uid TEXT NOT NULL UNIQUE, program_id INTEGER NOT NULL,
    day_key TEXT NOT NULL,                -- what session.day_key holds (Kotlin program_day.id)
    position INTEGER NOT NULL, name TEXT NOT NULL, word TEXT NOT NULL, accent_hex TEXT NOT NULL, archetype TEXT NOT NULL,
    weekday INTEGER,                      -- NEW: 1=Mon..7, the day it falls on (from schedule_weekly)
    updated_at INTEGER NOT NULL, deleted INTEGER NOT NULL DEFAULT 0, seq INTEGER NOT NULL DEFAULT 0);
CREATE INDEX program_day_program ON program_day (program_id, position);
-- Room program_slot with program_customization folded in (overrides applied at import).
CREATE TABLE program_slot (
    id INTEGER PRIMARY KEY, uid TEXT NOT NULL UNIQUE, day_id INTEGER NOT NULL,
    slot_key TEXT NOT NULL,               -- Room program_slot.id; logged_exercise.slot_key points here
    position INTEGER NOT NULL, exercise_id TEXT NOT NULL,   -- library id
    sets INTEGER NOT NULL, reps TEXT NOT NULL,             -- "8-12"
    source TEXT NOT NULL DEFAULT 'coach', -- OverlaySource: 'user' | 'coach'
    locked INTEGER NOT NULL DEFAULT 0,    -- NEW: "keep it" swap; the coach leaves this slot alone
    cue TEXT NOT NULL DEFAULT '',         -- NEW: prescribed technique ("3 second lowering", one side)
    updated_at INTEGER NOT NULL, deleted INTEGER NOT NULL DEFAULT 0, seq INTEGER NOT NULL DEFAULT 0);
CREATE INDEX program_slot_day ON program_slot (day_id, position);
-- Room warmup_routine_item (the day's prep drills).
CREATE TABLE warmup_item (
    id INTEGER PRIMARY KEY, uid TEXT NOT NULL UNIQUE, day_key TEXT NOT NULL, label TEXT NOT NULL,
    position INTEGER NOT NULL, duration_hint TEXT NOT NULL DEFAULT '',
    updated_at INTEGER NOT NULL, deleted INTEGER NOT NULL DEFAULT 0, seq INTEGER NOT NULL DEFAULT 0);

-- Room session. Active workout = finished_at IS NULL (at most one, enforced in write.rs as Kotlin's
-- SessionDao.getActiveSession does).
CREATE TABLE session (
    id INTEGER PRIMARY KEY,               -- Kotlin id kept on import (export "id")
    uid TEXT NOT NULL UNIQUE,
    day_key TEXT NOT NULL,
    started_at INTEGER NOT NULL, finished_at INTEGER,
    active_seconds INTEGER NOT NULL DEFAULT 0,      -- sum of segments, stamped at finish
    total_volume_lb REAL NOT NULL DEFAULT 0,        -- denormalised at finish (lb x reps)
    pr_count INTEGER NOT NULL DEFAULT 0, set_count INTEGER NOT NULL DEFAULT 0,
    session_type TEXT NOT NULL DEFAULT 'normal',    -- normal|deload|first_back (test/technique dead)
    intensity TEXT NOT NULL DEFAULT 'normal',       -- light|normal|hard
    is_untracked INTEGER NOT NULL DEFAULT 0,
    journal TEXT NOT NULL DEFAULT '',               -- session note
    tags TEXT NOT NULL DEFAULT '',                  -- kept for export; no control in RS
    deload_marked_here INTEGER NOT NULL DEFAULT 0,
    updated_at INTEGER NOT NULL, deleted INTEGER NOT NULL DEFAULT 0, seq INTEGER NOT NULL DEFAULT 0);
CREATE INDEX session_started ON session (started_at);
CREATE INDEX session_day_finished ON session (day_key, finished_at);
CREATE INDEX session_active ON session (finished_at) WHERE finished_at IS NULL;
-- Room session_segment (sittings; active_seconds and "Resume later").
CREATE TABLE session_segment (
    id INTEGER PRIMARY KEY, uid TEXT NOT NULL UNIQUE, session_id INTEGER NOT NULL,
    started_at INTEGER NOT NULL, ended_at INTEGER, last_seen_at INTEGER,
    updated_at INTEGER NOT NULL, deleted INTEGER NOT NULL DEFAULT 0, seq INTEGER NOT NULL DEFAULT 0);
CREATE INDEX session_segment_session ON session_segment (session_id);
-- Room logged_exercise.
CREATE TABLE logged_exercise (
    id INTEGER PRIMARY KEY, uid TEXT NOT NULL UNIQUE, session_id INTEGER NOT NULL,
    exercise_id TEXT NOT NULL,            -- what was performed (library id, or a legacy id from history)
    slot_key TEXT,                        -- Room slot_id: the plan slot, null when not swapped
    name TEXT NOT NULL,                   -- NEW: display name snapshot (export "name"; legacy ids outside the 58)
    unit TEXT NOT NULL,                   -- NEW: db|wt|plates|bw snapshot (Room swapped_unit or library)
    order_index INTEGER NOT NULL,
    difficulty TEXT,                      -- EffortRating code: easy|just-right|hard|brutal
    hit_full_target INTEGER NOT NULL DEFAULT 0,
    was_pr INTEGER NOT NULL DEFAULT 0,    -- recomputed, = any set is_pr
    skipped INTEGER NOT NULL DEFAULT 0, note TEXT NOT NULL DEFAULT '', superset_group TEXT,
    updated_at INTEGER NOT NULL, deleted INTEGER NOT NULL DEFAULT 0, seq INTEGER NOT NULL DEFAULT 0);
CREATE INDEX logged_exercise_session ON logged_exercise (session_id, order_index);
CREATE INDEX logged_exercise_lift ON logged_exercise (exercise_id, session_id);
-- Room logged_set.
CREATE TABLE logged_set (
    id INTEGER PRIMARY KEY, uid TEXT NOT NULL UNIQUE,  -- uid = the watch's set id, so a resend is a no-op
    logged_exercise_id INTEGER NOT NULL, set_index INTEGER NOT NULL,
    weight_text TEXT NOT NULL,            -- notation in lb ("20", "5 plates", "BW")
    weight_lb REAL,                       -- total lb the rules read; per dumbbell for db; null = bodyweight
    plates REAL,                          -- NEW: plate count as logged, plates unit only
    reps INTEGER NOT NULL,
    rpe REAL,                             -- 6..10 in halves
    to_failure INTEGER NOT NULL DEFAULT 0,
    difficulty_tag TEXT,                  -- easy|hard
    set_type TEXT,                        -- null|warmup|drop|myo|rest_pause|negative|... (history; RS writes null|warmup)
    duration_seconds INTEGER,             -- timed hold
    is_assisted INTEGER NOT NULL DEFAULT 0, is_amrap INTEGER NOT NULL DEFAULT 0, drop_annotation TEXT,
    completed_at INTEGER NOT NULL,
    is_pr INTEGER NOT NULL DEFAULT 0,     -- NEW: recomputed by crate::records::pr_flags
    updated_at INTEGER NOT NULL, deleted INTEGER NOT NULL DEFAULT 0, seq INTEGER NOT NULL DEFAULT 0);
CREATE INDEX logged_set_exercise ON logged_set (logged_exercise_id, set_index);
-- Room rest_event (the rest rule bends toward real rests after 8).
CREATE TABLE rest_event (
    id INTEGER PRIMARY KEY, uid TEXT NOT NULL UNIQUE, session_id INTEGER NOT NULL, exercise_id TEXT NOT NULL,
    set_index INTEGER NOT NULL, planned_seconds INTEGER NOT NULL, realized_seconds INTEGER NOT NULL,
    ended_by TEXT NOT NULL, seconds_added INTEGER NOT NULL, logged_at INTEGER NOT NULL,
    updated_at INTEGER NOT NULL, deleted INTEGER NOT NULL DEFAULT 0, seq INTEGER NOT NULL DEFAULT 0);
CREATE INDEX rest_event_exercise ON rest_event (exercise_id, logged_at);
-- Room session_hr_sample. uid derived 'hr:<session uid>:<at_ms>'.
CREATE TABLE hr_sample (
    id INTEGER PRIMARY KEY, uid TEXT NOT NULL UNIQUE, session_id INTEGER NOT NULL, at_ms INTEGER NOT NULL, bpm INTEGER NOT NULL,
    updated_at INTEGER NOT NULL, deleted INTEGER NOT NULL DEFAULT 0, seq INTEGER NOT NULL DEFAULT 0);
CREATE INDEX hr_sample_session ON hr_sample (session_id, at_ms);

-- The in-progress workout's screen state. LOCAL ONLY: no uid/seq, never synced, cleared at finish.
-- Replaces DataStore rest_timer_end_at / rest_timer_total / rest_timer_paused_remaining.
CREATE TABLE workout_draft (
    session_id INTEGER PRIMARY KEY, open_exercise INTEGER, rest_ends_at INTEGER, rest_total INTEGER,
    rest_paused_remaining INTEGER, warmup_done TEXT NOT NULL DEFAULT '[]', minutes_left INTEGER,
    today_swaps TEXT NOT NULL DEFAULT '{}', updated_at INTEGER NOT NULL);

-- Per movement. From exercise_customization + DataStore liked/disliked/pinned sets. uid 'ex:<exercise_id>'.
CREATE TABLE exercise_pref (
    id INTEGER PRIMARY KEY, uid TEXT NOT NULL UNIQUE, exercise_id TEXT NOT NULL UNIQUE,
    rest_seconds INTEGER,                 -- "always rest this long"; null = rule
    liking TEXT,                          -- 'liked' | 'disliked' | null
    pinned INTEGER NOT NULL DEFAULT 0,    -- generator `pinned`
    pinned_note TEXT NOT NULL DEFAULT '', -- cue in the card header
    note TEXT NOT NULL DEFAULT '',        -- NEW: standing note on the lift
    updated_at INTEGER NOT NULL, deleted INTEGER NOT NULL DEFAULT 0, seq INTEGER NOT NULL DEFAULT 0);
-- Gear. NEW. uid 'db:<lb>'. Plate weight and stack size are settings keys.
CREATE TABLE dumbbell (
    id INTEGER PRIMARY KEY, uid TEXT NOT NULL UNIQUE, weight_lb REAL NOT NULL UNIQUE, pairs INTEGER NOT NULL DEFAULT 1,
    updated_at INTEGER NOT NULL, deleted INTEGER NOT NULL DEFAULT 0, seq INTEGER NOT NULL DEFAULT 0);

-- Room bodyweight_entry. uid 'bw:<date>'.
CREATE TABLE bodyweight (
    id INTEGER PRIMARY KEY, uid TEXT NOT NULL UNIQUE, date TEXT NOT NULL UNIQUE, weight_lb REAL NOT NULL,
    recorded_at INTEGER NOT NULL, note TEXT NOT NULL DEFAULT '', source TEXT NOT NULL DEFAULT 'manual',  -- NEW source: manual|health_connect
    updated_at INTEGER NOT NULL, deleted INTEGER NOT NULL DEFAULT 0, seq INTEGER NOT NULL DEFAULT 0);
-- Room body_fat (percent), lean_mass (lb), body_measurement (cm, Kotlin canonical) in one table.
-- uid '<kind>:<date>'. kind = 'body_fat' | 'lean_mass' | measurement type code as Kotlin stores it.
CREATE TABLE body_metric (
    id INTEGER PRIMARY KEY, uid TEXT NOT NULL UNIQUE, kind TEXT NOT NULL, date TEXT NOT NULL, value REAL NOT NULL,
    recorded_at INTEGER NOT NULL, source TEXT NOT NULL DEFAULT 'manual',
    updated_at INTEGER NOT NULL, deleted INTEGER NOT NULL DEFAULT 0, seq INTEGER NOT NULL DEFAULT 0, UNIQUE (kind, date));
-- Room checkin_entry. uid 'ci:<date>'.
CREATE TABLE checkin (
    id INTEGER PRIMARY KEY, uid TEXT NOT NULL UNIQUE, date TEXT NOT NULL UNIQUE,
    sleep_quality INTEGER, soreness INTEGER, stress INTEGER, motivation INTEGER,
    sick INTEGER NOT NULL DEFAULT 0, sore_muscles TEXT NOT NULL DEFAULT '', skipped INTEGER NOT NULL DEFAULT 0, recorded_at INTEGER NOT NULL,
    updated_at INTEGER NOT NULL, deleted INTEGER NOT NULL DEFAULT 0, seq INTEGER NOT NULL DEFAULT 0);
-- Room rest_day_entry (sick/sore flags the coach reads). uid 'rd:<date>'.
CREATE TABLE rest_day (id INTEGER PRIMARY KEY, uid TEXT NOT NULL UNIQUE, date TEXT NOT NULL UNIQUE, type TEXT NOT NULL, note TEXT NOT NULL DEFAULT '',
    updated_at INTEGER NOT NULL, deleted INTEGER NOT NULL DEFAULT 0, seq INTEGER NOT NULL DEFAULT 0);
-- Room injury_restriction, vacation_period: unchanged columns.
CREATE TABLE injury (id INTEGER PRIMARY KEY, uid TEXT NOT NULL UNIQUE, scope TEXT NOT NULL, target_key TEXT NOT NULL, note TEXT NOT NULL DEFAULT '',
    started_at INTEGER NOT NULL, cleared_at INTEGER, updated_at INTEGER NOT NULL, deleted INTEGER NOT NULL DEFAULT 0, seq INTEGER NOT NULL DEFAULT 0);
CREATE TABLE vacation (id INTEGER PRIMARY KEY, uid TEXT NOT NULL UNIQUE, start_date TEXT NOT NULL, end_date TEXT NOT NULL, label TEXT NOT NULL DEFAULT '',
    updated_at INTEGER NOT NULL, deleted INTEGER NOT NULL DEFAULT 0, seq INTEGER NOT NULL DEFAULT 0);
-- Room cardio_entry: same columns. distance_km and elevation_m stay Kotlin's canonical metric.
CREATE TABLE cardio (
    id INTEGER PRIMARY KEY, uid TEXT NOT NULL UNIQUE, date INTEGER NOT NULL,  -- ms
    type TEXT NOT NULL, duration_min INTEGER NOT NULL, distance_km REAL, effort TEXT, rest_reason TEXT, note TEXT,
    interval_count INTEGER, hr_zone TEXT, incline_pct REAL, laps INTEGER, elevation_m REAL, conditions TEXT,
    planned_uid TEXT,                     -- NEW: the planned session it fulfilled (stage 5)
    source TEXT NOT NULL DEFAULT 'manual',-- NEW: manual|health_connect (stage 9)
    updated_at INTEGER NOT NULL, deleted INTEGER NOT NULL DEFAULT 0, seq INTEGER NOT NULL DEFAULT 0);
CREATE INDEX cardio_date ON cardio (date);

-- Room coach_pass. uid 'pass:<week_id>'.
CREATE TABLE coach_pass (id INTEGER PRIMARY KEY, uid TEXT NOT NULL UNIQUE, week_id TEXT NOT NULL UNIQUE, ran_at INTEGER NOT NULL,
    status TEXT NOT NULL, hold_reason TEXT,
    report TEXT,                          -- NEW: the week's report figures as JSON (stage 3 defines the shape)
    updated_at INTEGER NOT NULL, deleted INTEGER NOT NULL DEFAULT 0, seq INTEGER NOT NULL DEFAULT 0);
-- Room coach_decision.
CREATE TABLE coach_change (
    id INTEGER PRIMARY KEY, uid TEXT NOT NULL UNIQUE, week_id TEXT NOT NULL,
    scope TEXT NOT NULL DEFAULT 'week', scope_key TEXT NOT NULL DEFAULT '',
    type TEXT NOT NULL,                   -- deload|swap|rep_shift|weight_nudge|volume_up|volume_down|revert (+ RS: band_up, harder_variant, tempo, gear_advice)
    target_key TEXT NOT NULL, target_name TEXT NOT NULL, day_key TEXT NOT NULL DEFAULT '',
    summary TEXT NOT NULL, reason TEXT NOT NULL,
    evidence TEXT NOT NULL DEFAULT '{}',  -- NEW: the readings behind it, JSON
    payload TEXT, status TEXT NOT NULL,   -- RS writes applied|reverted; history may hold shadow|proposed|skipped
    applied_at INTEGER, watch_until INTEGER,        -- NEW: applied_at + 14 d
    outcome TEXT NOT NULL DEFAULT 'pending',        -- pending|ok|failed|not_followed
    outcome_at INTEGER,                   -- NEW
    undo_data TEXT, undo_expires_at INTEGER, lesson_id TEXT,
    updated_at INTEGER NOT NULL, deleted INTEGER NOT NULL DEFAULT 0, seq INTEGER NOT NULL DEFAULT 0);
CREATE INDEX coach_change_week ON coach_change (week_id);
-- Room training_block, focus_goal_id dropped.
CREATE TABLE training_block (id INTEGER PRIMARY KEY, uid TEXT NOT NULL UNIQUE, phase TEXT NOT NULL, week_index INTEGER NOT NULL,
    planned_weeks INTEGER NOT NULL, intent TEXT NOT NULL DEFAULT '', started_at INTEGER NOT NULL, last_advanced_week TEXT NOT NULL DEFAULT '',
    ended_at INTEGER, updated_at INTEGER NOT NULL, deleted INTEGER NOT NULL DEFAULT 0, seq INTEGER NOT NULL DEFAULT 0);

-- Progress photos: index rows; the files sit in <data>/photos/. From progress_photos/index.json. uid 'ph:<file_name>'.
CREATE TABLE photo (id INTEGER PRIMARY KEY, uid TEXT NOT NULL UNIQUE, file_name TEXT NOT NULL UNIQUE, taken_at INTEGER NOT NULL,
    title TEXT NOT NULL DEFAULT '', note TEXT NOT NULL DEFAULT '', pose TEXT NOT NULL DEFAULT '', weight_lb REAL,
    updated_at INTEGER NOT NULL, deleted INTEGER NOT NULL DEFAULT 0, seq INTEGER NOT NULL DEFAULT 0);
-- Room lesson_event (Academy "opened/finished").
CREATE TABLE lesson_event (id INTEGER PRIMARY KEY, uid TEXT NOT NULL UNIQUE, lesson_id TEXT NOT NULL, kind TEXT NOT NULL, at_ms INTEGER NOT NULL,
    updated_at INTEGER NOT NULL, deleted INTEGER NOT NULL DEFAULT 0, seq INTEGER NOT NULL DEFAULT 0);
-- Sync (docs/MONEY.md): every change takes the next number from one counter.
CREATE INDEX program_seq ON program (seq);
CREATE TRIGGER program_seq_insert AFTER INSERT ON program BEGIN
    UPDATE sync_counter SET n = n + 1; UPDATE program SET seq = (SELECT n FROM sync_counter) WHERE id = NEW.id; END;
CREATE TRIGGER program_seq_update AFTER UPDATE ON program WHEN NEW.seq = OLD.seq BEGIN
    UPDATE sync_counter SET n = n + 1; UPDATE program SET seq = (SELECT n FROM sync_counter) WHERE id = NEW.id; END;
CREATE INDEX program_day_seq ON program_day (seq);
CREATE TRIGGER program_day_seq_insert AFTER INSERT ON program_day BEGIN
    UPDATE sync_counter SET n = n + 1; UPDATE program_day SET seq = (SELECT n FROM sync_counter) WHERE id = NEW.id; END;
CREATE TRIGGER program_day_seq_update AFTER UPDATE ON program_day WHEN NEW.seq = OLD.seq BEGIN
    UPDATE sync_counter SET n = n + 1; UPDATE program_day SET seq = (SELECT n FROM sync_counter) WHERE id = NEW.id; END;
CREATE INDEX program_slot_seq ON program_slot (seq);
CREATE TRIGGER program_slot_seq_insert AFTER INSERT ON program_slot BEGIN
    UPDATE sync_counter SET n = n + 1; UPDATE program_slot SET seq = (SELECT n FROM sync_counter) WHERE id = NEW.id; END;
CREATE TRIGGER program_slot_seq_update AFTER UPDATE ON program_slot WHEN NEW.seq = OLD.seq BEGIN
    UPDATE sync_counter SET n = n + 1; UPDATE program_slot SET seq = (SELECT n FROM sync_counter) WHERE id = NEW.id; END;
CREATE INDEX warmup_item_seq ON warmup_item (seq);
CREATE TRIGGER warmup_item_seq_insert AFTER INSERT ON warmup_item BEGIN
    UPDATE sync_counter SET n = n + 1; UPDATE warmup_item SET seq = (SELECT n FROM sync_counter) WHERE id = NEW.id; END;
CREATE TRIGGER warmup_item_seq_update AFTER UPDATE ON warmup_item WHEN NEW.seq = OLD.seq BEGIN
    UPDATE sync_counter SET n = n + 1; UPDATE warmup_item SET seq = (SELECT n FROM sync_counter) WHERE id = NEW.id; END;
CREATE INDEX session_seq ON session (seq);
CREATE TRIGGER session_seq_insert AFTER INSERT ON session BEGIN
    UPDATE sync_counter SET n = n + 1; UPDATE session SET seq = (SELECT n FROM sync_counter) WHERE id = NEW.id; END;
CREATE TRIGGER session_seq_update AFTER UPDATE ON session WHEN NEW.seq = OLD.seq BEGIN
    UPDATE sync_counter SET n = n + 1; UPDATE session SET seq = (SELECT n FROM sync_counter) WHERE id = NEW.id; END;
CREATE INDEX session_segment_seq ON session_segment (seq);
CREATE TRIGGER session_segment_seq_insert AFTER INSERT ON session_segment BEGIN
    UPDATE sync_counter SET n = n + 1; UPDATE session_segment SET seq = (SELECT n FROM sync_counter) WHERE id = NEW.id; END;
CREATE TRIGGER session_segment_seq_update AFTER UPDATE ON session_segment WHEN NEW.seq = OLD.seq BEGIN
    UPDATE sync_counter SET n = n + 1; UPDATE session_segment SET seq = (SELECT n FROM sync_counter) WHERE id = NEW.id; END;
CREATE INDEX logged_exercise_seq ON logged_exercise (seq);
CREATE TRIGGER logged_exercise_seq_insert AFTER INSERT ON logged_exercise BEGIN
    UPDATE sync_counter SET n = n + 1; UPDATE logged_exercise SET seq = (SELECT n FROM sync_counter) WHERE id = NEW.id; END;
CREATE TRIGGER logged_exercise_seq_update AFTER UPDATE ON logged_exercise WHEN NEW.seq = OLD.seq BEGIN
    UPDATE sync_counter SET n = n + 1; UPDATE logged_exercise SET seq = (SELECT n FROM sync_counter) WHERE id = NEW.id; END;
CREATE INDEX logged_set_seq ON logged_set (seq);
CREATE TRIGGER logged_set_seq_insert AFTER INSERT ON logged_set BEGIN
    UPDATE sync_counter SET n = n + 1; UPDATE logged_set SET seq = (SELECT n FROM sync_counter) WHERE id = NEW.id; END;
CREATE TRIGGER logged_set_seq_update AFTER UPDATE ON logged_set WHEN NEW.seq = OLD.seq BEGIN
    UPDATE sync_counter SET n = n + 1; UPDATE logged_set SET seq = (SELECT n FROM sync_counter) WHERE id = NEW.id; END;
CREATE INDEX rest_event_seq ON rest_event (seq);
CREATE TRIGGER rest_event_seq_insert AFTER INSERT ON rest_event BEGIN
    UPDATE sync_counter SET n = n + 1; UPDATE rest_event SET seq = (SELECT n FROM sync_counter) WHERE id = NEW.id; END;
CREATE TRIGGER rest_event_seq_update AFTER UPDATE ON rest_event WHEN NEW.seq = OLD.seq BEGIN
    UPDATE sync_counter SET n = n + 1; UPDATE rest_event SET seq = (SELECT n FROM sync_counter) WHERE id = NEW.id; END;
CREATE INDEX hr_sample_seq ON hr_sample (seq);
CREATE TRIGGER hr_sample_seq_insert AFTER INSERT ON hr_sample BEGIN
    UPDATE sync_counter SET n = n + 1; UPDATE hr_sample SET seq = (SELECT n FROM sync_counter) WHERE id = NEW.id; END;
CREATE TRIGGER hr_sample_seq_update AFTER UPDATE ON hr_sample WHEN NEW.seq = OLD.seq BEGIN
    UPDATE sync_counter SET n = n + 1; UPDATE hr_sample SET seq = (SELECT n FROM sync_counter) WHERE id = NEW.id; END;
CREATE INDEX exercise_pref_seq ON exercise_pref (seq);
CREATE TRIGGER exercise_pref_seq_insert AFTER INSERT ON exercise_pref BEGIN
    UPDATE sync_counter SET n = n + 1; UPDATE exercise_pref SET seq = (SELECT n FROM sync_counter) WHERE id = NEW.id; END;
CREATE TRIGGER exercise_pref_seq_update AFTER UPDATE ON exercise_pref WHEN NEW.seq = OLD.seq BEGIN
    UPDATE sync_counter SET n = n + 1; UPDATE exercise_pref SET seq = (SELECT n FROM sync_counter) WHERE id = NEW.id; END;
CREATE INDEX dumbbell_seq ON dumbbell (seq);
CREATE TRIGGER dumbbell_seq_insert AFTER INSERT ON dumbbell BEGIN
    UPDATE sync_counter SET n = n + 1; UPDATE dumbbell SET seq = (SELECT n FROM sync_counter) WHERE id = NEW.id; END;
CREATE TRIGGER dumbbell_seq_update AFTER UPDATE ON dumbbell WHEN NEW.seq = OLD.seq BEGIN
    UPDATE sync_counter SET n = n + 1; UPDATE dumbbell SET seq = (SELECT n FROM sync_counter) WHERE id = NEW.id; END;
CREATE INDEX bodyweight_seq ON bodyweight (seq);
CREATE TRIGGER bodyweight_seq_insert AFTER INSERT ON bodyweight BEGIN
    UPDATE sync_counter SET n = n + 1; UPDATE bodyweight SET seq = (SELECT n FROM sync_counter) WHERE id = NEW.id; END;
CREATE TRIGGER bodyweight_seq_update AFTER UPDATE ON bodyweight WHEN NEW.seq = OLD.seq BEGIN
    UPDATE sync_counter SET n = n + 1; UPDATE bodyweight SET seq = (SELECT n FROM sync_counter) WHERE id = NEW.id; END;
CREATE INDEX body_metric_seq ON body_metric (seq);
CREATE TRIGGER body_metric_seq_insert AFTER INSERT ON body_metric BEGIN
    UPDATE sync_counter SET n = n + 1; UPDATE body_metric SET seq = (SELECT n FROM sync_counter) WHERE id = NEW.id; END;
CREATE TRIGGER body_metric_seq_update AFTER UPDATE ON body_metric WHEN NEW.seq = OLD.seq BEGIN
    UPDATE sync_counter SET n = n + 1; UPDATE body_metric SET seq = (SELECT n FROM sync_counter) WHERE id = NEW.id; END;
CREATE INDEX checkin_seq ON checkin (seq);
CREATE TRIGGER checkin_seq_insert AFTER INSERT ON checkin BEGIN
    UPDATE sync_counter SET n = n + 1; UPDATE checkin SET seq = (SELECT n FROM sync_counter) WHERE id = NEW.id; END;
CREATE TRIGGER checkin_seq_update AFTER UPDATE ON checkin WHEN NEW.seq = OLD.seq BEGIN
    UPDATE sync_counter SET n = n + 1; UPDATE checkin SET seq = (SELECT n FROM sync_counter) WHERE id = NEW.id; END;
CREATE INDEX rest_day_seq ON rest_day (seq);
CREATE TRIGGER rest_day_seq_insert AFTER INSERT ON rest_day BEGIN
    UPDATE sync_counter SET n = n + 1; UPDATE rest_day SET seq = (SELECT n FROM sync_counter) WHERE id = NEW.id; END;
CREATE TRIGGER rest_day_seq_update AFTER UPDATE ON rest_day WHEN NEW.seq = OLD.seq BEGIN
    UPDATE sync_counter SET n = n + 1; UPDATE rest_day SET seq = (SELECT n FROM sync_counter) WHERE id = NEW.id; END;
CREATE INDEX injury_seq ON injury (seq);
CREATE TRIGGER injury_seq_insert AFTER INSERT ON injury BEGIN
    UPDATE sync_counter SET n = n + 1; UPDATE injury SET seq = (SELECT n FROM sync_counter) WHERE id = NEW.id; END;
CREATE TRIGGER injury_seq_update AFTER UPDATE ON injury WHEN NEW.seq = OLD.seq BEGIN
    UPDATE sync_counter SET n = n + 1; UPDATE injury SET seq = (SELECT n FROM sync_counter) WHERE id = NEW.id; END;
CREATE INDEX vacation_seq ON vacation (seq);
CREATE TRIGGER vacation_seq_insert AFTER INSERT ON vacation BEGIN
    UPDATE sync_counter SET n = n + 1; UPDATE vacation SET seq = (SELECT n FROM sync_counter) WHERE id = NEW.id; END;
CREATE TRIGGER vacation_seq_update AFTER UPDATE ON vacation WHEN NEW.seq = OLD.seq BEGIN
    UPDATE sync_counter SET n = n + 1; UPDATE vacation SET seq = (SELECT n FROM sync_counter) WHERE id = NEW.id; END;
CREATE INDEX cardio_seq ON cardio (seq);
CREATE TRIGGER cardio_seq_insert AFTER INSERT ON cardio BEGIN
    UPDATE sync_counter SET n = n + 1; UPDATE cardio SET seq = (SELECT n FROM sync_counter) WHERE id = NEW.id; END;
CREATE TRIGGER cardio_seq_update AFTER UPDATE ON cardio WHEN NEW.seq = OLD.seq BEGIN
    UPDATE sync_counter SET n = n + 1; UPDATE cardio SET seq = (SELECT n FROM sync_counter) WHERE id = NEW.id; END;
CREATE INDEX coach_pass_seq ON coach_pass (seq);
CREATE TRIGGER coach_pass_seq_insert AFTER INSERT ON coach_pass BEGIN
    UPDATE sync_counter SET n = n + 1; UPDATE coach_pass SET seq = (SELECT n FROM sync_counter) WHERE id = NEW.id; END;
CREATE TRIGGER coach_pass_seq_update AFTER UPDATE ON coach_pass WHEN NEW.seq = OLD.seq BEGIN
    UPDATE sync_counter SET n = n + 1; UPDATE coach_pass SET seq = (SELECT n FROM sync_counter) WHERE id = NEW.id; END;
CREATE INDEX coach_change_seq ON coach_change (seq);
CREATE TRIGGER coach_change_seq_insert AFTER INSERT ON coach_change BEGIN
    UPDATE sync_counter SET n = n + 1; UPDATE coach_change SET seq = (SELECT n FROM sync_counter) WHERE id = NEW.id; END;
CREATE TRIGGER coach_change_seq_update AFTER UPDATE ON coach_change WHEN NEW.seq = OLD.seq BEGIN
    UPDATE sync_counter SET n = n + 1; UPDATE coach_change SET seq = (SELECT n FROM sync_counter) WHERE id = NEW.id; END;
CREATE INDEX training_block_seq ON training_block (seq);
CREATE TRIGGER training_block_seq_insert AFTER INSERT ON training_block BEGIN
    UPDATE sync_counter SET n = n + 1; UPDATE training_block SET seq = (SELECT n FROM sync_counter) WHERE id = NEW.id; END;
CREATE TRIGGER training_block_seq_update AFTER UPDATE ON training_block WHEN NEW.seq = OLD.seq BEGIN
    UPDATE sync_counter SET n = n + 1; UPDATE training_block SET seq = (SELECT n FROM sync_counter) WHERE id = NEW.id; END;
CREATE INDEX photo_seq ON photo (seq);
CREATE TRIGGER photo_seq_insert AFTER INSERT ON photo BEGIN
    UPDATE sync_counter SET n = n + 1; UPDATE photo SET seq = (SELECT n FROM sync_counter) WHERE id = NEW.id; END;
CREATE TRIGGER photo_seq_update AFTER UPDATE ON photo WHEN NEW.seq = OLD.seq BEGIN
    UPDATE sync_counter SET n = n + 1; UPDATE photo SET seq = (SELECT n FROM sync_counter) WHERE id = NEW.id; END;
CREATE INDEX lesson_event_seq ON lesson_event (seq);
CREATE TRIGGER lesson_event_seq_insert AFTER INSERT ON lesson_event BEGIN
    UPDATE sync_counter SET n = n + 1; UPDATE lesson_event SET seq = (SELECT n FROM sync_counter) WHERE id = NEW.id; END;
CREATE TRIGGER lesson_event_seq_update AFTER UPDATE ON lesson_event WHEN NEW.seq = OLD.seq BEGIN
    UPDATE sync_counter SET n = n + 1; UPDATE lesson_event SET seq = (SELECT n FROM sync_counter) WHERE id = NEW.id; END;
CREATE TRIGGER settings_seq_insert AFTER INSERT ON settings BEGIN
    UPDATE sync_counter SET n = n + 1; UPDATE settings SET seq = (SELECT n FROM sync_counter) WHERE key = NEW.key; END;
CREATE TRIGGER settings_seq_update AFTER UPDATE ON settings WHEN NEW.seq = OLD.seq BEGIN
    UPDATE sync_counter SET n = n + 1; UPDATE settings SET seq = (SELECT n FROM sync_counter) WHERE key = NEW.key; END;
CREATE TRIGGER tombstones_seq_insert AFTER INSERT ON tombstones BEGIN
    UPDATE sync_counter SET n = n + 1; UPDATE tombstones SET seq = (SELECT n FROM sync_counter) WHERE tbl = NEW.tbl AND uid = NEW.uid; END;
CREATE TRIGGER tombstones_seq_update AFTER UPDATE ON tombstones WHEN NEW.seq = OLD.seq BEGIN
    UPDATE sync_counter SET n = n + 1; UPDATE tombstones SET seq = (SELECT n FROM sync_counter) WHERE tbl = NEW.tbl AND uid = NEW.uid; END;
-- The owner's dumbbells (settled 2026-12-01): two 10s and two 20s, one pair each. Stamped 0 under
-- derived uids, so both devices seed the same rows and any real edit outranks them.
INSERT INTO dumbbell (uid, weight_lb, pairs, updated_at) VALUES ('db:10', 10, 1, 0), ('db:20', 20, 1, 0);
"#, r#"
-- Stage 2 (RS_STORE.md, "As built: stage 2 API"). The draft is local, so no seq and no sync
-- carry: the lifts declared done early (Kotlin kept that in memory, WearFocusHolder) and the lifts
-- the last "I have N minutes" fit skipped, so its Undo survives a killed app. Both JSON arrays of
-- library ids; `minutes_left` holds the minutes the fit was asked for.
ALTER TABLE workout_draft ADD COLUMN finished_early TEXT NOT NULL DEFAULT '[]';
ALTER TABLE workout_draft ADD COLUMN fit_skipped TEXT NOT NULL DEFAULT '[]';
"#, r#"
-- Stage 2, the workout screen's second slice (RS_STORE.md, "As built: stage 2c"). Local, as the
-- rest of the draft: `lifting` = 1 once "Start lifting" (or "Not today" / "Not this week") took
-- the warm-up page away for this workout; `open_lift` is the library id of the lift the screen
-- shows, so a reopened workout comes back on it (`open_exercise` names a logged exercise, which a
-- lift has only once it has a set, a skip or a note).
ALTER TABLE workout_draft ADD COLUMN lifting INTEGER NOT NULL DEFAULT 0;
ALTER TABLE workout_draft ADD COLUMN open_lift TEXT;
"#, r#"
-- Stage 2d (RS_STORE.md, "As built: stage 2d"). The slot's lift before its first every-week swap,
-- so the swap sheet can offer "Back to <lift>" (Kotlin kept it as the customization's slot id).
-- NULL while the slot holds what the plan gave it. A synced column of a synced table: a copy that
-- predates it reads NULL, which means "no swap to undo".
ALTER TABLE program_slot ADD COLUMN original_exercise_id TEXT;
"#, r#"
-- Stage 2f, the rest with the phone locked (RS_STORE.md, "As built: stage 2f"). From this version
-- `rest_ends_at` is on the phone's boot clock (`elapsedRealtime`, CLOCK_BOOTTIME), which keeps
-- counting in deep sleep and starts again at every boot; `rest_ends_wall` is the same end on the
-- wall clock (epoch ms), so a rest saved before a reboot is read back after it. NULL on a paused
-- rest, on no rest, and on a row written before this column (read as the boot clock's).
ALTER TABLE workout_draft ADD COLUMN rest_ends_wall INTEGER;
"#, r#"
-- Stage 4, the watch (RS_STORE.md, "As built: stage 4"). Kotlin's `wear_command`: one row per
-- command the wrist sent and the phone carried out, holding the ack it was answered with, so the
-- same command id sent again is answered with that ack and not done twice. LOCAL ONLY, as the
-- draft: no uid or seq, never synced or exported, dropped after seven days (`prune_watch_acks`).
CREATE TABLE wear_command (command_id TEXT PRIMARY KEY, ack_json TEXT NOT NULL, at_ms INTEGER NOT NULL);
CREATE INDEX wear_command_at ON wear_command (at_ms);
"#, r#"
-- Stage 9, Health Connect (RS_STORE.md, "As built: stage 9"). One reading a date and kind (sleep
-- minutes for the night that ended that date, resting heart rate and HRV averaged over the date,
-- the date's steps), replaced whole on a re-read. LOCAL ONLY, as wear_command: no uid or seq, never
-- synced or exported; Health Connect on the phone is where they live, and a lost table is read
-- again. `health_read` holds when each kind was last read without error, for `health::request`.
CREATE TABLE health_reading (
    date TEXT NOT NULL, kind TEXT NOT NULL,   -- sleep|resting_hr|hrv|steps
    value REAL NOT NULL, at_ms INTEGER NOT NULL,
    source TEXT NOT NULL DEFAULT 'health_connect', read_at INTEGER NOT NULL,
    PRIMARY KEY (date, kind));
CREATE TABLE health_read (kind TEXT PRIMARY KEY, read_at INTEGER NOT NULL);
"#, UIDS_FOR_IDS];

/// Migration 8, stage 8's sync (RS_SYNC.md, "Local ids hidden in text or JSON"; "As built: slice A"):
/// the three places a local id hid in a synced value now hold a uid, so every copy holds the same
/// bytes and the reference reads the same on each. A deload's `undo_data` (and its redo's `put`)
/// names `program_uid`, a revert's `payload` the reverted change's uid, `deload_from_program` the
/// program's uid. Rows are rewritten in place, unstamped: no copy had synced before this version.
/// A local id that names no row is left as it was; the readers take both shapes. The import runs
/// the same text after it fills the store, since a Kotlin backup holds Room's ids. Never edited
/// once shipped, as every migration.
pub(crate) const UIDS_FOR_IDS: &str = r#"
UPDATE coach_change SET undo_data = json_set(json_remove(undo_data, '$.program'), '$.program_uid',
        (SELECT p.uid FROM program p WHERE p.id = json_extract(coach_change.undo_data, '$.program')))
    WHERE type = 'deload' AND json_valid(undo_data) AND json_type(undo_data, '$.program') = 'integer'
      AND EXISTS (SELECT 1 FROM program p WHERE p.id = json_extract(coach_change.undo_data, '$.program'));
UPDATE coach_change SET undo_data = json_set(json_remove(undo_data, '$.redo.put.program'), '$.redo.put.program_uid',
        (SELECT p.uid FROM program p WHERE p.id = json_extract(coach_change.undo_data, '$.redo.put.program')))
    WHERE type = 'deload' AND json_valid(undo_data) AND json_type(undo_data, '$.redo.put.program') IN ('integer', 'null');
UPDATE coach_change SET payload = (SELECT o.uid FROM coach_change o WHERE o.id = CAST(coach_change.payload AS INTEGER))
    WHERE type = 'revert' AND payload GLOB '[0-9]*' AND payload NOT GLOB '*[^0-9]*'
      AND EXISTS (SELECT 1 FROM coach_change o WHERE o.id = CAST(coach_change.payload AS INTEGER));
UPDATE settings SET value = (SELECT uid FROM program WHERE id = CAST(settings.value AS INTEGER))
    WHERE key = 'deload_from_program' AND value GLOB '[0-9]*' AND value NOT GLOB '*[^0-9]*'
      AND EXISTS (SELECT 1 FROM program WHERE id = CAST(settings.value AS INTEGER));
"#;
