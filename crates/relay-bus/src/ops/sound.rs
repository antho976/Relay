//! `sound.*` (BUS.md §10.26, docs/SOUND.md): sound effects, voice and music for any project, made
//! with the ElevenLabs key the person saved, and a check that says what came back to an agent that
//! cannot hear it. No plugin: a game's agent has them as it has its shell. What it may spend a day
//! is the person's setting (`sound.credits_a_day`), kept by the engine.

use super::video::{VoicesIn, VoicesOut};
use crate::op;
use crate::registry::{OpMeta, Scope};
use crate::types::{Id, Ts};
use serde::{Deserialize, Serialize};

/// Most sounds one call takes, and takes one sound.
pub const MOST_SOUNDS: usize = 60;
pub const MOST_TAKES: u32 = 10;
/// The longest a call waits for its takes.
pub const MAX_WAIT_MS: u64 = 60 * 60 * 1000;
/// The setting for how many credits agents may spend a day; null is a tenth of the plan's month.
pub const CAP_SETTING: &str = "sound.credits_a_day";

#[derive(Debug, Clone, Copy, PartialEq, Eq, Serialize, Deserialize, schemars::JsonSchema)]
#[serde(rename_all = "snake_case")]
#[schemars(rename = "SoundWhat")]
pub enum What {
    Effect,
    /// `prompt` is what is said.
    Voice,
    Music,
}

impl What {
    pub fn name(self) -> &'static str {
        match self {
            What::Effect => "effect",
            What::Voice => "voice",
            What::Music => "music",
        }
    }
}

/// What a sound is meant to be: the same measurements are right for one and wrong for another.
#[derive(Debug, Clone, Copy, PartialEq, Eq, Serialize, Deserialize, schemars::JsonSchema)]
#[serde(rename_all = "snake_case")]
#[schemars(rename = "SoundExpect")]
pub enum Expect {
    /// Air alone: a breath, a whoosh, a whisper, cloth. A voice in it is wrong.
    Breath,
    /// One or more hits: a footstep, a clap, a drip. `count` says how many.
    Hit,
    /// Someone speaking, shouting or moaning.
    Voice,
    /// One steady pitch: a beep, a hum.
    Tone,
    /// Judged on its loudness, clipping and ends alone.
    Music,
    /// A place or a texture (wind, a room, a drone): as music.
    Ambience,
}

#[derive(Debug, Clone, Copy, PartialEq, Eq, Serialize, Deserialize, schemars::JsonSchema)]
#[serde(rename_all = "snake_case")]
#[schemars(rename = "SoundVerdict")]
pub enum Verdict {
    /// Nothing wrong was measured.
    Good,
    /// Usable, with something to know.
    Doubtful,
    /// Not what it was meant to be.
    Bad,
}

payload!(#[schemars(rename = "SoundSpec")] SoundSpec {
    /// `step-stone`: its takes are kept under this name.
    #[schemars(length(min = 1, max = 60))]
    pub name: String,
    /// Default effect.
    pub what: Option<What>,
    /// What it sounds like; for a voice, the words said.
    #[schemars(length(min = 1, max = 5000))]
    pub prompt: String,
    /// An effect 0.5 to 30 (left out, ElevenLabs decides), music 3 to 600 (needed), a voice none.
    pub seconds: Option<f64>,
    /// An effect made to go round without a seam.
    #[serde(rename = "loop")]
    pub looped: Option<bool>,
    /// How many takes it should have, 1 to 10 (default 1). Those there already count.
    pub takes: Option<u32>,
    /// What it must be, for the check that picks a take. A voice and music have their own.
    pub expect: Option<Expect>,
    /// With `expect` hit or breath: how many there should be.
    pub count: Option<u32>,
    /// One channel in the project (a sound with a place in the world).
    pub mono: Option<bool>,
    /// Where the picked take goes: a path in your checkout, `Content/Audio/Step.wav`.
    #[schemars(length(min = 1, max = 1024))]
    pub to: Option<String>,
    /// A voice's name or id (`sound.voices`).
    #[schemars(length(min = 1, max = 100))]
    pub voice: Option<String>,
    /// 0 to 1: how closely an effect follows the prompt (default 0.3).
    pub influence: Option<f64>,
    /// ElevenLabs' model, when not Relay's choice.
    #[schemars(length(min = 1, max = 60))]
    pub model: Option<String>,
});

