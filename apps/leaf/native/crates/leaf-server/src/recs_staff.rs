//! "From the artist of X" (features.md #11, 2026-11-28): a new series by the artist or writer of
//! one you are into. Readers' recommendations follow taste and reach a new series late, when few
//! have read it; its creators' names reach it at once.
//!
//! Once a day, with the picks: one AniList request more ([`QUERY`], in the background lane) for the
//! staff of your most weighted series ([`crate::recs::weight`]: a binge, your stars) and their
//! other works, newest first. A work still coming out, a comic, not adult, not yours or hidden,
//! one per creator and [`MOST`] in all, joins the Top picks near their top with its reason; its
//! titles are looked for on your sources within the same daily allowance as the rest.

use std::collections::HashSet;

use serde_json::Value;

use crate::recs::{Media, Mine, Scored, unwanted, weight};

/// Your series asked about: the ones you are most into.
pub const SERIES: usize = 6;
/// Picks from creators, at most.
pub const MOST: usize = 3;
/// Only series weighing this much lead to their creators' other works (reading it lately, a
/// binge, four or five stars).
pub const WEIGHT: f64 = 1.4;

/// The staff of up to [`SERIES`] titles (`$ids`) and their newest comics. `MEDIA` is recs.rs's.
pub fn query(media_fields: &str) -> String {
    format!(
        "query($ids:[Int]){{ Page(perPage:{SERIES}){{ media(id_in:$ids,type:MANGA){{ id staff(perPage:4,sort:RELEVANCE){{ edges{{ role node{{ id staffMedia(perPage:6,sort:START_DATE_DESC,type:MANGA){{ nodes{{ {media_fields} }} }} }} }} }} }} }} }}"
    )
}

/// A creator of one of your series, and their works.
#[derive(Clone, Debug, PartialEq)]
pub struct Creator {
    /// The AniList id of your series.
    pub of: i64,
    pub staff: i64,
    /// AniList's role: "Story & Art", "Art", "Story", "Original Creator"…
    pub role: String,
    pub works: Vec<Media>,
}

pub fn parse(data: &Value) -> Vec<Creator> {
    let mut out = Vec::new();
    for m in data["Page"]["media"].as_array().into_iter().flatten() {
        let Some(of) = m["id"].as_i64() else { continue };
        for e in m["staff"]["edges"].as_array().into_iter().flatten() {
            let Some(staff) = e["node"]["id"].as_i64() else { continue };
            let works = e["node"]["staffMedia"]["nodes"].as_array().into_iter().flatten().filter_map(Media::of).collect();
            out.push(Creator { of, staff, role: e["role"].as_str().unwrap_or("").to_string(), works });
        }
    }
    out
}

/// A role that made the comic: its story or its art ("Story (chs 1-92)", "Art", "Original
/// Creator"), not its translation, lettering or a novel's illustrations (AniList lists those too).
pub fn creative(role: &str) -> bool {
    let r = role.to_lowercase();
    (r.contains("story") || r.starts_with("art") || r.contains("& art") || r.contains("original")) && !r.contains("translat")
}

/// "From the artist of X", by the role.
pub fn reason(role: &str, title: &str) -> String {
    let r = role.to_lowercase();
    let who = match (r.contains("art"), r.contains("story") || r.contains("original")) {
        (true, true) => "creator",
        (true, false) => "artist",
        _ => "writer",
    };
    format!("From the {who} of {title}")
}

/// The series of yours to ask about: read, known to AniList, weighing [`WEIGHT`] or more, most
/// weighted first.
pub fn asked(mine: &[Mine]) -> Vec<(i64, f64)> {
    let mut v: Vec<(i64, f64)> = mine.iter().filter(|s| s.read).filter_map(|s| Some((s.al?, weight(s)))).filter(|(_, w)| *w >= WEIGHT).collect();
    v.sort_by(|a, b| b.1.total_cmp(&a.1).then(a.0.cmp(&b.0)));
    v.truncate(SERIES);
    v
}

/// The picks: per creator the newest work still coming out (or finished) that is a comic, not
/// adult, not hidden, not yours and not already scored, one per creator, [`MOST`] in all, your
/// most weighted series first. Each scores `at` (a place near the top of the picks).
pub fn picks(creators: &[Creator], mine: &[Mine], scored: &[Scored], hidden: &HashSet<i64>, at: f64) -> Vec<Scored> {
    let mine_al: HashSet<i64> = mine.iter().filter_map(|s| s.al).collect();
    let order = asked(mine);
    let mut seen_staff: HashSet<i64> = HashSet::new();
    let mut taken: HashSet<i64> = scored.iter().map(|s| s.media.id).collect();
    let mut out = Vec::new();
    for (of, _) in &order {
        let Some(me) = mine.iter().find(|s| s.al == Some(*of)) else { continue };
        for c in creators.iter().filter(|c| c.of == *of && creative(&c.role)) {
            if out.len() >= MOST || !seen_staff.insert(c.staff) {
                continue;
            }
            let pick = c.works.iter().find(|m| {
                m.id != *of && !mine_al.contains(&m.id) && !taken.contains(&m.id) && !unwanted(m, hidden) && matches!(m.status.as_str(), "RELEASING" | "FINISHED") && crate::recs::in_space(m, mine).is_none()
            });
            if let Some(m) = pick {
                taken.insert(m.id);
                out.push(Scored { media: m.clone(), score: at, from: vec![(me.work, me.title.clone())], why: Some(reason(&c.role, &me.title)) });
            }
        }
    }
    out
}

