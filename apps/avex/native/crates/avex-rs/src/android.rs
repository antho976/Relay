//! The Android build: GameActivity, everything else in Rust, as Relay Code, Leaf and Tally RS
//! (Relay Code's `android.rs`, trimmed). The soft keyboard is Relay Code's way: GameActivity's text
//! input, its type set per field, its whole text read back. `AvexActivity` (Java) turns edge to
//! edge on, hands Back here, opens the backup picker (`pickBackup`, answered by `nativePicked`), and
//! carries out what `shell::decide` decided (`applyShell`: the workout service, its notification,
//! the rest's alarm). With the app in the background the loop draws nothing but still takes the
//! worker's answers and hands the shell any change (`App::idle`).
//!
//! One thread runs the app. Each turn of the loop takes pending system events, then every pending
//! touch, then draws a frame if anything asked for one: input, a system event, a wake from another
//! thread, or the app itself (`Next`). Otherwise it sleeps until there is input, or until the time
//! the app named: an idle app draws nothing.
//!
//! The watch (stage 4): `WatchLink` (Java) starts the process's one store worker (`store::process`)
//! when the activity or the watch's listener comes first, and hands in the wrist's messages
//! (`nativeMessage`) and whether a watch is there (`nativeNodes`); the worker calls `WatchLink.put`,
//! `delete` and, with no screen open, `shell` back ([`JavaOut`]).
//!
//! JNI from this thread: it is attached for as long as `android_main` runs, and never returns to
//! Java, so every JNI sequence runs inside a local frame ([`with_activity`]).

use std::ffi::CString;
use std::sync::atomic::{AtomicBool, AtomicU64, Ordering};
use std::sync::{Arc, Mutex};
use std::time::Duration;

use android_activity::input::{
    ImeOptions, InputEvent, InputType, KeyAction, Keycode, MotionAction, TextInputAction,
    TextInputState, TextSpan,
};
use android_activity::{AndroidApp, AndroidAppWaker, InputStatus, MainEvent, PollEvent};
use jni::JNIEnv;
use jni::objects::{JClass, JObject, JValue};
use raw_window_handle::{
    AndroidDisplayHandle, AndroidNdkWindowHandle, RawDisplayHandle, RawWindowHandle,
};

use crate::app::{App, Host, Next};
use crate::shell::{Alarm, Chrono, Shell};
use crate::clock::now_ns;
use crate::gfx::{Gfx, Screen};
use crate::kit::Kb;
use crate::ui::{Phase, Touch};

/// A typical phone's width in Android's dp: the 390-unit column is drawn at density × 411 / 390
/// pixels per unit at most (with a tenth to spare for wider phones), so a tablet keeps a phone's
/// column, centred (Relay Code's `WIDTH_DP`).
const WIDTH_DP: f32 = 411.0;

struct AndroidHost {
    app: AndroidApp,
    /// When the keyboard was last asked to show or hide: the insets are watched for a while after.
    keyboard_at: AtomicU64,
}

impl Host for AndroidHost {
    fn log(&self, text: &str) {
        log(text);
    }

    fn keyboard(&self, show: bool, text: &str, kind: Kb) {
        self.keyboard_at.store(now_ns(), Ordering::SeqCst);
        if show {
            let (kind, action, options) = match kind {
                // A weight: words with no suggestions, so "20x12" and "BW" can be typed (Kotlin's
                // `KeyboardType.Text` with `ImeAction.Next`).
                Kb::Text => (
                    InputType::TYPE_CLASS_TEXT | InputType::TYPE_TEXT_FLAG_NO_SUGGESTIONS,
                    TextInputAction::Next,
                    ImeOptions::empty(),
                ),
                // The reps: the number pad, Done.
                Kb::Number => (
                    InputType::TYPE_CLASS_NUMBER,
                    TextInputAction::Done,
                    ImeOptions::empty(),
                ),
                // A note: several lines, Enter a new line.
                Kb::Prose => (
                    InputType::TYPE_CLASS_TEXT
                        | InputType::TYPE_TEXT_FLAG_MULTI_LINE
                        | InputType::TYPE_TEXT_FLAG_CAP_SENTENCES
                        | InputType::TYPE_TEXT_FLAG_AUTO_CORRECT,
                    TextInputAction::None,
                    ImeOptions::IME_FLAG_NO_ENTER_ACTION,
                ),
                Kb::Search => (
                    InputType::TYPE_CLASS_TEXT,
                    TextInputAction::Search,
                    ImeOptions::empty(),
                ),
            };
            self.app.set_ime_editor_info(kind, action, options);
            // The caret after the last character, counted in UTF-16 units as Java does.
            let end: usize = text.chars().map(char::len_utf16).sum();
            self.app.set_text_input_state(TextInputState {
                text: text.to_string(),
                selection: TextSpan { start: end, end },
                compose_region: None,
            });
            self.app.show_soft_input(true);
        } else {
            self.app.hide_soft_input(false);
        }
    }

