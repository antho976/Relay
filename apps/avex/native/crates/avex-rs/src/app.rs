//! The app's state and one frame of it: the tab that is open, each tab's scroll, and the finger.
//! Frames are drawn on demand: [`App::frame`] says when the next one is needed, and with nothing
//! moving that is "on input", so an idle app draws nothing.

use std::sync::Arc;

use crate::draw::Canvas;
use crate::kit;
use crate::setup::Form;
use crate::store::{Cmd, Link, Reply, When};
use crate::theme as t;
use crate::today::{self, State};
use crate::ui::{Scroll, Touch, Ui, layer};

/// What the platform gives the app (the desktop now, Android later).
pub trait Host: Send + Sync {
    fn log(&self, text: &str);
    /// Show the soft keyboard for a field holding `text`, or hide it (Android; nothing on the
    /// desktop, where the physical keyboard types).
    fn keyboard(&self, _show: bool, _text: &str, _kind: kit::Kb) {}
    /// Hand a link to another app (VIDEO's YouTube search): an intent on Android, the desktop's
    /// opener in the real window. Shots and tests record it and open nothing.
    fn open_link(&self, _url: &str) {}
    /// Open the system's file picker for the Kotlin app's backup; the answer comes back through
    /// [`App::picked`]. False when there is none (the desktop, which has `--import`).
    fn pick_backup(&self) -> bool {
        false
    }
    /// Carry out what [`crate::shell::decide`] decided: the foreground service, its notification
    /// and the rest's alarm (Android). Called only when it changed.
    fn apply_shell(&self, _shell: &crate::shell::Shell) {}
    /// Buzz once ([`crate::haptic`]): `View.performHapticFeedback` on Android, nothing on the
    /// desktop. Tests record it.
    fn haptic(&self, _kind: crate::haptic::Haptic) {}
    /// Open the system camera for a progress photo (Android's `ACTION_IMAGE_CAPTURE`, the file
    /// written into the photos folder); the answer comes back through [`App::photo`]. False when
    /// there is none (the desktop).
    fn take_photo(&self) -> bool {
        false
    }
    /// Offer a file written in the data folder to be saved where the person picks (Android's
    /// "Save to" sheet, `ACTION_CREATE_DOCUMENT`); the shell's words come back through
    /// [`App::saved`]. False when there is none (the desktop: the file stays where it is).
    fn save_file(&self, _path: &std::path::Path, _name: &str, _mime: &str) -> bool {
        false
    }
    /// Open the system photo picker; the copy comes back through [`App::photo`].
    fn pick_photo(&self) -> bool {
        false
    }
    /// The phone's notification permission and exact-alarm state (`None`: not a phone).
    fn phone(&self) -> Option<crate::settings::Phone> {
        None
    }
    /// Open the phone's settings page for "notifications" or "alarms".
    fn open_system(&self, _which: &str) {}
    /// Stage 9, Health Connect as the shell finds it (`relay_gym::health::Access::parse`'s format:
    /// "" unavailable, "ok,<kinds granted>"); `None` where there is no phone (the desktop).
    fn health(&self) -> Option<String> {
        None
    }
    /// Ask for the read permissions (Health Connect's own sheet), from the Settings row only.
    fn ask_health(&self) {}
    /// Open Health Connect's page for this app (its grants, its data).
    fn open_health(&self) {}
    /// Read Health Connect off the UI thread (`relay_gym::health::encode_request`'s lines); the
    /// answer comes back through [`App::health_answer`].
    fn read_health(&self, _request: &str) {}
    /// Hand the shell the week's reminders (`relay_gym::reminder::encode`'s lines; empty: none).
    fn reminders(&self, _list: &str) {}
    /// The launcher icon to show (`appearance::SKINS`' alias key): Android enables its alias once
    /// the app goes to the background. Shots and tests record it.
    fn set_icon(&self, _alias: &str) {}
    /// The phone's "Remove animations" is on (the animator duration scale is 0): nothing eases.
    fn animations_off(&self) -> bool {
        false
    }
}

/// When the host should draw the next frame.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum Next {
    Now,
    OnInput,
    /// Sleep until input or this time on [`crate::clock::now_ns`], whichever comes first.
    At(u64),
}

/// The history question's notice where there is no file picker.
pub const NO_PICKER: &str = "There is no file picker here. Start Avex RS with --import and the backup ZIP or its folder.";

/// The bundled faces, in [`crate::draw::Weight`]'s order.
pub const FONTS: [&[u8]; crate::draw::FACES] = [
    include_bytes!("../assets/fonts/geist_400.ttf"),
    include_bytes!("../assets/fonts/geist_500.ttf"),
    include_bytes!("../assets/fonts/geist_600.ttf"),
    include_bytes!("../assets/fonts/geist_700.ttf"),
    include_bytes!("../assets/fonts/noto_serif_400.ttf"),
    include_bytes!("../assets/fonts/geist_mono_400.ttf"),
    include_bytes!("../assets/fonts/geist_mono_500.ttf"),
    include_bytes!("../assets/fonts/noto_serif_400i.ttf"),
    include_bytes!("../assets/fonts/noto_sans_400i.ttf"),
];

/// The longest text a field holds.
pub const MAX_TYPED: usize = 2000;

/// The tabs, in the bar's order.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum Tab {
    Train = 0,
    Cardio = 1,
    Academy = 2,
    Profile = 3,
}

impl Tab {
    pub const ALL: [Tab; 4] = [Tab::Train, Tab::Cardio, Tab::Academy, Tab::Profile];

    pub fn parse(s: &str) -> Option<Tab> {
        Tab::ALL
            .into_iter()
            .find(|t| kit::TABS[*t as usize].0.eq_ignore_ascii_case(s))
    }
}

/// Where "today" comes from: the system clock in the system's zone, or a pinned date (`--today`,
/// tests) at noon.
#[derive(Clone, Debug)]
pub struct Clock {
    pub today: Option<jiff::civil::Date>,
    pub tz: jiff::tz::TimeZone,
    /// Pinned only: milliseconds added to the boot clock and the wall clock past the frames drawn
    /// (tests: a sleep moves both while the frame clock stands; a reboot sets the boot clock back;
    /// a wall clock set moves the wall alone).
    pub shift: (i64, i64),
}

/// A pinned clock's boot clock at its first frame: an hour after the boot.
pub const PINNED_BOOT_MS: i64 = 3_600_000;

impl Clock {
    /// The system clock and zone (UTC when the zone cannot be read).
    pub fn system() -> Clock {
        Clock {
            today: None,
            tz: jiff::tz::TimeZone::try_system().unwrap_or(jiff::tz::TimeZone::UTC),
            shift: (0, 0),
        }
    }

    /// A pinned day in UTC: shots and tests.
    pub fn pinned(today: jiff::civil::Date) -> Clock {
        Clock {
            today: Some(today),
            tz: jiff::tz::TimeZone::UTC,
            shift: (0, 0),
        }
    }

    /// Today and the time now. On a pinned day the time is noon plus the frame clock `ns` (the
    /// app's monotonic nanoseconds), so tests and shots move time by the frames they draw; the boot
    /// clock is [`PINNED_BOOT_MS`] plus the same, each plus its `shift`.
    pub fn when(&self, ns: u64) -> When {
        match self.today {
            Some(d) => When {
                today: d,
                now: crate::seed::at(d, jiff::civil::Time::constant(12, 0, 0, 0), &self.tz)
                    + (ns / 1_000_000) as i64
                    + self.shift.1,
                boot: PINNED_BOOT_MS + (ns / 1_000_000) as i64 + self.shift.0,
                tz: self.tz.clone(),
            },
            None => {
                let boot = crate::clock::boot_ms();
                let z = jiff::Timestamp::now().to_zoned(self.tz.clone());
                When {
                    today: z.date(),
                    now: z.timestamp().as_millisecond(),
                    boot,
                    tz: self.tz.clone(),
                }
            }
        }
    }
}

/// What fills the screen.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum Page {
    /// The four tabs (or the first-run page while there is no program).
    Tabs,
    /// The workout page (`workout.rs`).
    Workout,
    /// The finish summary over the screen (`summary.rs`), until Complete.
    Summary,
    /// History, pushed over the tabs (`history.rs`).
    History,
    /// One finished workout's page (`session.rs`), over Train or History.
    Session,
    /// One cardio session's page (`cardio_page.rs`), over the tabs, History or the feed.
    CardioSession,
    /// The notifications feed (`notify.rs`), over Train.
    Feed,
    /// The Coach page (`coach.rs`), over the feed.
    Coach,
    /// The Gear page (`gear.rs`), over the tabs, the Coach page or Settings.
    Gear,
    /// The day page (`plan.rs`), over Train.
    Plan,
    /// A lesson (`academy.rs`), over the Academy tab, the Coach page or the Gear page.
    Lesson,
    /// One lift's page (`lift.rs`), over Profile, History or a workout's page.
    Lift,
    /// Settings (`settings.rs`), over Profile.
    Settings,
    /// A progress photo full screen (`photo_view.rs`), over Profile.
    Photo,
    /// Then and now with the slider, over Profile.
    Compare,
    /// Appearance (`appearance.rs`), over Settings.
    Appearance,
}

/// The coach's snackbar: what was said, Undo's way back (a change that can be put back), its end.
#[derive(Clone, Debug, PartialEq)]
pub struct Snack {
    pub text: String,
    pub redo: Option<i64>,
    /// A cardio session just deleted: Undo brings it back.
    pub undo_cardio: Option<i64>,
    /// A weigh-in or a photo just deleted: Undo brings it back.
    pub undo_profile: Option<crate::profile::Undo>,
    pub until_ms: i64,
}

/// How long the coach's snackbar stays (ms).
pub const SNACK_MS: i64 = 6_000;

pub struct App {
    pub host: Arc<dyn Host>,
    pub canvas: Canvas,
    pub ui: Ui,
    /// The text field that has the keyboard.
    pub focus: kit::Focus,
    /// The soft keyboard shows (Android sets it from the insets; the desktop's is always there).
    pub keyboard_up: bool,
    pub tab: Tab,
    pub page: Page,
    scroll: [Scroll; 4],
    /// Input arrived since the last frame (a touch, a wheel turn, typing): the frame that takes
    /// it changes what its own controls hold after they were drawn (a lens, a stepper's number,
    /// a settings category), so one more frame follows to show it. Without it the change waited
    /// for the next touch.
    again: bool,
    /// What is easing between frames.
    pub motion: crate::motion::Motion,
    /// The page drawn last frame, how the one showing comes in, and how many pages came in (each
    /// its own name for the motion); `went_back` says the way there was Back.
    /// The control that dipped under the finger, until it has sprung back ([`Self::dip_pressed`]).
    dipped: Option<[f32; 4]>,
    here: Option<(usize, usize, usize)>,
    entering: Enter,
    enters: u64,
    went_back: bool,
    /// The phone's "Remove animations" is on (the host's answer, asked when the app comes to the
    /// front): nothing eases.
    pub still: bool,
    /// A shot of something mid-motion (`--shot --motion MS`): motion runs though the clock is
    /// pinned.
    pub motion_shot: bool,
    /// The workout page's scroll.
    wscroll: Scroll,
    /// The workout page's own state.
    pub wk: crate::workout::Local,
    /// The store's worker.
    pub store: Link,
    pub clock: Clock,
    /// What the worker last answered; `None` until its first answer.
    pub state: Option<State>,
    /// The store could not be opened: why, with the path.
    pub unopened: Option<String>,
    /// A command that failed, said on the page until the next answer.
    pub notice: Option<String>,
    pub setup: Form,
    /// Start was tapped: open the workout page when the answer has it.
    want_workout: bool,
    /// What the last frame's Train page asked for (tests read it).
    pub last_act: Option<crate::train::Act>,
    /// The finish summary, from the worker's answer to Finish until Complete.
    pub summary: Option<crate::summary::Open>,
    /// The notifications feed's state while it is open (`notify.rs`), kept under the Coach and
    /// Gear pages opened from it.
    pub feed: Option<crate::notify::Local>,
    /// History's state, from its opening until Back leaves it (kept under a workout's page).
    pub hist: Option<crate::history::Local>,
    /// The workout's page's state while it is open.
    pub sess: Option<crate::session::Local>,
    /// The cardio session's page while it shows.
    pub cpage: Option<crate::cardio_page::Local>,
    /// The first run's import is done: its summary, drawn until Continue.
    pub imported: Option<crate::backup::Summary>,
    /// What the shell was last handed ([`App::update_shell`]).
    pub last_shell: Option<crate::shell::Shell>,
    /// The workout's buzzes, fed after every frame ([`crate::haptic`]).
    cues: crate::haptic::Cues,
    /// The Coach page's state while it is open.
    pub coach: Option<crate::coach::Local>,
    /// The Gear page's state while it is open.
    pub gear: Option<crate::gear::Local>,
    /// The day page (`plan.rs`), over Train, and what it last read.
    pub plan: Option<crate::plan::Local>,
    pub plan_data: Option<crate::plan::PlanData>,
    /// The open lesson.
    pub lesson: Option<crate::academy::Reader>,
    /// The check-in sheet, while it is open.
    pub checkin: Option<crate::checkin::Sheet>,
    /// "Later" on the check-in: not offered again on this date.
    pub checkin_later: Option<jiff::civil::Date>,
    /// The coach's snackbar (Undo's answer).
    pub snack: Option<Snack>,
    /// The Cardio tab's state.
    pub cardio: crate::cardio::Local,
    /// The Academy's opening slot, turning through its featured lessons.
    pub hub: crate::academy::Hub,
    /// The cardio log sheet, while it is open (over the tabs or History).
    pub clog: Option<crate::cardio_log::Sheet>,
    /// A cardio session asked of the worker for its sheet.
    want_cardio: Option<i64>,
    /// Profile's state, and what the worker last read for it and for Settings.
    pub profile: crate::profile::Local,
    pub pdata: Option<crate::profile::ProfileData>,
    /// Profile's reads are older than the last change: asked again when Profile shows.
    profile_stale: bool,
    /// One lift's page, while it is open, and the page it went back to.
    pub lift: Option<crate::lift::Local>,
    lift_from: Page,
    pub settings: Option<crate::settings::Local>,
    /// The look (accent, theme, icon) and the palette it makes, set in force at each frame;
    /// Appearance's page; a hue-strip drag's look not kept yet (kept when the finger lifts).
    pub look: crate::appearance::Look,
    palette: crate::theme::Palette,
    pub appearance: Option<crate::appearance::Local>,
    look_unsaved: bool,
    /// The settings sheet's typed text, by field.
    pub typed: std::collections::HashMap<String, String>,
    /// The photo open full screen; Then and now's slider; their page's scroll.
    pub photo_open: Option<i64>,
    pub compare: crate::photo_view::Compare,
    pscroll: Scroll,
    /// Progress photos decoded for the screen.
    pub photos: crate::photos::Loader,
    /// Body's Log sheet, and the pose sheet before Take photo (true) or Import (false).
    pub log_sheet: Option<crate::profile::LogSheet>,
    pub pose_sheet: Option<bool>,
    /// The name's sheet open over Profile (Settings' own sheet, hosted here).
    pub name_sheet: Option<crate::settings::Local>,
    /// The list of what one of Train's readings can show (0 the left), over Train.
    pub shown_sheet: Option<usize>,
    /// The pose chosen for the photo the camera or the picker is bringing.
    photo_pose: Option<String>,
    /// The picker is open for Profile's cover, not a progress photo.
    cover_pick: bool,
    /// Settings' "Import from Avex" opened the picker (its answer is the import, not a photo).
    pub import_from_settings: bool,
    /// Health Connect as the host last said (`None`: not a phone).
    pub health: Option<relay_gym::health::Access>,
    /// The reminders last handed to the host.
    last_reminders: Option<String>,
    /// Sync with the owner's server (`sync.rs`): off until [`App::with_sync`] starts it.
    pub sync: crate::sync::State,
    /// The coach's pass waits for the sync on coming to the front ([`App::front`]).
    coach_after_sync: bool,
    /// Settings' "Import from Avex" was confirmed while connected: the import replaces the
    /// server's copy too, once it is in.
    import_replaces: bool,
    /// The frame clock of the last frame, for sync's threads (a pinned clock moves only by frames).
    frame_ns: Arc<std::sync::atomic::AtomicU64>,
    px: (f32, f32),
    insets: (f32, f32),
    last_ns: u64,
}