#[cfg(test)]
mod tests {
    use super::*;
    use serde_json::json;

    fn media(id: i64, title: &str, status: &str) -> Value {
        json!({ "id": id, "title": { "english": title }, "format": "MANGA", "status": status, "isAdult": false })
    }

    fn fixture() -> Value {
        json!({ "Page": { "media": [
            { "id": 1, "staff": { "edges": [
                { "role": "Art", "node": { "id": 501, "staffMedia": { "nodes": [media(1, "Nano Machine", "RELEASING"), media(90, "New Thing", "RELEASING"), media(91, "Older Thing", "FINISHED")] } } },
                { "role": "Story", "node": { "id": 502, "staffMedia": { "nodes": [media(92, "A Novel", "RELEASING")] } } },
            ] } },
            { "id": 2, "staff": { "edges": [
                { "role": "Story & Art", "node": { "id": 501, "staffMedia": { "nodes": [media(93, "Same Artist Again", "RELEASING")] } } },
                { "role": "Original Creator", "node": { "id": 503, "staffMedia": { "nodes": [media(94, "Cancelled One", "CANCELLED"), media(95, "Their Webtoon", "RELEASING")] } } },
            ] } },
        ] } })
    }

    fn mine() -> Vec<Mine> {
        vec![
            Mine { work: 101, title: "Nano Machine".into(), al: Some(1), read: true, momentum: 9.0, ..Default::default() },
            Mine { work: 102, title: "Murim Login".into(), al: Some(2), read: true, stars: Some(4), ..Default::default() },
            Mine { work: 103, title: "Plain".into(), al: Some(3), read: true, ..Default::default() },
        ]
    }

    #[test]
    fn creators_and_their_works_parse() {
        let c = parse(&fixture());
        assert_eq!(c.len(), 4);
        assert_eq!((c[0].of, c[0].staff, c[0].role.as_str(), c[0].works.len()), (1, 501, "Art", 3));
    }

    #[test]
    fn only_story_and_art_count_as_making_it() {
        for r in ["Story", "Story (chs 1-92)", "Art", "Art (chs 1-179)", "Story & Art", "Original Creator"] {
            assert!(creative(r), "{r}");
        }
        for r in ["Translator (English; vols 1-9)", "Illustration", "Lettering", "Editing", "Assistant"] {
            assert!(!creative(r), "{r}");
        }
    }

    #[test]
    fn the_reason_names_the_role() {
        assert_eq!(reason("Art", "X"), "From the artist of X");
        assert_eq!(reason("Story", "X"), "From the writer of X");
        assert_eq!(reason("Story & Art", "X"), "From the creator of X");
        assert_eq!(reason("Original Creator", "X"), "From the writer of X");
    }

    #[test]
    fn only_series_you_are_into_are_asked_about_most_first() {
        assert_eq!(asked(&mine()), [(1, 2.0), (2, 1.4)], "a plain one isn't asked about");
    }

    #[test]
    fn one_new_work_per_creator_never_yours_scored_or_stopped() {
        let mut creators = parse(&fixture());
        // A work that is no comic (a novel) isn't one.
        creators[1].works[0].format = "NOVEL".into();
        let scored = vec![Scored { media: Media { id: 91, ..Default::default() }, score: 9.0, from: vec![], why: None }];
        let p = picks(&creators, &mine(), &scored, &HashSet::new(), 5.0);
        let got: Vec<(i64, &str)> = p.iter().map(|s| (s.media.id, s.why.as_deref().unwrap())).collect();
        assert_eq!(got, [(90, "From the artist of Nano Machine"), (95, "From the writer of Murim Login")], "501 once, 502's novel and 503's cancelled one left out");
        assert!(p.iter().all(|s| s.score == 5.0 && s.reason().starts_with("From the")));
        let hidden: HashSet<i64> = [90].into();
        assert_eq!(picks(&creators, &mine(), &[], &hidden, 5.0).first().map(|s| s.media.id), Some(91), "a hidden one is passed for the next");
    }
}