    /// VIDEO: `AvexActivity.openLink`, an `ACTION_VIEW` intent. Handing a link to another app
    /// needs no permission (the app holds none).
    fn open_link(&self, url: &str) {
        with_activity(&self.app, |env, activity| {
            let s = env.new_string(url)?;
            env.call_method(activity, "openLink", "(Ljava/lang/String;)V", &[JValue::Object(&s)])
                .map(|_| ())
        });
    }

    /// The system's "Save to" sheet (`AvexActivity.saveFile`); its answer arrives through
    /// `nativeSaved`.
    fn save_file(&self, path: &std::path::Path, name: &str, mime: &str) -> bool {
        with_activity(&self.app, |env, activity| {
            let p = env.new_string(path.to_string_lossy())?;
            let n = env.new_string(name)?;
            let m = env.new_string(mime)?;
            env.call_method(
                activity,
                "saveFile",
                "(Ljava/lang/String;Ljava/lang/String;Ljava/lang/String;)V",
                &[JValue::Object(&p), JValue::Object(&n), JValue::Object(&m)],
            )
            .map(|_| ())
        })
        .is_some()
    }

    /// The system's document picker (`AvexActivity.pickBackup`); its answer arrives through
    /// `nativePicked`.
    fn pick_backup(&self) -> bool {
        with_activity(&self.app, |env, activity| {
            env.call_method(activity, "pickBackup", "()V", &[]).map(|_| ())
        })
        .is_some()
    }

    /// The system camera (`AvexActivity.takePhoto`: `ACTION_IMAGE_CAPTURE` into a file of the
    /// photos folder, through a FileProvider; no camera permission, since the app declares none);
    /// its answer arrives through `nativePhoto`.
    fn take_photo(&self) -> bool {
        with_activity(&self.app, |env, activity| env.call_method(activity, "takePhoto", "()V", &[]).map(|_| ())).is_some()
    }

    /// The system photo picker (`AvexActivity.pickPhoto`, no storage permission); the copy arrives
    /// through `nativePhoto`.
    fn pick_photo(&self) -> bool {
        with_activity(&self.app, |env, activity| env.call_method(activity, "pickPhoto", "()V", &[]).map(|_| ())).is_some()
    }

    /// `AvexActivity.phoneState`: bit 1 notifications allowed, bit 2 exact alarms allowed.
    fn phone(&self) -> Option<crate::settings::Phone> {
        let bits = with_activity(&self.app, |env, activity| env.call_method(activity, "phoneState", "()I", &[])?.i())?;
        Some(crate::settings::Phone { notifications: bits & 1 != 0, exact_alarms: bits & 2 != 0 })
    }

    /// `AvexActivity.animationsOff`: the system's "Remove animations".
    fn animations_off(&self) -> bool {
        with_activity(&self.app, |env, activity| env.call_method(activity, "animationsOff", "()Z", &[])?.z()).unwrap_or(false)
    }

    /// `AvexActivity.openSystem`: the app's notification settings or "Alarms and reminders".
    fn open_system(&self, which: &str) {
        with_activity(&self.app, |env, activity| {
            let s = env.new_string(which)?;
            env.call_method(activity, "openSystem", "(Ljava/lang/String;)V", &[JValue::Object(&s)]).map(|_| ())
        });
    }

    /// `AvexActivity.healthState`: "" without Health Connect, else "ok" and the kinds granted.
    fn health(&self) -> Option<String> {
        with_activity(&self.app, |env, activity| {
            let o = env.call_method(activity, "healthState", "()Ljava/lang/String;", &[])?.l()?;
            Ok(read_jstring(env, &o.into()))
        })
    }

    /// `AvexActivity.askHealth`: Health Connect's permission sheet, from the Settings row.
    fn ask_health(&self) {
        with_activity(&self.app, |env, activity| env.call_method(activity, "askHealth", "()V", &[]).map(|_| ()));
    }

    /// `AvexActivity.openHealth`: Health Connect's page for this app.
    fn open_health(&self) {
        with_activity(&self.app, |env, activity| env.call_method(activity, "openHealth", "()V", &[]).map(|_| ()));
    }

    /// `AvexActivity.readHealth`: the request, read on the shell's own thread; the answer comes back
    /// through `nativeHealth`.
    fn read_health(&self, request: &str) {
        with_activity(&self.app, |env, activity| {
            let s = env.new_string(request)?;
            env.call_method(activity, "readHealth", "(Ljava/lang/String;)V", &[JValue::Object(&s)]).map(|_| ())
        });
    }

    /// `AvexActivity.setIcon`: the launcher icon's alias, enabled by `LauncherIcons.java` once the
    /// app has left the foreground.
    fn set_icon(&self, alias: &str) {
        with_activity(&self.app, |env, activity| {
            let s = env.new_string(alias)?;
            env.call_method(activity, "setIcon", "(Ljava/lang/String;)V", &[JValue::Object(&s)]).map(|_| ())
        });
    }

