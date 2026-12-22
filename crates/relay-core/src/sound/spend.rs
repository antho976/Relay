//! What agents may spend of the person's ElevenLabs credits (docs/SOUND.md, "Money"), kept here and
//! not by the agent. Before every paid request of an agent, its estimated credits are written to
//! `sound_spend` in the transaction that adds the day up, so calls made at once cannot each fit
//! into the same room; after it, the row takes what ElevenLabs says it took. A request that surely
//! was not charged gives its credits back; one whose answer was lost keeps them.
//!
//! The day's most is the person's setting ([`CAP_SETTING`]), else a tenth of the plan's month. A
//! day is the machine's own, midnight to midnight. The rows are in the store, so chats, projects
//! and restarts share one day. The person's own requests are written down and never refused.

use crate::engine::{Engine, IntoBus, Unlocked};
use crate::video::eleven::{self, Plan};
use relay_bus::error::BusError;
use relay_bus::ops::sound::{Budget, CAP_SETTING};
use relay_bus::types::Id;
use rusqlite::{params, Connection, OptionalExtension};
use serde_json::{json, Value};

/// Whose request it is.
#[derive(Debug, Clone)]
pub struct By {
    pub actor: String,
    /// A session's or a thread's agent: counted against the day.
    pub agent: bool,
    pub session_id: Option<Id>,
    pub project_id: Id,
}

impl By {
    pub fn of(ctx: &Unlocked, project_id: Id) -> Result<By, BusError> {
        // A request inside another's transaction (an undo's replay) would wait on its own lock.
        if ctx.holds_store() {
            return Err(BusError::conflict("sound.nested", "sounds are made by a request of their own"));
        }
        let agent = ctx.actor.is_agent() || ctx.thread().is_some();
        let actor = ctx.actor.session_name().map(str::to_string).unwrap_or_else(|| if agent { "assistant".into() } else { "user".into() });
        Ok(By { actor, agent, session_id: ctx.actor_session_id(), project_id })
    }
}

/// Credits held back for one request.
#[derive(Debug, Clone, Copy, PartialEq)]
pub struct Hold {
    id: i64,
    pub credits: i64,
}

// What a request takes, estimated. ElevenLabs' documentation and its pricing page as read on
// 2026-12-22: an effect 40 credits a second of a length asked for (200 when it chooses), a
// character one credit (half on its Flash and Turbo models), music $0.15 a minute where a thousand
// characters are $0.08, hearing $0.20 an hour. Its plans may count otherwise: what a request took
// is what its answer says.

pub fn effect(seconds: Option<f64>) -> i64 {
    seconds.map_or(200, |s| (s * 40.0).ceil() as i64)
}

pub fn voice(text: &str, model: &str) -> i64 {
    let rate = if model.contains("flash") || model.contains("turbo") { 0.5 } else { 1.0 };
    (text.chars().count() as f64 * rate).ceil() as i64
}

pub fn music(seconds: f64) -> i64 {
    (seconds * 1875.0 / 60.0).ceil() as i64
}

pub fn hearing(seconds: f64) -> i64 {
    (seconds * 2500.0 / 3600.0).ceil().max(1.0) as i64
}

fn today() -> String {
    jiff::Zoned::now().date().to_string()
}

fn setting(conn: &Connection) -> Result<Option<i64>, BusError> {
    let text: Option<String> = conn.prepare_cached("SELECT value FROM settings WHERE path = ?1").bus()?
        .query_row([CAP_SETTING], |r| r.get(0)).optional().bus()?;
    Ok(text.and_then(|t| serde_json::from_str::<Value>(&t).ok()).and_then(|v| v.as_f64()).filter(|v| *v >= 0.0).map(|v| v as i64))
}

fn spent(conn: &Connection, day: &str) -> Result<i64, BusError> {
    conn.prepare_cached("SELECT COALESCE(SUM(credits), 0) FROM sound_spend WHERE day = ?1 AND agent = 1").bus()?
        .query_row([day], |r| r.get(0)).bus()
}

fn day_of(conn: &Connection, plan: &Plan) -> Result<Budget, BusError> {
    let set = setting(conn)?;
    Ok(Budget { left: plan.left, a_day: set.or(plan.a_month.map(|m| m / 10)), set_by_person: set.is_some(), spent_today: spent(conn, &today())? })
}

/// What `plan` has left and what of today is spent.
pub fn budget(engine: &Engine, plan: &Plan) -> Budget {
    engine.read_store("sound.budget", |conn| day_of(conn, plan))
        .unwrap_or(Budget { left: plan.left, a_day: None, set_by_person: false, spent_today: 0 })
}

/// 12345 as 12,345.
pub fn grouped(n: i64) -> String {
    let digits = n.unsigned_abs().to_string();
    let mut out = String::new();
    for (i, c) in digits.chars().enumerate() {
        if i > 0 && (digits.len() - i).is_multiple_of(3) {
            out.push(',');
        }
        out.push(c);
    }
    if n < 0 { format!("-{out}") } else { out }
}

