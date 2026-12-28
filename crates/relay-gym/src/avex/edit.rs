//! The owner's own edits to a day of the plan, made from Avex RS's day page (the workout's name
//! on Train): a lift's sets, its place in the day, a lift taken out and put back, and a lift
//! given back to the coach. A lift swapped for every week is [`Avex::swap`]'s, its way back
//! [`Avex::restore_slot`]'s.
//!
//! A slot the owner set is his: `source = 'user'`, `locked = 1`, as an every-week swap leaves it,
//! so the weekly pass neither swaps the lift nor changes its sets (`locked_exercise_ids`) until
//! [`Avex::release_slot`]. None of these is taken while a workout is open on the slot's day: its
//! cards read the plan as they go, and a day changed under a workout would move its logged sets.

use super::records::stamp;
use super::{invalid, Avex, AvexError, Result};
use rusqlite::{params, OptionalExtension, Transaction};

/// The most sets the owner may give a slot: the weekly pass's own ceiling (Kotlin `MAX_SLOT_SETS`).
pub const MAX_SETS: u32 = crate::week::planner::MAX_SLOT_SETS as u32;

/// The active program's slot `slot_key`, deleted or not: its row, its day's row and key, its
/// position.
fn slot_of(tx: &Transaction, slot_key: &str, deleted: bool) -> Result<(i64, i64, String, i64)> {
    let row = tx.prepare_cached(
        "SELECT ps.id, pd.id, pd.day_key, ps.position FROM program_slot ps JOIN program_day pd ON pd.id = ps.day_id JOIN program p ON p.id = pd.program_id
         WHERE ps.slot_key = ?1 AND p.id = (SELECT id FROM program WHERE active = 1 AND deleted = 0 ORDER BY updated_at DESC, uid DESC LIMIT 1) AND p.deleted = 0 AND pd.deleted = 0 AND ps.deleted = ?2",
    )?.query_row(params![slot_key, deleted], |r| Ok((r.get(0)?, r.get(1)?, r.get(2)?, r.get(3)?))).optional()?;
    row.ok_or_else(|| AvexError::NotFound(format!("No slot {slot_key}")))
}

/// Refused while a workout is open on `day_key`.
fn not_open(tx: &Transaction, day_key: &str) -> Result<()> {
    let open: bool = tx.prepare_cached("SELECT EXISTS (SELECT 1 FROM session WHERE finished_at IS NULL AND deleted = 0 AND day_key = ?1)")?
        .query_row([day_key], |r| r.get(0))?;
    if open { invalid("This day's workout is open. Finish it or change it there.") } else { Ok(()) }
}

impl Avex {
    /// The lifts taken out of the active program's day `day_key` ([`Self::remove_slot`]), in the
    /// order they held: each slot's key and its lift.
    pub fn removed_slots(&self, day_key: &str) -> Result<Vec<(String, String)>> {
        Ok(self.conn.prepare_cached(
            "SELECT ps.slot_key, ps.exercise_id FROM program_slot ps JOIN program_day pd ON pd.id = ps.day_id JOIN program p ON p.id = pd.program_id
             WHERE pd.day_key = ?1 AND p.id = (SELECT id FROM program WHERE active = 1 AND deleted = 0 ORDER BY updated_at DESC, uid DESC LIMIT 1) AND p.deleted = 0 AND pd.deleted = 0 AND ps.deleted = 1
             ORDER BY ps.position, ps.id",
        )?.query_map([day_key], |r| Ok((r.get(0)?, r.get(1)?)))?.collect::<rusqlite::Result<_>>()?)
    }

    /// The slot does `sets` sets every week, 1 to [`MAX_SETS`], and is the owner's from now on.
    pub fn set_slot_sets(&mut self, slot_key: &str, sets: u32, now: i64) -> Result<()> {
        if !(1..=MAX_SETS).contains(&sets) { return invalid(format!("A lift takes 1 to {MAX_SETS} sets")); }
        let tx = self.conn.transaction()?;
        let (id, _, day, _) = slot_of(&tx, slot_key, false)?;
        not_open(&tx, &day)?;
        tx.prepare_cached(&format!("UPDATE program_slot SET sets = ?1, source = 'user', locked = 1, {} WHERE id = ?2", stamp("?3")))?
            .execute(params![sets, id, now])?;
        tx.commit()?;
        Ok(())
    }