    /// `AvexActivity.setReminders`: the week's reminders, kept and armed by `Reminders.java`.
    fn reminders(&self, list: &str) {
        with_activity(&self.app, |env, activity| {
            let s = env.new_string(list)?;
            env.call_method(activity, "setReminders", "(Ljava/lang/String;)V", &[JValue::Object(&s)]).map(|_| ())
        });
    }

    /// `AvexActivity.applyShell`, the decision flattened into plain values: no logic on the way.
    /// `AvexActivity.haptic`: `performHapticFeedback` on the window's view, Kotlin's Strong
    /// mapping ([`crate::haptic::Haptic::strong`]).
    fn haptic(&self, kind: crate::haptic::Haptic) {
        with_activity(&self.app, |env, activity| {
            env.call_method(activity, "haptic", "(I)V", &[JValue::Int(kind.strong())]).map(|_| ())
        });
    }

    fn apply_shell(&self, s: &Shell) {
        with_activity(&self.app, |env, activity| {
            shell_call(env, s, |env, args| env.call_method(activity, "applyShell", SHELL_SIG, args).map(|_| ()))
        });
    }
}

/// `applyShell`'s (and `WatchLink.shell`'s) signature.
const SHELL_SIG: &str =
    "(ZLjava/lang/String;Ljava/lang/String;IJIJLjava/lang/String;Ljava/lang/String;Ljava/lang/String;Ljava/lang/String;IJZ)V";

/// The shell flattened into `applyShell`'s values, handed to `call`.
fn shell_call(
    env: &mut JNIEnv,
    s: &Shell,
    call: impl FnOnce(&mut JNIEnv, &[JValue]) -> jni::errors::Result<()>,
) -> jni::errors::Result<()> {
    let chrono = |c: Chrono| match c {
        Chrono::None => (0, 0i64),
        Chrono::DownTo(at) => (1, at),
        Chrono::UpFrom(at) => (2, at),
    };
    let (title, text, (ck, cat)) = match &s.ongoing {
        Some(o) => (o.title.as_str(), o.text.as_str(), chrono(o.chrono)),
        None => ("", "", (0, 0)),
    };
    let none = (String::new(), String::new());
    let (ak, aat, done, then) = match &s.alarm {
        Alarm::None => (0, 0i64, none.clone(), None),
        Alarm::Keep => (1, 0, none.clone(), None),
        Alarm::At { boot_ms, zero } => (2, *boot_ms, zero.alert.clone().unwrap_or(none.clone()), Some(&zero.then)),
    };
    let (then_title, then_text, (tk, tat)) = match then {
        Some(o) => (o.title.as_str(), o.text.as_str(), chrono(o.chrono)),
        None => ("", "", (0, 0)),
    };
    let strs = [title, text, &done.0, &done.1, then_title, then_text];
    let mut j = Vec::with_capacity(strs.len());
    for x in strs {
        j.push(env.new_string(x)?);
    }
    let args = [
        JValue::Bool(s.ongoing.is_some() as u8),
        JValue::Object(&j[0]),
        JValue::Object(&j[1]),
        JValue::Int(ck),
        JValue::Long(cat),
        JValue::Int(ak),
        JValue::Long(aat),
        JValue::Object(&j[2]),
        JValue::Object(&j[3]),
        JValue::Object(&j[4]),
        JValue::Object(&j[5]),
        JValue::Int(tk),
        JValue::Long(tat),
        JValue::Bool(s.ask_permission as u8),
    ];
    call(env, &args)
}

// ── The watch's door (WatchLink.java) ─────────────────────────────────────────

/// The VM and `WatchLink`'s class, kept from the first call in (a class can only be found by name
/// on a thread Java started, not on the store's worker).
static VM: std::sync::OnceLock<jni::JavaVM> = std::sync::OnceLock::new();
static LINK: std::sync::OnceLock<jni::objects::GlobalRef> = std::sync::OnceLock::new();

/// Calls `WatchLink`'s static methods from the store's worker: the Data Layer writes, and the
/// shell when no screen is open.
struct JavaOut;

fn on_link(f: impl FnOnce(&mut JNIEnv, &JClass) -> jni::errors::Result<()>) {
    let (Some(vm), Some(class)) = (VM.get(), LINK.get()) else { return };
    let run = || -> jni::errors::Result<()> {
        let mut env = vm.attach_current_thread_permanently()?;
        let class: &JClass = class.as_obj().into();
        let out = env.with_local_frame(16, |env| f(env, class));
        if env.exception_check().unwrap_or(false) {
            let _ = env.exception_describe();
            let _ = env.exception_clear();
        }
        out
    };
    if let Err(e) = run() {
        log(&format!("jni (watch): {e}"));
    }
}