/// Where sync keeps its key, and the way out: the real network, or a test's fake.
pub struct SyncStart {
    pub dir: Option<std::path::PathBuf>,
    pub net: crate::sync_net::Net,
}

impl App {
    /// The app over the store `store` reaches; asks it for everything at once.
    pub fn new(host: Arc<dyn Host>, now: u64, store: Link, clock: Clock) -> App {
        App::with_sync(host, now, store, clock, None)
    }

    /// [`App::new`] with sync started (`Some`): the phone and the desktop window pass the data
    /// folder and the real network; tests a fake. Shots pass `None`: nothing reaches a network.
    pub fn with_sync(host: Arc<dyn Host>, now: u64, store: Link, clock: Clock, sync: Option<SyncStart>) -> App {
        let frame_ns = Arc::new(std::sync::atomic::AtomicU64::new(now));
        let mut st = match &sync {
            Some(s) => {
                let (c, f) = (clock.clone(), frame_ns.clone());
                crate::sync::State::with_net(s.net.clone(), Arc::new(move || c.when(f.load(std::sync::atomic::Ordering::Relaxed)).now))
            }
            None => crate::sync::State::with_net(crate::sync_net::Net { dial: Arc::new(crate::sync_net::Offline), http: Arc::new(crate::sync_net::Offline) }, Arc::new(|| 0)),
        };
        if let Some(s) = sync {
            let (c, f) = (clock.clone(), frame_ns.clone());
            st.start(s.dir, store.jobs(), Arc::new(move || c.when(f.load(std::sync::atomic::Ordering::Relaxed))));
        }
        let mut app = App {
            host,
            canvas: Canvas::new(FONTS),
            ui: Ui::default(),
            focus: kit::Focus::default(),
            keyboard_up: true,
            tab: Tab::Train,
            page: Page::Tabs,
            scroll: [Scroll::default(); 4],
            again: false,
            motion: Default::default(),
            dipped: None,
            here: None,
            entering: Enter::Fade(0),
            enters: 0,
            went_back: false,
            still: false,
            motion_shot: false,
            wscroll: Scroll::default(),
            wk: crate::workout::Local::default(),
            store,
            clock,
            state: None,
            unopened: None,
            notice: None,
            setup: Form::default(),
            want_workout: false,
            last_act: None,
            summary: None,
            feed: None,
            hist: None,
            sess: None,
            cpage: None,
            imported: None,
            last_shell: None,
            cues: Default::default(),
            coach: None,
            gear: None,
            plan: None,
            plan_data: None,
            lesson: None,
            checkin: None,
            checkin_later: None,
            snack: None,
            cardio: crate::cardio::Local::default(),
            hub: crate::academy::Hub::default(),
            clog: None,
            want_cardio: None,
            profile: crate::profile::Local::default(),
            pdata: None,
            profile_stale: true,
            lift: None,
            lift_from: Page::Tabs,
            settings: None,
            look: crate::appearance::Look::default(),
            palette: crate::theme::Palette::default(),
            appearance: None,
            look_unsaved: false,
            typed: std::collections::HashMap::new(),
            photo_open: None,
            compare: crate::photo_view::Compare::default(),
            pscroll: Scroll::default(),
            photos: crate::photos::Loader::default(),
            log_sheet: None,
            pose_sheet: None,
            name_sheet: None,
            shown_sheet: None,
            photo_pose: None,
            cover_pick: false,
            import_from_settings: false,
            health: None,
            last_reminders: None,
            sync: st,
            coach_after_sync: false,
            import_replaces: false,
            frame_ns,
            px: (390.0, 868.0),
            insets: (0.0, 0.0),
            last_ns: now,
        };
        // Opening is coming to the front: the coach runs, then everything is read.
        // The look first, so a kept accent is in force before the first frame with data.
        app.send(Cmd::Look(None));
        app.front();
        app
    }

    /// The app came back to the front: the coach's watch and the week's pass run on the worker
    /// (once a week by themselves), and the pages redraw when the answer lands. Then Health
    /// Connect: the worker says what is due a read (at most every few hours), the host reads it.
    ///
    /// Connected to the owner's server, a sync goes first and the coach waits for it to finish or
    /// fail (RS_SYNC.md: the weekly pass runs on the merged store), [`App::sync_step`].
    pub fn front(&mut self) {
        // What happened away (a rest's end the alarm said, a set from the wrist) is not felt
        // again: the first frame back is the buzzes' baseline.
        self.cues = Default::default();
        self.still = self.host.animations_off();
        let now = self.now_ms();
        if self.sync.front(now) {
            self.coach_after_sync = true;
            self.sync_step();
        } else {
            self.send(Cmd::Front);
        }
        self.health_check();
    }

    /// The coach's pass is waiting for the sync on coming to the front.
    pub fn coach_waiting(&self) -> bool {
        self.coach_after_sync
    }

    /// Sync's news taken and a sync started when due; the coach sent once the sync it waited for
    /// ended. True when the screen should draw again.
    pub fn sync_step(&mut self) -> bool {
        let now = self.now_ms();
        let workout = self.workout().is_some();
        let changed = self.sync.tick(now, workout);
        if self.sync.take_finished() && std::mem::take(&mut self.coach_after_sync) {
            self.send(Cmd::Front);
        }
        changed
    }

    /// Health Connect's state read again (at the front, and after the permission sheet), and the
    /// worker asked what is due a read.
    pub fn health_check(&mut self) {
        self.health = self.host.health().map(|s| relay_gym::health::Access::parse(&s));
        if let Some(a) = self.health.clone().filter(|a| a.available && !a.granted.is_empty()) {
            self.send(Cmd::HealthFront(a));
        }
        self.profile_stale = true;
    }

    /// Health Connect's answer from the host: the worker writes it, then everything is read again.
    pub fn health_answer(&mut self, text: String) {
        self.send(Cmd::HealthIn(text));
    }

    /// The coach's data, once the store has a program.
    pub fn coach_data(&self) -> Option<&today::CoachData> {
        match &self.state {
            Some(State::Ready { train, .. }) => train.coach.as_deref(),
            _ => None,
        }
    }

    /// Open the notifications feed from Train's bell. Opening it is what reads it: the bell's
    /// count of the coach's news starts again from now.
    pub fn open_feed(&mut self) {
        self.feed = Some(crate::notify::Local::default());
        self.page = Page::Feed;
        self.focus.blur();
        self.ui.reset();
        self.send(Cmd::FeedSeen);
    }

    /// The page under the Coach page, the Gear page and the check-in: the feed while it is open,
    /// else the tabs.
    fn under(&self) -> Page {
        if self.feed.is_some() { Page::Feed } else { Page::Tabs }
    }

    /// Open the Coach page on This week.
    pub fn open_coach(&mut self) {
        self.coach = Some(crate::coach::Local::default());
        self.page = Page::Coach;
        self.focus.blur();
        self.ui.reset();
    }

    /// The day page on the plan day `key`, from Train's title. What it read last shows until the
    /// worker answers again.
    pub fn open_plan(&mut self, key: &str) {
        self.plan = Some(crate::plan::Local { day: key.to_string(), ..Default::default() });
        self.page = Page::Plan;
        self.ui.reset();
        self.send(Cmd::Plan);
    }

    /// One lift's page, from Profile's Progress, History or a workout's page.
    pub fn open_lift(&mut self, id: &str) {
        self.lift_from = self.page;
        self.lift = Some(crate::lift::Local { id: id.to_string(), ..Default::default() });
        self.page = Page::Lift;
        self.ui.reset();
        self.send(Cmd::Lift(id.to_string()));
    }

    /// Appearance, from Settings' row.
    pub fn open_appearance(&mut self) {
        self.appearance = Some(crate::appearance::Local::default());
        self.page = Page::Appearance;
        self.notice = None;
        self.ui.reset();
    }

    /// A look picked: in force now, kept by the store unless a drag is still going.
    fn set_look(&mut self, l: crate::appearance::Look, live: bool) {
        if l.icon != self.look.icon {
            self.host.set_icon(l.skin().key);
        }
        self.palette = l.palette();
        crate::theme::set_palette(self.palette);
        self.look = l;
        self.look_unsaved = live;
        if !live {
            self.send(Cmd::Look(Some(self.look.clone())));
        }
    }

    /// On Settings, open the category whose page holds this mark (tests and shot steps name a
    /// row; a person taps the category first). True when it opened one.
    pub fn reveal(&mut self, mark: &str) -> bool {
        let Some(c) = crate::settings::cat_of(mark) else { return false };
        // A row inside a list sheet (an export, a delete, a hidden lift): the sheet opens too.
        let sheet = crate::settings::sheet_of(mark);
        match &mut self.settings {
            Some(l) if self.page == Page::Settings && (l.sub != Some(c) || (sheet.is_some() && l.sheet != sheet)) => {
                if l.sub != Some(c) {
                    l.sub = Some(c);
                    l.scroll = Default::default();
                }
                if sheet.is_some() {
                    l.sheet = sheet;
                }
                self.ui.reset();
                true
            }
            _ => false,
        }
    }

    pub fn open_settings(&mut self) {
        self.settings = Some(crate::settings::Local::default());
        self.page = Page::Settings;
        self.notice = None;
        self.ui.reset();
        self.profile_stale = true;
    }

    /// The photos folder (the data folder's), for the decoder.
    pub fn set_photo_dir(&mut self, dir: Option<std::path::PathBuf>) {
        self.photos = crate::photos::Loader::new(dir);
    }

    /// The camera's or the picker's answer: the file (in the photos folder on Android), or none
    /// and why. The photo is added with the pose chosen before.
    pub fn photo(&mut self, file: Option<std::path::PathBuf>, why: Option<String>) {
        if std::mem::take(&mut self.cover_pick) {
            match file {
                Some(f) => {
                    if !self.photos.set_cover(f) {
                        self.notice = Some("The cover is kept beside the store, and this store is in memory.".into());
                    }
                }
                None => self.notice = why,
            }
            return;
        }
        let pose = self.photo_pose.take().unwrap_or_default();
        match file {
            Some(f) => self.send(Cmd::AddPhoto(f, pose)),
            None => self.notice = why,
        }
    }

    /// Open the Gear page (from Train, or over the Coach page).
    pub fn open_gear(&mut self) {
        self.gear = Some(crate::gear::Local { from: (self.page != Page::Tabs).then_some(self.page), ..Default::default() });
        self.page = Page::Gear;
        self.focus.blur();
        self.ui.reset();
    }

    /// Open a lesson (a current or a retired id) over where it was asked from; marked opened.
    pub fn open_lesson(&mut self, id: &str, from: crate::academy::From) {
        let Some(r) = crate::academy::Reader::new(id, from) else { return };
        let id = r.id;
        self.lesson = Some(r);
        self.page = Page::Lesson;
        self.focus.blur();
        self.ui.reset();
        self.send(Cmd::Lesson(id.to_string(), relay_gym::academy::EventKind::Opened));
    }

    /// Open the check-in sheet over Train, with today's answers if there are any.
    pub fn open_checkin(&mut self) {
        let today = self.coach_data().and_then(|c| c.checkin.clone());
        let mut s = crate::checkin::Sheet::new(today.as_ref());
        let ask = s.changed();
        self.checkin = Some(s);
        self.send(ask);
    }

    /// The check-in is offered on Train: once a day, until it is saved or put off with Later.
    pub fn offer_checkin(&self) -> bool {
        let today = self.clock.when(self.last_ns).today;
        self.coach_data().is_some_and(|c| c.checkin.is_none()) && self.checkin_later != Some(today)
    }

    /// Arrow keys: on the check-in, up and down pick a slider and left and right move it.
    pub fn arrow(&mut self, dx: i32, dy: i32) {
        if let Some(s) = &mut self.checkin
            && let Some(c) = s.key(dx, dy)
        {
            self.send(c);
        }
    }

    pub fn send(&mut self, cmd: Cmd) {
        let when = self.clock.when(self.last_ns);
        if cmd.writes() && self.workout().is_none() {
            self.sync.edited(when.now);
        }
        // A cardio session logged, edited, deleted or put back (from its page over History, the
        // sheet, or Undo): History, if open, reads its rows again after it, in order.
        let again = matches!(cmd, Cmd::LogCardio(_) | Cmd::EditCardio(..) | Cmd::DeleteCardio(_) | Cmd::RestoreCardio(_));
        self.store.send(cmd, when.clone());
        if again && let Some(h) = &mut self.hist {
            let c = h.fresh();
            self.store.send(c, when);
        }
    }

    /// The time now (epoch ms) on the app's clock ([`Clock::when`]).
    pub fn now_ms(&self) -> i64 {
        self.clock.when(self.last_ns).now
    }

    /// The boot clock now (ms): the rest's clock ([`Clock::when`]).
    pub fn rest_ms(&self) -> i64 {
        self.clock.when(self.last_ns).boot
    }

    /// The workout page reads the rest on the boot clock: its offset from the wall clock now.
    fn sync_skew(&mut self) {
        let w = self.clock.when(self.last_ns);
        self.wk.boot_skew = w.boot - w.now;
    }

