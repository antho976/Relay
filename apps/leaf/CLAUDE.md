# Leaf: `apps/leaf`

Leaf is Antho's reading app: Rust drawn with wgpu (like Tally RS), for Android and a desktop
window. **Books** (EPUB, PDF, text) are imported from the phone and kept in a local SQLite shelf;
**comics** are fetched by the owner's server. The approved mockups are Relay design 42 ("Leaf ·
reading app"). What is built and how: `README.md`.

## Two halves, one workspace

`native/` is its own Cargo workspace with its own `Cargo.lock`, not a member of the root one:
run cargo from there, and plain `cargo test` at the root never builds it.

| Crate | What |
|---|---|
| `leaf-proto` | The wire types the phone and the server share, and the rules both must read alike: title matching, gaps, which copy of a chapter to read. |
| `leaf-server` | The comics autopilot beside a Suwayomi it drives (`server/compose.yml`). Headless: `autopilot` (the pass), `budget` (per-source requests), `thumbs`, `recs` (AniList), `webtoon` (paid episodes), `novel` (a comic's web novel), `api`. |
| `leaf-app` | The phone app (wgpu; renderer copied from Tally RS): tabs Home, Search, My space (`home`, `search`, `space`); books (`shelf`, `epub`, `typeset`, `book`, `notes`, `stats`), comics (`series`, `reader`), a comic's novel (`novel`), picks (`recs`), app updates (`update`), the offline prompt (`online`) and drag to select (`sweep`). |

```fish
cd apps/leaf/native
cargo test
cargo clippy --all-targets -- -D warnings
```

## The promise that is easy to break

Following a series must need nothing more from the owner: the autopilot picks the source,
keeps chapters downloaded ahead, and moves a series to another source when its own runs out or
stops answering, carrying the place across. It moves only for a clear gain (`decide` in
`autopilot.rs`, with tests): never trade places between sources that keep pace, and keep the
translation being read until it runs out. A change there keeps those tests and adds one.
Failures count toward moving (or "blocked") only once the source has failed for a day
(`counted_fails`, `fail_since:{id}`), and a pass in which Suwayomi itself stops answering counts
nothing and stops (2026-11-28): an afternoon's outage, or a Suwayomi restart, never moves a series.

The server watches itself (`watch.rs`, 2026-11-28): background work runs under `watch::guard`, so
a panic is logged and told rather than ending the pass for good; every five minutes the watch posts
each new problem (no pass for 3 h, Suwayomi down 30 min, the disk nearly full or the room stuck, no
backup in 2 days, the PC's copy 3 days old, a panic) once as a "server" event, which the phone
posts as a notice and Settings shows on the server's card; an autopilot that hasn't moved in 4 h
ends the process so Docker starts it again. The phone's chapters job says once when the server
itself hasn't answered for 6 h (a server that is down can't post).

The store is behind `store::Shared` (2026-11-28): a thread that asks for it while it holds it
panics instead of waiting for itself for good (the first deploy of the watch froze every request
so). Keep a guard out of struct literals and call arguments where a later part asks again; read
under one `let st = self.store();` instead. `api::tests` runs every request that needs no site on
a whole `Ctx` (`Ctx::for_test`): a new route goes in its list. Deploy with
`tools/deploy-server.sh`, never by hand: it tries the server here, keeps the running image, and
puts it back when the new one doesn't answer. Data kept per page or chapter is let go of when the
page or series goes (re-encode marks, page hashes kept to 20,000, chapter pictures).

Suwayomi is never exposed: leaf-server is the only door, and it needs `LEAF_TOKEN` to listen
anywhere but loopback.

## The server asks each source politely (2026-11-23)

The owner's IP must not get banned. Everything in leaf-server that reaches a site through
Suwayomi (a search, `refresh`, `pages`, page pictures not downloaded, `enqueue`) or AniList goes
through `Ctx::ask` with its source's name: `Lane::Back` for the autopilot (waits its turn, skipped
while the source is paused), `Lane::Fore` only for what the phone is waiting on. A new call that
reaches a site goes through it too, a background loop never asks every series at once (`plan`
spreads the pass), and downloads go through the line (`queue_downloads`, drained per source), not
straight to Suwayomi. An error starting with `PAUSED` is not the source's failure: it never counts
toward moving a series. Chapter pictures come only from Suwayomi's downloaded files. Tests of
these rules pass time in; none sleep.

