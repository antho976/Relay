Leaf features of 2026-11-28, from `outputs/leaf-2026-11-28/features.md` (approved by the owner).
Base: `relay/umber-heron` @ fbe9e455e (PR #212). Each feature is its own commit.

## What changed

1. **Auto downloads take new chapters as they arrive** (`arrivals.rs`, small hunk in `smart.rs`,
   `LeafChaptersJob.nativeArrived`). The night run keeps its ranking. About hourly, the chapters
   job puts in line the chapters that came for a ranked series, using the same room, per-series
   and Wi-Fi rules; `LeafLineJob` saves them. No extra request to any site: these are the same
   chapters the night run would fetch, only earlier.
2. **One notice when a source dies**, plus new alarms (`watch.rs`). A source that has failed for a
   day while series still read from it gets one notice; it is not raised while the source is
   paused or Suwayomi is down, and its series' own "blocked" notices are folded into it. New
   alarms cover an extension the list lacks, installs failing for an hour, and AniList refusing
   the token. Settings › AniList then says **Reconnect**, not Connected.
3. **Sources managed from the phone** (`leaf-server/src/sources.rs`; `GET/POST /v1/sources`,
   `/v1/sources/catalog`, `/v1/sources/add`; Settings › Sources). Sources can be reordered, turned
   off (no longer searched or compared) and added from Suwayomi's own extension list (English, not
   adult, never a typed address). `Ctx::prefs()` and `Ctx::active_sources()` replace direct
   `prefs` and `suwa.sources` reads. Budget cost: up to 3 searches per series per day for each
   added source, spread by `plan`, under the default `limits_for` row.
4. **The end of the newest chapter** says when the next one usually comes, offers "Tell me when 85
   comes" while the bell is off, and shows the Webtoon paid row (`reader::EndExtras`).
5. **Picks learn from what you do** (`recs::weight`). Dropped counts 0 and leads no rail. A binge
   counts like 5 stars, recent reading like 4, a series left early like half. Stars still win.
6. **Nightly test-restore of the PC copy.** `tools/check-backup.sh` runs from `pull-backup.sh`,
   the verdict goes to the server as `offsite_check`, the watch posts an alarm if it fails, and
   Settings › Backups shows "checked".
7. **Done shelves itself** (`logic::shelf_of`): a series its source calls completed with nothing
   left to read moves to Done. A shelf the owner chose still wins.
8. **Chapters read on Webtoon count.** Back from the paid chapters, the series page asks "Read up
   to 23 on Webtoon?". Mark read keeps `wt_read:{id}` on the server (`POST
   /v1/series/{id}/webtoon`), so those chapters arrive already read and don't trigger a
   new-chapter notice (`news_floor`).
9. **Chapter notices show the series' cover**, read from the phone's own `covers/c-s<id>`. Nothing
   is fetched.
11. **"From the artist of X" among Top picks** (`recs_staff.rs`). One extra AniList request a day,
    at most three picks, and only writer and artist credits count (translators and novel
    illustrators don't). I checked the query shape against AniList once by hand.
12. **Wrapped shares its summary as a picture** (`app::Capture`: the frame is drawn again off
    screen, cropped and encoded as PNG). If no picture can be made, it shares the text as before.

Also:
- The two copy-fallback sorts in `autopilot.rs` now use the roster order.
- New desktop shot flags: `--fake-sources`, `--fake-comic`, `--webtoon-asked`, `--fake-history`
  and `--share`.
- Docs updated in Leaf's CLAUDE.md and README.

**Skipped: #10, find a series from a screenshot.** It needed a hand test of hit rate on real
manhwa screenshots with a SauceNAO key, and I had neither. The README lists it under "Not done
yet".

## Verified

- `cd apps/leaf/native && cargo test --locked`: 218 leaf-app tests and 95 leaf-server tests pass
  (after the rebase onto fbe9e455e).
  Two flows tests fail intermittently: `search_with_nothing_typed_shows_whats_popular…` fails 1 in
  4 runs on the untouched base 777ab4319 too, and `books_copied_from_one_phone…` failed once under
  load and passes when run alone. Neither is in code this PR touches.
- `cargo clippy --all-targets -- -D warnings` passes.
- `cargo check -p leaf-app --lib --target aarch64-linux-android` (NDK toolchain) passes, as does
  Gradle `:app:compileDebugJavaWithJavac` (Java jobs).
- Capped desktop shots of the Sources page, the add list, the reader's end, the series page's
  Webtoon question and Wrapped's shared picture, all checked by eye.

## Not verified

- Nothing ran on the phone or on server1: no APK built or installed, no server deployed.
- Auto downloads on arrival, notice covers and sharing a picture on Android are compiled but have
  not run on a device.
- The sources roster has not been tried against a live Suwayomi, including installing an
  extension through `/v1/sources/add`.

🤖 Generated with [Claude Code](https://claude.com/claude-code)