    /// The file picker's answer: the backup copied into the app's cache (the import runs on the
    /// worker, and deletes that copy), or `None` when nothing was picked or it could not be copied
    /// (`why`, in the shell's words, or none for a picker closed with nothing picked).
    pub fn picked(&mut self, file: Option<std::path::PathBuf>, why: Option<String>) {
        self.import_from_settings = false;
        match file {
            Some(path) => {
                self.setup.importing = true;
                self.setup.step = None;
                self.send(Cmd::Import(crate::backup::Picked::Zip { path, delete: true }));
                // Confirmed while connected: queued after the import, so it marks the store the
                // import made, and the next sync replaces the server's copy with it.
                if self.import_replaces {
                    self.sync.import_confirmed();
                }
            }
            None => {
                self.setup.importing = false;
                self.setup.step = None;
                self.notice = why;
            }
        }
    }

    /// The "Save to" sheet's answer: what to say (empty: cancelled, nothing said).
    pub fn saved(&mut self, words: String) {
        if !words.is_empty() {
            let now = self.now_ms();
            self.snack = Some(Snack { text: words, redo: None, undo_cardio: None, undo_profile: None, until_ms: now + SNACK_MS });
        }
    }

    /// Decide what Android shows and schedules ([`crate::shell::decide`]) and hand it to the host
    /// when it changed. Called after every frame and, with the app in the background, after every
    /// answer from the worker.
    pub fn update_shell(&mut self) {
        let when = self.clock.when(self.last_ns);
        let facts = self.workout().map(|w| {
            let on_page = self.page == Page::Workout;
            let timer = if on_page { self.wk.timer } else { w.timer };
            let shown = if on_page { self.wk.shown.as_deref() } else { w.day.open_lift.as_deref() };
            crate::shell::facts(w, shown, timer)
        });
        let shell = crate::shell::decide(facts.as_ref(), when.clocks());
        if self.last_shell.as_ref() != Some(&shell) {
            self.host.apply_shell(&shell);
            self.last_shell = Some(shell);
        }
        // The week's reminders, decided by the worker (`reminder::plan`), handed over when changed.
        if let Some(list) = self.coach_data().map(|c| c.reminders.clone())
            && self.last_reminders.as_ref() != Some(&list)
        {
            self.host.reminders(&list);
            self.last_reminders = Some(list);
        }
    }

    /// The workout's buzzes for this frame, played through the host, and when the rest next
    /// crosses a cue (its last ten seconds, its end) as frame nanoseconds, so a frame comes then
    /// even off the workout page. Frames only: the app in the background buzzes nothing here.
    fn play_cues(&mut self, now_ns: u64) -> Option<u64> {
        let boot = self.rest_ms();
        let on_page = self.page == Page::Workout;
        let (reading, wake) = match self.workout() {
            Some(w) => {
                let sets = w.day.slots.iter().filter_map(|s| s.logged.as_ref()).flat_map(|l| l.sets.iter());
                let (n, prs) = sets.fold((0, 0), |(n, p), s| (n + 1, p + usize::from(s.is_pr)));
                let timer = if on_page { self.wk.timer } else { w.timer };
                let rest = timer.map(|t| (t.remaining_seconds(boot), t.is_finished(boot)));
                let warn = crate::haptic::WARNING_SECONDS as i64 * 1000;
                let wake = timer.filter(|t| !t.is_paused()).and_then(|t| {
                    let left = t.remaining_ms(boot);
                    [left - warn, left].into_iter().filter(|d| *d > 0).min()
                });
                (Some(crate::haptic::Reading { sets: n, prs, rest }), wake)
            }
            None => (None, None),
        };
        for h in self.cues.advance(reading) {
            self.host.haptic(h);
        }
        wake.map(|d| now_ns.saturating_add((d as u64).saturating_mul(1_000_000)))
    }

    /// The app in the background: take the worker's answers and keep the shell up to date, with no
    /// frame drawn.
    pub fn idle(&mut self) {
        let synced = self.sync_step();
        if self.take_replies() || synced {
            self.update_shell();
        }
    }

    /// The open workout, when the store has one.
    pub fn workout(&self) -> Option<&today::Workout> {
        match &self.state {
            Some(State::Ready { workout, .. }) => workout.as_deref(),
            _ => None,
        }
    }

    /// Open the workout page fresh: nothing open on it, its rest taken from the store.
    fn open_workout(&mut self) {
        self.page = Page::Workout;
        self.wk = crate::workout::Local::default();
        self.wk.timer = self.workout().and_then(|w| w.timer);
        // Back on the lift it showed when it was left (the draft's `open_lift`).
        self.wk.shown = self.workout().and_then(|w| w.day.open_lift.clone());
        self.focus.blur();
        self.wscroll = Scroll::default();
        self.ui.reset();
    }

    /// Open History over the tabs, at its top, its first page asked for.
    pub fn open_history(&mut self) {
        let mut h = crate::history::Local::default();
        let cmd = h.fresh();
        self.hist = Some(h);
        self.page = Page::History;
        self.focus.blur();
        self.ui.reset();
        self.send(cmd);
    }

    /// Open a finished workout's page; Back returns to where it was opened from.
    pub fn open_session(&mut self, id: i64) {
        let from = if self.page == Page::History {
            crate::session::From::History
        } else {
            crate::session::From::Train
        };
        self.sess = Some(crate::session::Local::new(id, from));
        self.page = Page::Session;
        self.focus.blur();
        self.ui.reset();
        self.send(Cmd::Session(id));
    }

    /// Cardio's reads, once the worker has answered.
    pub fn cardio_data(&self) -> Option<&today::CardioData> {
        match &self.state {
            Some(State::Ready { train, .. }) => train.cardio.as_deref(),
            _ => None,
        }
    }

    /// The log sheet: against today's planned session (`planned`, when there is one), else blank.
    pub fn open_log(&mut self, planned: bool) {
        let w = self.clock.when(self.last_ns);
        let data = self.cardio_data().cloned();
        let p = data.as_ref().filter(|_| planned).and_then(|d| {
            d.week.planned.iter().find(|p| p.state == relay_gym::avex::PlannedState::Today).cloned()
        });
        self.clog = Some(crate::cardio_log::Sheet::new(data.as_ref(), p.as_ref(), w.now, &w.tz));
        self.focus.blur();
    }

    /// A logged cardio session's page (Edit on it opens the sheet); read by the worker.
    pub fn open_cardio(&mut self, id: i64) {
        let from = if self.page == Page::CardioSession { self.cpage.as_ref().map_or(Page::Tabs, |l| l.from) } else { self.page };
        self.cpage = Some(crate::cardio_page::Local::new(id, from));
        self.page = Page::CardioSession;
        self.clog = None;
        self.focus.blur();
        self.ui.reset();
        self.send(Cmd::CardioPage(id));
    }

    /// A logged cardio session's sheet: asked of the worker, opened when it answers.
    pub fn open_cardio_sheet(&mut self, id: i64) {
        self.want_cardio = Some(id);
        self.send(Cmd::OpenCardio(id));
    }

    /// The sheet's commit: the session to the worker, the sheet closed; a session it cannot send
    /// says why on the sheet.
    fn save_log(&mut self) {
        let w = self.clock.when(self.last_ns);
        let Some(s) = &mut self.clog else { return };
        match s.input(w.today, &w.tz) {
            Ok(input) => {
                let cmd = match s.edit {
                    Some(id) => Cmd::EditCardio(id, Box::new(input)),
                    None => Cmd::LogCardio(Box::new(input)),
                };
                self.clog = None;
                self.focus.blur();
                self.send(cmd);
                // Edited over its page: the page reads it again (after the edit, in order).
                if let Some(l) = &mut self.cpage {
                    let id = l.id;
                    self.send(Cmd::CardioPage(id));
                }
            }
            Err(e) => s.error = Some(e),
        }
    }

    /// Delete from the sheet: gone at once, with Undo on the snackbar.
    fn delete_log(&mut self, id: i64) {
        let what = self.clog.as_ref().map(|s| s.kind.name().to_string()).unwrap_or_default();
        self.clog = None;
        self.focus.blur();
        self.send(Cmd::DeleteCardio(id));
        self.snack = Some(Snack { text: format!("Deleted: {what}"), redo: None, undo_cardio: Some(id), undo_profile: None, until_ms: self.now_ms() + SNACK_MS });
        // Deleted from the sheet over its page: the page goes too.
        if self.page == Page::CardioSession {
            self.back();
        }
    }

    /// Take the worker's answers that have arrived. Never waits.
    pub fn take_replies(&mut self) -> bool {
        let replies = self.store.poll();
        let any = !replies.is_empty();
        for r in replies {
            self.answer(r);
        }
        any
    }

    /// Shots and tests: wait (up to `limit` each) until every command sent is answered.
    pub fn settle_store(&mut self, limit: std::time::Duration) -> bool {
        while self.store.pending() > 0 {
            match self.store.wait(limit) {
                Some(r) => self.answer(r),
                None => return false,
            }
        }
        true
    }

    fn answer(&mut self, r: Reply) {
        match r {
            Reply::History(p) => {
                if let Some(h) = &mut self.hist {
                    h.take(*p);
                }
            }
            Reply::Session(p) => {
                if let Some(l) = &mut self.sess
                    && l.id == p.id
                {
                    l.page = Some(*p);
                }
            }
            Reply::Finished(sum, s) => {
                self.answer(Reply::State(s));
                let now = self.now_ms();
                self.sync.finished_workout(now);
                // Over the screen until Complete; counting up unless the clock is pinned.
                let at = self.clock.today.is_none().then(|| self.now_ms());
                self.summary = Some(crate::summary::Open {
                    s: *sum,
                    picks: Default::default(),
                    asking: false,
                    at,
                });
                self.page = Page::Summary;
                self.wscroll = Scroll::default();
                self.focus.blur();
                self.ui.reset();
            }
            Reply::Said(said, s) => {
                self.answer(Reply::State(s));
                let until_ms = self.now_ms() + SNACK_MS;
                self.snack = Some(match said {
                    crate::store::Said::Undone { id, what, redo } => Snack {
                        text: format!("Undone: {what}"),
                        redo: redo.then_some(id),
                        undo_cardio: None,
                        undo_profile: None,
                        until_ms,
                    },
                    crate::store::Said::Redone(what) => Snack { text: format!("Put back: {what}"), redo: None, undo_cardio: None, undo_profile: None, until_ms },
                    crate::store::Said::Refused(words) => Snack { text: words, redo: None, undo_cardio: None, undo_profile: None, until_ms },
                    crate::store::Said::Cleared(k, n) => Snack { text: crate::settings::Cat::cleared(k, n), redo: None, undo_cardio: None, undo_profile: None, until_ms },
                });
            }
            Reply::Preview(n, line) => {
                if let Some(s) = &mut self.checkin
                    && s.n == n
                {
                    s.line = line;
                }
            }
            Reply::Cardio(id, e) => {
                if self.want_cardio == Some(id) {
                    self.want_cardio = None;
                    match e {
                        Some(e) => {
                            let w = self.clock.when(self.last_ns);
                            let data = self.cardio_data().cloned();
                            self.clog = Some(crate::cardio_log::Sheet::from_entry(&e, data.as_ref(), w.now, &w.tz));
                            self.focus.blur();
                        }
                        None => self.notice = Some("That session was deleted.".into()),
                    }
                }
            }
            Reply::CardioPage(id, p) => {
                if let Some(l) = &mut self.cpage
                    && l.id == id
                {
                    l.page = Some(p);
                }
            }
            Reply::Look(l) => {
                // A drag under way wins over an older answer.
                if !self.look_unsaved {
                    if l.icon != self.look.icon {
                        self.host.set_icon(l.skin().key);
                    }
                    self.palette = l.palette();
                    self.look = l;
                }
            }
            Reply::Profile(p) => {
                if self.photos.dir != p.data_dir {
                    self.set_photo_dir(p.data_dir.clone());
                }
                self.pdata = Some(*p);
            }
            Reply::Plan(p) => self.plan_data = Some(*p),
            Reply::Lift(id, p) => {
                if let Some(l) = &mut self.lift
                    && l.id == id
                {
                    l.page = Some(p);
                }
            }
            Reply::Record(from, weeks) => {
                if let Some(l) = &mut self.coach {
                    l.take(from, weeks);
                }
            }
            Reply::Unopened(why) => {
                self.host.log(&why);
                self.unopened = Some(why);
            }
            Reply::Progress(step) => {
                self.setup.step = Some(step);
            }
            Reply::Imported(done, s) => {
                if std::mem::take(&mut self.import_replaces) {
                    let now = self.now_ms();
                    self.sync.trigger(now);
                }
                self.setup.importing = false;
                self.setup.step = None;
                self.imported = Some(done.summary);
                // The import clears the settings. A backup that carried a look (the Kotlin app's
                // accent, theme and icon) brings it: it is read from the store. One that carried
                // none leaves this phone's look, kept again.
                self.send(Cmd::Look(if done.look { None } else { Some(self.look.clone()) }));
                // The backup's profile picture is the cover now.
                self.photos.forget_cover();
                self.ui.reset();
                self.answer(Reply::State(s));
            }
            Reply::Failed(why) => {
                self.import_replaces = false;
                self.host.log(&why);
                self.notice = Some(why);
                self.setup.importing = false;
                self.setup.step = None;
                self.setup.building = false;
                self.want_workout = false;
                self.settle_workout();
            }
            Reply::Exported(path, name, mime) => {
                // Android asks where to save it (the system's "Save to" sheet); elsewhere it stays
                // in the data folder and the snackbar says where.
                if !self.host.save_file(&path, &name, mime) {
                    let now = self.now_ms();
                    self.snack = Some(Snack { text: format!("Saved to exports/{name}"), redo: None, undo_cardio: None, undo_profile: None, until_ms: now + SNACK_MS });
                }
            }
            Reply::Erased(s) => {
                // Nothing of the erased store is put back by a snackbar still up (a reset's Undo).
                self.snack = None;
                // The look as the store now holds it (an erase may have taken it with the rest).
                self.send(Cmd::Look(None));
                // The cover was put aside with the store's copy.
                self.photos.forget_cover();
                self.appearance = None;
                self.settings = None;
                self.page = Page::Tabs;
                self.tab = Tab::Train;
                self.ui.reset();
                self.answer(Reply::State(s));
                self.profile_stale = true;
            }
            Reply::HealthAsk(request) => {
                if !request.is_empty() {
                    self.host.read_health(&request);
                }
            }
            Reply::Synced(s) => {
                // A sync changed the store: the pages redraw with it.
                self.answer(Reply::State(s));
            }
            Reply::Watched(s, lift) => {
                // The wrist changed the store: the screen redraws with it, on the lift a wrist set
                // went on.
                self.answer(Reply::State(s));
                if self.page == Page::Workout && lift.is_some() {
                    self.wk.shown = lift;
                }
            }
            Reply::State(s) => {
                self.profile_stale = true;
                // The day page reads the plan again after anything changed.
                if self.plan.is_some() {
                    self.send(Cmd::Plan);
                }
                self.notice = None;
                self.setup.building = false;
                let open = matches!(
                    &s,
                    State::Ready {
                        workout: Some(_),
                        ..
                    }
                );
                self.notice = None;
                self.state = Some(s);
                if self.want_workout && open {
                    self.open_workout();
                }
                if !open && self.page == Page::Workout && self.summary.is_none() {
                    self.page = Page::Tabs;
                    self.ui.reset();
                }
                self.want_workout = false;
                self.settle_workout();
            }
        }
    }

