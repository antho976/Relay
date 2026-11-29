# Leaf: feature proposals, 2026-11-28 (proud-dingo)

Proposals only: no code, designs or PR. Books are out of scope.

**What I read.** Main (`e4fc4d65f`) has none of Leaf's last two rounds. I read the newest Leaf, on
`relay/umber-heron` at `777ab4319` (2026-11-28 10:40), exported read-only. That tree is ahead of
`relay/leaf-round-3`: it adds `watch.rs`, `rebuild.rs`, restore, `deploy-server.sh`, Popular now,
pull to refresh, `LeafLineJob` and the back-after-a-break cue. File and line references below are
to that tree. I left out everything already built and everything the brief listed as rejected,
and I checked each idea against the code.

**The owner's rule as I applied it:** follow once, then read. Each proposal below either removes a
tap or SSH session the owner needs today, or uses something the app already knows. None of them
adds a setting the owner has to tend. A new request to a site goes through `Ctx::ask`. Where a
proposal costs requests, it says how many.

## Ranked

| # | Proposal | Area | Effort | New site requests |
|---|---|---|---|---|
| 1 | Auto downloads take new chapters as they come | offline | S–M | none (same chapters, earlier) |
| 2 | One notice when a source dies; the watch covers sources and AniList | server ops | S–M | none |
| 3 | Sources managed from the phone | autopilot / Settings | M | +1–3 searches per series per day per source added, inside its budget |
| 4 | The end of the latest chapter: when the next one comes, plus the bell | reader | S | none |
| 5 | Picks learn from what you do, not from stars | recs | S | none |
| 6 | Each night's backup is test-restored | server ops | S | none |
| 7 | Done shelves itself | My space | S | none |
| 8 | Chapters read on Webtoon count in Leaf | series / Webtoon | S | none |
| 9 | Notices show the series' cover | notifications | S | none (the phone's own cache) |
| 10 | Find a series from a screenshot | search | M | 1 reverse-image lookup per share (new provider, own budget row) |
| 11 | "From the artist of X" among Top picks | discovery | M | +1–2 AniList requests a day |
| 12 | Wrapped shares a picture, not only text | Wrapped | M | none |

---

## 1. Auto downloads take new chapters as they come

**Problem.** Auto downloads run once a night. `smart::due` is
`prefs.on && day_of(now) > last.day` (`smart.rs:257`), and the only other trigger is a changed
setting. Say a new chapter of the series the owner is bingeing arrives at 14:00. If the owner is
on the subway at 17:00, the chapter isn't on the phone until after midnight. The hourly
`LeafChaptersJob` already sees that chapter's `new` event. Its Download key only *opens Leaf*
(`LeafChaptersJob.java:260`, `opening(EXTRA_DOWNLOAD, …)`), so the download still needs a tap and
the app open.

**What it does.** The nightly run writes the series it ranked into `offline/smart.json`
(`Night` today keeps only `day/at/added/removed/error`, `smart.rs:230`). When `LeafChaptersJob`
gets `new` events for a ranked series, it hands them to Rust. Rust puts the new chapters into the
download line under the same rules: room, chapters per series, Wi-Fi only, marked `auto`.
`LeafLineJob` then saves them while Leaf is closed, which is already built. If the room is full,
the chapter waits for the night run as it does today.

**Fit.** Nothing new on screen. Downloads just show up sooner.
**Politeness.** No extra request: the night run would fetch the same chapter a few hours later.
It goes through the server's line (`queue_downloads`), within each source's budget. The Wi-Fi rule
holds.
**Files.** `smart.rs` (keep the ranking in `Night`; a new `arrived(events)` that chooses within
room), `android.rs` (JNI `nativeArrived`), `LeafChaptersJob.java` (call it after `planned`, then
schedule `LeafLineJob`). Tests in `smart.rs`: a new chapter of a ranked series is queued, a full
room queues nothing, an unranked series queues nothing, and metered with `wifi_only` queues
nothing.
**Risks.** Chapters can arrive in a burst (a source move fills 20 at once). Cap it with
`per_series`, which already applies. The night run must not count these as "added" twice; one
source of truth, the manifest's `auto`, handles that.

## 2. One notice when a source dies; the watch covers sources and AniList

**Problem.** `watch.rs` now reports on the server itself: the pass, Suwayomi, the disk, backups,
the PC copy and panics. It has no reading for a *source*. When a site dies or moves domain, each
of its series that no other source carries posts its own `blocked` event
(`autopilot.rs:1717`). `blocked` is in `notices::ALONE` (`notices.rs:79`), so it never folds into
a summary. A source carrying 10 series that only it has means 10 separate notices with the same
cause and no hint of the fix.

Two more failures are silent today:
- A preferred source whose extension is missing from the list is only logged
  (`main.rs`: "LEAF_SOURCES: no extension called …").