    /// The slot changes places with the one before it (`up`) or after it in its day. At the
    /// day's end already, nothing changes. The order is nobody's lock: the lift stays the coach's.
    pub fn move_slot(&mut self, slot_key: &str, up: bool, now: i64) -> Result<()> {
        let tx = self.conn.transaction()?;
        let (id, day_id, day, _) = slot_of(&tx, slot_key, false)?;
        not_open(&tx, &day)?;
        let order: Vec<i64> = tx.prepare_cached("SELECT id FROM program_slot WHERE day_id = ?1 AND deleted = 0 ORDER BY position, id")?
            .query_map([day_id], |r| r.get(0))?.collect::<rusqlite::Result<_>>()?;
        let Some(i) = order.iter().position(|x| *x == id) else { return Err(AvexError::NotFound(format!("No slot {slot_key}"))) };
        let j = if up { i.checked_sub(1) } else { (i + 1 < order.len()).then_some(i + 1) };
        let Some(j) = j else { return Ok(()) };
        let mut order = order;
        order.swap(i, j);
        // Positions counted again, so two slots an import left on one position still part.
        for (n, row) in order.iter().enumerate() {
            tx.prepare_cached(&format!("UPDATE program_slot SET position = ?1, {} WHERE id = ?2 AND position <> ?1", stamp("?3")))?
                .execute(params![n as i64, row, now])?;
        }
        tx.commit()?;
        Ok(())
    }

    /// The slot leaves its day (the row is kept, marked deleted, so it syncs and
    /// [`Self::put_back_slot`] returns it). A day keeps at least one lift.
    pub fn remove_slot(&mut self, slot_key: &str, now: i64) -> Result<()> {
        let tx = self.conn.transaction()?;
        let (id, day_id, day, _) = slot_of(&tx, slot_key, false)?;
        not_open(&tx, &day)?;
        let n: i64 = tx.prepare_cached("SELECT COUNT(*) FROM program_slot WHERE day_id = ?1 AND deleted = 0")?.query_row([day_id], |r| r.get(0))?;
        if n <= 1 { return invalid("A day keeps at least one lift"); }
        tx.prepare_cached(&format!("UPDATE program_slot SET deleted = 1, {} WHERE id = ?1", stamp("?2")))?.execute(params![id, now])?;
        tx.commit()?;
        Ok(())
    }

    /// Undo of [`Self::remove_slot`]: the slot is back in its day, at the place it held.
    pub fn put_back_slot(&mut self, slot_key: &str, now: i64) -> Result<()> {
        let tx = self.conn.transaction()?;
        let (id, _, day, _) = slot_of(&tx, slot_key, true)?;
        not_open(&tx, &day)?;
        tx.prepare_cached(&format!("UPDATE program_slot SET deleted = 0, {} WHERE id = ?1", stamp("?2")))?.execute(params![id, now])?;
        let ex: String = tx.prepare_cached("SELECT exercise_id FROM program_slot WHERE id = ?1")?.query_row([id], |r| r.get(0))?;
        super::workout::unhide(&tx, &ex, now)?;
        tx.commit()?;
        Ok(())
    }