    /// Nothing is in flight: the workout page drops what it drew ahead of the worker.
    fn settle_workout(&mut self) {
        if self.store.pending() > 0 {
            return;
        }
        if let Some(Some(w)) = match &self.state {
            Some(State::Ready { workout, .. }) => Some(workout),
            _ => None,
        } {
            crate::workout::settle(w, &mut self.wk);
        }
    }

    /// The target's size and the system bars' insets, in pixels.
    pub fn resize(&mut self, w: f32, h: f32, inset_top: f32, inset_bottom: f32) {
        // The keyboard came up (or changed height) under a field: show the field above it.
        if inset_bottom > self.insets.1 && self.focus.id.is_some() {
            self.focus.reveal = true;
        }
        self.px = (w, h);
        self.insets = (inset_top, inset_bottom);
    }

    pub fn clear_colour(&self) -> [f32; 3] {
        t::ground().rgb_f32()
    }

    /// A touch in pixels.
    pub fn touch(&mut self, t: Touch) {
        let u = self.canvas.u.max(0.01);
        let x0 = ((self.px.0 - crate::draw::WIDTH * u) * 0.5).max(0.0);
        self.again = true;
        self.ui.touch(t, (t.x - x0) / u, t.y / u);
    }

    /// A mouse wheel, in pixels down.
    pub fn wheel(&mut self, dy: f32) {
        self.again = true;
        let s = if let (Page::History, Some(h)) = (self.page, &mut self.hist) {
            &mut h.scroll
        } else if let (Page::CardioSession, Some(l)) = (self.page, &mut self.cpage) {
            &mut l.scroll
        } else if let (Page::Session, Some(l)) = (self.page, &mut self.sess) {
            &mut l.scroll
        } else if let (Page::Coach, Some(l)) = (self.page, &mut self.coach) {
            &mut l.scroll
        } else if let (Page::Feed, Some(l)) = (self.page, &mut self.feed) {
            &mut l.scroll
        } else if let (Page::Gear, Some(l)) = (self.page, &mut self.gear) {
            &mut l.scroll
        } else if let (Page::Plan, Some(l)) = (self.page, &mut self.plan) {
            &mut l.scroll
        } else if let (Page::Lesson, Some(l)) = (self.page, &mut self.lesson) {
            &mut l.scroll
        } else if let (Page::Lift, Some(l)) = (self.page, &mut self.lift) {
            &mut l.scroll
        } else if let (Page::Settings, Some(l)) = (self.page, &mut self.settings) {
            &mut l.scroll
        } else if let (Page::Appearance, Some(l)) = (self.page, &mut self.appearance) {
            &mut l.scroll
        } else if matches!(self.page, Page::Photo | Page::Compare) {
            &mut self.pscroll
        } else if matches!(self.page, Page::Workout | Page::Summary) {
            &mut self.wscroll
        } else {
            &mut self.scroll[self.tab as usize]
        };
        s.off = (s.off + dy / self.canvas.u.max(0.01)).clamp(0.0, s.max.max(0.0));
    }

    /// Back: from the workout page to Train, and to Train from another tab. False when there is
    /// nowhere to go back to.
    pub fn back(&mut self) -> bool {
        if self.focus.id.is_some() {
            self.done_typing();
            return true;
        }
        self.went_back = true;
        // The summary has no way out but Complete (Kotlin's `onDismissRequest = {}`).
        if self.page == Page::Summary {
            return true;
        }
        // The import's summary: Back closes it as its own key does, onto Train.
        if self.imported.is_some() {
            self.imported = None;
            self.page = Page::Tabs;
            self.tab = Tab::Train;
            self.scroll[Tab::Train as usize] = Scroll::default();
            self.ui.reset();
            return true;
        }
        if self.clog.is_some() {
            self.clog = None;
            return true;
        }
        if self.checkin.is_some() {
            self.checkin = None;
            self.checkin_later = Some(self.clock.when(self.last_ns).today);
            return true;
        }
        if self.page == Page::Lesson {
            let from = self.lesson.take().map(|r| r.from);
            self.page = match from {
                Some(crate::academy::From::Coach) if self.coach.is_some() => Page::Coach,
                Some(crate::academy::From::Gear) if self.gear.is_some() => Page::Gear,
                _ => Page::Tabs,
            };
            self.ui.reset();
            return true;
        }
        if self.log_sheet.is_some() {
            self.log_sheet = None;
            self.focus.blur();
            return true;
        }
        if self.pose_sheet.is_some() {
            self.pose_sheet = None;
            return true;
        }
        if self.shown_sheet.take().is_some() {
            return true;
        }
        if self.name_sheet.is_some() {
            self.name_sheet = None;
            self.typed.clear();
            self.focus.blur();
            return true;
        }
        if self.page == Page::CardioSession {
            let from = self.cpage.take().map_or(Page::Tabs, |l| l.from);
            self.page = match from {
                Page::History if self.hist.is_some() => Page::History,
                Page::Feed if self.feed.is_some() => Page::Feed,
                _ => Page::Tabs,
            };
            self.ui.reset();
            return true;
        }
        if self.page == Page::Appearance {
            self.appearance = None;
            self.focus.blur();
            self.page = if self.settings.is_some() { Page::Settings } else { Page::Tabs };
            self.ui.reset();
            return true;
        }
        if self.page == Page::Settings {
            if let Some(l) = &mut self.settings {
                if l.confirm.is_some() {
                    l.confirm = None;
                    return true;
                }
                if l.sheet.is_some() {
                    l.sheet = None;
                    l.error = None;
                    self.typed.clear();
                    return true;
                }
                if l.sub.is_some() {
                    l.sub = None;
                    l.error = None;
                    l.scroll = Default::default();
                    self.ui.reset();
                    return true;
                }
            }
            self.settings = None;
            self.page = Page::Tabs;
            self.ui.reset();
            return true;
        }
        if self.page == Page::Plan {
            // Its sheet first: the swap list back to the lift's own, then closed.
            if let Some(l) = &mut self.plan
                && let Some(sh) = l.sheet.take()
            {
                if let crate::plan::Sheet::Swap(slot) = sh {
                    l.sheet = Some(crate::plan::Sheet::Lift(slot));
                }
                return true;
            }
            self.plan = None;
            self.page = Page::Tabs;
            self.ui.reset();
            return true;
        }
        if self.page == Page::Lift {
            self.lift = None;
            self.page = match self.lift_from {
                Page::History if self.hist.is_some() => Page::History,
                Page::Session if self.sess.is_some() => Page::Session,
                _ => Page::Tabs,
            };
            self.ui.reset();
            return true;
        }
        if matches!(self.page, Page::Photo | Page::Compare) {
            self.photo_open = None;
            self.page = Page::Tabs;
            self.ui.reset();
            return true;
        }
        if self.page == Page::Gear {
            // Back where it was opened from, while that page is still open.
            self.page = match self.gear.take().and_then(|g| g.from) {
                Some(Page::Coach) if self.coach.is_some() => Page::Coach,
                Some(Page::Settings) if self.settings.is_some() => Page::Settings,
                _ => self.under(),
            };
            self.ui.reset();
            return true;
        }
        if self.page == Page::Coach {
            self.coach = None;
            self.page = self.under();
            self.ui.reset();
            return true;
        }
        if self.page == Page::Feed {
            self.feed = None;
            self.page = Page::Tabs;
            self.ui.reset();
            return true;
        }
        if self.page == Page::Session {
            if let Some(l) = &mut self.sess
                && l.sheet.is_some()
            {
                l.sheet = None;
                return true;
            }
            let from = self.sess.take().map(|l| l.from);
            self.page = match (from, &self.hist) {
                (Some(crate::session::From::History), Some(_)) => Page::History,
                _ => Page::Tabs,
            };
            self.ui.reset();
            return true;
        }
        if self.page == Page::History {
            self.hist = None;
            self.page = Page::Tabs;
            self.ui.reset();
            return true;
        }
        if self.page == Page::Workout {
            match &self.state {
                Some(State::Ready {
                    workout: Some(w), ..
                }) => crate::workout::back(w, &mut self.wk),
                _ => {
                    self.page = Page::Tabs;
                    self.tab = Tab::Train;
                    self.ui.reset();
                }
            }
            return true;
        }
        if self.tab == Tab::Train {
            return false;
        }
        self.tab = Tab::Train;
        self.ui.reset();
        true
    }

    // Typing

    /// Characters typed on a physical keyboard (the desktop): added at the caret's end.
    pub fn type_text(&mut self, s: &str) {
        if self.focus.id.is_some() && self.focus.text.chars().count() < MAX_TYPED {
            let s: String = s.chars().filter(|c| !c.is_control()).collect();
            self.focus.text.push_str(&s);
            self.focus.sel = None;
        }
    }

    pub fn backspace(&mut self) {
        self.again = true;
        if self.focus.id.is_some() {
            self.focus.text.pop();
            self.focus.sel = None;
        }
    }

    /// The keyboard's whole text and selection (Android's input state).
    pub fn set_text_sel(&mut self, text: &str, sel: Option<(usize, usize)>) {
        self.again = true;
        if self.focus.id.is_some() {
            self.focus.text = text.chars().take(MAX_TYPED).collect();
            self.focus.sel = sel;
        }
    }

    /// Enter, or the keyboard's corner key: a note takes it as a new line, any other field's page
    /// takes it on the next frame (Next, Done), else typing ends.
    pub fn enter(&mut self) {
        if self.focus.id.is_none() {
            return;
        }
        self.again = true;
        if self.focus.kind == kit::Kb::Prose {
            self.type_text_raw("\n");
        } else {
            self.focus.enter = true;
        }
    }

    fn type_text_raw(&mut self, s: &str) {
        if self.focus.text.chars().count() < MAX_TYPED {
            self.focus.text.push_str(s);
            self.focus.sel = None;
        }
    }

    /// Typing ends: the keyboard goes.
    pub fn done_typing(&mut self) {
        self.focus.blur();
        if let Some(show) = self.focus.ask.take() {
            self.host.keyboard(show, &self.focus.text, self.focus.kind);
        }
    }

    /// Train's one key: Resume opens the workout page; Start and Train anyway open a workout and
    /// the page once the worker has it.
    pub fn key(&mut self, k: today::Key) {
        match k {
            today::Key::Resume => self.open_workout(),
            today::Key::Cardio => self.open_log(true),
            today::Key::Start(day) | today::Key::Anyway(day) => {
                self.want_workout = true;
                self.send(Cmd::Start(day));
            }
        }
    }

    /// Shots: a named step on the workout page (`workout::script`), or typing: `field:ID` gives
    /// the field ID the keyboard, empty (as after select-all and delete), `keys:TEXT` types (one
    /// frame a character, as a person types), `enter` presses Enter. Err when no workout is open
    /// or the step is unknown.
    pub fn script(&mut self, step: &str) -> Result<(), String> {
        // History and a workout's page: opened directly, or a named control tapped.
        if step == "history" {
            self.open_history();
            return Ok(());
        }
        match step {
            "coach" => {
                self.open_coach();
                return Ok(());
            }
            "record" | "readings" => {
                self.open_coach();
                if let Some(l) = &mut self.coach {
                    l.lens = if step == "record" { crate::coach::Lens::Record } else { crate::coach::Lens::Readings };
                }
                return Ok(());
            }
            "gear" => {
                self.open_gear();
                return Ok(());
            }
            "academy" => {
                self.tab = Tab::Academy;
                self.page = Page::Tabs;
                self.ui.reset();
                return Ok(());
            }
            "checkin" => {
                self.open_checkin();
                return Ok(());
            }
            "cardio-log" => {
                self.tab = Tab::Cardio;
                self.open_log(true);
                return Ok(());
            }
            "nosnack" if self.page != Page::Workout => {
                self.snack = None;
                return Ok(());
            }
            _ => {}
        }
        if let Some(rest) = step.strip_prefix("slider:") {
            // `slider:I=V`: the check-in's slider I set to V by keys.
            let (i, v) = rest.split_once('=').ok_or(format!("--then {step}: slider:I=V"))?;
            let i: usize = i.parse().map_err(|_| format!("--then {step}: a slider"))?;
            let v: i32 = v.parse().map_err(|_| format!("--then {step}: a value"))?;
            let s = self.checkin.as_mut().ok_or(format!("--then {step}: no check-in open"))?;
            s.focus = i.min(3);
            s.answers[s.focus] = Some(v.clamp(1, 5));
            let c = s.changed();
            self.send(c);
            return Ok(());
        }
        if let Some(id) = step.strip_prefix("lesson:") {
            if relay_gym::academy::lesson(id).is_none() {
                return Err(format!("--then {step}: no such lesson"));
            }
            self.tab = Tab::Academy;
            self.open_lesson(id, crate::academy::From::Academy);
            return Ok(());
        }
        if let Some(id) = step.strip_prefix("session:") {
            let id = id.parse().map_err(|_| format!("--then {step}: an id"))?;
            self.open_session(id);
            return Ok(());
        }
        if let Some(name) = step.strip_prefix("tab:") {
            self.tab = Tab::parse(name).ok_or(format!("--then {step}: no such tab"))?;
            self.page = Page::Tabs;
            self.ui.reset();
            return Ok(());
        }
        if let Some(n) = step.strip_prefix("cardio-open:") {
            // The nth session logged this week, newest first.
            let n: usize = n.parse().map_err(|_| format!("--then {step}: a number"))?;
            let id = self.cardio_data().and_then(|d| d.week.entries.iter().rev().nth(n)).map(|e| e.id).ok_or(format!("--then {step}: no such session"))?;
            self.open_cardio(id);
            return Ok(());
        }
        if let Some(rest) = step.strip_prefix("holiday:") {
            // `holiday:FIRST:LAST` (YYYY-MM-DD): a holiday set, for shots of days away.
            let (a, b) = rest.split_once(':').ok_or(format!("--then {step}: holiday:FIRST:LAST"))?;
            let (a, b) = (a.parse().map_err(|_| format!("--then {step}: a date"))?, b.parse().map_err(|_| format!("--then {step}: a date"))?);
            self.send(Cmd::AddHoliday(a, b));
            return Ok(());
        }
        if let Some(id) = step.strip_prefix("hide:") {
            // A lift hidden as "Hide" on the swap prompt hides it: Settings' Hidden lifts in a shot.
            self.send(Cmd::Dislike(id.to_string()));
            return Ok(());
        }
        // `press:NAME`: a finger down on the control and resting there (for a shot of it pressed).
        if let Some(name) = step.strip_prefix("press:") {
            let r = self.ui.marks.iter().find(|m| m.0 == name).map(|m| m.1).ok_or(format!("no control named {name} on screen"))?;
            let touch = Touch { id: 1, phase: crate::ui::Phase::Down, x: 0.0, y: 0.0, t_ns: crate::clock::now_ns() };
            self.ui.touch(touch, r[0] + r[2] / 2.0, r[1] + r[3] / 2.0);
            self.again = true;
            return Ok(());
        }
        // `reveal:NAME`: on Settings, the page (and the sheet) that holds the row, not tapped.
        if let Some(name) = step.strip_prefix("reveal:") {
            return if self.reveal(name) { Ok(()) } else { Err(format!("--then {step}: nothing holds it, or it already shows")) };
        }
        if let Some(name) = step.strip_prefix("tap:") {
            if self.ui.marks.iter().all(|m| m.0 != name) && self.reveal(name) {
                self.frame(crate::clock::now_ns());
            }
            return self.tap_mark(name);
        }
        if let Some(rest) = step.strip_prefix("nth:") {
            // `nth:PREFIX:N`: the Nth control (0 the first drawn) whose name starts with PREFIX.
            let (prefix, n) = rest.rsplit_once(':').ok_or(format!("--then {step}: nth:PREFIX:N"))?;
            let n: usize = n.parse().map_err(|_| format!("--then {step}: a number"))?;
            let name = self.ui.marks.iter().filter(|m| m.0.starts_with(prefix)).nth(n).map(|m| m.0.clone())
                .ok_or(format!("--then {step}: no such control"))?;
            return self.tap_mark(&name);
        }
        if let Some(n) = step.strip_prefix("row:") {
            // The nth workout row of History (0 the newest).
            let n: usize = n.parse().map_err(|_| format!("--then {step}: a number"))?;
            let name = self
                .ui
                .marks
                .iter()
                .filter(|m| m.0.starts_with("row:"))
                .nth(n)
                .map(|m| m.0.clone())
                .ok_or(format!("--then {step}: no such row"))?;
            return self.tap_mark(&name);
        }
        if let Some(id) = step.strip_prefix("field:") {
            let kind = match id {
                "r" | "edit:r" => kit::Kb::Number,
                "search" => kit::Kb::Search,
                i if i.starts_with("note") || i == "session-note" => kit::Kb::Prose,
                _ => kit::Kb::Text,
            };
            let id = if id == "note" {
                format!("note:{}", self.wk.shown.clone().unwrap_or_default())
            } else {
                id.to_string()
            };
            self.focus.take(&id, "", kind);
            return Ok(());
        }
        if step == "enter" {
            self.enter();
            return Ok(());
        }
        self.sync_skew();
        let now_ms = self.now_ms();
        let mut out = crate::workout::Out::default();
        let Some(State::Ready {
            workout: Some(w), ..
        }) = &self.state
        else {
            return Err(format!("--then {step}: no workout is open"));
        };
        if !crate::workout::script(w, &mut self.wk, step, now_ms, &mut out) {
            return Err(format!("--then {step}: not a step"));
        }
        for c in out.cmds {
            self.send(c);
        }
        if out.leave {
            self.page = Page::Tabs;
            self.tab = Tab::Train;
        }
        Ok(())
    }