impl crate::store::Out for JavaOut {
    fn put(&self, path: &str, data: &[u8]) {
        on_link(|env, class| {
            let p = env.new_string(path)?;
            let b = env.byte_array_from_slice(data)?;
            env.call_static_method(class, "put", "(Ljava/lang/String;[B)V", &[JValue::Object(&p), JValue::Object(&b)]).map(|_| ())
        });
    }
    fn delete(&self, path: &str) {
        on_link(|env, class| {
            let p = env.new_string(path)?;
            env.call_static_method(class, "delete", "(Ljava/lang/String;)V", &[JValue::Object(&p)]).map(|_| ())
        });
    }
    fn shell(&self, s: &Shell) {
        on_link(|env, class| shell_call(env, s, |env, args| env.call_static_method(class, "shell", SHELL_SIG, args).map(|_| ())));
    }
}

fn read_jstring(env: &mut JNIEnv, s: &jni::objects::JString) -> String {
    if s.is_null() {
        return String::new();
    }
    env.get_string(s).map(String::from).unwrap_or_default()
}

/// `WatchLink.nativeStart`: the worker on the app's files folder, its watch writes to Java.
#[unsafe(no_mangle)]
pub extern "system" fn Java_com_quietsoftware_avex_rs_WatchLink_nativeStart<'local>(
    mut env: JNIEnv<'local>,
    class: JClass<'local>,
    dir: jni::objects::JString<'local>,
) {
    if VM.get().is_none()
        && let Ok(vm) = env.get_java_vm()
    {
        let _ = VM.set(vm);
    }
    if LINK.get().is_none()
        && let Ok(g) = env.new_global_ref(&class)
    {
        let _ = LINK.set(g);
    }
    let dir = read_jstring(&mut env, &dir);
    crate::store::process(std::path::PathBuf::from(dir)).set_out(Box::new(JavaOut));
}

/// `WatchLink.nativeMessage`: a message from the wrist, handled on the worker before this returns
/// (up to ten seconds); false when it was not.
#[unsafe(no_mangle)]
pub extern "system" fn Java_com_quietsoftware_avex_rs_WatchLink_nativeMessage<'local>(
    mut env: JNIEnv<'local>,
    _class: JClass<'local>,
    path: jni::objects::JString<'local>,
    data: jni::objects::JByteArray<'local>,
) -> jni::sys::jboolean {
    let path = read_jstring(&mut env, &path);
    let data = env.convert_byte_array(&data).unwrap_or_default();
    let Some(shared) = crate::store::running() else { return 0 };
    let when = crate::app::Clock::system().when(now_ns());
    shared.watch(crate::watch::In::Message { path, data }, when, Duration::from_secs(10)) as u8
}

/// `WatchLink.nativeNodes`: whether a watch with the wear app is paired, and in reach.
#[unsafe(no_mangle)]
pub extern "system" fn Java_com_quietsoftware_avex_rs_WatchLink_nativeNodes<'local>(
    _env: JNIEnv<'local>,
    _class: JClass<'local>,
    paired: jni::sys::jboolean,
    reachable: jni::sys::jboolean,
) {
    if let Some(shared) = crate::store::running() {
        let when = crate::app::Clock::system().when(now_ns());
        shared.tell(crate::watch::In::Nodes { paired: paired != 0, reachable: reachable != 0 }, when);
    }
}

/// Runs `f` with this thread attached to the VM and the activity at hand, inside a local frame.
/// A Java exception is cleared and logged.
fn with_activity<T>(
    app: &AndroidApp,
    f: impl FnOnce(&mut JNIEnv, &JObject) -> jni::errors::Result<T>,
) -> Option<T> {
    let run = || -> jni::errors::Result<T> {
        let vm = unsafe { jni::JavaVM::from_raw(app.vm_as_ptr().cast()) }?;
        let mut env = vm.attach_current_thread()?;
        // A global reference that android-activity holds for the activity's life; never deleted here.
        let activity = unsafe { JObject::from_raw(app.activity_as_ptr().cast()) };
        let out = env.with_local_frame(16, |env| f(env, &activity));
        if env.exception_check().unwrap_or(false) {
            let _ = env.exception_describe();
            let _ = env.exception_clear();
        }
        out
    };
    run().map_err(|e| log(&format!("jni: {e}"))).ok()
}

/// Wakes the app's loop from another thread. Replaced on each `android_main`.
static WAKER: Mutex<Option<AndroidAppWaker>> = Mutex::new(None);

fn wake() {
    if let Some(w) = WAKER.lock().unwrap_or_else(|e| e.into_inner()).as_ref() {
        w.wake();
    }
}

/// The picker's answer, from `AvexActivity.nativePicked`: the copy's path (empty: none), and the
/// shell's words when the copy failed (empty: none).
static PICKED: Mutex<Option<(String, String)>> = Mutex::new(None);