- A rejected AniList token makes `sync_anilist` return quietly. Settings still says "Connected",
  because `anilist_on` only checks that a token is stored (`autopilot.rs:1540`).

**What it does.** New watch readings, each posted once as a `server` event:
- A source failing for a day for every series on it: "A source stopped answering a day ago:
  9 series moved, 4 have nowhere to go · Settings › Sources".
- An extension the owner listed that can't be found or installed.
- AniList refusing the token: Settings › AniList then says "Reconnect" instead of "Connected".

Per-series `blocked` events from a source already covered by the first alarm are folded into it,
not posted one by one.

**Fit.** The words name no source, as `watch.rs:70` requires. Settings › Sources, the one place
allowed to name sources, shows which one.
**Politeness.** Zero requests. It reads `store().health()`, `fail_since:`, and what
`ensure_extensions` and `sync_anilist` already return.
**Files.** `watch.rs` (new `Readings` fields and `alarms` cases, with tests), `autopilot.rs`
(`check`: no per-series `blocked` while the source alarm stands; `sync_anilist`: keep
`anilist_bad`), `main.rs` (keep `missing`), `settings.rs` (the AniList row's state).
**Risks.** The source alarm must not fire during a Suwayomi outage. The "a pass in which Suwayomi
stops answering counts nothing" rule already covers that; add a test.

## 3. Sources managed from the phone

**Problem.** The autopilot handles almost everything except the source list. Adding a site,
dropping a dead one or changing the preference order means SSH to server1, editing `.env`
(`LEAF_SOURCES`) and restarting the container. Scanlation sites die and rename often. The compose
file already lists nine, and #2 above would tell the owner when one goes. Today the fix is
terminal work. Settings › Sources is read-only (`settings.rs`, `Part::Sources`).

**What it does.** Settings › Sources gets three actions:
- **Add a source**: the English, non-adult entries from Suwayomi's extension list (Keiyoushi's
  repo only, which is already configured).
- **Turn off**: no searches or comparisons; series on it stay until it fails.
- **Move up / Move down**: the preference order `best` and `decide` use.

The server keeps the list in kv. It overrides `LEAF_SOURCES` once set, and `ensure_extensions`
runs when it changes.

