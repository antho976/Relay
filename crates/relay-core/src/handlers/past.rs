//! `past.*` (docs/engine/PAST.md): what past chats came to, searched. The rows are `crate::past`'s.

use crate::engine::{Engine, Unlocked};
use crate::past;
use crate::sessions;
use relay_bus::ops::past::*;
use relay_bus::types::Id;
use relay_bus::BusError;

/// Whose past `ctx`'s caller may read: an agent its own project's (`None` for the person: all),
/// and whether that takes in the turns that read the person's own data.
fn reach(ctx: &mut Unlocked) -> Result<(Option<Id>, bool), BusError> {
    if !ctx.actor.is_agent() {
        return Ok((None, true));
    }
    let id = ctx.actor_session_id().ok_or_else(|| BusError::actor("agent actor is not bound to a live session"))?;
    ctx.read(|conn| {
        let project = sessions::by_id(conn, id)?.ok_or_else(|| BusError::actor("bound session vanished"))?.session.project_id;
        let personal = crate::plugins::enabled_ids(conn, project).map_err(crate::engine::internal)?.iter().any(|id| id == "your-data");
        Ok((Some(project), personal))
    })
}

pub fn register(e: &mut Engine) {
    e.register_unlocked::<Search>(|ctx, p| {
        let (own, personal) = reach(ctx)?;
        if own.is_some() && p.project_id.is_some() && p.project_id != own {
            return Err(BusError::not_own("project"));
        }
        let query = p.query.trim();
        if query.is_empty() || query.chars().count() > 4000 {
            return Err(BusError::invalid("past.query", "query is what to find, in words: at most 4000 characters"));
        }
        let project = own.or(p.project_id);
        let most = p.limit.unwrap_or(5).clamp(1, 20) as usize;
        past::with_db(ctx.engine(), |db| {
            let found = db.find(query, project, personal, most)?;
            Ok(SearchOut { hits: db.hits(&found, query)?, kept: db.held(project)? })
        })
    });
    e.register_unlocked::<Get>(|ctx, p| {
        let (own, personal) = reach(ctx)?;
        // Another project's reads as none: an agent is not told what is kept elsewhere.
        past::with_db(ctx.engine(), |db| db.turn(p.id))?
            .filter(|(turn, theirs)| own.is_none_or(|own| own == turn.project_id) && (personal || !theirs)).map(|(turn, _)| turn)
            .ok_or_else(|| BusError::not_found("past.not_found", format!("no past turn {}", p.id)))
    });
}