#[unsafe(no_mangle)]
pub extern "system" fn Java_com_quietsoftware_avex_rs_AvexActivity_nativePicked<'local>(
    mut env: JNIEnv<'local>,
    _class: JClass<'local>,
    path: jni::objects::JString<'local>,
    why: jni::objects::JString<'local>,
) {
    let mut read = |s: &jni::objects::JString<'local>| -> String {
        if s.is_null() {
            return String::new();
        }
        env.get_string(s).map(String::from).unwrap_or_default()
    };
    let got = (read(&path), read(&why));
    *PICKED.lock().unwrap_or_else(|e| e.into_inner()) = Some(got);
    wake();
}

/// The "Save to" sheet's answer, from `AvexActivity.nativeSaved`: what to say (empty: cancelled).
static SAVED: Mutex<Option<String>> = Mutex::new(None);

#[unsafe(no_mangle)]
pub extern "system" fn Java_com_quietsoftware_avex_rs_AvexActivity_nativeSaved<'local>(
    mut env: JNIEnv<'local>,
    _class: JClass<'local>,
    words: jni::objects::JString<'local>,
) {
    let w = if words.is_null() { String::new() } else { env.get_string(&words).map(String::from).unwrap_or_default() };
    *SAVED.lock().unwrap_or_else(|e| e.into_inner()) = Some(w);
    wake();
}

/// The camera's or the photo picker's answer, from `AvexActivity.nativePhoto`: the file in the
/// photos folder (empty: none), and the shell's words when it failed (empty: none).
static PHOTO: Mutex<Option<(String, String)>> = Mutex::new(None);

#[unsafe(no_mangle)]
pub extern "system" fn Java_com_quietsoftware_avex_rs_AvexActivity_nativePhoto<'local>(
    mut env: JNIEnv<'local>,
    _class: JClass<'local>,
    path: jni::objects::JString<'local>,
    why: jni::objects::JString<'local>,
) {
    let mut read = |s: &jni::objects::JString<'local>| -> String {
        if s.is_null() {
            return String::new();
        }
        env.get_string(s).map(String::from).unwrap_or_default()
    };
    let got = (read(&path), read(&why));
    *PHOTO.lock().unwrap_or_else(|e| e.into_inner()) = Some(got);
    wake();
}

/// Health Connect's answers (`AvexActivity.nativeHealth`), and whether its grants may have changed
/// (`nativeHealthChanged`, after the permission sheet).
static HEALTH_IN: Mutex<Vec<String>> = Mutex::new(Vec::new());
static HEALTH_CHANGED: AtomicBool = AtomicBool::new(false);

#[unsafe(no_mangle)]
pub extern "system" fn Java_com_quietsoftware_avex_rs_AvexActivity_nativeHealth<'local>(
    mut env: JNIEnv<'local>,
    _class: JClass<'local>,
    text: jni::objects::JString<'local>,
) {
    let text = read_jstring(&mut env, &text);
    HEALTH_IN.lock().unwrap_or_else(|e| e.into_inner()).push(text);
    wake();
}

#[unsafe(no_mangle)]
pub extern "system" fn Java_com_quietsoftware_avex_rs_AvexActivity_nativeHealthChanged<'local>(
    _env: JNIEnv<'local>,
    _class: JClass<'local>,
) {
    HEALTH_CHANGED.store(true, Ordering::SeqCst);
    wake();
}

/// Back, from AvexActivity's back callback.
static BACK: AtomicBool = AtomicBool::new(false);

#[unsafe(no_mangle)]
pub extern "system" fn Java_com_quietsoftware_avex_rs_AvexActivity_nativeBack<'local>(
    _env: JNIEnv<'local>,
    _class: JClass<'local>,
) {
    BACK.store(true, Ordering::SeqCst);
    wake();
}

#[link(name = "log")]
unsafe extern "C" {
    fn __android_log_write(
        priority: i32,
        tag: *const std::ffi::c_char,
        text: *const std::ffi::c_char,
    ) -> i32;
}

/// A line in the system log, under the tag `avex` (`adb logcat -s avex`).
pub fn log(text: &str) {
    if let Ok(text) = CString::new(text.replace('\0', " ")) {
        unsafe { __android_log_write(4, c"avex".as_ptr(), text.as_ptr()) };
    }
}

/// How this Android reports the window's insets, decided once.
enum InsetsApi {
    /// Android 11 and later: `WindowInsets.getInsets(Type)`.
    Types { bars: i32, cutout: i32, ime: i32 },
    /// Android 8 to 10: the stable insets, and the cut-out from Android 9.
    Legacy { cutout: bool },
}

impl InsetsApi {
    fn new(app: &AndroidApp) -> InsetsApi {
        let sdk = AndroidApp::sdk_version();
        let legacy = InsetsApi::Legacy { cutout: sdk >= 28 };
        if sdk < 30 {
            return legacy;
        }
        let types = with_activity(app, |env, _| {
            let mut mask = |kind: &str| {
                env.call_static_method("android/view/WindowInsets$Type", kind, "()I", &[])?
                    .i()
            };
            Ok(InsetsApi::Types {
                bars: mask("systemBars")?,
                cutout: mask("displayCutout")?,
                ime: mask("ime")?,
            })
        });
        types.unwrap_or(legacy)
    }