payload!(#[schemars(rename = "SoundPlanIn")] PlanIn {
    pub project_id: Id,
    #[schemars(length(min = 1, max = 60))]
    pub sounds: Vec<SoundSpec>,
});
result!(#[schemars(rename = "SoundPlanned")] Planned {
    pub name: String,
    /// Takes with these words there already, and those to pay for.
    pub kept: u32,
    pub to_make: u32,
    /// Estimated credits for them.
    pub credits: i64,
});
result!(#[schemars(rename = "SoundBudget")] Budget {
    /// Credits left in the plan, as ElevenLabs says.
    #[serde(default, skip_serializing_if = "Option::is_none")]
    pub left: Option<i64>,
    /// What agents may spend a day here, whether the person set it, and what they have spent today.
    #[serde(default, skip_serializing_if = "Option::is_none")]
    pub a_day: Option<i64>,
    pub set_by_person: bool,
    pub spent_today: i64,
});
result!(#[schemars(rename = "SoundPlanOut")] PlanOut {
    /// In a sentence: what is made, what it costs, whether it fits.
    pub said: String,
    pub fits: bool,
    /// From ElevenLabs' documented prices: an estimate, until it says what a take took.
    pub estimate: i64,
    pub budget: Budget,
    pub sounds: Vec<Planned>,
});
op!(Plan, "sound.plan", PlanIn => PlanOut,
    OpMeta::query(Scope::Project, 12, "What sounds would cost before they are made (ElevenLabs effects, voice, music): credits, what the plan has left, what agents may still spend today. Takes sound.make's list"));

payload!(#[schemars(rename = "SoundMakeIn")] MakeIn {
    pub project_id: Id,
    #[schemars(length(min = 1, max = 60))]
    pub sounds: Vec<SoundSpec>,
    /// Pay for `takes` new ones although some with the same words are there.
    pub again: Option<bool>,
    /// How long to wait for them, up to an hour (default 10 minutes); the takes go on after it.
    pub timeout_ms: Option<u64>,
});
result!(#[schemars(rename = "SoundTake")] Take {
    /// What sound.place takes: `step-stone/3f9a21bc-2`.
    pub id: String,
    /// The take itself, kept outside the project.
    pub path: String,
    pub prompt: String,
    pub credits: i64,
    /// `credits` is Relay's estimate: ElevenLabs did not say.
    pub estimated: bool,
    pub made_at: Ts,
    #[serde(default, skip_serializing_if = "Option::is_none")]
    pub check: Option<CheckOut>,
});
result!(#[schemars(rename = "SoundMade")] Made {
    pub name: String,
    /// Every take with these words, best first by the check.
    pub takes: Vec<Take>,
    /// The take chosen, and why; none when none is what was asked for.
    #[serde(default, skip_serializing_if = "Option::is_none")]
    pub picked: Option<String>,
    pub why: String,
    /// Where the chosen take was put in the project.
    #[serde(default, skip_serializing_if = "Option::is_none")]
    pub placed: Option<String>,
    /// Each take that was not made, or a file that was not written, with the reason.
    #[serde(default, skip_serializing_if = "Vec::is_empty")]
    pub failed: Vec<String>,
});
result!(#[schemars(rename = "SoundMakeOut")] MakeOut {
    pub job: u64,
    /// `false`: takes are still being made; sound.wait gives the rest.
    pub done: bool,
    pub said: String,
    /// Credits these takes took, and how much of that is Relay's estimate.
    pub spent: i64,
    pub spent_estimated: i64,
    /// What the plan had left before.
    #[serde(default, skip_serializing_if = "Option::is_none")]
    pub left_before: Option<i64>,
    /// And now, with the day's.
    pub budget: Budget,
    pub sounds: Vec<Made>,
});
op!(Make, "sound.make", MakeIn => MakeOut,
    OpMeta::mutation(Scope::Project, 12, "Make sound effects, voice and music with the person's ElevenLabs key (you never see it): a batch, several takes each. Every take is kept and checked; the best goes to `to` in your checkout. Set `expect`, and look at a take's picture: you cannot hear it. Costs credits, never twice for the same words")
        .emits(&["sound.made"]));