/// Whether `credits` more fit into the day and the plan: refused in words the agent can pass on.
pub fn fits(day: &Budget, credits: i64) -> Result<(), BusError> {
    let Some(most) = day.a_day else {
        return Err(BusError::unavailable("sound.no_cap", "ElevenLabs did not say how many credits the plan has, so there is no limit to keep to")
            .with_hint("tell the person: Relay's Settings, under Sound, takes a number of credits a day"));
    };
    if day.spent_today + credits > most {
        let whose = if day.set_by_person { "the person's limit" } else { "a tenth of the plan's month" };
        return Err(BusError::refused("sound.cap", format!("this takes about {} credits; agents may spend {} a day ({whose}) and {} are spent today",
            grouped(credits), grouped(most), grouped(day.spent_today)))
            .with_details(json!({"credits": credits, "a_day": most, "spent_today": day.spent_today, "setting": CAP_SETTING}))
            .with_hint("make fewer or shorter takes, or tell the person: they can raise it in Relay's Settings, under Sound (Credits a day). It starts again at midnight"));
    }
    left(day, credits)
}

/// Whether the plan itself still holds `credits`: past its end some plans go on for money.
pub fn left(day: &Budget, credits: i64) -> Result<(), BusError> {
    match day.left {
        Some(left) if credits > left => Err(BusError::refused("sound.credits", format!("this takes about {} credits and the ElevenLabs plan has {} left", grouped(credits), grouped(left.max(0))))
            .with_hint("tell the person: the plan refills once a month")),
        _ => Ok(()),
    }
}

/// Hold `credits` back for a request of `what` before it is sent; refused past the day's most.
pub fn reserve(engine: &Engine, by: &By, what: &str, credits: i64) -> Result<Hold, BusError> {
    // Asked of ElevenLabs with nothing locked. The person is not held up by a plan that cannot be read.
    let plan = match eleven::plan(engine, false) {
        Ok(plan) => plan,
        Err(e) if !by.agent && !matches!(e.code.as_str(), "video.elevenlabs.no_key" | "video.elevenlabs.key") => Plan::default(),
        Err(e) => return Err(e),
    };
    engine.system_write("sound.spend", None, Some(by.project_id), by.session_id, json!({"what": what, "credits": credits}), |tx, now| {
        if by.agent {
            fits(&day_of(tx, &plan)?, credits)?;
        }
        tx.prepare_cached("INSERT INTO sound_spend(day, agent, credits, estimated, what, actor, project_id, at) VALUES (?1, ?2, ?3, 1, ?4, ?5, ?6, ?7)").bus()?
            .execute(params![today(), by.agent, credits, what, by.actor, by.project_id, now]).bus()?;
        Ok((Hold { id: tx.last_insert_rowid(), credits }, Vec::new()))
    })
}

/// Whether a refusal of ElevenLabs' says nothing was made, so nothing was paid.
fn uncharged(why: &BusError) -> bool {
    ["no_key", "key", "quota", "busy", "invalid", "format", "offline", "server", "keyring"].iter().any(|end| why.code == format!("video.elevenlabs.{end}"))
}

impl Hold {
    /// The request came back as `result`: the day takes what `cost` says of it (the estimate when it
    /// says nothing), or has its credits back when nothing was paid.
    pub fn after<T>(self, engine: &Engine, result: Result<T, BusError>, cost: impl Fn(&T) -> Option<i64>) -> Result<T, BusError> {
        let said = match &result {
            Ok(made) => match cost(made) {
                Some(credits) => Some(credits),
                None => return result,
            },
            Err(why) if uncharged(why) => None,
            Err(_) => return result,
        };
        let written = engine.system_write("sound.spend", None, None, None, json!({"held": self.credits, "credits": said.unwrap_or(0)}), |tx, _| {
            match said {
                Some(credits) => tx.prepare_cached("UPDATE sound_spend SET credits = ?2, estimated = 0 WHERE id = ?1").bus()?.execute(params![self.id, credits]).bus()?,
                None => tx.prepare_cached("DELETE FROM sound_spend WHERE id = ?1").bus()?.execute([self.id]).bus()?,
            };
            Ok(((), Vec::new()))
        });
        if let Err(e) = written {
            tracing::warn!(error = %e.message, "sound: what a request took could not be written; its estimate stands");
        }
        result
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn what_a_request_takes_is_estimated_from_the_documented_prices() {
        assert_eq!((effect(Some(1.5)), effect(None)), (60, 200));
        assert_eq!((voice("Hello", "eleven_multilingual_v2"), voice("Hello", "eleven_flash_v2_5")), (5, 3));
        assert_eq!((music(60.0), hearing(3600.0), hearing(0.4)), (1875, 2500, 1));
        assert_eq!((grouped(1234567), grouped(-999), grouped(0)), ("1,234,567".into(), "-999".into(), "0".into()));
    }

    #[test]
    fn only_what_was_surely_not_made_is_given_back() {
        let why = |code: &str| uncharged(&BusError::unavailable(format!("video.elevenlabs.{code}"), ""));
        assert!(why("busy") && why("format") && why("offline") && why("server"));
        assert!(!why("timeout") && !why("lost"), "an answer that never came may have been paid for");
    }

    #[test]
    fn past_the_day_or_the_plan_it_is_refused_in_words() {
        let day = |a_day, left| Budget { left, a_day, set_by_person: false, spent_today: 900 };
        assert!(fits(&day(Some(1000), Some(5000)), 100).is_ok());
        let past = fits(&day(Some(1000), Some(5000)), 101).unwrap_err();
        assert_eq!(past.code, "sound.cap");
        assert!(past.message.contains("1,000 a day") && past.hint.as_deref().unwrap_or_default().contains("Settings"), "{past:?}");
        assert_eq!(fits(&day(Some(100_000), Some(50)), 100).unwrap_err().code, "sound.credits");
        assert_eq!(fits(&day(None, None), 1).unwrap_err().code, "sound.no_cap");
    }
}