A source that is down is not asked again and again (2026-12-31, the owner: "252 request instead of
the 60"; `rest.rs`): a chapter no copy sends rests 1, 2, then 5 minutes and is refused from here
meanwhile, one ask at a time fetches its list, and a failed page never throws the list away more
than once. After three failed pages another copy with as many pages takes over. The phone asks for
a refused chapter three times, then shows Retry (`reader::REFUSED_RETRY_NS`). In a pass, a source
that failed three series in a row is not asked for the rest (`DOWN_AFTER`), and failing series take
at most half the pass's places. Pages go to the phone through `Ctx::page_for`, not `page_out`.

Two sources for every series, where there are two (the owner, 2026-12-31: "one is too thin"): a
second is linked (`add_link`), never moved to for that alone. `backs_up` says whether a copy could
take over; a series without one is searched for under six names, again after 3, 6 and 12 h if a
source was silent (`thin:{id}`), and at once when a chapter of it won't come (`wants_backup`, at
most every 3 h). All in the background lane. A series whose source is paused is still compared:
that asks only the others.

Every source has ceilings below what its provider publishes, and modest ones where it publishes
nothing (`budget::limits_for`, tested against the published numbers): per second and per minute for
both lanes together, with pictures, page lists and the rest counted apart, and a day's share for the
background. The phone's request waits a moment over a ceiling and is told "busy" past 5 s; while a
source is paused it gets a quarter of its ceilings. A new provider gets its own row there.

Search asks only the broad sources (`LEAF_SEARCH_SOURCES`) unless the owner asks for all, keeps
each source's answer 10 minutes, and the phone searches only after typing pauses. Promo pages are
recognised only from page bytes already passing through (`promo.rs`): never fetch a page to hash it,
except the one page the owner hides by hand.

`Series` and `Chapter` gain fields only through JSON the server adds (`paid`, `thumb`): leaf-server
builds both structs field by field (`autopilot.rs`), and leaf-app in its tests, so a new field on
them breaks both builds. The phone reads `paid` and `thumb` beside the structs, from the same JSON
(`net::Extras`, 2026-11-23); moving them into the structs is a change to both crates at once.

## Books: what is easy to break

- A place and a highlight are (section, block, byte) into the parsed EPUB, and stored that way in
  `shelf.db`: `epub.rs` must keep giving the same blocks for the same file. A change to how XHTML
  becomes blocks moves every saved place and highlight; don't make one without a migration plan.
- Nothing slow on the UI thread: a book is parsed on a worker, set in lines only near the screen,
  and every shelf write goes through the shelf's thread. Shots (`--shot`) run capped:
  `systemd-run --user --scope -q -p MemoryMax=3G -p MemorySwapMax=0 target/debug/leaf --shot ...`.
- Reading time counts only while the page moves (`book::ReadClock`); don't count frames.
- Shots of books use public-domain EPUBs downloaded into `.dev/` (never committed).

## The phone's UI: settled (design 42, 2026-11-22)

- Tabs are Home, Search and My space only; Notes and Stats are not tabs (My space's ⋯ reaches
  them). My space's own tabs are Updates (first), Recent, Following, Downloads (2026-11-23). No
  source names anywhere in the UI, except Settings' Sources list, which the owner asked for
  (2026-11-23). Adding a series is not following it: the bell is.
- A download is a copy on this phone for reading offline (`offline.rs`, `offline/<chapter>/`, apart
  from the page cache, which may be trimmed): nothing downloads without being asked. What the
  server keeps (its one next chapter, chapters it fetched for the phone's line) is plumbing and is
  never shown as a download; Downloads and the rows' states come from the phone's folder alone,
  and deleting one never asks the server (2026-11-23). Its line goes one chapter at a time and
  puts a chapter the server lacks in the server's own line first, so pages come from the server's
  disk; select bars (`saved::select_bar`) are fixed chrome, tested in `flows.rs`.
- While a menu is open, the page under it takes no tap (`kit::hold`; `flows.rs` tests it). Nor
  does a tap on fixed chrome drawn after the page (the tab bar, a fixed top): `Ui::begin_frame`
  holds it and `kit::chrome` / `kit::fixed_top` give it back; new fixed chrome registers itself so.
- The spotlight is never dragged: it rests 18 s on each, slides gently, and its dots choose one.
  It is a rounded card on Home (design 42 page 15, 2026-11-23), and only covers that fill it sharp
  take a turn. No cover is drawn past 1.3× its own pixels (`images::MAX_UPSCALE`).
- My space rows and chapter rows use smaller pictures than the artboards draw (the owner,
  2026-11-23): square covers 88 (`space::ROW_H`), chapter pictures 72 × 54 (`series::PIC`).
- Chapter pictures come only from the server (`/v1/chapters/{id}/thumb`): the phone never fetches
  pages to make one.
- The reader (2026-11-24): a drag that starts on the phone's gesture strips (the top and bottom
  28 units, or the bars if taller) never scrolls the strip. The phone's bars (time, battery) show
  while the overlay is up and hide with it (`App::immersive`, books too); headings keep the
  bars-hidden inset so nothing moves when they come. The saved place only moves down the strip
  (`Reader::further`): scrolling back up leaves it, and the server's page, where reading got to.
  With the overlay up it is marked where it is on the strip, a line and a hanging "BOOKMARK" tag;
  the header names it only when it is in another chapter (the owner, 2026-11-24).
