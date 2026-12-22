//! `relay serve` (and `relay serve --remote`, which adds the phone door in the same process) does
//! this: take the instance lock, become the subreaper for everything below it, open the store
//! exclusively, build the engine, open the socket door, run until quit. The desktop app is a
//! client of this socket; it does not host an engine.

use crate::engine::Engine;
use crate::paths::Instance;
use crate::socket::{BindError, InstanceLock, SocketServer};
use crate::store::Store;
use anyhow::Result;
use std::path::PathBuf;
use std::sync::Arc;

/// A running engine with its socket door. Keep it alive; drop to stop.
pub struct Served {
    pub engine: Arc<Engine>,
    pub socket: SocketServer,
}

impl Served {
    /// Stop: no new requests, the socket door closed and its connections ended, then every
    /// child killed and marked restorable. The door goes first, so nothing a client sends can
    /// land after [`Engine::shutdown`] has drained the PTYs (RA-333). A mirror still open has
    /// its adb forward removed before this returns: its worker would do it on the way out, but
    /// the process exits without waiting for it, and adb would keep the port until it restarts.
    pub fn stop(self) {
        let Served { engine, socket } = self;
        engine.request_quit();
        crate::aide::shutdown(&engine);
        crate::clips::shutdown(&engine);
        drop(socket);
        let mirrors: Vec<_> = engine.mirrors.lock().unwrap().values().cloned().collect();
        engine.shutdown();
        crate::handlers::device::remove_mirror_forwards(&engine, &mirrors);
    }
}

/// Take the instance lock, open the store (exclusive), build the engine, bind the socket. Does
/// not block.
pub async fn start(instance: Instance, store_path: Option<PathBuf>) -> Result<Served, BindError> {
    // The lock first: a second engine for this instance is told so, before it opens a store
    // or runs recovery on one (RA-624).
    let lock = InstanceLock::take(instance)?;
    // Before any child exists: a session descendant that double-forks must land under the
    // engine, not init, or the socket door would take it for the user (RA-096, D165).
    let subreaper = crate::peer::become_subreaper();
    if !subreaper {
        tracing::warn!(error = %std::io::Error::last_os_error(), "could not become a child subreaper; a session's orphans can claim the user actor");
    }
    // The instance's folder holds the store and the databases beside it (threads, money,
    // arbiter, gym); older installs made it 0755. A store path chosen by the caller keeps its
    // folder as it is.
    if store_path.is_none() {
        crate::private::private_data_dir(&instance.data_dir());
    }
    let path = store_path.unwrap_or_else(|| instance.store_path());
    let store = Store::open(&path, true).map_err(BindError::Other)?;
    let engine = Engine::new(instance, store);
    // The smoke run's stock photos come from saved answers, on the test instance only, which
    // otherwise never goes online (pictures-SPEC-v2 §1.11).
    if instance == Instance::Test {
        if let Some(dir) = std::env::var_os("RELAY_PICTURE_FIXTURES").map(PathBuf::from).filter(|dir| dir.is_absolute() && dir.is_dir()) {
            crate::pictures::set_fake_fetch(&engine, Arc::new(crate::pictures::net::Fixtures { dir }));
        }
    }
    if subreaper {
        crate::peer::spawn_orphan_reaper(&engine);
    }
    if let Err(e) = crate::recovery::run_with(&engine, crate::recovery::DirtyScan::Deferred) {
        tracing::warn!(error = %e, "crash recovery failed; continuing");
    }
    // Your data on for the chats with no folder of a store from before the plugin (once).
    if let Err(e) = crate::handlers::workspace::your_data_at_home(&engine) {
        tracing::warn!(error = %e, "switching Your data on for the chats with no folder");
    }
    // Mirror forwards the last run of this engine left open (it crashed, or quit before adb).
    crate::handlers::device::clear_stale_forwards(&engine);
    // Renders this engine's last run left queued or running did not finish (video::jobs).
    crate::video::jobs::reconcile(&engine);
    crate::video::kit::warm(&engine);
    // Plugin texts from the folder the person set, before anything writes them out.
    crate::plugin_folder::spawn(&engine);
    // Every checkout picks up the app-wide skill folders once at start, so a workspace that
    // already existed when a skill was installed does not wait for its next launch (D147).
    // One shot on a worker, not a timer: nothing here repeats.
    let skills = engine.clone();
    std::thread::Builder::new()
        .name("skill-materialize".into())
        .spawn(move || crate::skills::refresh_all(&skills))
        .ok();
    // Branches whose PR merged after their session closed (branch_cleanup).
    crate::branch_cleanup::spawn_sweeper(&engine);
    // What GitHub says of each open chat's branch, beside its name in the window (chat_pr).
    crate::chat_pr::spawn(&engine);
    // What chats came to while this was not running, or before it was kept (past).
    crate::past::spawn(&engine);
    // Retention: soft-deleted rows past the undo window, old notifications and mail (purge).
    crate::purge::spawn_timer(&engine);
    crate::gaming::spawn_worker(&engine);
    // Memory running short while agents work is said once, to the person and the biggest user.
    crate::machine::spawn_watch(&engine);
    // Turns on the machine start as room comes free (turns).
    crate::turns::spawn_worker(&engine);
    // Background runs the last engine left going take their turns again, or are told lost (runs).
    crate::runs::restore(&engine);
    // Jobs split over chats go on from where the last engine left them (split).
    crate::split::spawn(&engine);
    {
        let engine = engine.clone();
        let _ = std::thread::Builder::new().name("undo-sweep".into()).spawn(move || crate::undo::sweep(&engine));
    }
    // Arbiter's strategies wake on their bars (arbiter::spawn_runner).
    crate::arbiter::spawn_runner(&engine);
    // Aide's jobs wake on their schedules and on the person's data (aide::spawn).
    crate::aide::spawn(&engine);
    // Clips: VODs worked on one at a time, renders watched, approved clips posted (clips::spawn).
    crate::clips::spawn(&engine);
    // Banks connected through Plaid are read every four hours, where Plaid is set up (plaid).
    crate::plaid::spawn_timer(&engine);
    // A design is drawn here when no desktop app offers to (design_render::draw_here). The
    // v4 app's smoke run measures the app's own renderer, so it asks for this one off.
    if !(instance == Instance::Test && std::env::var_os("RELAY_NO_OWN_RENDERER").is_some()) {
        crate::design_render::draw_here(&engine);
    }
    let socket = lock.bind(engine.clone()).await?;
    Ok(Served { engine, socket })
}

/// `relay serve`: start, then block until `app.quit` or SIGINT/SIGTERM.
pub async fn serve(instance: Instance, store_path: Option<PathBuf>) -> Result<(), BindError> {
    let served = start(instance, store_path).await?;
    tracing::info!(instance = %instance, store = %served.engine.store.path().display(), "engine up");
    let quit = served.engine.clone();
    tokio::select! {
        _ = quit.wait_quit() => tracing::info!("app.quit received"),
        _ = tokio::signal::ctrl_c() => tracing::info!("SIGINT"),
        _ = sigterm() => tracing::info!("SIGTERM"),
    }
    served.stop();
    Ok(())
}

async fn sigterm() {
    match tokio::signal::unix::signal(tokio::signal::unix::SignalKind::terminate()) {
        Ok(mut s) => {
            s.recv().await;
        }
        Err(_) => std::future::pending::<()>().await,
    }
}