    /// A tap at the middle of the control the last frame named `name` ([`Ui::marks`]).
    pub fn tap_mark(&mut self, name: &str) -> Result<(), String> {
        let r = self
            .ui
            .marks
            .iter()
            .find(|m| m.0 == name)
            .map(|m| m.1)
            .ok_or(format!("no control named {name} on screen"))?;
        let (x, y) = (r[0] + r[2] / 2.0, r[1] + r[3] / 2.0);
        let t = crate::clock::now_ns();
        for (phase, at) in [(crate::ui::Phase::Down, t), (crate::ui::Phase::Up, t + 50_000_000)] {
            let touch = Touch {
                id: 1,
                phase,
                x: 0.0,
                y: 0.0,
                t_ns: at,
            };
            self.ui.touch(touch, x, y);
        }
        Ok(())
    }

    /// Shots: (the lift shown is done, every lift is done), when a workout is open.
    pub fn progress(&mut self) -> Option<(bool, bool)> {
        match &self.state {
            Some(State::Ready {
                workout: Some(w), ..
            }) => Some(crate::workout::progress(w, &mut self.wk)),
            _ => None,
        }
    }

    /// Move the app's clock on (shots: "rest at a given second").
    pub fn advance(&mut self, ns: u64) {
        self.last_ns += ns;
    }

    /// The key Train offers now, when Train is showing.
    pub fn train_key(&self) -> Option<today::Key> {
        match &self.state {
            Some(State::Ready { train, .. }) => Some(train.key.clone()),
            _ => None,
        }
    }

    /// Which page this frame draws.
    fn showing(&self) -> Showing {
        if self.unopened.is_some() {
            return Showing::Unopened;
        }
        if self.page == Page::Summary && self.summary.is_some() {
            return Showing::Summary;
        }
        if self.imported.is_some() {
            return Showing::Imported;
        }
        if self.page == Page::History && self.hist.is_some() {
            return Showing::History;
        }
        if self.page == Page::CardioSession && self.cpage.is_some() {
            return Showing::CardioSession;
        }
        if self.page == Page::Session && self.sess.is_some() {
            return Showing::Session;
        }
        if self.page == Page::Lesson && self.lesson.is_some() && matches!(self.state, Some(State::Ready { .. })) {
            return Showing::Lesson;
        }
        if matches!(self.state, Some(State::Ready { .. })) {
            match self.page {
                Page::Lift if self.lift.is_some() => return Showing::Lift,
                Page::Plan if self.plan.is_some() => return Showing::Plan,
                Page::Settings if self.settings.is_some() => return Showing::Settings,
                Page::Appearance if self.appearance.is_some() => return Showing::Appearance,
                Page::Photo => return Showing::Photo,
                Page::Compare => return Showing::Compare,
                _ => {}
            }
        }
        if self.coach_data().is_some() {
            if self.page == Page::Gear && self.gear.is_some() {
                return Showing::Gear;
            }
            if self.page == Page::Coach && self.coach.is_some() {
                return Showing::Coach;
            }
        }
        if self.page == Page::Feed && self.feed.is_some() && matches!(self.state, Some(State::Ready { .. })) {
            return Showing::Feed;
        }
        match &self.state {
            None => Showing::Nothing,
            Some(State::Setup(_)) => Showing::Setup,
            Some(State::Ready {
                workout: Some(_), ..
            }) if self.page == Page::Workout => Showing::Workout,
            Some(State::Ready { .. }) => Showing::Tabs,
        }
    }

    /// How the page drawn since `mark` comes in, as the Kotlin app's screens do (`ForgeNavHost`):
    /// a page opened over another slides in from the right by a sixth of the width as it fades
    /// in, and from the left on the way back; the workout and its summary rise; a tab's content
    /// only fades (tabs are peers: they never slide). Only what comes in moves: the page before
    /// is gone, as everywhere in this app a frame draws one page.
    fn page_in(&mut self, here: (usize, usize, usize), mark: usize) {
        use crate::motion::{self, FAST, PAGE};
        let depth = |k: (usize, usize, usize)| -> usize {
            if k.0 == Showing::Tabs as usize { 0 } else if k.2 > 0 || k.0 == Showing::Appearance as usize { 2 } else { 1 }
        };
        if self.here != Some(here) {
            let was = self.here.replace(here);
            // What dipped under the finger was the page before's.
            self.dipped = None;
            let back = std::mem::take(&mut self.went_back) || was.is_some_and(|w| depth(here) < depth(w));
            let tabs = Showing::Tabs as usize;
            let rises = [Showing::Workout as usize, Showing::Summary as usize, Showing::Setup as usize, Showing::Imported as usize];
            self.entering = match was {
                // The first page of a start: it fades in.
                None => Enter::Fade(PAGE),
                Some(w) if w.0 == tabs && here.0 == tabs => Enter::Fade(FAST),
                Some(w) if rises.contains(&here.0) || rises.contains(&w.0) => if back { Enter::Fade(PAGE) } else { Enter::Rise },
                Some(_) => Enter::Slide(if back { -1.0 } else { 1.0 }),
            };
            self.enters += 1;
        }
        let id = motion::id("page", self.enters);
        self.motion.scope = self.enters;
        let (dx, dy, e) = match self.entering {
            Enter::Fade(ms) => (0.0, 0.0, self.motion.appear(id, ms)),
            Enter::Rise => {
                let e = self.motion.appear(id, PAGE);
                (0.0, (1.0 - e) * 48.0, e)
            }
            Enter::Slide(dir) => {
                let e = self.motion.appear(id, PAGE);
                (dir * (1.0 - e) * crate::draw::WIDTH / 6.0, 0.0, e)
            }
        };
        self.canvas.move_since(mark, dx, dy, 1.0, (0.0, 0.0), e);
    }

    /// The control under the finger dips to 97% and springs back when let go, with the Kotlin
    /// app's small bounce (`bounceClick`: "press = bounce everywhere"). It is found by where it
    /// is ([`Ui::pressed_control`]), so every page's keys, rows and chips do it with no code of
    /// their own.
    fn dip_pressed(&mut self) {
        use crate::motion::{self, PRESS};
        let key = |r: [f32; 4]| motion::id("press", (r[0] as i32, r[1] as i32, r[2] as i32, r[3] as i32));
        match self.ui.pressed_control() {
            Some(r) => {
                // It starts from rest. (Another control than one still springing back: that one
                // is simply at rest.)
                if self.dipped != Some(r) {
                    self.motion.set(key(r), 1.0);
                }
                self.dipped = Some(r);
                let s = self.motion.spring(key(r), PRESS, 1.0, 0.12);
                self.canvas.scale_within(r, s);
            }
            None => {
                if let Some(r) = self.dipped {
                    let s = self.motion.spring(key(r), 1.0, 0.5, 0.25);
                    if s == 1.0 {
                        self.dipped = None;
                    }
                    self.canvas.scale_within(r, s);
                }
            }
        }
    }