- A tap in the reader (comics and books) only shows or hides the overlay: no tap zones and no
  volume-key paging, and no setting for either (the owner, 2026-11-23).
- A search result or a pick (Top picks, Because you read, Collections, Readers also like) opens its
  page on a tap: a preview (`/v1/preview`, a negative id, `App::open_preview`) with Follow and the
  download key beside it, nothing added. Reading a chapter, Follow or a download adds it
  (`App::adopt`: `/v1/follow` with its entries, then the chapter or the downloads by number). A
  long press on a pick opens its sheet (why, Follow, Read chapter 1, Not interested, Fewer like).
  A series shows in My space and on Home only once a chapter is read, it is followed or something
  is downloaded (`logic::in_space`); opening a page adds nothing (2026-11-23).
- Every sheet with a grab bar is pulled down by it (`kit::sheet`, `Ui::drag_sheet`): it follows
  the finger, closes when let go past 30% of its height or flicked, else springs back; a sheet with
  a list inside is pulled by its head (`kit::sheet_grab`). A drag on a sheet never moves the page or
  a rail under it. A sheet holds every tap from the page under it; the series page's bottom key is
  fixed chrome (`kit::chrome`). `flows.rs` tests each.
- Home has no "Finished, to binge" and no Collections (the server still makes both; the owner
  never used Collections, 2026-11-24), and no Because rail of fewer than two picks; each Because
  rail has a banner, a still collage of its covers. Nothing there moves (2026-11-23). Top picks
  show six of the server's 24, the next six every four hours (`logic::rotating`, 2026-11-24).
