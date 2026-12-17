//! `machine.turns`, `machine.claim`, `machine.release`. The line itself is `crate::turns`.

use crate::engine::{Ctx, Engine, IntoBus};
use crate::sessions;
use crate::turns::{self, Ask, Room};
use relay_bus::error::BusError;
use relay_bus::ops::machine::{Claim, ClaimIn, Ended, EndedOut, Release, ReleaseOut, Turns};

pub fn register(e: &mut Engine) {
    e.register_unlocked::<Turns>(|ctx, _| Ok(ctx.engine().turns.list()));

    // What the machine has left is asked with the store released: `nvidia-smi` is a subprocess.
    e.register_staged::<Claim, Room>(
        |_, p| {
            let ask = p.gpu_gb.is_some_and(|gb| gb > 0.0);
            let gpu = if ask { crate::machine::refresh_gpu() } else { crate::machine::gpu() };
            Room::read(gpu.as_deref()).ok_or_else(|| BusError::unavailable("machine.unreadable", "this system does not say how much memory is free (no /proc/meminfo)"))
        },
        |ctx: &mut Ctx, p, room| {
            let session = match ctx.actor_session_id() {
                Some(id) => {
                    let row = sessions::by_id(ctx.tx(), id)?.ok_or_else(|| BusError::internal("bound session vanished"))?;
                    Some((id, row.session.name))
                }
                None if ctx.actor.is_agent() => return Err(BusError::actor("a turn on the machine needs a bound agent session")),
                None => None,
            };
            let id = match p.turn_id {
                Some(id) => ctx.engine().turns.hand_over(id, session.map(|(id, _)| id), ask(p)?)?,
                None => ctx.engine().turns.ask(session, ask(p)?, &room)?,
            };
            // The grant itself is the worker's, a few milliseconds later and off this request.
            ctx.after_commit(move |engine| {
                turns::announce(&engine);
                turns::nudge();
            });
            ctx.engine().turns.get(id).ok_or_else(|| BusError::internal("the turn vanished"))
        },
    );

    // Why is read off the store (the kernel's counters); the telling writes its own, afterwards.
    e.register_staged::<Ended, Option<turns::Ending>>(
        |ctx, p| turns::report(ctx.engine(), p.turn_id, ctx.actor_session_id(), !ctx.actor.is_agent(), p.signal),
        |ctx: &mut Ctx, _, ending| {
            let why = ending.as_ref().map(|ending| ending.why().to_string());
            if let Some(ending) = ending {
                ctx.after_commit(move |engine| turns::tell(&engine, ending));
            }
            Ok(EndedOut { why })
        },
    );

    e.register::<Release>(|ctx: &mut Ctx, p| {
        let (session, person) = (ctx.actor_session_id(), !ctx.actor.is_agent());
        let released = ctx.engine().turns.release(|id, holder| match p.turn_id {
            Some(wanted) => id == wanted && (person || holder == session),
            None => holder == session,
        });
        if released == 0 {
            if let Some(turn) = p.turn_id.and_then(|id| ctx.engine().turns.get(id)) {
                return Err(BusError::conflict("machine.not_yours", format!("turn {} is {}'s", turn.turn_id, turn.session.as_deref().unwrap_or("the person")))
                    .with_hint("only its holder or the person can give it back"));
            }
        } else {
            ctx.after_commit(|engine| {
                turns::announce(&engine);
                turns::nudge();
            });
        }
        Ok(ReleaseOut { released: u32::try_from(released).bus()? })
    });
}

fn ask(p: ClaimIn) -> Result<Ask, BusError> {
    let invalid = |message: &str| Err(BusError::invalid("machine.claim", message));
    let gpu = p.gpu_gb.unwrap_or(0.0);
    let what = p.what.split_whitespace().collect::<Vec<_>>().join(" ");
    if what.is_empty() || what.chars().count() > 120 {
        return invalid("say what you will run, in up to 120 characters");
    }
    if !p.memory_gb.is_finite() || !gpu.is_finite() || p.memory_gb < 0.0 || gpu < 0.0 || p.memory_gb + gpu <= 0.0 {
        return invalid("say how many GB of memory, or of graphics memory, it will take at its largest");
    }
    if p.at_once == Some(0) || p.at_once.is_some() && p.kind.is_none() {
        return invalid("at_once is how many of `kind` may run together, from 1");
    }
    let kind = p.kind.map(|kind| kind.trim().to_ascii_lowercase()).filter(|kind| !kind.is_empty());
    Ok(Ask {
        what, memory: p.memory_gb * 1024.0, gpu: gpu * 1024.0, kind, at_once: p.at_once, alone: p.alone.unwrap_or(false),
        pid: p.pid, minutes: p.minutes.map(|minutes| minutes.clamp(1, turns::CLAIM_MAX_MINUTES)),
        command: p.command.map(|command| command.trim().to_string()).filter(|command| !command.is_empty() && command.len() <= 4000 && !command.contains('\n')),
        cwd: p.cwd.filter(|cwd| std::path::Path::new(cwd).is_absolute() && !cwd.contains('\n')),
    })
}

/// A session's agent exited, by itself or killed. Its jobs that went with it were ended, and are
/// told as such; one still running keeps its turn, which ends with it.
pub fn session_exited(engine: &std::sync::Arc<Engine>, session_id: relay_bus::types::Id) {
    turns::session_gone(engine, session_id);
    if engine.turns.release_claims(session_id) > 0 {
        turns::announce(engine);
    }
    turns::nudge();
}

/// A session closed: its turns go back, and whoever waited may start.
pub fn release_session(engine: &Engine, session_id: relay_bus::types::Id) {
    if engine.turns.release(|_, holder| holder == Some(session_id)) > 0 {
        turns::announce(engine);
        turns::nudge();
    }
}