    /// The top (status bar or cut-out, whichever is deeper), bottom (gesture or navigation bar)
    /// and keyboard insets, in pixels.
    fn read(&self, app: &AndroidApp) -> Option<(f32, f32, f32)> {
        with_activity(
            app,
            |env, activity| -> jni::errors::Result<Option<(f32, f32, f32)>> {
                let window = env
                    .call_method(activity, "getWindow", "()Landroid/view/Window;", &[])?
                    .l()?;
                let decor = env
                    .call_method(&window, "getDecorView", "()Landroid/view/View;", &[])?
                    .l()?;
                let insets = env
                    .call_method(
                        &decor,
                        "getRootWindowInsets",
                        "()Landroid/view/WindowInsets;",
                        &[],
                    )?
                    .l()?;
                if insets.is_null() {
                    return Ok(None);
                }
                match *self {
                    InsetsApi::Types { bars, cutout, ime } => {
                        let mut read = |mask: i32| -> jni::errors::Result<(i32, i32)> {
                            let i = env
                                .call_method(
                                    &insets,
                                    "getInsets",
                                    "(I)Landroid/graphics/Insets;",
                                    &[JValue::Int(mask)],
                                )?
                                .l()?;
                            Ok((
                                env.get_field(&i, "top", "I")?.i()?,
                                env.get_field(&i, "bottom", "I")?.i()?,
                            ))
                        };
                        let (top, bottom) = read(bars)?;
                        let (cut_top, cut_bottom) = read(cutout)?;
                        let (_, keys) = read(ime)?;
                        Ok(Some((
                            top.max(cut_top) as f32,
                            bottom.max(cut_bottom) as f32,
                            keys as f32,
                        )))
                    }
                    InsetsApi::Legacy { cutout } => {
                        let mut int = |name: &str| -> jni::errors::Result<i32> {
                            env.call_method(&insets, name, "()I", &[])?.i()
                        };
                        let top = int("getStableInsetTop")?;
                        let bottom = int("getStableInsetBottom")?;
                        let with_keyboard = int("getSystemWindowInsetBottom")?;
                        let mut cut_top = 0;
                        if cutout {
                            let c = env
                                .call_method(
                                    &insets,
                                    "getDisplayCutout",
                                    "()Landroid/view/DisplayCutout;",
                                    &[],
                                )?
                                .l()?;
                            if !c.is_null() {
                                cut_top =
                                    env.call_method(&c, "getSafeInsetTop", "()I", &[])?.i()?;
                            }
                        }
                        Ok(Some((
                            top.max(cut_top) as f32,
                            bottom as f32,
                            with_keyboard.max(bottom) as f32,
                        )))
                    }
                }
            },
        )
        .flatten()
    }
}

/// Send the task to the back, as Back does on an app's first screen.
fn leave(app: &AndroidApp) {
    with_activity(app, |env, activity| {
        env.call_method(activity, "moveTaskToBack", "(Z)Z", &[JValue::Bool(1)])
            .map(|_| ())
    });
}

const RETRY_NS: u64 = 16_000_000;
const KEYBOARD_POLL: Duration = Duration::from_millis(120);
const KEYBOARD_SETTLE_NS: u64 = 1_500_000_000;