**Fit.** The owner asked for the Sources list in Settings, and it is the one place names are
allowed. A long press on a row gives the menu, matching other lists. No new tab or chrome.
**Politeness.** An added source joins the daily comparisons: up to 3 searches per series
(`compare`, `names().take(3)`). For about 170 series that's 170–510 background requests a day,
spread by `plan`, under the default `back_per_day: 3_000` (`budget.rs:87`). A provider with
published limits gets its own row in `limits_for`, as CLAUDE.md requires. Turning a source off
lowers the count.
**Files.** `api.rs` (`GET/POST /v1/sources`, plus the route in `api::tests`' list), `autopilot.rs`
(`prefs` read from kv, behind `store::Shared`; `search_scope` and `compare` skip sources turned
off), `suwa.rs` (`list_extensions`), `settings.rs`, `leaf-proto` (a `SourcePref` type).
**Risks.** An extension is code running in Suwayomi's JVM, so stay on the configured repo and
never accept a typed URL. A source turned off while it is the only copy of a series must not
orphan that series. Treat it like a paused source: refresh only, no searches.

## 4. The end of the latest chapter: when the next one comes, plus the bell

**Problem.** Adding a series is not following it, so a series read straight through without the
bell is never announced. The moment the owner catches up is the best time to offer the bell, and
the reader doesn't use it. The end item says "That's the latest chapter, 84 / New ones arrive in
your library as your server finds them." (`reader.rs:883–887`). The app already knows more:
- `rhythm.rs` says "New chapter usually Wednesday".
- `paid` says chapters 85–99 are on Webtoon.
- The series' bell state.

**What it does.** The end of the newest chapter says when the next one is due. With `paid`, it
shows the Webtoon row with Open, as on the series page. If the bell is off, a key under the line
says "Tell me when 85 comes", which turns the bell on (`App::set_bell`). Next up stays below.

**Fit.** It is inside the strip, not fixed chrome, and a tap on it is a key, not a tap zone.
Add a `flows.rs` test that the key takes the tap and the overlay doesn't toggle.
**Politeness.** Zero requests (`uploads` and `paid` come with the detail).
**Files.** `reader.rs` (the `Item::End` drawing and `END_H`), `rhythm.rs` (reuse `words`),
`flows.rs`.
**Risks.** Hardly any. Keep it to one line and one key.

## 5. Picks learn from what you do, not from stars

**Problem.** `recs::weight` uses only stars and "finished" (`recs.rs:183–191`). `Mine` has no
shelf field (`recs.rs:164`), so a series the owner put on **Dropped** counts like an unrated one
and can lead a "Because you read X" rail. The owner reads and doesn't rate. `smart.rs` already
ranks interest by recent reading (each chapter counts e^(−days/7)) because the owner said a binge
beats a long-ago read. Picks ignore that signal.

**What it does.** Weight comes from behaviour when there are no stars:
- Dropped counts 0, like 1–2 stars, and never leads a rail.
- Left early (under 10 chapters, nothing for 30 days, not finished) counts 0.5.
- A binge (high momentum from the server's own `history_of`, Suwayomi's read times) counts like
  4–5 stars.

Stars still override all of these.

**Fit.** Nothing on screen changes except better picks.
**Politeness.** Zero requests: same AniList answer, same daily search allowance.
**Files.** `recs.rs` (`Mine` gains `shelf` and `momentum`; `weight`; `recent` skips dropped;
tests), and the code that builds `Mine` (`recs.rs:~496`).
**Risks.** Few. Keep momentum in one helper shared by `leaf-proto` and both crates, so the phone
and the server rank interest the same way.

## 6. Each night's backup is test-restored

**Problem.** Backups and restores exist now: `leaf-store-*.db`, `restore`, `rebuild`, and the PC
copy. The only check is `tar -tzf` that the archive opens (`pull-backup.sh:23`). Nothing shows a
night's store or JSON would actually restore. A backup that opens but doesn't restore would only
be found on the day it's needed.

**What it does.** Add `leaf-server check <db|json>`: it opens the store read-only, runs
`integrity_check`, and counts series, bells and lists against what the JSON says. `pull-backup.sh`
runs it on the archive it just pulled (`docker run --rm leaf-server:local …`, or a local build),
then touches `offsite_at` only on success and writes `offsite_check` with the reason on failure.
The watch then reports "The PC's copy from last night wouldn't restore" alongside its existing
"PC copy 3 days old" alarm.

**Fit.** Server ops only. Settings › Backups gets "checked" next to "copied to your PC".
**Politeness.** None.
**Files.** `main.rs` (subcommand), `store.rs` (`check`), `tools/pull-backup.sh`, `watch.rs`,
`settings.rs` (one word).
**Risks.** The PC needs the binary. `deploy-server.sh` already builds and tests it here, so keep
the last good one in `~/.local`.

## 7. Done shelves itself

**Problem.** `logic::shelf_of` derives only Reading or Plan to read (`logic.rs:1096–1101`). A
series the source calls completed and the owner has read to the end stays on **Reading** forever
unless moved by long press. The server already knows that state: `finished` in recs and the
`finished` event.

**What it does.** With no shelf chosen, a completed series with nothing unread shows on **Done**.
A new chapter or a status change moves it back. A shelf the owner chose always wins.
**Fit.** Following's shelf counts and chips become correct without input. Next up and Continue
reading already put caught-up series last, so nothing else moves.
**Politeness.** None.
**Files.** `logic.rs` (`shelf_of`, one test). Add `smart.rs:116` if derived Done should also
exclude a series from auto downloads; it already excludes `"done"` by key.
**Risks.** "Completed" from a source is sometimes wrong. A status that flips back simply moves the
series back.

## 8. Chapters read on Webtoon count in Leaf

**Problem.** The paid row's Open hands the series to the Webtoon app (`series.rs:506–540`).
Suppose the owner buys and reads chapters 9–23 there. When a free source later brings those
chapters, Leaf treats them as unread. The bell posts "15 new chapters", Continue reading says "15
new", and auto downloads (#1 or the nightly run) fetch chapters the owner has already read. The
holes row ("N chapters before X are unread · Mark read") only appears afterwards, if at all.

**What it does.** When Leaf comes back to the front within a couple of hours of an Open from the
paid row, that series page shows one row: "Read up to 23 on Webtoon? · Mark read". It uses
`POST /v1/series/{id}/read` with `before = 24`, which already exists. The server remembers
`wt_read:{id}` = 23. When those numbers arrive from another source, they come in read and the
bell skips them.

**Fit.** One inline row on the page the owner is already on, shown once, no sheet. No source
name; Webtoon is already named on the paid row.
**Politeness.** None.
**Files.** `series.rs` (row and state), `app.rs` (remember the Open), `autopilot.rs` (`check`:
arrivals at or below `wt_read` are marked read and not announced), test in `autopilot.rs`.
**Risks.** Webtoon's episode numbers don't always match scanlators' chapter numbers (a prologue
counted as episode 1). This may be related to the unexplained off-by-one on about 5 imported
series. Show the number and let the owner change it by one before marking.

## 9. Notices show the series' cover

**Problem.** Chapter notices are text only. `LeafChaptersJob` builds no `setLargeIcon` or
picture style; grep finds no `Bitmap` in the job. With several series belled, "3 new chapters of
…" is slow to scan in the shade.