payload!(#[schemars(rename = "SoundWaitIn")] WaitIn {
    pub project_id: Id,
    pub job: u64,
    pub timeout_ms: Option<u64>,
});
op!(Wait, "sound.wait", WaitIn => MakeOut,
    OpMeta::query(Scope::Project, 12, "Wait for a sound.make that was still at work; answers as it does"));

payload!(#[schemars(rename = "SoundCheckIn")] CheckIn {
    pub project_id: Id,
    /// A sound in your checkout (wav, mp3, ogg, flac), or a take's path.
    #[schemars(length(min = 1, max = 4096))]
    pub path: String,
    pub expect: Option<Expect>,
    pub count: Option<u32>,
    #[serde(rename = "loop")]
    pub looped: Option<bool>,
    pub mono: Option<bool>,
});
result!(#[schemars(rename = "SoundHit")] Hit {
    /// Seconds.
    pub at: f64,
    /// Under the loudest moment, dB.
    pub db: f64,
});
result!(#[schemars(rename = "SoundCheckOut")] CheckOut {
    pub verdict: Verdict,
    /// What is wrong, plainly.
    #[serde(default)]
    pub wrong: Vec<String>,
    /// What to know that is not wrong.
    #[serde(default)]
    pub notes: Vec<String>,
    /// The sound drawn: time across, pitch up with Hz marks, level under it. Open it: stripes over
    /// each other are a voice, an even haze is air, an upright edge is a hit.
    #[serde(default, skip_serializing_if = "Option::is_none")]
    pub picture: Option<String>,
    pub seconds: f64,
    pub channels: u32,
    /// Of its loud moments, how many hum as a voice does, 0 to 1, and at what pitch.
    pub hums: f64,
    #[serde(default, skip_serializing_if = "Option::is_none")]
    pub hums_at_hz: Option<f64>,
    pub hits: Vec<Hit>,
    #[serde(default, skip_serializing_if = "Option::is_none")]
    pub lufs: Option<f64>,
    pub peak_db: f64,
    /// Its quietest tenth, dBFS.
    pub floor_db: f64,
    /// Silence before and after, seconds.
    pub lead_s: f64,
    pub tail_s: f64,
});
op!(Check, "sound.check", CheckIn => CheckOut,
    OpMeta::query(Scope::Project, 12, "Hear a sound file for you: what is wrong with it for what it should be (a moan for a breath, two hits for one, clipped, cut off, a loop that does not meet), its loudness, and a picture of it to open. Free"));

payload!(#[schemars(rename = "SoundListIn")] ListIn {
    pub project_id: Id,
    /// Only the sounds whose name holds this.
    pub name: Option<String>,
});
result!(#[schemars(rename = "SoundKept")] Kept {
    pub name: String,
    pub takes: Vec<Take>,
    /// Where one of them was put in a checkout: the take's id and the path.
    #[serde(default, skip_serializing_if = "Vec::is_empty")]
    pub placed: Vec<PlacedAt>,
});
result!(#[schemars(rename = "SoundPlacedAt")] PlacedAt { pub take: String, pub path: String });
result!(#[schemars(rename = "SoundListOut")] ListOut {
    /// The folder they are kept in, outside the project.
    pub folder: String,
    pub sounds: Vec<Kept>,
    pub budget: Budget,
});
op!(List, "sound.list", ListIn => ListOut,
    OpMeta::query(Scope::Project, 12, "Every take this project has, paid for and kept: words, credits, check, picture, and where each was put"));

payload!(#[schemars(rename = "SoundPlaceIn")] PlaceIn {
    pub project_id: Id,
    /// A take's id: `step-stone/3f9a21bc-2`.
    #[schemars(length(min = 1, max = 200))]
    pub take: String,
    /// A path in your checkout; its extension says the format.
    #[schemars(length(min = 1, max = 1024))]
    pub to: String,
    pub mono: Option<bool>,
});
result!(#[schemars(rename = "SoundPlaceOut")] PlaceOut { pub path: String, pub replaced: bool });
op!(Place, "sound.place", PlaceIn => PlaceOut,
    OpMeta::mutation(Scope::Project, 12, "Put another kept take in your checkout, when the person wants a sound swapped. Free"));

op!(Voices, "sound.voices", VoicesIn => VoicesOut,
    OpMeta::query(Scope::Project, 12, "The ElevenLabs voices sound.make can speak with, by name"));

entries!(Plan, Make, Wait, Check, List, Place, Voices);
