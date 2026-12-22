# Sounds

Agents make sound effects, voice and music for any project with the person's ElevenLabs key, without seeing
the key, and check what came back, since they cannot hear it. `sound.*` (BUS.md §10.26); the engine's part is
`crates/relay-core/src/sound/`. The one ElevenLabs client is the videos' (`video/eleven.rs`).

The person is not waited on: the check picks a take, every take is kept, and the person says later what to swap
(`sound.place`).

## Making them

`sound.make` takes a batch, for each sound a name, the words, how long, how many takes, what it must be and where it
goes:

```json
{"sounds": [
  {"name": "inhale", "prompt": "One short shaky inhale through the mouth, close, dry. No voice.", "seconds": 1,
   "takes": 4, "expect": "breath", "count": 1, "mono": true, "to": "Content/Audio/Inhale.wav"},
  {"name": "wind", "prompt": "Cold wind through a broken window, low.", "seconds": 30, "loop": true, "expect": "ambience"},
  {"name": "guard", "what": "voice", "prompt": "Who goes there?", "voice": "Chris"}
]}
```

- It is a job on a thread of its own (`make.rs`), three requests to ElevenLabs at once over all jobs. The call waits
  for it, 10 minutes unless told; `sound.wait` waits again. One take of every sound first, then the second of each, so a
  job cut short has something of all. One that fails does not stop the rest; no key, no credits or the day's most does,
  and each take says so.
- **Kept**: `sounds/p<project>/<name>/<key>-<n>.wav` beside the store, outside every checkout, which nothing of Relay's
  clears away (removing the project leaves them too), with how it was made, what it took and the check beside it
  (`.json`), and its picture (`.png`). The key is a hash of what was asked for: the same words find their takes again,
  after a restart too, and only those missing are paid for. `again` pays for more.
- **WAV at 48 kHz** where the plan has it, else MP3 at 192, then 128 kbit/s: a format the plan refuses is not charged
  and not asked for again. Music is MP3 (up to 320 kbit/s): its raw samples do not say how many channels they hold.
- **Models** are named in each request: `eleven_text_to_sound_v3`, `eleven_multilingual_v2`, `music_v2_5`. ElevenLabs
  takes its older defaults away in 2027 (`music_v1` on 31 January, `eleven_text_to_sound_v2` on 1 March).
- **Into the project** goes the picked take, in the format `to` names, in one channel with `mono` (ElevenLabs' effects
  come in two). Only inside the agent's own checkout, links followed, past the project's guardrails; over a file only
  when git holds it as it is, or Relay put it there and nobody changed it since (`placed.json`).

## Money

`spend.rs`. What agents may spend a day is the person's: `sound.credits_a_day`, in v5's Settings under Sound; empty is a
tenth of the plan's month. The engine keeps to it, not the agent:

- Before every paid request its estimate is written to the store (`sound_spend`) in the transaction that adds the day
  up, so two chats at once cannot both take what is left. After it the row takes what ElevenLabs' answer says it took
  (`character-cost`). A request surely not charged gives its credits back; one whose answer was lost keeps them.
- A batch that does not fit is refused whole, before anything is paid, saying what it takes, what is left and where the
  person raises it. So is one the plan has no credits for: some plans go on past their end for money.
- The day is the machine's, midnight to midnight, over all chats, projects and restarts. The video ops spend from it too.
  A request can take more than its estimate, so a day can end a little over.
- Estimates are the documented prices (read 2026-12-22): an effect 40 credits a second (200 when ElevenLabs chooses its
  length), a character one credit (half on Flash and Turbo), music 1,875 a minute, hearing 2,500 an hour. The last two are
  worked out from its dollar prices. ElevenLabs says plans may count otherwise.

The key is written only: `video.elevenlabs.key_set` checks it and hands it to the desktop's keyring; no answer, event,
log or audit row has it, and it is cut out of what ElevenLabs says should it ever say it back.

## Hearing for an agent

`sound.check` measures the samples (`hear.rs`), judges them as what they were meant to be (`judge.rs`) and draws them
(`look.rs`). No model, no request, 5 to 250 ms a sound beside the decoding.

| It says | From |
|---|---|
| "this hums at about 300 Hz for 97% of it: a moan or a voice, not a breath" | the autocorrelation of 64 ms frames: a voice repeats itself, air does not |
| "2 hits, at 0.05 and 0.62 s, not 1" | the level in 10 ms windows, whole and above 2 kHz: a hit is 9 dB over the 130 ms before it |
| "2 breaths with quiet between them" | stretches of sound with 120 ms of quiet between |
| cut off, silence at the ends, clipped, never quiet | the ends' levels, runs of samples at the top, the quietest tenth |
| "the end does not meet the start" | the level and the spectrum across the seam against what is usual in the sound |
| mixed to one channel it loses 5 dB | the two channels' sum |
| loudness, true peak | BS.1770, as a render's (`video/audio.rs`) |

`expect` decides what is wrong: wind hums as a moan does. Without it the check only tells. Takes are put in order by what
their faults weigh; when all are bad, none is picked and it says so. The picture has time across, pitch up on a scale of
octaves with Hz marks, the level under it and a line at each hit: stripes over each other are a voice, an even haze is air.

What it does not hear: what a thing is (a bell or a pot), whether a voice says its words (`video.transcribe`), whether it
is beautiful. On the 142 takes of a real scene (2026-12-21) it told all eight moans asked for as inhales, five of six
gasps and picked the breaths a person had picked. It missed the second thump of three soft heartbeats in six (hits closer than some 100 ms, or not 9 dB
over the first's tail, count as one), sharp drops of water over a ringing room, and reads a very deep breath's rumble as half a hum
at 85 Hz. Look at the picture.