**What it does.** Each series' notice carries its cover as the large icon. The cover is read from
the phone's own cover cache, the file `Images` keeps on disk, so the job makes no network request.
If there's no cached cover, the notice goes out as today.
**Fit.** System chrome only. The daily summary stays text.
**Politeness.** None.
**Files.** `LeafChaptersJob.java` (`notify`), and a small Rust helper through JNI that answers the
cached file for a series id (`images.rs`'s path rule, so Java doesn't duplicate it).
**Risks.** None to speak of. Decode with `inSampleSize` to about 256 px.

## 10. Find a series from a screenshot

**Problem.** Shared *words* open Search (`logic::shared_title`, manifest `text/plain` only,
`AndroidManifest.xml:58–60`). Manhwa are mostly found as panels on TikTok, Reddit or Discord,
without a title. Today the owner has to find the name somewhere else first.

**What it does.** Leaf accepts shared images (`image/*`). The phone sends the picture to
leaf-server (`POST /v1/search/image`). The server asks a reverse-image service (SauceNAO indexes
MangaDex and other manga sites) through `Ctx::ask("SauceNAO", Lane::Fore, …)`, then runs the usual
Search with the title found. When nothing matches with confidence, it says so plainly.

**Fit.** It lands in Search with the title filled in, the same as a shared link. Nothing new on
Home.
**Politeness.** One external lookup per share, only when the owner shares. Give it its own
`limits_for` row from SauceNAO's published free-tier limits (about 4 per 30 s and 100 a day; check
before building). The key lives in the server's `.env`, never in the app.
**Files.** Manifest (`image/*` filter), `LeafActivity.java` (read the shared stream into
`inbox/`), `logic.rs`/`search.rs` (open Search with "Looking…"), `api.rs` + new `saucenao.rs`,
`budget.rs`.
**Risks.** Hit rate on manhwa panels is unproven. **Before building**, try 10 real screenshots by
hand. If fewer than 6 match, don't build it. The image leaves the server; it's a panel, not
personal data, but say so in the README.

## 11. "From the artist of X" among Top picks

**Problem.** Recs come from AniList recommendations (`recs.rs`), which follow readers' taste. They
miss a strong signal for this kind of reader: a new series by the artist or writer of something
the owner binged. These start with few readers, so recommendation edges for them are thin or
missing.

**What it does.** The daily recs pass asks AniList, in one batched query, for the staff of the
owner's top-weighted series (#5) and their other works. It keeps the ones that are releasing and
carried by the rec sources. They compete inside **Top picks** with the reason "From the artist of
Solo Leveling" in the accent. No new rail.
**Fit.** Home's rules hold: no new section, and the six rotating every four hours still apply.
**Politeness.** One or two AniList requests a day (`Ctx::ask("AniList", Lane::Back)`). Candidate
titles count against the existing `LEAF_REC_SEARCHES` daily allowance, not a new one.
**Files.** `anilist.rs` (staff query), `recs.rs` (candidates, score, reason, tests), `leaf-proto`
(`Rec` reason kind, if reasons are typed).
**Risks.** A prolific artist could flood the picks; cap it at one pick per staff member. Adult
works from the same artist are filtered as today.

## 12. Wrapped shares a picture, not only text

**Problem.** Wrapped is the one place the owner sees reading numbers, and the owner likes it.
Share sends only "the period's readings in a few lines" as text (`wrapped.rs:143`). The cards are
designed to be seen.

**What it does.** Share renders the current card, or the summary card, to a PNG at phone
resolution and hands it to the share sheet, with the text as the caption. The desktop saves the
PNG under `exports/`.
**Fit.** Same Share key, design 45 unchanged.
**Politeness.** None.
**Files.** `wrapped.rs`, `gfx.rs` (render one card to a texture and read it back, as `--shot`
does, with `Gfx::flush`), `LeafActivity.java` (share a file through the existing FileProvider;
`panels.rs` already writes pictures out).
**Risks.** GPU readback memory. Follow the `--shot` rule (flush uploads) and render one card, not
the whole deck.

---

## Considered and left out

- **Bell on automatically after N chapters.** It contradicts "adding ≠ following". #4 offers the
  bell at the right moment instead.
- **Hiding "notice" and "hiatus" chapters.** Only about 5% of chapters have any title (memory
  note, 2026-11-26), so detection would rarely fire.
- **Notifying when a series goes on a break.** Following already says "On a break", and a notice
  would be noise.
- **A Suwayomi upgrade rehearsal.** Useful, but each try asks sites for real. Better done by hand
  when an extension needs it, which #2's "can't install" alarm would show.
- **A server health history in Settings.** Already covered by the current state plus the watch.
