# A cloud copy: Tally and Avex sync while the PC is off

Tally syncs its ledger with the PC (docs/MONEY.md) and Relay reads Avex's training history
(docs/GYM.md), but only while the PC is on. A **cloud copy** is a second, headless Relay engine on
an always-on server. Tally and Avex send their data to it whenever they have a connection, and the
PC's **cloud link** merges that copy into its own while it runs: within a second or two of a phone's
data landing there, and every minute regardless.

```
Tally ──money.sync──▶ ┐                              ┌──── PC: relay serve --remote
Avex RS ─gym.sync───▶ │  server: rendezvous + cloud  │     (cloud link, on each change:
Avex ──gym.upload───▶ ┘  engine (--remote-ops cloud) └────  money.sync both ways, then gym.sync
                                                            both ways or gym.raw home)
```

Decided with Antho on 2026-10-11:

- **One server for everything.** The cloud copy runs in the same container as Antho's Discord bot
  on Render (antho976/antho-s-bot, `deploy/relay/`), behind the bot's own address: the server's
  rendezvous at `/relay`, the bot's dashboard everywhere else. The rendezvous and the engine take
  about 35 MB between them, and the Caddy in front of both about 40 MB.
- **Avex uploads only in Antho's own build.** Avex's public build keeps its promise that it
  "physically cannot upload anything": the uploader is a separate `personal` build type in Avex
  (`forge-android/app/src/personal/`), the only place that holds the INTERNET permission.
- **The PC stays where the dev side lives.** Agents, terminals, files and git need the PC's
  repositories; the cloud copy holds none of them and offers no op that reaches them. The phone
  app reaches those through the PC as before (docs/MOBILE.md).

## What the cloud copy is

`relay serve --remote --remote-ops cloud`: the same engine, whose door admits a paired device to
`CLOUD_OPS` (`crates/relay-remote/src/wire.rs`) and nothing else: `money.sync` and the ledger's
reads, Tally's bank connections (`money.bank.*`, docs/MONEY.md "Banks"), `gym.sync` (Avex RS's store),
`gym.upload`, `gym.raw` and the training history's reads, and `bus.ping` /
`bus.subscribe`. A terminal, a file, a git command, a thread, a reset or an import from a path is
refused with `remote.op`, whatever the credential. Its data is the engine's usual files on the
server's disk: `money.db`, `avex.db` (Avex RS's store, with `avex-backups/` beside it), `gym.db`,
`gym-upload.json`, the text of the last upload, and
`plaid.db`, the connected banks with their access tokens sealed under `PLAID_TOKEN_KEY`. Plaid's
keys are the server's environment (docs/MONEY.md, "Banks"); only an engine that has them reads
banks, so on this server the bank entries land in the cloud's ledger and reach the PC by the link.

It is reached through a rendezvous only. The engine dials its rendezvous on loopback, while its
pairing links name the public address (`relay remote via ws://127.0.0.1:7430 --public
wss://<server>/relay`), and `relay remote pair --via-only` leaves the container's own addresses out
of the link.

## The two new ops

| op | who | what |
| --- | --- | --- |
| `gym.upload` | the person | Avex's whole `avex_export.json` as text: read as `gym.import` reads a file, replaces the copy, and keeps the text |
| `gym.raw` | the person | the last uploaded text and its sha256; with `have` set to that digest, the text is left out |

Both are in `CLOUD_OPS` and not in `PHONE_OPS`: on the PC, only the cloud link uploads, through the
socket door. An import from a path, or a reset, drops the kept text, so `gym.raw` never hands out
an export the copy no longer holds.

## The cloud link (`crates/relay-remote/src/cloud.rs`)

The PC pairs with the cloud copy like a phone, and keeps the credential in `cloud.json` beside
`remote.json` (mode 0600). While `relay serve --remote` runs, it merges every minute, and sooner
when the cloud copy takes a change: the link holds a second connection to it, subscribed to
`money.changed` and `gym.changed`, and a change there starts a round half a second later (the rest
of a burst rides along). The link's own `money.sync` names it, so its own rounds wake nothing. That
connection pings every 30 s and dials again when it drops (from 1 s, doubling to a minute); the
minute's round runs regardless, so a dropped connection costs speed, never data. `relay cloud sync`
merges now.

