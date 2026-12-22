//! `machine.turns`, `machine.claim`, `machine.release`. The line itself is `crate::turns`.

use crate::engine::{Ctx, Engine, IntoBus};
use crate::sessions;
use crate::turns::{self, Ask, Room};
use relay_bus::error::BusError;
use relay_bus::ops::machine::{Claim, ClaimIn, Ended, EndedOut, Release, ReleaseOut, RunGet, RunOpen, RunStop, Turns};
use std::time::Duration;

pub fn register(e: &mut Engine) {
    e.register_unlocked::<Turns>(|ctx, _| Ok(turns::listed(ctx.engine())));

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
            let mut asked = ask(p.clone())?;
            // A background run's process: the run is its from here.
            if let Some(run) = asked.run {
                crate::runs::check(ctx.engine(), run, session.as_ref().map(|(id, _)| *id), !ctx.actor.is_agent())?;
                crate::runs::link(ctx.engine(), run, &asked)?;
                asked.expect = crate::runs::get(ctx.engine(), run, 0)?.expect_minutes;
            }
            let run = asked.run;
            let (id, new) = match p.turn_id {
                Some(id) => (ctx.engine().turns.hand_over(id, session.map(|(id, _)| id), asked)?, true),
                None => ctx.engine().turns.ask(session, asked, &room)?,
            };
            // The grant itself is the worker's, a few milliseconds later and off this request.
            // Asked for again, a turn is as it was: said to have changed, it woke whoever waits
            // for a change to ask again, for as long as they waited.
            ctx.after_commit(move |engine| {
                if let Some(run) = run {
                    crate::runs::saved(&engine, run);
                }
                if new {
                    turns::announce(&engine);
                    turns::nudge();
                }
            });
            ctx.engine().turns.get(id).ok_or_else(|| BusError::internal("the turn vanished"))
        },
    );

    // Why is read off the store (the kernel's counters); the telling writes its own, afterwards.
    // A background run's end is found by its run, whose turn may be gone since a restart, and
    // told as the run's.
    e.register_staged::<Ended, Result<Option<turns::Ending>, Option<String>>>(
        |ctx, p| match p.run_id {
            Some(run) => {
                crate::runs::check(ctx.engine(), run, ctx.actor_session_id(), !ctx.actor.is_agent())?;
                Ok(Err(turns::report_run(ctx.engine(), run, p.signal)))
            }
            None => turns::report(ctx.engine(), p.turn_id, ctx.actor_session_id(), !ctx.actor.is_agent(), p.signal).map(Ok),
        },
        |ctx: &mut Ctx, p, ending| match ending {
            Ok(ending) => {
                let why = ending.as_ref().map(|ending| ending.why().to_string());
                if let Some(ending) = ending {
                    ctx.after_commit(move |engine| turns::tell(&engine, ending));
                }
                Ok(EndedOut { why })
            }
            Err(why) => {
                let (run, code, signal, told) = (p.run_id.unwrap_or_default(), p.code, p.signal, why.clone());
                ctx.after_commit(move |engine| crate::runs::ended(&engine, run, crate::runs::End::Said { code, signal, why: told }));
                Ok(EndedOut { why })
            }
        },
    );

    e.register::<RunOpen>(|ctx: &mut Ctx, p| {
        let session = match ctx.actor_session_id() {
            Some(id) => Some((id, sessions::by_id(ctx.tx(), id)?.ok_or_else(|| BusError::internal("bound session vanished"))?.session.name)),
            None if ctx.actor.is_agent() => return Err(BusError::actor("a background run needs a bound agent session")),
            None => None,
        };
        let invalid = |message: &str| Err(BusError::invalid("machine.run", message));
        let what = p.what.split_whitespace().collect::<Vec<_>>().join(" ");
        if what.is_empty() || what.chars().count() > 120 {
            return invalid("say what it is, in up to 120 characters");
        }
        let command = p.command.trim().to_string();
        if command.is_empty() || command.len() > 4000 || command.contains('\n') {
            return invalid("the command, on one line of up to 4000 characters");
        }
        if p.cwd.as_deref().is_some_and(|cwd| !std::path::Path::new(cwd).is_absolute() || cwd.contains('\n')) {
            return invalid("cwd is an absolute folder");
        }
        if p.expect_minutes.is_some_and(|minutes| minutes == 0 || minutes > 7 * 24 * 60) {
            return invalid("expect_minutes is from 1 to a week's");
        }
        let run = crate::runs::open(ctx.engine(), session, what, command, p.cwd, p.expect_minutes);
        let id = run.run_id;
        ctx.after_commit(move |engine| {
            crate::runs::saved(&engine, id);
            turns::announce(&engine);
        });
        Ok(run)
    });

    // Waits for the run off the store, at most WAIT_MAX_S.
    e.register_unlocked::<RunGet>(|ctx, p| {
        crate::runs::check(ctx.engine(), p.run_id, ctx.actor_session_id(), true)?;
        if let Some(seconds) = p.wait_s.filter(|seconds| *seconds > 0) {
            crate::runs::wait(ctx.engine(), p.run_id, Duration::from_secs(u64::from(seconds.min(crate::runs::WAIT_MAX_S))));
        }
        crate::runs::get(ctx.engine(), p.run_id, p.lines.unwrap_or(0))
    });

    // Signals its process, and ends one not started, off the store: the end is told with writes
    // of its own.
    e.register_staged::<RunStop, relay_bus::ops::machine::Run>(
        |ctx, p| {
            let person = !ctx.actor.is_agent();
            crate::runs::check(ctx.engine(), p.run_id, ctx.actor_session_id(), person)?;
            let engine = ctx.engine().arc().ok_or_else(|| BusError::internal("the engine is stopping"))?;
            crate::runs::stop(&engine, p.run_id, if person { "by the person" } else { "by its session" })
        },
        |_, _, run| Ok(run),
    );

    e.register::<Release>(|ctx: &mut Ctx, p| {
        let (session, person) = (ctx.actor_session_id(), !ctx.actor.is_agent());
        // A background run's turn is its process's, and ends with it (`machine.run.stop`).
        let released = ctx.engine().turns.release(|id, holder, run| !run && match p.turn_id {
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
    // A background run may need no more than any command: it still has a turn, to be shown, and
    // to hand to what it leaves running.
    if !p.memory_gb.is_finite() || !gpu.is_finite() || p.memory_gb < 0.0 || gpu < 0.0 || p.memory_gb + gpu <= 0.0 && p.run_id.is_none() && p.turn_id.is_none() {
        return invalid("say how many GB of memory, or of graphics memory, it will take at its largest");
    }
    if p.at_once == Some(0) || p.at_once.is_some() && p.kind.is_none() {
        return invalid("at_once is how many of `kind` may run together, from 1");
    }
    if p.run_id.is_some() && p.pid.is_none() {
        return invalid("a background run's turn is its process's: say which (`pid`)");
    }
    let kind = p.kind.map(|kind| kind.trim().to_ascii_lowercase()).filter(|kind| !kind.is_empty());
    Ok(Ask {
        what, memory: p.memory_gb * 1024.0, gpu: gpu * 1024.0, kind, at_once: p.at_once, alone: p.alone.unwrap_or(false),
        pid: p.pid, minutes: p.minutes.map(|minutes| minutes.clamp(1, turns::CLAIM_MAX_MINUTES)),
        command: p.command.map(|command| command.trim().to_string()).filter(|command| !command.is_empty() && command.len() <= 4000 && !command.contains('\n')),
        cwd: p.cwd.filter(|cwd| std::path::Path::new(cwd).is_absolute() && !cwd.contains('\n')),
        run: p.run_id, expect: None,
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

/// A session closed: its background runs are stopped, its turns go back, and whoever waited may
/// start.
pub fn release_session(engine: &Engine, session_id: relay_bus::types::Id) {
    if let Some(engine) = engine.arc() {
        crate::runs::session_closed(&engine, session_id);
        crate::split::closed(&engine, session_id);
    }
    if engine.turns.release(|_, holder, _| holder == Some(session_id)) > 0 {
        turns::announce(engine);
        turns::nudge();
    }
}