    /// Draw one frame at `now` (ns). Returns when the next is needed.
    pub fn frame(&mut self, now: u64) -> Next {
        let dt = (now.saturating_sub(self.last_ns) as f32 / 1e9).min(0.1);
        self.last_ns = now;
        self.frame_ns.store(now, std::sync::atomic::Ordering::Relaxed);
        let synced = self.sync_step();
        let answered = self.take_replies() || synced;
        // A long press fires inside a frame no input asked for: it counts as input too.
        let (again, caught) = (std::mem::take(&mut self.again), self.ui.caught());
        // Nothing eases under a pinned clock (shots and tests draw pages at rest) or with the
        // phone's animations removed.
        self.motion.begin(now, (self.clock.today.is_none() || self.motion_shot) && !self.still);
        crate::theme::set_palette(self.palette);
        self.photos.pump(&mut self.canvas);
        if let Some(n) = self.photos.cover_note.take() {
            self.notice = Some(n);
        }
        self.ui.marks.clear();
        let tapped = self.ui.tap.is_some();
        self.focus.hit = false;
        self.focus.keyboard_up = self.keyboard_up;
        self.canvas
            .begin(self.px.0, self.px.1, self.insets.0, self.insets.1);
        let showing = self.showing();
        let tabs = showing == Showing::Tabs;
        // Profile's reads, asked when Profile, Settings or a photo shows and something changed.
        let profile_shows = (tabs && self.tab == Tab::Profile) || matches!(showing, Showing::Settings | Showing::Photo | Showing::Compare);
        if profile_shows && self.profile_stale && matches!(self.state, Some(State::Ready { .. })) {
            self.profile_stale = false;
            self.send(Cmd::Profile);
        }
        // The tab bar covers its strip from the frame's start: the page drawn first never takes a
        // tap meant for the bar (Relay Code's "no tap falls through").
        let bottom = if tabs {
            let bar = kit::tabs_area(&self.canvas);
            self.ui.layer = layer::CHROME;
            self.ui.occlude(bar);
            self.ui.layer = layer::CONTENT;
            bar[1]
        } else {
            self.canvas.h - self.canvas.inset_bottom
        };

        let view = [0.0, 0.0, crate::draw::WIDTH, bottom];
        let tab = self.tab as usize;
        let on_workout = showing == Showing::Workout;
        let on_summary = showing == Showing::Summary;
        let on_history = showing == Showing::History;
        let on_session = showing == Showing::Session;
        let on_cpage = showing == Showing::CardioSession;
        let on_coach = showing == Showing::Coach;
        let on_feed = showing == Showing::Feed;
        let on_gear = showing == Showing::Gear;
        let on_lesson = showing == Showing::Lesson;
        let on_lift = showing == Showing::Lift;
        let on_plan = showing == Showing::Plan;
        let on_settings = showing == Showing::Settings;
        let on_appearance = showing == Showing::Appearance;
        let on_photo = matches!(showing, Showing::Photo | Showing::Compare);
        let scroll = if let (true, Some(l)) = (on_lift, &mut self.lift) {
            &mut l.scroll
        } else if let (true, Some(l)) = (on_plan, &mut self.plan) {
            &mut l.scroll
        } else if let (true, Some(l)) = (on_settings, &mut self.settings) {
            &mut l.scroll
        } else if let (true, Some(l)) = (on_appearance, &mut self.appearance) {
            &mut l.scroll
        } else if on_photo {
            &mut self.pscroll
        } else if let (true, Some(h)) = (on_history, &mut self.hist) {
            &mut h.scroll
        } else if let (true, Some(l)) = (on_cpage, &mut self.cpage) {
            &mut l.scroll
        } else if let (true, Some(l)) = (on_session, &mut self.sess) {
            &mut l.scroll
        } else if let (true, Some(l)) = (on_coach, &mut self.coach) {
            &mut l.scroll
        } else if let (true, Some(l)) = (on_feed, &mut self.feed) {
            &mut l.scroll
        } else if let (true, Some(l)) = (on_gear, &mut self.gear) {
            &mut l.scroll
        } else if let (true, Some(l)) = (on_lesson, &mut self.lesson) {
            &mut l.scroll
        } else if on_workout || on_summary {
            &mut self.wscroll
        } else {
            &mut self.scroll[tab]
        };
        let moving = scroll.update(&self.ui, view, dt);
        // Scrolled content never shows through the status bar: once a page has moved, the strip
        // above the inset is covered with the ground after the page is drawn (below).
        let scrolled = scroll.off > 0.5;
        self.canvas.dy = -scroll.off;
        self.sync_skew();
        let now_ms = self.now_ms();
        let mut wout = crate::workout::Out::default();
        self.wk.animate = self.motion.on();
        let held = if (on_workout && (self.wk.dialog.is_some() || self.wk.sheet.is_some()))
            || ((tabs || on_feed) && self.checkin.is_some())
            || ((tabs || on_history || on_feed || on_cpage) && self.clog.is_some())
            || (on_session && self.sess.as_ref().is_some_and(|l| l.sheet.is_some()))
            || (tabs && (self.log_sheet.is_some() || self.pose_sheet.is_some() || self.name_sheet.is_some() || self.shown_sheet.is_some()))
            || (on_settings && self.settings.as_ref().is_some_and(|l| l.sheet.is_some() || l.confirm.is_some()))
            || (on_plan && self.plan.as_ref().is_some_and(|l| l.sheet.is_some()))
        {
            let mut cx = crate::cx!(self);
            Some(kit::hold(&mut cx))
        } else {
            None
        };
        // The summary is a sheet with its own scrim and clip: it reaches the screen's foot, over
        // the gesture bar, as every other sheet does.
        let clip_h = if on_summary { self.canvas.h } else { view[3] };
        self.canvas.push_clip(view[0], view[1], view[2], clip_h);
        let notice = self.notice.clone();
        let mut sent = None;
        let mut pressed = None;
        let mut sum_out = crate::summary::Out::default();
        let mut hist_out = crate::history::Out::default();
        let mut sess_out = crate::session::Out::default();
        let mut cpage_out = crate::cardio_page::Out::default();
        let mut coach_out = crate::coach::Out::default();
        let mut feed_out = crate::notify::Out::default();
        let mut gear_out = crate::gear::Out::default();
        let mut lesson_out = crate::academy::Out::default();
        let mut lift_out = crate::lift::Out::default();
        let mut plan_out = crate::plan::Out::default();
        let plan_data = self.plan_data.clone();
        let mut set_out = crate::settings::Out::default();
        let mut ap_out = crate::appearance::Out::default();
        let mut pv_out = crate::photo_view::Out::default();
        let mut profile_act: Option<crate::profile::Act> = None;
        let phone = self.host.phone();
        // The "Your server" section, once sync was started.
        let server = self.sync.started().then(|| self.sync.view(now_ms));
        let health = self.health.clone();
        let pdata = self.pdata.clone();
        let mut academy_act = None;
        let mut academy_wake = None;
        let coach_data = self.coach_data().cloned();
        let offer = self.offer_checkin();
        let when = self.clock.when(self.last_ns);
        let mut pick = false;
        let mut leave_import = false;
        let mut cardio_act: Option<crate::cardio::Act> = None;
        // What is showing, for the way it comes in ([`Self::enter`]).
        let here = (showing as usize, if showing == Showing::Tabs { tab + 1 } else { 0 }, self.settings.as_ref().and_then(|l| l.sub).map_or(0, |c| c as usize + 1));
        let page_mark = self.canvas.mark();
        let height = {
            let mut cx = crate::cx!(self);
            match (showing, &self.state) {
                (Showing::Unopened, _) => {
                    crate::setup::unopened(&mut cx, self.unopened.as_deref().unwrap_or_default())
                }
                (Showing::Nothing, _) => 0.0,
                (Showing::Lift, _) => match self.lift.as_mut() {
                    Some(l) => crate::lift::page(&mut cx, l, when.today, &when.tz, coach_data.as_ref(), &mut lift_out),
                    None => 0.0,
                },
                (Showing::Settings, _) => match self.settings.as_mut() {
                    Some(l) => {
                        l.connected = server.as_ref().is_some_and(|v| v.connected);
                        l.look = format!("Accent {} · {}", self.look.accent_words(), if self.look.amoled { "AMOLED" } else { "Pearl" });
                        crate::settings::page(&mut cx, pdata.as_ref(), l, phone, health.as_ref(), server.as_ref(), notice.as_deref(), &mut set_out)
                    }
                    None => 0.0,
                },
                (Showing::Appearance, st) => match self.appearance.as_mut() {
                    Some(l) => {
                        let train = match st {
                            Some(State::Ready { train, .. }) => Some(&**train),
                            _ => None,
                        };
                        let pv = crate::appearance::Preview {
                            date: train.map_or("", |t| t.date.as_str()),
                            title: train.map_or("Upper A", |t| t.title.as_str()),
                            key: train.map_or("Start workout", |t| t.key_words),
                            week: train.map(|t| &t.week),
                        };
                        crate::appearance::page(&mut cx, &self.look, l, &pv, &mut ap_out)
                    }
                    None => 0.0,
                },
                (Showing::Photo, _) => {
                    let p = pdata.as_ref().and_then(|d| d.rows.photos.iter().find(|p| Some(p.id) == self.photo_open));
                    crate::photo_view::photo(&mut cx, p, &mut self.photos, bottom, &mut pv_out)
                }
                (Showing::Compare, _) => {
                    let tn = pdata.as_ref().and_then(|d| relay_gym::stats::then_and_now(&d.rows.photos));
                    crate::photo_view::compare(&mut cx, tn.as_ref(), &mut self.compare, &mut self.photos, bottom, &mut pv_out)
                }
                (Showing::History, _) => match self.hist.as_mut() {
                    Some(h) => crate::history::page(&mut cx, h, when.today, &when.tz, &mut hist_out),
                    None => 0.0,
                },
                (Showing::CardioSession, _) => match self.cpage.as_mut() {
                    Some(l) => crate::cardio_page::page(&mut cx, l, when.today, &when.tz, &mut cpage_out),
                    None => 0.0,
                },
                (Showing::Session, _) => match self.sess.as_mut() {
                    Some(l) => crate::session::page(&mut cx, l, when.today, &when.tz, &mut sess_out),
                    None => 0.0,
                },
                (Showing::Coach, _) => match (self.coach.as_mut(), &coach_data) {
                    (Some(l), Some(d)) => crate::coach::page(&mut cx, d, l, &when.tz, &mut coach_out),
                    _ => 0.0,
                },
                (Showing::Feed, Some(State::Ready { train, .. })) => {
                    let groups = crate::notify::groups(train.coach.as_deref(), train.cardio.as_deref(), offer);
                    crate::notify::page(&mut cx, &groups, &mut feed_out)
                }
                (Showing::Plan, _) => match self.plan.as_mut() {
                    Some(l) => crate::plan::page(&mut cx, plan_data.as_ref(), l, &mut plan_out),
                    None => 0.0,
                },
                (Showing::Gear, _) => match (self.gear.as_mut(), &coach_data) {
                    (Some(l), Some(d)) => crate::gear::page(&mut cx, d, l, &when.tz, &mut gear_out),
                    _ => 0.0,
                },
                (Showing::Lesson, Some(State::Ready { train, .. })) => match self.lesson.as_mut() {
                    Some(r) => {
                        let d = crate::academy::Data { reads: train.academy.as_deref(), coach: train.coach.as_deref() };
                        crate::academy::reader(&mut cx, r, d, bottom, &mut lesson_out)
                    }
                    None => 0.0,
                },
                (Showing::Summary, _) => match self.summary.as_mut() {
                    Some(o) => crate::summary::page(&mut cx, o, now_ms, bottom, &mut sum_out),
                    None => 0.0,
                },
                (Showing::Imported, _) => {
                    let (h, done) = match &self.imported {
                        Some(sum) => crate::setup::imported(&mut cx, sum),
                        None => (0.0, false),
                    };
                    if done {
                        leave_import = true;
                    }
                    h
                }
                (Showing::Setup, Some(State::Setup(_))) if !self.setup.week => {
                    let (h, act) = crate::setup::history(&mut cx, &self.setup, notice.as_deref());
                    match act {
                        Some(crate::setup::Act::Bring(b)) => self.setup.bring = b,
                        Some(crate::setup::Act::Continue) if self.setup.bring => {
                            pick = true;
                        }
                        Some(crate::setup::Act::Continue) => {
                            self.setup.week = true;
                            self.notice = None;
                        }
                        _ => {}
                    }
                    h
                }
                (Showing::Setup, Some(State::Setup(s))) => {
                    let (h, act) = crate::setup::page(&mut cx, s, &self.setup, notice.as_deref());
                    match act {
                        Some(crate::setup::Act::Day(i)) => {
                            let mut days = self.setup.days;
                            days[i] = !days[i];
                            // At least one day stays on.
                            if days.iter().any(|d| *d) {
                                self.setup.days = days;
                            }
                        }
                        Some(crate::setup::Act::Build) => {
                            self.setup.building = true;
                            sent = Some(Cmd::Build {
                                days: self.setup.days,
                                seed: self.clock.when(self.last_ns).now,
                            });
                        }
                        _ => {}
                    }
                    h
                }
                (
                    Showing::Workout,
                    Some(State::Ready {
                        workout: Some(w), ..
                    }),
                ) => crate::workout::page(
                    &mut cx,
                    w,
                    &mut self.wk,
                    now_ms,
                    notice.as_deref(),
                    &mut wout,
                ),
                (Showing::Tabs, Some(State::Ready { train, .. })) => match self.tab {
                    Tab::Train => {
                        let waiting = crate::notify::waiting(train.coach.as_deref(), train.feed_seen, offer);
                        let (h, act) = crate::train::page(&mut cx, train, notice.as_deref(), waiting);
                        if let Some(crate::train::Act::Key(k)) = &act {
                            pressed = Some(k.clone());
                        }
                        self.last_act = act;
                        h
                    }
                    Tab::Cardio => {
                        let (h, act) = crate::cardio::page(&mut cx, train.cardio.as_deref(), &mut self.cardio, &when.tz);
                        if let Some(a) = act {
                            cardio_act = Some(a);
                        }
                        h
                    }
                    Tab::Academy => {
                        let d = crate::academy::Data { reads: train.academy.as_deref(), coach: train.coach.as_deref() };
                        let (h, act, wake) = crate::academy::tab(&mut cx, d, &mut self.hub, now);
                        academy_act = act;
                        academy_wake = wake;
                        h
                    }
                    Tab::Profile => {
                        let (h, act) = crate::profile::page(&mut cx, pdata.as_ref(), &mut self.profile, when.today, &mut self.photos, health.as_ref());
                        profile_act = act;
                        h
                    }
                },
                _ => 0.0,
            }
        };
        self.page_in(here, page_mark);
        self.canvas.pop_clip();
        if scrolled && !on_photo && !on_summary && self.canvas.inset_top > 0.0 {
            self.canvas.dy = 0.0;
            let w = crate::draw::WIDTH;
            let top = self.canvas.inset_top;
            self.canvas.rect(0.0, 0.0, w, top, 0.0, crate::theme::ground());
        }
        if let (true, Some(h)) = (on_history, &mut self.hist) {
            h.scroll.max = height - view[3];
        } else if let (true, Some(l)) = (on_cpage, &mut self.cpage) {
            l.scroll.max = height - view[3];
        } else if let (true, Some(l)) = (on_session, &mut self.sess) {
            l.scroll.max = height - view[3];
        } else if let (true, Some(l)) = (on_coach, &mut self.coach) {
            l.scroll.max = height - view[3];
        } else if let (true, Some(l)) = (on_feed, &mut self.feed) {
            l.scroll.max = height - view[3];
        } else if let (true, Some(l)) = (on_gear, &mut self.gear) {
            l.scroll.max = height - view[3];
        } else if let (true, Some(l)) = (on_lesson, &mut self.lesson) {
            l.scroll.max = height - view[3];
        } else if let (true, Some(l)) = (on_lift, &mut self.lift) {
            l.scroll.max = height - view[3];
        } else if let (true, Some(l)) = (on_plan, &mut self.plan) {
            l.scroll.max = height - view[3];
        } else if let (true, Some(l)) = (on_settings, &mut self.settings) {
            l.scroll.max = height - view[3];
        } else if let (true, Some(l)) = (on_appearance, &mut self.appearance) {
            l.scroll.max = height - view[3];
        } else if on_photo {
            self.pscroll.max = height - view[3];
        } else if on_workout || on_summary {
            self.wscroll.max = height - view[3];
        } else {
            self.scroll[tab].max = height - view[3];
        }
        self.canvas.dy = 0.0;
        if on_workout
            && let Some(Some(w)) = match &self.state {
                Some(State::Ready { workout, .. }) => Some(workout),
                _ => None,
            }
        {
            let mut cx = crate::cx!(self);
            if let Some(held) = held {
                kit::release(&mut cx, held);
            }
            let off = self.wscroll.off;
            crate::workout::overlay(&mut cx, w, &mut self.wk, now_ms, off, bottom, &mut wout);
        }
        // The lift's chart sheet over a workout's page.
        if on_session && let Some(l) = self.sess.as_mut() {
            let mut cx = crate::cx!(self);
            if let Some(held) = held {
                kit::release(&mut cx, held);
            }
            crate::session::overlay(&mut cx, l, bottom);
            cx.ui.layer = layer::CONTENT;
        }
        if on_history {
            if let Some(h) = self.hist.as_mut() {
                if let Some(c) = crate::history::typed(h, &self.focus) {
                    hist_out.cmds.push(c);
                }
                // The next page while the list is scrolled; the rows in stay on screen.
                if let Some(c) = h.more(height, view[3]) {
                    hist_out.cmds.push(c);
                }
            }
            for c in hist_out.cmds.drain(..) {
                self.send(c);
            }
            if let Some(id) = hist_out.open {
                self.open_session(id);
            } else if let Some(id) = hist_out.open_cardio {
                self.open_cardio(id);
            } else if hist_out.back {
                self.back();
            }
        }
        if on_cpage {
            if let Some(e) = cpage_out.edit.take() {
                let w = self.clock.when(self.last_ns);
                let data = self.cardio_data().cloned();
                self.clog = Some(crate::cardio_log::Sheet::from_entry(&e, data.as_ref(), w.now, &w.tz));
                self.focus.blur();
            } else if let Some((id, what)) = cpage_out.delete.take() {
                self.send(Cmd::DeleteCardio(id));
                self.snack = Some(Snack { text: format!("Deleted: {what}"), redo: None, undo_cardio: Some(id), undo_profile: None, until_ms: self.now_ms() + SNACK_MS });
                self.back();
            } else if cpage_out.back {
                self.back();
            }
        }
        if on_session {
            for c in sess_out.cmds.drain(..) {
                self.send(c);
            }
            if let Some(id) = sess_out.lift.take() {
                self.open_lift(&id);
            } else if sess_out.back {
                self.back();
            }
        }
        if tabs {
            match self.last_act.clone() {
                Some(crate::train::Act::Open(id)) => {
                    self.last_act = None;
                    self.open_session(id);
                }
                Some(crate::train::Act::History) => {
                    self.last_act = None;
                    self.open_history();
                }
                Some(crate::train::Act::Feed) => {
                    self.last_act = None;
                    self.open_feed();
                }
                Some(crate::train::Act::LogCardio) => {
                    self.last_act = None;
                    self.open_log(true);
                }
                Some(crate::train::Act::OpenCardio(id)) => {
                    self.last_act = None;
                    self.open_cardio(id);
                }
                Some(crate::train::Act::Plan(key)) => {
                    self.last_act = None;
                    self.open_plan(&key);
                }
                Some(crate::train::Act::Reading(slot)) => {
                    self.last_act = None;
                    self.shown_sheet = Some(slot);
                }
                _ => {}
            }
        }
        match cardio_act.take() {
            Some(crate::cardio::Act::Log(p)) => {
                let w = self.clock.when(self.last_ns);
                let data = self.cardio_data().cloned();
                self.clog = Some(crate::cardio_log::Sheet::new(data.as_ref(), p.as_deref(), w.now, &w.tz));
                self.focus.blur();
            }
            Some(crate::cardio::Act::Open(id)) => self.open_cardio(id),
            Some(crate::cardio::Act::Idea(kind, min)) => {
                let w = self.clock.when(self.last_ns);
                let data = self.cardio_data().cloned();
                self.clog = Some(crate::cardio_log::Sheet::idea(data.as_ref(), kind, min, w.now, &w.tz));
                self.focus.blur();
            }
            Some(crate::cardio::Act::History) => {
                self.open_history();
                if let Some(h) = &mut self.hist {
                    h.kind = relay_gym::avex::HistoryKind::Cardio;
                    let c = h.fresh();
                    self.send(c);
                }
            }
            None => {}
        }
        // The cardio log sheet, over the tabs or History, to the screen's foot.
        if (tabs || on_history || on_feed || on_cpage) && self.clog.is_some() {
            let mut cx = crate::cx!(self);
            if let Some(held) = held {
                kit::release(&mut cx, held);
            }
            let foot = cx.c.h - cx.c.inset_bottom;
            let mut s = self.clog.take().unwrap_or_else(|| unreachable!());
            let act = crate::cardio_log::sheet(&mut cx, &mut s, when.today, foot);
            self.clog = Some(s);
            match act {
                Some(crate::cardio_log::Act::Save) => self.save_log(),
                Some(crate::cardio_log::Act::Delete(id)) => self.delete_log(id),
                Some(crate::cardio_log::Act::Close) => {
                    self.clog = None;
                    self.focus.blur();
                }
                None => {}
            }
        }
        let mut next_at: Option<u64> = academy_wake;
        // A sync due later (a quiet five seconds after an edit, a finish, a retry): a frame then.
        if let Some(at) = self.sync.wake_at() {
            let at = now + ((at - now_ms).max(0) as u64) * 1_000_000;
            next_at = Some(next_at.map_or(at, |n: u64| n.min(at)));
        }
        if on_feed {
            match feed_out.act.take() {
                Some(crate::notify::Act::Checkin) => self.open_checkin(),
                Some(crate::notify::Act::Coach) => self.open_coach(),
                Some(crate::notify::Act::Gear) => self.open_gear(),
                Some(crate::notify::Act::Undo(id)) => self.send(Cmd::UndoChange(id)),
                Some(crate::notify::Act::Cardio) => {
                    self.feed = None;
                    self.page = Page::Tabs;
                    self.tab = Tab::Cardio;
                    self.ui.reset();
                }
                // The log sheet over the feed, against the planned session the row is.
                Some(crate::notify::Act::LogPlanned(uid)) => {
                    let w = self.clock.when(self.last_ns);
                    let data = self.cardio_data().cloned();
                    let plan = data.as_ref().and_then(|d| d.week.planned.iter().find(|p| p.uid == uid));
                    self.clog = Some(crate::cardio_log::Sheet::new(data.as_ref(), plan, w.now, &w.tz));
                    self.focus.blur();
                }
                Some(crate::notify::Act::OpenCardio(id)) => self.open_cardio(id),
                None if feed_out.back => {
                    self.back();
                }
                None => {}
            }
        }
        if on_coach {
            for c in coach_out.cmds.drain(..) {
                self.send(c);
            }
            if let Some(id) = coach_out.lesson.take() {
                self.open_lesson(&id, crate::academy::From::Coach);
            } else if coach_out.back {
                self.back();
            }
        }
        if on_gear {
            for c in gear_out.cmds.drain(..) {
                self.send(c);
            }
            // A pair removed: said, with Undo (adding it puts it back).
            if let Some(lb) = gear_out.removed.take() {
                self.send(Cmd::RemovePair(lb));
                let text = format!("Removed the {} lb pair", relay_gym::units::trim_decimal(lb));
                self.snack = Some(Snack { text, redo: None, undo_cardio: None, undo_profile: Some(crate::profile::Undo::Pair(lb)), until_ms: now_ms + SNACK_MS });
            }
            if let Some(id) = gear_out.lesson.take() {
                self.open_lesson(&id, crate::academy::From::Gear);
            } else if gear_out.back {
                self.back();
            }
        }
        if on_appearance {
            if let Some(l) = ap_out.set.take() {
                self.set_look(l, ap_out.live);
            }
            if ap_out.back {
                self.back();
            }
        }
        // A hue drag's look is kept once the finger lifts.
        if self.look_unsaved && !self.ui.busy() {
            self.look_unsaved = false;
            self.send(Cmd::Look(Some(self.look.clone())));
        }
        if on_plan {
            // Its sheet, over the page, to the screen's foot.
            if let (Some(mut l), Some(d)) = (self.plan.take(), plan_data.as_ref()) {
                let mut cx = crate::cx!(self);
                if let Some(held) = held {
                    kit::release(&mut cx, held);
                }
                let foot = cx.c.h - cx.c.inset_bottom;
                crate::plan::sheet(&mut cx, d, &mut l, foot, &mut plan_out);
                cx.ui.layer = layer::CONTENT;
                self.plan = Some(l);
            }
            for c in plan_out.cmds.drain(..) {
                self.send(c);
            }
            // A lift taken out of its day: said, with Undo.
            if let Some((slot, text)) = plan_out.removed.take() {
                self.send(Cmd::PlanRemove(slot.clone()));
                self.snack = Some(Snack { text, redo: None, undo_cardio: None, undo_profile: Some(crate::profile::Undo::Slot(slot)), until_ms: now_ms + SNACK_MS });
            }
            if plan_out.back {
                self.back();
            }
        }
        if on_lift {
            if let Some(id) = lift_out.lesson.take() {
                self.open_lesson(&id, crate::academy::From::Academy);
            } else if lift_out.back {
                self.back();
            }
        }
        if on_settings {
            // Its sheet or confirm, over the page, to the screen's foot.
            if let (Some(mut l), Some(d)) = (self.settings.take(), pdata.as_ref()) {
                let mut cx = crate::cx!(self);
                if let Some(held) = held {
                    kit::release(&mut cx, held);
                }
                let foot = cx.c.h - cx.c.inset_bottom;
                if l.confirm.is_some() {
                    crate::settings::confirm(&mut cx, d, &mut l, foot, &mut set_out);
                } else if l.sheet.is_some() {
                    crate::settings::sheet(&mut cx, d, &mut l, &mut self.typed, foot, &mut set_out);
                }
                cx.ui.layer = layer::CONTENT;
                self.settings = Some(l);
            }
            for c in set_out.cmds.drain(..) {
                self.send(c);
            }
            if let Some((days, goal, exp, minutes)) = set_out.rebuild.take() {
                let seed = self.now_ms();
                self.send(Cmd::Rebuild(days, goal, exp, minutes, seed));
            }
            if let Some(which) = set_out.system {
                self.host.open_system(which);
            }
            match set_out.health {
                Some(true) => self.host.ask_health(),
                Some(false) => self.host.open_health(),
                None => {}
            }
            if let Some(act) = set_out.sync.take() {
                use crate::settings::SyncAct;
                match act {
                    SyncAct::Connect => self.sync.connect_now(),
                    SyncAct::SyncNow => self.sync.sync_now(now_ms),
                    SyncAct::Disconnect => self.sync.disconnect(),
                    SyncAct::Keep => self.sync.answer(true, now_ms),
                    SyncAct::Take => self.sync.answer(false, now_ms),
                }
                self.sync_step();
            }
            if set_out.import {
                self.import_replaces = self.sync.on();
                if self.host.pick_backup() {
                    self.import_from_settings = true;
                } else {
                    self.notice = Some(NO_PICKER.into());
                }
            }
            if let Some((id, a, b)) = set_out.holiday_removed.take() {
                self.send(Cmd::RemoveHoliday(id));
                let words = format!("Holiday removed: {}", crate::settings::range_words(a, b, self.clock.when(self.last_ns).today));
                self.snack = Some(Snack { text: words, redo: None, undo_cardio: None, undo_profile: Some(crate::profile::Undo::Holiday(a, b)), until_ms: now_ms + SNACK_MS });
            }
            if let Some((g, undo, words)) = set_out.reset.take() {
                self.send(Cmd::ResetSettings(g));
                self.snack = Some(Snack { text: words, redo: None, undo_cardio: None, undo_profile: Some(crate::profile::Undo::Settings(undo)), until_ms: now_ms + SNACK_MS });
            }
            if let Some(k) = set_out.export.take() {
                self.send(Cmd::Export(k));
            }
            // The snackbar comes with the store's answer (`Said::Cleared`); a refusal is a notice.
            if let Some((k, _)) = set_out.clear.take() {
                self.send(Cmd::ClearData(k));
            }
            if set_out.erase {
                // Off the server first, so no sync runs against the store being erased; its copy
                // stays as it is.
                if self.sync.on() {
                    self.sync.disconnect();
                    self.sync_step();
                }
                self.send(Cmd::EraseAll);
            }
            if set_out.appearance {
                self.open_appearance();
            } else if set_out.gear {
                self.open_gear();
            } else if set_out.back {
                self.back();
            }
        }
        if on_photo {
            if let Some(id) = pv_out.delete {
                self.send(Cmd::DeletePhoto(id));
                self.snack = Some(Snack {
                    text: "Photo deleted".into(),
                    redo: None,
                    undo_cardio: None,
                    undo_profile: Some(crate::profile::Undo::Photo(id)),
                    until_ms: now_ms + SNACK_MS,
                });
                self.back();
            } else if pv_out.back {
                self.back();
            }
        }
        match profile_act.take() {
            Some(crate::profile::Act::Gear) => self.open_gear(),
            Some(crate::profile::Act::Settings) => self.open_settings(),
            Some(crate::profile::Act::Session(id)) => self.open_session(id),
            Some(crate::profile::Act::Cardio(id)) => self.open_cardio(id),
            Some(crate::profile::Act::Lift(id)) => self.open_lift(&id),
            Some(crate::profile::Act::Log) => {
                self.log_sheet = Some(crate::profile::LogSheet::default());
                self.focus.blur();
            }
            Some(crate::profile::Act::DeleteWeight(d, lb)) => {
                self.send(Cmd::DeleteWeight(d));
                self.snack = Some(Snack {
                    text: format!("Deleted: {} lb on {} {}", relay_gym::units::trim_decimal(lb), d.day(), today::MONTHS[d.month() as usize - 1]),
                    redo: None,
                    undo_cardio: None,
                    undo_profile: Some(crate::profile::Undo::Weight(d, lb)),
                    until_ms: now_ms + SNACK_MS,
                });
            }
            Some(crate::profile::Act::Photo(take)) => self.pose_sheet = Some(take),
            Some(crate::profile::Act::Name) => {
                self.typed.clear();
                self.name_sheet = Some(crate::settings::Local { sheet: Some(crate::settings::Sheet::Name), ..Default::default() });
            }
            Some(crate::profile::Act::Cover) => {
                self.cover_pick = self.host.pick_photo();
                if !self.cover_pick {
                    self.snack = Some(Snack { text: "There is no photo picker here.".into(), redo: None, undo_cardio: None, undo_profile: None, until_ms: now_ms + SNACK_MS });
                }
            }
            Some(crate::profile::Act::OpenPhoto(id)) => {
                self.photo_open = Some(id);
                self.page = Page::Photo;
                self.pscroll = Scroll::default();
                self.ui.reset();
            }
            Some(crate::profile::Act::Compare) => {
                self.compare = crate::photo_view::Compare::default();
                self.page = Page::Compare;
                self.pscroll = Scroll::default();
                self.ui.reset();
            }
            None => {}
        }
        // Body's Log sheet and the pose sheet, over Profile.
        if tabs && self.log_sheet.is_some() {
            let mut cx = crate::cx!(self);
            if let Some(held) = held {
                kit::release(&mut cx, held);
            }
            let foot = cx.c.h - cx.c.inset_bottom;
            let mut sh = self.log_sheet.take().unwrap_or_default();
            let act = crate::profile::log_sheet(&mut cx, &mut sh, foot);
            cx.ui.layer = layer::CONTENT;
            self.log_sheet = Some(sh);
            match act {
                Some(crate::profile::LogAct::Save(w, f, waist)) => {
                    self.log_sheet = None;
                    let day = when.today;
                    if let Some(w) = w {
                        self.send(Cmd::LogWeight(day, w));
                    }
                    if let Some(f) = f {
                        self.send(Cmd::LogMetric("body_fat".into(), day, f));
                    }
                    if let Some(c) = waist {
                        self.send(Cmd::LogMetric("waist".into(), day, (c * 10.0).round() / 10.0));
                    }
                }
                Some(crate::profile::LogAct::Close) => {
                    self.log_sheet = None;
                    self.focus.blur();
                }
                None => {}
            }
        }
        if tabs && let Some(take) = self.pose_sheet {
            let mut cx = crate::cx!(self);
            if let Some(held) = held {
                kit::release(&mut cx, held);
            }
            let foot = cx.c.h - cx.c.inset_bottom;
            let act = crate::profile::pose_sheet(&mut cx, take, foot);
            cx.ui.layer = layer::CONTENT;
            match act {
                Some(crate::profile::PoseAct::Pick(pose)) => {
                    self.pose_sheet = None;
                    self.photo_pose = Some(pose.unwrap_or_default().to_string());
                    let opened = if take { self.host.take_photo() } else { self.host.pick_photo() };
                    if !opened {
                        self.photo_pose = None;
                        self.snack = Some(Snack {
                            text: if take { "There is no camera here.".into() } else { "There is no photo picker here.".into() },
                            redo: None,
                            undo_cardio: None,
                            undo_profile: None,
                            until_ms: now_ms + SNACK_MS,
                        });
                    }
                }
                Some(crate::profile::PoseAct::Close) => self.pose_sheet = None,
                None => {}
            }
        }
        // What a reading of Train shows: the list, over Train.
        if tabs && let Some(slot) = self.shown_sheet {
            let shown = match &self.state {
                Some(State::Ready { train, .. }) => Some(train.shown),
                _ => None,
            };
            let mut cx = crate::cx!(self);
            if let Some(held) = held {
                kit::release(&mut cx, held);
            }
            let foot = cx.c.h - cx.c.inset_bottom;
            let (picked, out) = match shown {
                Some(p) => crate::train::shown_sheet(&mut cx, p, slot, foot),
                None => (None, true),
            };
            cx.ui.layer = layer::CONTENT;
            if let (Some(k), Some(p)) = (picked, shown) {
                self.shown_sheet = None;
                let to = crate::today::Shown::picked(p, slot, k);
                if to != p {
                    self.send(Cmd::Shown(to));
                }
            } else if out {
                self.shown_sheet = None;
            }
        }
        // The name's sheet over Profile: Settings' own, with its Save.
        if tabs && let (Some(mut l), Some(d)) = (self.name_sheet.take(), pdata.as_ref()) {
            let mut cx = crate::cx!(self);
            if let Some(held) = held {
                kit::release(&mut cx, held);
            }
            let foot = cx.c.h - cx.c.inset_bottom;
            let mut o = crate::settings::Out::default();
            crate::settings::sheet(&mut cx, d, &mut l, &mut self.typed, foot, &mut o);
            cx.ui.layer = layer::CONTENT;
            if l.sheet.is_some() {
                self.name_sheet = Some(l);
            }
            for c in o.cmds {
                // The store refuses a name of spaces or past 40 letters; said here, where it was typed.
                if let Cmd::Setting(relay_gym::avex::SettingEdit::Name(n)) = &c
                    && !(1..=40).contains(&n.trim().chars().count())
                {
                    self.snack = Some(Snack { text: "A name is 1 to 40 letters.".into(), redo: None, undo_cardio: None, undo_profile: None, until_ms: now_ms + SNACK_MS });
                    continue;
                }
                self.send(c);
            }
        }
        if let Some(crate::academy::Act::Open(id)) = academy_act {
            self.open_lesson(id, crate::academy::From::Academy);
        }
        if on_lesson {
            for c in lesson_out.cmds.drain(..) {
                self.send(c);
            }
            if let Some(id) = lesson_out.open {
                let from = self.lesson.as_ref().map_or(crate::academy::From::Academy, |r| r.from);
                self.open_lesson(id, from);
            } else if lesson_out.back {
                self.back();
            }
        }
        // The check-in sheet, over the feed (and over Train, where a test or a script opens it).
        if (tabs || on_feed) && self.checkin.is_some() {
            let mut cx = crate::cx!(self);
            if let Some(held) = held {
                kit::release(&mut cx, held);
            }
            let mut s = self.checkin.take().unwrap_or_default();
            // Over the tab bar too, to the screen's foot.
            let foot = cx.c.h - cx.c.inset_bottom;
            let act = crate::checkin::sheet(&mut cx, &mut s, foot);
            self.checkin = Some(s);
            match act {
                Some(crate::checkin::Act::Ask(c)) => self.send(c),
                Some(crate::checkin::Act::Later) => {
                    self.checkin = None;
                    self.checkin_later = Some(when.today);
                    self.focus.blur();
                }
                Some(crate::checkin::Act::Save) => {
                    if let Some(s) = &mut self.checkin {
                        match s.weight_lb() {
                            Ok(w) => {
                                let input = s.input();
                                self.checkin = None;
                                self.focus.blur();
                                self.send(Cmd::Checkin(input, w));
                            }
                            Err(e) => s.error = Some(e),
                        }
                    }
                }
                None => {}
            }
        }
        // A sheet or dialog the page drew last frame and not this one leaves with its own motion,
        // whatever closed it (its pages only stop drawing it).
        if self.canvas.exits(|name, ms| self.motion.since(crate::motion::id("exit", name), ms)) {
            self.again = true;
        }
        // The coach's snackbar, over Train, the feed and the Coach page.
        if (tabs || on_feed || on_coach || on_history || on_gear || (on_plan && self.plan.as_ref().is_some_and(|l| l.sheet.is_none())) || (on_settings && self.settings.as_ref().is_some_and(|l| l.confirm.is_none() && l.sheet.is_none()))) && self.clog.is_none() && self.log_sheet.is_none() && self.pose_sheet.is_none() && self.name_sheet.is_none() && self.shown_sheet.is_none() && let Some(sn) = self.snack.clone() {
            if now_ms >= sn.until_ms {
                self.snack = None;
            } else {
                let mut cx = crate::cx!(self);
                let mark = cx.c.mark();
                // Gone (its time up, or its key tapped), it fades out where it stood.
                cx.c.region("snack", crate::draw::Exit::Fade { scrim: crate::draw::Rgba::CLEAR });
                let hit = snackbar(&mut cx, &sn, bottom);
                cx.c.region_end("snack");
                // It rises into place as it fades in (Kotlin's snackbar host).
                let e = cx.m.appear(crate::motion::id("snack", &sn.text), crate::motion::STANDARD);
                cx.c.move_since(mark, 0.0, (1.0 - e) * 16.0, 1.0, (0.0, 0.0), e);
                if let Some(c) = hit {
                    self.snack = None;
                    self.send(c);
                }
                let at = now.saturating_add(((sn.until_ms - now_ms).max(1) as u64).saturating_mul(1_000_000));
                next_at = Some(next_at.map_or(at, |n: u64| n.min(at)));
            }
        }
        if on_summary {
            for c in sum_out.cmds.drain(..) {
                self.send(c);
            }
            if sum_out.done {
                self.summary = None;
                self.page = Page::Tabs;
                self.tab = Tab::Train;
                self.scroll[Tab::Train as usize] = Scroll::default();
                self.ui.reset();
            } else if let Some(o) = &self.summary
                && let Some(at) = crate::summary::next_change(o, now_ms)
            {
                next_at = Some(now + ((at - now_ms).max(1) as u64) * 1_000_000);
            }
        }
        if on_workout {
            if let Some(url) = wout.link.take() {
                self.host.open_link(&url);
            }
            for c in wout.cmds.drain(..) {
                self.send(c);
            }
            if let Some(n) = wout.notice.take() {
                self.notice = Some(n);
            }
            if wout.leave {
                self.page = Page::Tabs;
                self.tab = Tab::Train;
                self.ui.reset();
            }
            if let Some(at) = crate::workout::next_change(&self.wk, now_ms) {
                next_at = Some(
                    now.saturating_add(((at - now_ms).max(1) as u64).saturating_mul(1_000_000)),
                );
            }
            // A finger resting on LOG SET or the lift's name: wake when the hold is long enough.
            for k in [self.wk.log_key, self.wk.name_key].into_iter().flatten() {
                let Some(((px, py), d)) = self.ui.resting(crate::clock::now_ns()) else {
                    continue;
                };
                let y = py + self.wscroll.off;
                if !self.wk.held
                    && px >= k[0]
                    && px < k[0] + k[2]
                    && y >= k[1]
                    && y < k[1] + k[3]
                    && d < crate::workout::HOLD_NS
                {
                    let at = now + (crate::workout::HOLD_NS - d);
                    next_at = Some(next_at.map_or(at, |n: u64| n.min(at)));
                }
            }
        }
        if let Some(cmd) = sent {
            self.send(cmd);
        }
        if pick {
            self.setup.importing = true;
            self.setup.step = None;
            self.notice = None;
            if !self.host.pick_backup() {
                self.setup.importing = false;
                self.notice = Some(NO_PICKER.into());
            }
        }
        if leave_import {
            self.imported = None;
            self.page = Page::Tabs;
            self.tab = Tab::Train;
            self.scroll[Tab::Train as usize] = Scroll::default();
            self.ui.reset();
        }
        if let Some(k) = pressed {
            self.key(k);
        }

        // A tap that reached no field, or an Enter no page took, ends typing; then the keyboard is
        // shown or hidden as the frame asked.
        if (tapped && !self.focus.hit)
            || self.focus.enter
            || (self.focus.id.is_some() && !on_workout && !on_history && !on_gear && self.checkin.is_none() && self.clog.is_none() && self.log_sheet.is_none() && self.name_sheet.is_none() && !on_settings && !on_appearance)
        {
            self.focus.blur();
        }
        if let Some(show) = self.focus.ask.take() {
            self.host.keyboard(show, &self.focus.text, self.focus.kind);
        }
        // A field that just took the keyboard (or whose keyboard just grew) is scrolled above it,
        // with the key under it ([`kit::Focus::rect`]).
        let mut revealed = false;
        if on_workout
            && self.focus.reveal
            && let Some(r) = self.focus.rect
        {
            self.focus.reveal = false;
            let foot = self.canvas.h - self.canvas.inset_bottom;
            let off = reveal(r, self.wscroll.off, self.canvas.inset_top, foot);
            if (off - self.wscroll.off).abs() > 0.5 {
                self.wscroll.off = off;
                revealed = true;
            }
        }
        let pending_reveal = on_workout && self.focus.reveal && self.focus.id.is_some();
        let mut switched = self.showing() != showing;
        if tabs && self.checkin.is_none() && self.clog.is_none() && self.log_sheet.is_none() && self.pose_sheet.is_none() && self.name_sheet.is_none() && self.shown_sheet.is_none() {
            let fresh = match &self.state {
                Some(State::Ready { train, .. }) => crate::academy::badge(crate::academy::Data { reads: train.academy.as_deref(), coach: train.coach.as_deref() }),
                _ => 0,
            };
            let mut cx = crate::cx!(self);
            let hit = kit::tabs(&mut cx, tab);
            kit::tab_badge(&mut cx, Tab::Academy as usize, fresh);
            if let Some(i) = hit {
                self.tab = Tab::ALL[i];
                self.ui.reset();
            }
            switched |= self.tab as usize != tab;
        }
        let held = !caught && self.ui.caught();
        self.dip_pressed();
        if switched {
            self.ui.reset();
        }
        self.canvas.finish();
        self.ui.end_frame();
        let easing = self.motion.end();
        self.update_shell();
        if let Some(at) = self.play_cues(now) {
            next_at = Some(next_at.map_or(at, |n: u64| n.min(at)));
        }
        if switched || moving || answered || again || held || easing || revealed || pending_reveal || self.canvas.take_late() {
            Next::Now
        } else if let Some(at) = next_at {
            Next::At(at)
        } else {
            Next::OnInput
        }
    }
}