The cloud copy moves with its server. When the link's address stops answering and `cloud.json`
names the owner's server (the `server` that connecting through it wrote), the link dials the same
room there, `wss://<server>/relay/join/<room>`, and keeps that address if the engine answering is
the one it paired with (the same `host_id`, accepting its credential); otherwise it reports the
first failure. The cloud copy moved off Render on 2026-11-04, and the link kept dialing the old
host until 2026-11-21.

A round:

1. Ask this PC for its changes since the link's cursor here (`money.sync` with no changes).
2. Send them to the cloud with the link's cursor there; take the cloud's changes from its answer.
3. Send those to this PC. What this PC answers with is an edit made here while the round ran: it
   goes on to the cloud, for up to four passes; past that, the PC's cursor stays put and the next
   round asks again (what is sent twice, the other side already has: an equal stamp is ignored).
4. Ask the cloud for `gym.raw` with the digest last taken; a newer export is `gym.upload`ed here.
   The export this PC's training history last came from (its own `gym.raw`) is first kept in
   `cloud-gym/avex-<time>-<n>.json` beside `cloud.json` (0700 folder, 0600 files, the newest five):
   `gym.import` of that file puts it back. A history imported from a file has no such text on the
   PC; the file is wherever it was imported from. Step 4 is how every round ends until Avex RS's
   store is live (next section); from then on step 5 replaces it.
5. Merge Avex RS's store (`gym.sync`), below.

### Avex RS's store (`gym.sync`)

Avex RS syncs its own store, `avex.db`, row by row with the cloud copy (`gym.sync`,
apps/avex/docs/RS_SYNC.md). Only the phone writes it: the cloud copy and this PC take what sync
gives them. The link carries it as it carries the ledger, with its own cursor and generation for
each side in `cloud.json` (`gym_pc`, `gym_cloud`), and the training history's half of a round
switches from the export to it once it is live: the link has merged it before, or the cloud's
`avex.db` answers the one-row probe (`since: 0`, no generation, no changes, `limit: 1`) holding a
workout or a cardio session. Until then the round brings the newest export home exactly as before;
a cloud engine without `gym.sync` (`bus.unknown_op`, or `remote.op` from a door that does not list
it) stays on the export too. The probe writes `sync.device.PC (<name>)` on the cloud's store each
round until then; it applies nothing and announces nothing. This PC's readings follow `avex.db`
once it holds a finished workout (docs/GYM.md).

A merge is the money round's (`merge_gym`, a copy of `merge_money`), with these differences:

- **This PC never sends its store whole.** When this PC answers `gym.sync_stale` (its `avex.db`
  erased or put back by hand), the cloud's store replaces it, as when the cloud's was replaced
  (the owner's import on the phone, or "Keep this phone's"; the cloud answers `gym.sync_stale`).
  The replace is `replace: true` on this PC, which first copies the `avex.db` it erases to
  `avex-backups/avex-<time>-<n>.db` beside it (0700 folder, 0600 file, money's retention).
- **The hold counts workouts and cardio sessions**, from both sides' probes (`holds`): when this
  PC holds some and the cloud's would leave fewer than half, nothing is copied; `cloud.json`
  records `gym_held` (the cloud's generation and both counts) and every round fails with
  `cloud.gym_replace_held` until the person chooses. `relay cloud accept cloud --gym` takes the
  cloud's store here; `relay cloud accept pc --gym` sends this PC's to the cloud in its place
  (where the cloud's is copied first). `relay cloud accept` without `--gym` still answers only the
  ledger's hold, and an agent session can run neither. A later replace on the cloud is looked at
  afresh, and a round that goes through clears the hold.
- **No sweep check**: no edit is made on this PC for a sweep to take away.
- **A replace cut short runs again whole** (`gym_replacing`); there is no `landed` resume.

The money half and the training-history half run each whatever the other did, so a held ledger
never stops Avex's rows, nor a held Avex store the ledger. The link's own `gym.sync` names it, so
the `gym.changed` it causes on the cloud wakes nothing; the phone's does.

The link keeps no ledger of its own, only a cursor and a generation for each side. Newest edit wins
per row on each side, as with Tally, so the two converge. The wholesale acts keep their meaning:

- **The cloud's ledger was replaced** (Tally's first sync with the cloud, which makes the cloud's
  ledger the phone's; or a restore there): the cloud answers `money.sync_stale`, and its whole
  ledger replaces this PC's, unless it is held (below).
- **This PC's ledger was restored, erased or replaced**: this PC answers `money.sync_stale`, and
  its whole ledger replaces the cloud's, and from there Tally's on its next sync.

Either way the ledger being replaced is copied first, on its own machine: every `money.sync` with
`replace: true` that erases a ledger holding anything writes `money-backups/money-<time>-<n>.db`
beside that `money.db` (0700 folder, 0600 file, the newest ten and each day's first for fourteen
days; docs/MONEY.md, "Sync"). To go back
to one, stop Relay and put it in place of `money.db`.

**A replace from the cloud may be held.** Any device the cloud copy lets sync can replace its
ledger (`money.sync` is in `CLOUD_OPS`, so Avex's credential can too), and the replace would reach
this PC and every phone after it. So when the cloud's new ledger has no accounts and entries, or
fewer than half of this PC's, while this PC's has some, the link does not copy it over this PC's:
it records `held` in `cloud.json` (the cloud's generation and both counts), and every round fails
with `cloud.replace_held` until the person chooses; `relay cloud status` shows it, with
`last error`. `relay cloud accept cloud` takes the cloud's ledger here; `relay cloud accept pc`
sends this PC's to the cloud in its place (the choice is written to `cloud.json`, so a running
engine's next round carries it out as well). While held, a round looks at the cloud's generation
with a one-row `money.sync` and reads neither ledger whole; a later wholesale act on the cloud
(Tally pairing again with its whole ledger) is looked at afresh. An agent session cannot run
`relay cloud accept`.

**So may changes that amount to one.** The same loss can come as ordinary changes: tombstones, or
every row rewritten, from any credential the cloud lets sync or from the server itself, and these
used to pass unchecked, with no copy kept (copies are taken before a replace only). A round whose
changes from the cloud would delete or blank (rewrite to nothing) at least half of this PC's
accounts and entries, and at least 20 of them, is held the same way, with `cloud.changes_held` and
`held.lost` (how many it would take away); `relay cloud accept cloud` applies it as the replace it
amounts to, `relay cloud accept pc` sends this PC's ledger to the cloud instead. An ordinary edit
(a recategorised entry, a renamed account) takes nothing away and is not counted, so a phone's own
deletes and edits come nowhere near it, in a young ledger too. A round that goes through clears a
hold it no longer needs, and the money half failing never stops the training history coming home.

Before a replace clears either side, `cloud.json` records which side is going over (`replacing`).
Once the first batch has landed, it also records where the side being filled then stood
(`landed`: its new generation and cursor), and both sides' cursors move there. A round that stops
partway (a batch failed, the engine shut down) leaves the other side holding part of the ledger,
which would read as stale next time; the next round instead finishes the same replace from the
same side, before anything else, and clears the mark. It finishes by sending the source's whole
ledger again with `replace: false` under the generation in `landed`, so the newest edit wins per
row: what was edited on the half-filled side since (on this PC while the cloud was out of reach,
or by Tally on the cloud's partial ledger) stays, and goes on to the source. If either side's
ledger was replaced again since, the mark is dropped and the round goes on as any other: the
latest wholesale act wins by the rules above. A mark with no `landed` (the first batch never
landed, or a build from before wrote it) runs the replace again whole, as it always did.

Rows the side being filled answers with during a replace are edits made there between two batches:
they go to the source in the same round. Otherwise a side's cursor moves only once the other side
has taken its changes: a round that fails partway is asked again.

Each side lists the link as a device (`PC (<name>)` on the cloud, `Cloud (<name>)` here), so
neither posts bills: Tally alone does, as when it syncs with the PC directly. A long name is cut to
the 64 characters `money.sync` takes.

Large merges go in batches of 2,000 rows, in dependency order across batches, under the 8 MiB a
device may send the rendezvous in one message. Answers come back in pages of 2,000 rows
(`money.sync`'s `limit` and `more`, docs/MONEY.md), so the cloud's whole ledger never has to fit
the 15 MiB line the rendezvous carries to a device; the link reads every page before it hands the
rows on, keeps the newest of each, drops what the other side handed back unchanged, and moves a
cursor only as it did before. A cloud engine from before pages refuses `limit` (`bus.schema`) and
is asked whole, as before.

## Setting it up

On the server (the bot's container does all of this from `deploy/relay/start.sh` when
`RELAY_PUBLIC_URL` is set):

```fish
relay remote rendezvous --bind 127.0.0.1:7430 --queue-mib 64
relay --instance stable remote via ws://127.0.0.1:7430 --public wss://<server>/relay
relay --instance stable serve --remote --remote-bind 127.0.0.1:7420 --remote-ops cloud
```

Then each device connects with one tap on Discord (next section). Without the bot, a shell on the
server (Render: the service's **Shell** tab) still pairs a device, once per device:

```fish
relay --instance stable remote pair --via-only
```

It prints a `relay://pair` link and asks `[y/N]` before the device that presents it is paired:
`relay cloud pair '<the link>'` on the PC, or the link pasted into the device.

## Connecting through your server (`crates/relay-remote/src/connect.rs`)

The bot beside the cloud copy (antho976/antho-s-bot, `/api/connect`, `deploy/relay/README.md`)
takes a request from a device, DMs the owner **Allow** / **Deny** with a four-character code the
device shows too, and hands the device a pairing link once allowed. The device proves it is the one
that asked: it sent only the sha256 of a secret it keeps, and collects the link with the secret.

- **The PC:** `relay cloud connect <server>` (e.g. `relay cloud connect antho-s-bot-8dve.onrender.com`),
  tap Allow, then restart `relay serve --remote` (or Relay). It pairs with the cloud copy as `relay
  cloud pair` did, and keeps a token for the server in `cloud.json` (`server`, `server_token`). A PC
  already linked with `relay cloud pair` keeps its link and only adds the token.
- **Tally** asks the first time it opens; **Avex** (personal build) from "Avex → Relay".
- **The Relay app** (every build): Pair, **Server**, the server's address, Connect through my
  server. The address is typed the way Tally 2's is (a bare host, `https://…`, or the
  `wss://…/relay` the PC prints all read), remembered for the next pairing, and filled in by the
  personal build (`apps/relay-android/app/src/personal`, the only build that names the owner's
  server); QR, link and code pairing stay beside it. The bot cannot reach the PC, so the PC comes to it: while `relay serve
  --remote` runs on a PC connected this way, it asks the server every five seconds for Relay phones
  the owner allowed, opens a pairing window that **this desktop confirms** for each, and hands the
  phone that window's link through the server. When the phone presents the code, the PC asks with a
  notification carrying Accept and Deny (`notify-send --wait`; `RELAY_ASK` names another program
  that prints `accept` or `deny`). With nothing to ask with, a toast says to run `relay remote
  approve` (or `decline`) while the phone waits, about a minute and a half. The Discord tap alone
  never gives a phone the PC: the phone gets in only once both answered yes.

`relay cloud status` shows the server; forgetting the PC on the dashboard (Devices) stops its token
working, and `relay cloud off` forgets the link here.

## Security

- The server ends TLS: whoever runs it (Antho, and Render) can read the ledger and the training
  history in flight and on its disk. The phone link is not sealed after the handshake
  (docs/MOBILE.md §6); here the reach of an injected line is `CLOUD_OPS`: the data, never the PC.
- `CLOUD_OPS` is one list for every device the cloud copy admits: Avex's credential may send
  `money.sync`, a replace included. The PC's link holds a replace that would empty or shrink its
  ledger (above), and every replace leaves a copy of what it erased on that machine, but the
  cloud's own ledger is still replaced. Narrowing ops per device is not done yet.
- The link's credential on the PC is good for the cloud copy alone. Revoke it there with `relay
  remote revoke <id>` (`relay remote devices` lists it).
- Connecting through the server: the bot sees the PC's pairing link for a Relay phone, code
  included, so whoever runs the server could present that code first. That is why the PC opens the
  window with confirmation on: a phone gets in only after the person at the PC accepts the device
  the notification names. The PC's token for the server opens nothing on the PC; it only lets the
  PC ask for waiting phones and hand them links.
- `relay remote rendezvous --queue-mib` caps what the server queues toward phones; the default
  (512 MiB) is more than a 512 MB container holds.
- The rendezvous hosts any room whose secret is presented unless it is given a list (docs/MOBILE.md
  §4). On this server, list the two rooms it is for: the PC's and the cloud engine's
  (`RELAY_RENDEZVOUS_ROOMS=<pc room>,<cloud room>`; each is the `room:` that `relay remote via`
  printed, or `rendezvous.room` in that engine's `remote.json`). Without the list it still works and
  warns at start, but every deploy or spin-down restarts it remembering nothing (`start.sh` passes
  no `--state`), and a room is remembered only once its host has held it five minutes. Until the
  PC and the cloud engine have, a stranger holding the 16 new-room places keeps them out. The list
  closes that; `RELAY_RENDEZVOUS_STATE=<a file on the service's disk>` only narrows it.
- Per address, on Render: Render's proxy hands the connection to Caddy in the same container,
  which hands it to the rendezvous on loopback. The rendezvous's peer is always Caddy on
  127.0.0.1, which is never counted, so with `RELAY_RENDEZVOUS_TRUST_PROXY` unset (0, what runs
  now) the per-address caps count nothing here; the 15 s hello deadline, the room caps and the
  connection cap still apply. Leave it unset with the bot's Caddyfile as it is. That Caddyfile
  sets no `trusted_proxies`, so Caddy drops the `X-Forwarded-For` Render's proxy sent and writes
  only its own peer, Render's proxy: 1 would count that one address for every phone, and eight
  quiet joins from anyone would turn every phone away (2 or more finds a single entry, fewer than
  it trusts, and counts the loopback peer, which does nothing). To count phones here, add
  `servers { trusted_proxies static 0.0.0.0/0 ::/0 }` to the Caddyfile's global options (nothing
  but Render's proxy, and the account's own services on its private network, reaches `$PORT`).
  Caddy then appends Render's proxy to the header Render wrote, and the phone's address is 2 from
  the right if the last entry Render's proxy writes is the address it saw (a CDN hop in front of
  it, appending its own, would make it 3). Confirm that once with
  `RELAY_LOG=info,relay_remote::rendezvous=debug` (each join logs its header and the address
  counted) before setting `RELAY_RENDEZVOUS_TRUST_PROXY=2`. A phone that joins and never says
  hello is cut after 15 s either way.

## Verifying

`cargo test -p relay-remote` runs the round against two ledgers (`cloud.rs`: replaces cut short
and finished, edits between batches, a held replace and both answers to it, a `cloud.json` from
before the gym fields), Avex RS's store end to end
(`the_link_carries_avex_rs_store_from_the_cloud_copy_to_the_pc`: a first push, the readings
switching, a later workout, a replace with the PC's copy kept, a held shrinking replace accepted,
an unreachable cloud), and end to end
(`tests/remote.rs`, `a_cloud_copy_takes_the_phones_data_and_the_pc_link_brings_it_home`): a cloud
engine behind a real rendezvous takes a phone's ledger and an Avex export, refuses a terminal, and a
PC engine's link brings both home and sends its own entry back. `crates/relay-core/tests/gym.rs`
covers `gym.upload` and `gym.raw`.