    /// The slot is the coach's again (`source = 'coach'`, unlocked): it keeps the lift and the
    /// sets it holds, and the weekly pass may change them from here. A slot swapped for every week
    /// is given back by [`Self::restore_slot`] instead, which also returns the plan's lift.
    pub fn release_slot(&mut self, slot_key: &str, now: i64) -> Result<()> {
        let tx = self.conn.transaction()?;
        let (id, ..) = slot_of(&tx, slot_key, false)?;
        tx.prepare_cached(&format!("UPDATE program_slot SET source = 'coach', locked = 0, original_exercise_id = NULL, {} WHERE id = ?1", stamp("?2")))?
            .execute(params![id, now])?;
        tx.commit()?;
        Ok(())
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::generator::{self, GenerationParams, Preferences};

    fn planned() -> (Avex, String) {
        let mut a = Avex::open_in_memory().unwrap();
        let params = GenerationParams::new(3);
        let made = generator::generate(&params, &a.gear().unwrap(), &Preferences::default(), 7);
        a.save_program(&params, &Preferences::default(), 7, &made, 1).unwrap();
        let day = made[0].key.clone();
        (a, day)
    }

    fn slots(a: &Avex, day: &str) -> Vec<crate::avex::ProgramSlot> {
        a.program().unwrap().unwrap().days.into_iter().find(|d| d.day_key == day).unwrap().slots
    }

    #[test]
    fn a_slots_sets_are_the_owners_until_released() {
        let (mut a, day) = planned();
        let s = slots(&a, &day)[0].clone();
        assert!(!s.locked);
        a.set_slot_sets(&s.slot_key, 2, 10).unwrap();
        let now = slots(&a, &day)[0].clone();
        assert_eq!((now.sets, now.locked, now.source.as_str(), now.exercise_id == s.exercise_id), (2, true, "user", true));
        assert!(matches!(a.set_slot_sets(&s.slot_key, 0, 11), Err(AvexError::Invalid(_))));
        assert!(matches!(a.set_slot_sets(&s.slot_key, MAX_SETS + 1, 11), Err(AvexError::Invalid(_))));
        assert!(matches!(a.set_slot_sets("no-such-slot", 3, 11), Err(AvexError::NotFound(_))));
        a.release_slot(&s.slot_key, 12).unwrap();
        let now = slots(&a, &day)[0].clone();
        assert_eq!((now.sets, now.locked, now.source.as_str()), (2, false, "coach"), "the coach's again, as it stands");
    }

    #[test]
    fn a_slot_moves_one_place_and_stops_at_the_days_ends() {
        let (mut a, day) = planned();
        let keys = |a: &Avex| slots(a, &day).into_iter().map(|s| s.slot_key).collect::<Vec<_>>();
        let was = keys(&a);
        a.move_slot(&was[0], true, 10).unwrap();
        assert_eq!(keys(&a), was, "first already");
        a.move_slot(&was[0], false, 11).unwrap();
        let mut want = was.clone();
        want.swap(0, 1);
        assert_eq!(keys(&a), want);
        assert!(!slots(&a, &day)[1].locked, "order locks nothing");
        let last = was.last().unwrap();
        a.move_slot(last, false, 12).unwrap();
        assert_eq!(keys(&a), want, "last already");
        a.move_slot(last, true, 13).unwrap();
        let n = want.len();
        want.swap(n - 1, n - 2);
        assert_eq!(keys(&a), want);
    }

    #[test]
    fn a_slot_is_taken_out_and_put_back_where_it_was() {
        let (mut a, day) = planned();
        let was: Vec<String> = slots(&a, &day).into_iter().map(|s| s.slot_key).collect();
        a.remove_slot(&was[1], 10).unwrap();
        let now: Vec<String> = slots(&a, &day).into_iter().map(|s| s.slot_key).collect();
        assert_eq!(now.len(), was.len() - 1);
        assert!(!now.contains(&was[1]));
        assert!(matches!(a.remove_slot(&was[1], 11), Err(AvexError::NotFound(_))), "gone already");
        assert_eq!(a.removed_slots(&day).unwrap().iter().map(|x| x.0.clone()).collect::<Vec<_>>(), [was[1].clone()]);
        a.put_back_slot(&was[1], 12).unwrap();
        assert_eq!(slots(&a, &day).into_iter().map(|s| s.slot_key).collect::<Vec<_>>(), was);
        assert!(a.removed_slots(&day).unwrap().is_empty());
        // A day keeps one lift.
        for k in &was[1..] {
            a.remove_slot(k, 20).unwrap();
        }
        assert!(matches!(a.remove_slot(&was[0], 21), Err(AvexError::Invalid(_))));
    }

    #[test]
    fn a_day_with_its_workout_open_is_not_edited() {
        let (mut a, day) = planned();
        let was = slots(&a, &day);
        let s = a.start_workout(&day, 1_000).unwrap();
        for r in [a.set_slot_sets(&was[0].slot_key, 2, 2_000), a.move_slot(&was[0].slot_key, false, 2_000), a.remove_slot(&was[0].slot_key, 2_000)] {
            assert!(matches!(r, Err(AvexError::Invalid(m)) if m.contains("open")));
        }
        assert_eq!(slots(&a, &day), was);
        // Another day's lifts are free while this one is open.
        let other = a.program().unwrap().unwrap().days.into_iter().find(|d| d.day_key != day).unwrap();
        a.set_slot_sets(&other.slots[0].slot_key, 2, 2_001).unwrap();
        a.discard_workout(s, 3_000).unwrap();
        a.set_slot_sets(&was[0].slot_key, 2, 3_001).unwrap();
    }
}