/// The scroll that puts the content rectangle `r` (with the key under it) between the top inset
/// and the view's foot (the keyboard's top while it shows), 12 units clear; `off` unchanged when it
/// already is.
pub fn reveal(r: [f32; 4], off: f32, top: f32, foot: f32) -> f32 {
    let margin = 12.0;
    let (y0, y1) = (r[1] - off, r[1] + r[3] - off);
    if y1 > foot - margin {
        off + (y1 - (foot - margin))
    } else if y0 < top + margin {
        (off - (top + margin - y0)).max(0.0)
    } else {
        off
    }
}

/// The coach's snackbar at the foot of the page: its words, and "Put back" when the change can be.
/// Returns the command its key asked for.
fn snackbar(cx: &mut kit::Ctx, s: &Snack, bottom: f32) -> Option<Cmd> {
    use crate::draw::WIDTH;
    let ts = t::ty::b_m().size_to(14.0);
    let key = if s.undo_cardio.is_some() || s.undo_profile.is_some() { "Undo" } else { "Put back" };
    let ks = t::ty::lab_l().color(t::accent()).right();
    let kw = if s.redo.is_some() || s.undo_cardio.is_some() || s.undo_profile.is_some() { cx.c.measure(&key.to_uppercase(), ks) + 32.0 } else { 0.0 };
    let tw = WIDTH - 56.0 - kw;
    let lines = cx.c.wrap(&s.text, tw, ts, 2).len().max(1) as f32;
    let h = 24.0 + lines * ts.lh();
    let y = bottom - 12.0 - h;
    kit::above(cx, layer::POPUP, [12.0, y, WIDTH - 24.0, h]);
    cx.c.rect(12.0, y, WIDTH - 24.0, h, 4.0, t::tile2());
    cx.c.para(&s.text, 28.0, y + 12.0, tw, ts, 2);
    let mut out = None;
    if let Some(u) = &s.undo_profile {
        cx.c.text(&key.to_uppercase(), WIDTH - 28.0, y + (h - ks.lh()) / 2.0, ks);
        cx.mark("undo", WIDTH - 12.0 - kw, y, kw, h);
        if cx.tap(WIDTH - 12.0 - kw, y, kw, h) {
            out = Some(match u {
                crate::profile::Undo::Weight(d, lb) => Cmd::LogWeight(*d, *lb),
                crate::profile::Undo::Photo(id) => Cmd::RestorePhoto(*id),
                crate::profile::Undo::Settings(list) => Cmd::Settings(list.clone()),
                crate::profile::Undo::Holiday(a, b) => Cmd::AddHoliday(*a, *b),
                crate::profile::Undo::Pair(lb) => Cmd::AddPair(*lb),
                crate::profile::Undo::Slot(slot) => Cmd::PlanPutBack(slot.clone()),
            });
        }
    }
    if let Some(id) = s.undo_cardio {
        cx.c.text(&key.to_uppercase(), WIDTH - 28.0, y + (h - ks.lh()) / 2.0, ks);
        cx.mark("undo-cardio", WIDTH - 12.0 - kw, y, kw, h);
        if cx.tap(WIDTH - 12.0 - kw, y, kw, h) {
            out = Some(Cmd::RestoreCardio(id));
        }
    }
    if let Some(id) = s.redo {
        cx.c.text(&key.to_uppercase(), WIDTH - 28.0, y + (h - ks.lh()) / 2.0, ks);
        cx.mark("put-back", WIDTH - 12.0 - kw, y, kw, h);
        if cx.tap(WIDTH - 12.0 - kw, y, kw, h) {
            out = Some(Cmd::RedoChange(id));
        }
    }
    cx.ui.layer = layer::CONTENT;
    out
}

/// How the page showing comes in ([`App::page_in`]).
#[derive(Clone, Copy, Debug, PartialEq)]
enum Enter {
    /// In place, over this many ms.
    Fade(u32),
    /// From this side: 1 the right (opened), -1 the left (back).
    Slide(f32),
    /// From a little below (the workout, its summary, the first run).
    Rise,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
enum Showing {
    CardioSession,
    Lift,
    Settings,
    Appearance,
    Photo,
    Compare,
    Lesson,
    Coach,
    Feed,
    Gear,
    Plan,
    Summary,
    Imported,
    History,
    Session,
    Unopened,
    Nothing,
    Setup,
    Tabs,
    Workout,
}