#[unsafe(no_mangle)]
fn android_main(android: AndroidApp) {
    std::panic::set_hook(Box::new(|info| log(&format!("panic: {info}"))));
    *WAKER.lock().unwrap_or_else(|e| e.into_inner()) = Some(android.create_waker());
    crate::wake::set(Box::new(wake));
    // The store: `avex.db` in the app's internal data folder, owned by the store's worker thread.
    let data = android
        .internal_data_path()
        .unwrap_or_else(|| std::path::PathBuf::from("/data/data/com.quietsoftware.avex.rs/files"));
    // The process's one worker: started here or by the watch's listener (WatchLink), whichever came
    // first; this screen attaches to it and is told of what the wrist changes.
    let store = crate::store::process(data.clone()).attach();
    let host = Arc::new(AndroidHost {
        app: android.clone(),
        keyboard_at: AtomicU64::new(0),
    });
    // Sync with the owner's server: only once connected from Settings (never by itself), its key
    // in the data folder beside `avex.db`.
    let sync = crate::app::SyncStart { dir: Some(data), net: crate::sync_net::Net::real() };
    let mut app = App::with_sync(host.clone(), now_ns(), store, crate::app::Clock::system(), Some(sync));
    let mut gfx: Option<Gfx> = None;
    let mut screen: Option<Screen<'static>> = None;
    let mut window = None;
    let mut next = Next::Now;
    let mut dirty = true;
    let multi_resume = AndroidApp::sdk_version() >= 29;
    let mut foreground = false;
    // Back to the front after the first time: the coach runs again (`App::front`); the first is
    // `App::new`'s.
    let mut was_front = false;
    let mut fronted = false;
    let mut arrow: (i32, i32) = (0, 0);
    let mut quit = false;
    let mut insets_api: Option<InsetsApi> = None;
    let mut last_insets = (0.0, 0.0, 0.0);
    app.keyboard_up = false;

    while !quit {
        let drawing = screen.is_some() && foreground;
        let now = now_ns();
        // After the keyboard is asked to show or hide, its insets are read again for a while
        // (they arrive late and without an event on some phones), as Relay Code does.
        let watch_until = host
            .keyboard_at
            .load(Ordering::SeqCst)
            .saturating_add(KEYBOARD_SETTLE_NS);
        let watching = now < watch_until;
        let timeout = if !drawing {
            None
        } else if dirty || matches!(next, Next::Now) {
            Some(Duration::ZERO)
        } else {
            let due = match next {
                Next::At(at) => Some(Duration::from_nanos(at.saturating_sub(now))),
                _ => None,
            };
            let watch = watching.then_some(KEYBOARD_POLL);
            match (due, watch) {
                (Some(a), Some(b)) => Some(a.min(b)),
                (a, b) => a.or(b),
            }
        };
        let mut resized = false;
        android.poll_events(timeout, |event| match event {
            PollEvent::Wake => dirty = true,
            PollEvent::Main(event) => match event {
                MainEvent::InitWindow { .. } => {
                    let Some(native) = android.native_window() else {
                        return;
                    };
                    let (w, h) = (native.width().max(1) as u32, native.height().max(1) as u32);
                    let ptr = native.ptr().cast::<std::ffi::c_void>();
                    let display = RawDisplayHandle::Android(AndroidDisplayHandle::new());
                    let handle = RawWindowHandle::AndroidNdk(AndroidNdkWindowHandle::new(ptr));
                    let made = match &gfx {
                        Some(g) => unsafe { g.raw_screen(display, handle, w, h) },
                        None => unsafe { Gfx::with_raw(display, handle, w, h) }.map(|(g, s)| {
                            gfx = Some(g);
                            s
                        }),
                    };
                    match made {
                        Ok(s) => {
                            if let Some(g) = &gfx {
                                log(&format!("drawing {w}x{h} with {}", g.adapter_name()));
                            }
                            screen = Some(s);
                            window = Some(native);
                            resized = true;
                        }
                        Err(e) => log(&format!("no screen: {e}")),
                    }
                }
                MainEvent::TerminateWindow { .. } => {
                    screen = None;
                    window = None;
                }
                MainEvent::WindowResized { .. }
                | MainEvent::ContentRectChanged { .. }
                | MainEvent::InsetsChanged { .. }
                | MainEvent::ConfigChanged { .. } => resized = true,
                MainEvent::RedrawNeeded { .. } => dirty = true,
                MainEvent::Start => {
                    if !multi_resume {
                        foreground = true;
                        dirty = true;
                    }
                }
                MainEvent::Stop => {
                    if !multi_resume {
                        foreground = false;
                    }
                }
                MainEvent::Resume { .. } => {
                    foreground = true;
                    dirty = true;
                }
                MainEvent::GainedFocus => dirty = true,
                MainEvent::Pause => {
                    if multi_resume {
                        foreground = false;
                    }
                }
                MainEvent::Destroy => quit = true,
                _ => {}
            },
            _ => {}
        });

        if (resized || watching)
            && let (Some(g), Some(s), Some(native)) = (&gfx, &mut screen, &window)
        {
            let (w, h) = (native.width().max(1) as u32, native.height().max(1) as u32);
            let api = insets_api.get_or_insert_with(|| InsetsApi::new(&android));
            let found = api.read(&android).unwrap_or_else(|| {
                let content = android.content_rect();
                (
                    content.top.max(0) as f32,
                    (h as i32 - content.bottom).max(0) as f32,
                    0.0,
                )
            });
            if resized || found != last_insets {
                last_insets = found;
                let (top, bars, keys) = found;
                // The keyboard's height is the page's foot while it shows, so the field being typed
                // in can be scrolled above it.
                let bottom = bars.max(keys);
                app.keyboard_up = keys > bars + 1.0;
                s.resize(g, w, h);
                // The density: a phone's scale at most, so a tablet keeps the phone's column.
                let d = android
                    .config()
                    .density()
                    .map_or(0.0, |dpi| dpi as f32 / 160.0);
                app.canvas.max_u = if d > 0.0 {
                    d * (WIDTH_DP / crate::draw::WIDTH) * 1.1
                } else {
                    f32::INFINITY
                };
                app.resize(w as f32, h as f32, top, bottom);
                dirty = true;
            }
        }

        if let Some((path, why)) = PHOTO.lock().unwrap_or_else(|e| e.into_inner()).take() {
            let file = (!path.is_empty()).then(|| std::path::PathBuf::from(path));
            app.photo(file, (!why.is_empty()).then_some(why));
            dirty = true;
        }
        if let Some(words) = SAVED.lock().unwrap_or_else(|e| e.into_inner()).take() {
            app.saved(words);
            dirty = true;
        }
        if let Some((path, why)) = PICKED.lock().unwrap_or_else(|e| e.into_inner()).take() {
            let file = (!path.is_empty()).then(|| std::path::PathBuf::from(path));
            app.picked(file, (!why.is_empty()).then_some(why));
            dirty = true;
        }
        for text in std::mem::take(&mut *HEALTH_IN.lock().unwrap_or_else(|e| e.into_inner())) {
            app.health_answer(text);
        }
        if HEALTH_CHANGED.swap(false, Ordering::SeqCst) {
            app.health_check();
            dirty = true;
        }
        let mut go_back = BACK.swap(false, Ordering::SeqCst);
        let mut text: Option<(String, (usize, usize))> = None;
        let mut enter = false;
        if let Ok(mut events) = android.input_events_iter() {
            loop {
                let more = events.next(|event| match event {
                    InputEvent::MotionEvent(motion) => {
                        let t_ns = motion.event_time().max(0) as u64;
                        let mut send = |index: usize, phase: Phase| {
                            let p = motion.pointer_at_index(index);
                            app.touch(Touch {
                                id: p.pointer_id() as u64,
                                phase,
                                x: p.x(),
                                y: p.y(),
                                t_ns,
                            });
                        };
                        match motion.action() {
                            MotionAction::Down | MotionAction::PointerDown => {
                                send(motion.pointer_index(), Phase::Down)
                            }
                            MotionAction::Up | MotionAction::PointerUp => {
                                send(motion.pointer_index(), Phase::Up)
                            }
                            MotionAction::Move => {
                                (0..motion.pointer_count()).for_each(|i| send(i, Phase::Move))
                            }
                            MotionAction::Cancel => {
                                (0..motion.pointer_count()).for_each(|i| send(i, Phase::Cancel))
                            }
                            _ => {}
                        }
                        InputStatus::Handled
                    }
                    InputEvent::KeyEvent(key)
                        if matches!(key.key_code(), Keycode::DpadLeft | Keycode::DpadRight | Keycode::DpadUp | Keycode::DpadDown) =>
                    {
                        if key.action() == KeyAction::Down {
                            arrow = match key.key_code() {
                                Keycode::DpadLeft => (-1, 0),
                                Keycode::DpadRight => (1, 0),
                                Keycode::DpadUp => (0, -1),
                                _ => (0, 1),
                            };
                        }
                        InputStatus::Handled
                    }
                    InputEvent::KeyEvent(key) if key.key_code() == Keycode::Back => {
                        if key.action() == KeyAction::Up {
                            go_back = true;
                        }
                        InputStatus::Handled
                    }
                    InputEvent::TextEvent(state) => {
                        // The whole text and its selection, in characters (Java counts UTF-16).
                        let to_chars = |u: usize| -> usize {
                            let mut n = 0;
                            let mut units = 0;
                            for c in state.text.chars() {
                                if units >= u {
                                    break;
                                }
                                units += c.len_utf16();
                                n += 1;
                            }
                            n
                        };
                        let (a, b) = (
                            state.selection.start.min(state.selection.end),
                            state.selection.start.max(state.selection.end),
                        );
                        text = Some((state.text.clone(), (to_chars(a), to_chars(b))));
                        InputStatus::Handled
                    }
                    InputEvent::TextAction(_) => {
                        enter = true;
                        InputStatus::Handled
                    }
                    _ => InputStatus::Unhandled,
                });
                if !more {
                    break;
                }
                dirty = true;
            }
        }
        if let Some((t, sel)) = text {
            app.set_text_sel(&t, Some(sel));
            dirty = true;
        }
        if enter {
            app.enter();
            dirty = true;
        }
        if foreground && !was_front {
            if fronted {
                app.front();
            }
            fronted = true;
            dirty = true;
        }
        was_front = foreground;
        if arrow != (0, 0) {
            app.arrow(arrow.0, arrow.1);
            arrow = (0, 0);
            dirty = true;
        }
        if go_back {
            dirty = true;
            if !app.back() {
                leave(&android);
            }
        }

        let due =
            dirty || matches!(next, Next::Now) || matches!(next, Next::At(at) if now_ns() >= at);
        if foreground
            && due
            && let (Some(g), Some(s)) = (&mut gfx, &mut screen)
        {
            dirty = false;
            next = app.frame(now_ns());
            g.upload_glyphs(&mut app.canvas.uploads);
            app.canvas.set_images_size(g.images_size());
            g.upload_images(&mut app.canvas.image_uploads);
            let (globals, clear) = (app.canvas.globals, app.clear_colour());
            if !s.frame(g, &globals, clear, &app.canvas.insts, &app.canvas.batches) {
                next = Next::At(now_ns() + RETRY_NS);
            }
        } else {
            // In the background (or with no surface): the worker's answers still reach the shell.
            app.idle();
        }
    }
}
