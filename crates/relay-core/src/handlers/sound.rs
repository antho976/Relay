//! `sound.*` (BUS.md §10.26, docs/SOUND.md): what a batch of sounds would cost, making it, and
//! hearing for an agent that cannot. Requests, decoding and the files run with nothing locked; a
//! batch is a job of its own (`sound::make`) that `sound.make` and `sound.wait` wait for.

use crate::engine::{Ctx, Engine, Unlocked};
use crate::handlers::notes::{assert_actor_project, check_project};
use crate::sound::{self, judge::Want, make, spend};
use crate::video::eleven;
use relay_bus::error::BusError;
use relay_bus::ops::sound::{Check, CheckIn, Kept, List, ListOut, Make, MakeOut, Place, PlaceOut, Plan, Voices, Wait, MAX_WAIT_MS};
use relay_bus::ops::video::VoicesOut;
use relay_bus::types::Id;
use std::path::{Path, PathBuf};
use std::time::Duration;

fn check_mine(ctx: &Unlocked, project_id: Id) -> Result<(), BusError> {
    let (session_id, agent) = (ctx.actor_session_id(), ctx.actor.is_agent());
    ctx.read(|conn| check_project(conn, project_id, session_id, agent))
}

fn wait_for(timeout_ms: Option<u64>) -> Duration {
    Duration::from_millis(timeout_ms.unwrap_or(10 * 60 * 1000).min(MAX_WAIT_MS))
}

/// The sound an agent names: in its own checkout, or a take of its project. The person names any.
fn heard_path(ctx: &Unlocked, p: &CheckIn) -> Result<PathBuf, BusError> {
    let raw = Path::new(p.path.trim());
    let session_id = ctx.actor_session_id();
    let (project, chosen) = ctx.read(|conn| crate::handlers::file::root_choice(conn, session_id, p.project_id, None))?;
    let root = crate::handlers::file::root_verify(&project, chosen, "sound.path")?;
    let path = if raw.is_absolute() { raw.to_path_buf() } else { root.join(raw) };
    let real = std::fs::canonicalize(&path).map_err(|_| BusError::invalid("sound.path", format!("no file {}", p.path)))?;
    let takes = sound::folder(ctx.engine(), p.project_id);
    let mine = real.starts_with(&root) || std::fs::canonicalize(takes).is_ok_and(|takes| real.starts_with(takes));
    if ctx.actor.is_agent() && !mine {
        return Err(BusError::refused("sound.path", format!("{} is not in your checkout", p.path)));
    }
    if !real.is_file() {
        return Err(BusError::invalid("sound.path", format!("{} is not a file", p.path)));
    }
    Ok(real)
}

pub fn register(e: &mut Engine) {
    e.register_unlocked::<Plan>(|ctx, p| {
        check_mine(ctx, p.project_id)?;
        make::plan(ctx.engine(), &spend::By::of(ctx, p.project_id)?, &make::read(ctx.engine(), p.project_id, &p.sounds, false)?)
    });

    // Staged: the takes are made by a job of their own, and waited for, with nothing locked.
    e.register_staged::<Make, MakeOut>(|ctx, p| {
        check_mine(ctx, p.project_id)?;
        let by = spend::By::of(ctx, p.project_id)?;
        let engine = ctx.engine().arc().ok_or_else(|| BusError::unavailable("sound.stopped", "Relay is closing"))?;
        let mut items = make::read(&engine, p.project_id, &p.sounds, p.again.unwrap_or(false))?;
        let mut places = std::collections::HashSet::new();
        for item in &mut items {
            let Some(to) = item.spec.to.as_deref() else { continue };
            // Every place is looked at before anything is paid for.
            let target = sound::target(ctx, p.project_id, to)?;
            if !places.insert(target.path()) {
                return Err(BusError::invalid("sound.to", format!("two sounds go to {to}")));
            }
            item.to = Some(target);
        }
        let job = make::start(&engine, by, items)?;
        Ok(make::wait(&engine, &job, wait_for(p.timeout_ms)))
    }, |ctx: &mut Ctx, p, out| {
        ctx.set_project(p.project_id);
        Ok(out)
    });

    e.register_unlocked::<Wait>(|ctx, p| {
        check_mine(ctx, p.project_id)?;
        let job = make::job(ctx.engine(), p.project_id, p.job)?;
        Ok(make::wait(ctx.engine(), &job, wait_for(p.timeout_ms)))
    });

    e.register_unlocked::<Check>(|ctx, p| {
        check_mine(ctx, p.project_id)?;
        let path = heard_path(ctx, &p)?;
        let want = Want { expect: p.expect, count: p.count, looped: p.looped.unwrap_or(false), mono: p.mono.unwrap_or(false) };
        let title = path.file_name().map(|n| n.to_string_lossy().into_owned()).unwrap_or_default();
        sound::check(ctx.engine(), &path, &want, &sound::look_path(ctx.engine(), p.project_id), &title).map(|(out, _)| out)
    });

    e.register_unlocked::<List>(|ctx, p| {
        check_mine(ctx, p.project_id)?;
        let folder = sound::folder(ctx.engine(), p.project_id);
        let holds = p.name.as_deref().map(str::to_lowercase).unwrap_or_default();
        let mut names: Vec<String> = std::fs::read_dir(&folder).into_iter().flatten().flatten().filter(|e| e.path().is_dir())
            .map(|e| e.file_name().to_string_lossy().into_owned()).filter(|n| !n.starts_with('.') && n.to_lowercase().contains(&holds)).collect();
        names.sort();
        let sounds = names.into_iter().map(|name| Kept {
            takes: sound::kept(&folder.join(&name), None).iter().map(|(file, k)| sound::take(file, k)).collect(),
            placed: sound::placed_of(ctx.engine(), p.project_id, &name), name,
        }).filter(|s| !s.takes.is_empty()).collect();
        // What the plan said last: listing asks the network nothing it need not.
        let budget = spend::budget(ctx.engine(), &eleven::plan(ctx.engine(), false).unwrap_or_default());
        Ok(ListOut { folder: folder.display().to_string(), sounds, budget })
    });

    // Staged: the file may be converted. Like design.asset.add it changes no row, so it emits
    // nothing (BUS.md §3.3's exemption); the checkout's watcher tells of the file.
    e.register_staged::<Place, PlaceOut>(|ctx, p| {
        check_mine(ctx, p.project_id)?;
        let (file, _) = sound::find(ctx.engine(), p.project_id, &p.take)?;
        let target = sound::target(ctx, p.project_id, &p.to)?;
        let replaced = sound::place(ctx.engine(), p.project_id, &file, &p.take, &target, p.mono.unwrap_or(false))?;
        Ok(PlaceOut { path: target.path().display().to_string(), replaced })
    }, |ctx: &mut Ctx, p, out| {
        assert_actor_project(ctx, p.project_id)?;
        ctx.set_project(p.project_id);
        Ok(out)
    });

    e.register_unlocked::<Voices>(|ctx, p| Ok(VoicesOut { voices: eleven::voices_like(ctx.engine(), p.search.as_deref())? }));
}