- A request that fails is only a doubt (2026-12-31, the owner: "keeps spamming me with offline and
  back online"): the server is pinged (`/v1/ping`), and only two failing in a row are out of reach
  (`online::pinged`). leaf-server never answers its own errors with 502–504: Cloudflare replaces
  their words, and a source's failure then read as the server being down. Out of reach, a sheet says "You're offline" once a spell
  (`online.rs`): the cloud struck through, what still opens, Open downloads (My space › Downloads)
  and Not now, or OK alone when nothing is downloaded. Never over a strip or a book being read (it
  waits until the reader closes); at most once in half an hour; "Back online" is a toast, only
  after the sheet. While out of reach the server is pinged after 20 s, then less often (to 2 min),
  and on coming back to the front; the platform's network state is not read (2026-11-23).
- As little over the network as it can (2026-12-31): JSON is gzipped, and what the phone keeps a
  copy of is asked for with its tag (`Client::get_since`, `leaf_proto::body_tag`, worked out from
  the copy itself: keep the bytes as they came) and answered `304` when unchanged. The server
  sends no page wider than `leaf_proto::PAGE_W` and re-encodes big ones as they go
  (`squeeze::page`, covers too). The reader keeps ahead only what comes after the page read: the
  next chapter past this one's middle, 8 pages on mobile data (`reader::ahead_pages`). A page the
  network lost is asked for again by itself (`Images::retry_lost`); one the server refused is not.
  The books' daily copy waits for Wi-Fi, a week at most.
- Recent (2026-11-25): what was read here, last read first; then series partway through but never
  opened here (progress that came with them), fewest chapters left first, saying "2 chapters left"
  and Continue rather than "Not started"; then caught up; then not started (`logic::recent_key`).
  A completed or cancelled series read to its end never says "Caught up" (nothing more is
  coming): "All 177 chapters" under "Read" (`logic::over`; the owner, 2026-12-11). On hiatus
  it is still caught up. The reader's end says "That's the last chapter, 177" and "The series
  is completed." for one, not "the latest" and that new ones arrive, and offers no bell.
- Next up (2026-11-25): under the end of the newest chapter, the series in My space with the
  fewest chapters left (not On hold, Dropped or Done), opened where you are (`logic::next_up`).
  It is worked out from the library as it is when the reader opens and again when the server's
  library arrives (`App::next_up_for`), and chapters the reader finished are counted in the
  series' own row as it closes (`App::count_read`), before the server answers: a series just
  read to its end was offered back as "1 chapter left" (the owner, 2026-12-11).
- Imported progress (2026-11-25): a series page with unread chapters below the furthest read shows
  "N chapters before X are unread · Mark read" (`logic::holes`); ⋯ → "I've read up to…" marks every
  chapter to N read and every one after unread (`ReadBefore::unread_after`).
- Books are copied to the server once a day (`booksync.rs`, `leaf-server/src/phone.rs`): the
  books, covers and a `VACUUM INTO` copy of `shelf.db`, under `<LEAF_DATA>/phone/`. A phone that
  never made a copy never sends its shelf over one already there: Settings offers Restore (or "Use
  this phone's"). Restore replaces the shelf's rows in one transaction (`shelf::Op::Restore`).
  Files over 95 MB stay on the phone (Cloudflare takes 100 MB at most).
- Followed twice (2026-11-25): the server pairs followed series whose titles or aliases name one
  work (`GET /v1/duplicates`, `duplicate_pairs`); My space's Recent and Following show "N series are
  in My space twice", and Merge keeps the one read further (`logic::merge_keep`, `POST
  /v1/series/{id}/merge`: the other's copies become links, its bell, shelf and progress carried).
  "Not the same" is kept for good (`notdup:` in kv).
- Auto downloads (Settings › Auto downloads, off by default, 2026-11-27; `smart.rs`) replaced
  "Download Next up on Wi-Fi" (a phone that had that on gets this on). Series are ranked by how
  much you read them *lately*: each chapter read counts e^(-days/7) from `/v1/history` (the owner:
  50 chapters in 2 days beats 300 read 3 months ago). Settings: room on this phone, chapters per
  series, only on Wi-Fi, series just started (<10 read), series slowed down on (21 days, or read
  only before Leaf). Once a night after midnight the read ones go and newer ones take their place
  (`LeafNightJob`, hourly, while Leaf is closed; the app does it itself when open; one run at a
  time, `offline/smart.json`). It only ever deletes its own (`auto` in the manifest); one saver
  per data folder per process (`Saver::shared`). Pages come through the server's line as any
  download, within each source's budget.
- Blank pages (2026-11-26: MangaFire sent zeros for a chapter): the server checks each downloaded
  chapter as it cuts its picture (`thumbs::blank_chapter`) and moves a blank one to another copy
  (`elsewhere:{id}`, which downloads and the detail's `downloaded` follow); a page served blank is
  an error (`BLANK_PAGE`) on which the reader moves the chapter itself, once; a phone copy saved
  blank is dropped (`SAVED_BROKEN`) and downloads refuse blank pages.
- A series' description (2026-11-25, design 42 page 18: B on the page, A in the sheet) is taken
  apart by `logic::about`: the source's rating and bookmarks become readings (★ 9.29 · 41.1K
  bookmarks · Ongoing under the title), a bracketed tagline its own line, a quotation standing as
  its own sentence a pull quote, "Alternative Titles" a list. The page shows the tagline, two lines
  and More (opening in place); ⓘ shows it all with the readings in a row.
- A tap on the series page's cover opens it full screen (`zoom.rs`): at its own size (never past
  the screen), two fingers zoom to 5x, a double tap zooms in and back, a pull down closes. The
  picture is the cover's own file (`Images::full`). `Ui` follows a second finger for this
  (`Ui::pinch`); nothing else uses it yet.
- A pick opens with what it knows (2026-11-25): `Preview::stand_in` (title, status) and AniList's
  description (`Rec::description`, from the picks' own AniList query: no extra request) show at
  once, the pick's cover stands in for the entry's, and the chapters fill in as the server answers.
  The server asks for Top picks' pages (and the first six of each Because rail) as it makes the
  day's picks, in the background lane, and keeps them a day (`warm_previews`, `WARM_KEEP_MS`).
- Your rating is three thumbs (the owner, 2026-12-10: "the thumbs up like Netflix"; it was five
  stars): Not for me, I like this, Love this, in a row on the sheet (`series::thumbs_sheet`,
  `logic::Thumb`); a tap on the one given takes it back. The thumb given bounces where it is (a
  swell, a dip, a ring going out; `thumb_bounce`, 620 ms) with a haptic tick, then the sheet
  closes itself; the rating is sent on the tap, not after the bounce. The server is unchanged and still keeps
  stars, so a thumb is sent as 1, 4 or 5 and stars given before read as the nearest thumb.
- Your stars (2026-11-25): a series' readings line ends with your thumb ("You like it") or
  "Rate"; a tap opens the sheet (`POST /v1/series/{id}/rating`, `stars:{id}` on the server). Picks weigh a
  series by them (`recs::weight`: 1–2 stars point nowhere and lead no rail, 4 counts 1.4, 5
  counts 2), and "Because you finished X" is the series finished last (`recs::recent`), from the
  same AniList answer and within the same daily search allowance: no request more.
- When chapters come (`rhythm.rs`): the server sends each series' newest upload dates beside it
  (`uploads`, one a day, 12 at most) and its genres (`genres`, Suwayomi's own); the phone says
  "New chapter usually Wednesday" under the readings, lists "Due today" atop Updates, and a series
  six weeks without a chapter says "On a break" in Following (`leaf_proto::BREAK_MS`). Following
  has genre chips under the shelves (`logic::top_genres`).
- The reader (2026-11-25): two fingers zoom the strip (to `reader::ZOOM_MAX`, one finger then
  moves it across; no double tap: a tap still only shows the overlay); Warmth, an amber veil, sits
  under Brightness (books too). A long press on a page offers Save picture (what of the page is
  on screen, kept in `panels/` and put in Pictures/Leaf, `panels.rs`; the series page shows
  "Saved pictures", the viewer's trash key lets one go from Leaf), "This page is broken: read it
  elsewhere" (`POST /v1/chapters/{id}/elsewhere`: the chapter is read from another copy from then
  on, `elsewhere:{chapter}`), and Hide.
- Search lists what is in My space first ("In My space"); the very title of one of yours asks no
  source until "Search your sources too". Searches that led to a page are kept (8) and shown under
  the field. Words shared to Leaf (a link or a title, Android's share sheet) open Search with the
  title (`logic::shared_title`).
- Settings: "Delete downloads once read" (when leaving the reader), "Open where I left off"
  (`reading_now` in config), and Server: the last pass, the download line, the room chapters take
  and its size (`POST /v1/settings/disk`; `disk.rs`: at 90% of it the chapters read longest ago
  go down to 80%, never an unread one nor the last two read of a series), the nightly backup and
  the copy on the owner's PC (`tools/pull-backup.sh`, installed by `tools/install-offsite.sh` as a
  user timer; the server learns of it from `offsite_at`).
- Your lists (the owner, 2026-11-26: "a wait list for the next series"; `lists.rs`, server
  `lists.rs`, `GET`/`POST /v1/lists` with the whole set, `leaf_proto::tidy_lists`): a name and
  series in your order. My space has a fifth tab, Lists, with every list, on Home or not; a list
  put on Home is a rail of its own under Continue reading (its name opens it, a long press opens
  its edit sheet). A series' ⋯ has "Add to list…"; a preview's ⋯ is that alone (it is added to
  the library first, nothing more). A list's page: Add series (a picker of your library), a long
  press for Move to top / Remove, ⋯ for Order, Home, Rename, Delete. The sheets are drawn over any page
  (`lists::draw_sheet`, as the update sheet). A merge carries a series' place on lists over; a
  series removed leaves them. The five tab names shrink a step only when they don't fit.
- List kinds (the owner, 2026-12-10: "a next up where when you read a chapter or two it gets
  removed from that list since it was picked up", and "some others too"; `leaf_proto::ListKind`):
  New list asks which first (`lists::Sheet::Kind`, five rows, each with what it does), then its
  name, a kind with a rule coming named after it. Plain is yours alone. **Next up** lets a series
  go once two chapters are read since it came on, and only if it was read since (`ListMark`:
  chapters that merely came in marked read take nothing off); **Catching up** once you are caught
  up, having been behind while on the list. **Almost caught up** (5 chapters or fewer left) and
  **Not started** keep no series and are worked out from the library (`list_series`): no Add, no
  Remove, no Move to top, never offered by "Add to list…". The rules are the phone's to run
  (`settle_lists`, with every edit and whenever the server's library or lists arrive, never on
  the copy on disk); the server only keeps `kind` and `marks`. A series that left is said in a
  toast. A list you fill changes kind from ⋯ › Change kind (its marks start over); one that fills
  itself cannot become another. A list named after its kind doesn't say its kind again in the
  Lists tab. The reader's end offers your Next up list's first series before the old rule
  (`logic::next_listed`). A kind a newer build made reads as `Unknown` and behaves as plain: an
  unknown kind must never cost the lists.
- A list's order and its edit sheet (the owner, 2026-12-10; `logic::Order`, `lists::Sheet::Edit`
  and `Sheet::Order`): every list shows in Your order (the rule's own, for one that fills
  itself), Most likely to like, Most chapters unread or Fewest chapters unread, from the key by
  the count on its page (as Following's sort) or its edit sheet. One order per list, the same
  on its page, in My space and on its Home rail; kept on this phone (`list_orders` in the
  config, as the chapter order keys are), never sent, and your own order is never lost under
  it. By chapters unread, a series with nothing left goes last either way. "Most likely to
  like" is `logic::Taste`: your thumb for the series first, then how its genres have gone for
  you (thumbs, how far you read each, dropped ones against), from the library alone. While
  another order shows, a series held offers Remove only (Move to top would change nothing you
  could see). A list held, in My space's Lists or by its name on Home, opens the edit sheet:
  Open list, Add series, Order, Home, Rename, Kind, and Delete apart in the danger ink. Add
  series is the list's last row (a plus where a cover would be), not a pill beside the count.
  The reader's Next up reads your Next up list in its order; with no such list, Settings ›
  Reading › Next up chooses Fewest unread (as it always was), Most unread or Likely to like
  (`ReadPrefs::next_up`).
- Completed, On hiatus and Cancelled are said wherever a comic is seen or chosen (the owner,
  2026-12-10; `logic::ended_word`): a tag on the cover's lower left where covers are 88 or
  more (`kit::ended_tag`: My space's rows, a list's rows, Home's rails, picks' rails), words
  after the line where they are smaller (Search, the list picker, Updates, the reader's Next
  up). Ongoing is not said: it is the usual case. Search results from sources carry no status
  (`Candidate` has none), so they say nothing.
- Readers also like (2026-12-10): six picks, two rows (`series::ALSO_SHOWN`); the answer is
  kept on the phone six hours (`net::ALSO_FRESH_MS`, `also/<id>.json`; an older copy still
  answers when the server doesn't) and let go of when a pick is followed or hidden. A series
  page left for a page opened from it keeps the tab it showed (`App::tabs_left`): Back from a
  pick, the reader or its Downloads returns to that tab, while a page opened afresh starts on
  Chapters.
- The progress line glides (the owner, 2026-12-10: "instead of skipping to pages from pages it
  could drag down fast"; `reader::Scrub`): the finger asks for a place in pages and parts of a
  page, the strip eases to it (`SCRUB_EASE`) and finishes the glide when let go. In pages, not
  units, so a page whose height comes late moves nothing under a still finger; the line stays its
  chapter's while the finger is down, and a page not in the strip is passed over.
- Settings is an index like a phone's settings page (the owner, 2026-11-26, pointing at Claude's
  app; it replaced one long page the same day): the server on a card at the top (address, how it
  answered), then rows in groups, each opening its own page (`Route::Setting(Part)`): This phone
  (Reading, Downloads, Notifications), Your server (Sources with "9 working"/"1 failing", AniList
  "Connected"/"Off", Backups with when the last was made); the build last. The Server page holds
  the address with Change (folding out the address and token) and the pass, line and room. The
  full Connect form is the first run's alone (`connect.rs`).
- Notices: "finished" (a belled series the source now calls completed) and "blocked" (no source
  answers) post on their own; new chapters of one series carry Read now and Download keys
  (`LeafChaptersJob`, `App::launched`). No source's name in either.
- Wrapped (design 45, 2026-11-25; `wrapped.rs`, numbers in `wrapped_stats.rs`): the month's, and
  the year's, as cards tapped through. The only place reading numbers show. From
  `/v1/history` (Suwayomi's own read times, chapters marked in bulk left out) and the books'
  clocked time; a comic's time is told from the gaps between chapters ("about"). Home shows a card
  in a month's first week (the year's in January's first two), first until opened; My space's ⋯
  has last month's; a notice on the 1st at 9 says it is ready. Share sends the readings as text.
- Every select mode selects in bulk by sweeping (`sweep.rs`, the owner, 2026-11-23): a long press on
  a row and a drag without lifting selects the range from that row to the finger, dragging back lets
  go, a long press on a selected row de-selects, the list scrolls by itself in a 72-unit band at its
  edges, and a haptic tick marks each row caught. A drag that did not start with a long press
  scrolls (`Ui::claim` holds lists still only for a sweep). A list that selects records its rows
  and calls `App::sweep_rows` after `page_end`; `flows.rs` tests each list.
- Long presses are timed on the frames' clock (`Ui::begin_frame` stamps the touch), so tests pass
  time in rather than sleep.
- The app asks for a newer build every time it opens (the time of the last ask is not kept
  between runs) and whenever it comes back to the front, at most once a minute (`update::due`;
  it was 15 minutes, and the owner reopened Leaf after a publish and saw nothing, 2026-12-10).
  Settings ends with "Check for updates" under the build (`update::check_now`): it asks at once,
  offers a build put off with Later again, and says "You have the newest Leaf" or why the server
  didn't answer; asks the app makes by itself stay silent. Later still hides a build for a day.
- Webtoon (2026-11-23): a series' paid row ("Chapters 9–23 are on Webtoon (paid)") is cut at send
  time to what the series has (`webtoon::still_paid`), so a chapter another source brings drops out
  of it at once; each Webtoon list page is read at most once a day (`wt:{url}`). A search result
  only Webtoon has, whose newer chapters are sold, says "Webtoon only, chapters 8–23 paid" under its
  title (`Candidate::paid`, at most four pages read per search). A series only Webtoon has gets a
  row under the paid one, "Tell me when another source has it" (Watch): the daily comparison posts
  one "elsewhere" notice when one does, never folded into the daily summary, and the watch ends.
- The reader decodes pages five screens ahead (`reader::DECODE_AHEAD`): failures shown only
  within two screens, the rest tried again as they come near. Pages only kept on disk ahead never
  take the last free page worker (`images::PLAIN_AT_ONCE`), so the page you scroll to never waits
  on a slow network (2026-11-23).
- Series ids are never reused by the server (`work_next_id` in `kv`); the phone still lets go of
  what it kept for an id that comes back naming another series (`known.rs`, 2026-11-23).

- Round of 2026-11-28 (the owner: "do everything" from the review, books left for later):
  - Each tab keeps its scroll while another shows; the tab showing tapped again goes to its top
    (`App::go_tab`).
  - Pull to refresh on Home and My space (not Downloads): the page never moves past its top; a
    mark comes down over it under the fixed top and turns while it asks (`Scroll::pull`,
    `App::pull_refresh`, `kit::pull_mark`).
  - The reader: a finger along the overlay's progress line moves through the chapter ("Page 8
    of 40" above it; since 2026-12-10 the strip glides with it rather than landing on page
    tops); a heading after chapters no source has says so ("Chapters 23–44 aren't on any source
    yet", `Reader::gap_before`); a page on its way turns a small mark; offline, a chapter
    not on the phone says it opens once you're back online. A place 3 days old or more opens 160
    units above it, marked "YOU STOPPED HERE 12 DAYS AGO" for 5 s (`Reader::back_cue`).
  - Settings › Reading › Dimmer and warmer at night (off until turned on, 21:00 to 07:00): in
    those hours the page keeps its own dim and warmth, set by the sliders while it is night
    (`ReadPrefs::tint`), comics and books.
  - Search with nothing typed shows "Popular now": AniList's trending this week that your sources
    carry, made with the day's picks (one AniList request more, titles looked for within the same
    daily allowance; `recs::popular_of`, `Recs::popular`).
  - Downloads asked for keep saving while Leaf is closed: `LeafLineJob`, asked for when Leaf
    leaves the screen with chapters in its line, runs `smart::line` for most of a job's ten
    minutes, again while chapters were still saving.
- Polish round of 2026-11-28 (vivid-llama's review, every item approved but chapter
  pictures):
  - A comic with no cover gets one drawn from its title, as books do (`book::drawn_cover`; a
    row-sized one shows the first letter), only once the server said it has none
    (`Images::cover_missing`).
  - What takes something away is never the green primary: Delete N is `kit::danger` (danger ink
    on a quiet key); a menu's Remove sits apart at its end (`kit::menu_ending`).
  - Undo over confirm: Mark read N and Not interested toast with Undo for 5 s (`App::toast_undo`);
    Not interested reaches the server only once the Undo is over (it has no way back).
  - The reader's bars are opaque (`t::S1`). The spotlight's scrim is flat from its title down.
  - Every Settings index row says its value. Errors from sources are said in words
    (`settings::error_words`). Auto downloads says why without numbers (Wrapped keeps those).

- Features of 2026-11-28 (the owner approved all of `outputs/leaf-2026-11-28/features.md`):
  - Auto downloads take new chapters as they arrive (`arrivals.rs`): the night run keeps its ranking
    in `smart.json`; the chapters job, about hourly, puts chapters that came since for a ranked
    series in line (same room, chapters per series and Wi-Fi rules), and `LeafLineJob` saves them.
  - One notice when a source dies (`watch.rs`: failing a day with series still on it, not paused,
    not while Suwayomi is down), its series' own "blocked" notices left to it; alarms too for an
    extension the list lacks, installs failing an hour, AniList refusing the token (Settings ›
    AniList then says Reconnect), and a PC copy that wouldn't restore (`tools/check-backup.sh`, run
    by `pull-backup.sh`, told in `offsite_check`; Backups says "checked").
  - Sources from the phone (`leaf-server/src/sources.rs`, Settings › Sources): order, on or off,
    added from Suwayomi's own extension list. Ask `Ctx::prefs()` for the order and
    `Ctx::active_sources()` for what may be searched or compared; the `prefs` field is only
    `LEAF_SOURCES`, the default until the owner changes the list.
  - The end of the newest chapter says when the next one usually comes, offers "Tell me when 85
    comes" while the bell is off, and shows the paid row (`reader::EndExtras`).
  - Picks weigh behaviour without stars (`recs::weight`): Dropped 0, a binge as five stars, lately
    as four, left early half; and "From the artist of X" (`recs_staff.rs`, one AniList request a
    day, three at most, among Top picks).
  - A finished series read to its end shelves itself as Done (`logic::shelf_of`); a chosen shelf wins.
  - Back from Webtoon's paid chapters, the series page asks "Read up to 23 on Webtoon?" (20 s to 2 h
    after Open); Mark read keeps `wt_read:{id}` on the server, so those chapters come in read and
    are no news (`news_floor`).
  - Chapter notices carry the series' cover from the phone's own `covers/c-s<id>` (never fetched).
  - Wrapped's Share sends the summary card as a picture (`app::Capture`: the platform's loop reads
    the frame back after drawing it; the words when that fails).
  - Not built: find a series from a screenshot (features.md #10): its hit rate was to be tried by
    hand on real screenshots with a SauceNAO key first, and neither was at hand.

- A comic's novel (the owner, 2026-12-07: "novels kinda like books but to manhwas", a first build
  to see how it works, mainly for one finished novel whose comic is on a break; `novel.rs` in both
  crates, README "A comic's novel"):
  - It belongs to a series: found from Search's Comics | Novels option or the series' ⋯ ("Find
    its novel"), shown as the series page's Novel tab beside Chapters, read in the book reader.
    No tab, shelf or Home rail of its own, and the site's name shows nowhere.
  - The server reads the novel site itself, through `Ctx::ask_as` with its own budget row
    (`novelfull`: 10 a minute for both lanes, a 15 s gap and 400 a day in the background). Every
    page is asked for once and kept; nothing asks a chapter twice, and a 403 or 429 pauses the
    line for an hour. Don't raise those numbers or add a second reader of the site.
  - A novel's place is (chapter, block, byte) by the chapter's key, not its number: the list may
    grow. The phone's document has a section per chapter; one not on the phone is its name alone,
    and the one being read says "This chapter is on its way." until `novel::patch` sets the text
    in place (the screen stays on that chapter's heading).
  - A novel's reader takes no highlights (the stand-in book has no row in `shelf.db`; its id is
    the series' negated) and counts no reading time. Progress is told in percent of chapters.
  - Fixtures are made up (`desktop::fake_novel`, the parsers' tests): never commit a real novel's
    text or a page saved from the site.
  - The site answers HTTP/2 and challenges HTTP/1.1 (its 403 of 2026-12-07), so `novel.rs`
    asks through reqwest and nothing else in the server does (2026-12-10, the owner: "try to make
    it work"). Speaking the protocol is all that was done: a challenge page is still an error
    that pauses the line, never something to solve or route around (no FlareSolverr here).
  - Its chapters list oldest first, with the comic's own order key by the count ("Oldest ⇅",
    kept per series in `novel_newest`; the owner, 2026-12-10). A book's contents keep the book's
    order.
  - Your place from the comic (the owner, 2026-12-10: "a way for the novels to know where you're
    at based on the comics"; `novel::Find`): nothing says which novel chapter a comic chapter was
    drawn from, so Leaf asks. The sheet shows how a chapter opens and you answer Not yet or Yes;
    each answer halves what is left (ten at most for 535 chapters), "Back one" takes an answer
    back, and Start here marks every chapter before the place read, takes back any read after
    it, and opens it (`start_at`). From the series' ⋯ ("Find my place in its novel") and from a
    row over the Novel tab's list while the novel isn't begun and the comic is. Each chapter
    asked about is fetched at once through the same budget as any chapter and kept for good; one
    on this phone is read here and asks nothing (`Job::NovelText` reads the phone's file first).
    Don't guess the place from chapter counts: the two don't keep pace.
  - Your own copy (the owner, 2026-12-10: "I want both"): a book on the shelf can stand as a
    series' novel (`Novels::books`, `novel_books` in the phone's config; "Use a book from your
    shelf" on the search for a series' novel). The tab is then the book's contents and the book
    opens as from the shelf, highlights and all. It is the phone's alone: nothing about it is
    sent anywhere. Removing it asks nothing (nothing is lost); a series removed frees its book,
    a merge carries it. What the library says of the server's novel (`Novels::said`) never
    touches a book link.

## Developing against a real Suwayomi

`apps/leaf/.dev/` (gitignored) holds a local Suwayomi jar and data. Run it with its root dir there
(`-Dsuwayomi.tachidesk.config.server.rootDir=$PWD/data`), then `leaf-server` with
`LEAF_DATA=apps/leaf/.dev/leaf-data`. Never commit `.dev/`.
