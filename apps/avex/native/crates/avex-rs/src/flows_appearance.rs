//! Appearance driven by taps and keys (Relay design 52, "ap"): a preset, the theme and Monochrome
//! kept in the store's local settings and in force on the next start, the ink each preset takes,
//! an icon picked handed to the shell with Match accent to icon, the hex field, and Back. A real
//! store on disk behind the real worker; the host only records the icon (the alias swap itself is
//! Android's, `LauncherIcons.java`, and cannot run here).

use std::path::PathBuf;
use std::sync::{Arc, Mutex};
use std::time::Duration;

use jiff::civil::{Date, date};
use relay_gym::avex::Avex;

use crate::app::{App, Clock, Host, Page};
use crate::appearance::{self as ap, Look};
use crate::draw::Rgba;
use crate::store::{Link, Source};
use crate::theme as t;
use crate::ui::{Phase, Touch};

#[derive(Default)]
struct Rec {
    icons: Mutex<Vec<String>>,
}
impl Host for Rec {
    fn log(&self, _: &str) {}
    fn set_icon(&self, alias: &str) {
        self.icons.lock().unwrap().push(alias.to_string());
    }
}

const SAT: Date = date(2026, 11, 28);
const LIMIT: Duration = Duration::from_secs(30);

struct Disk(PathBuf);
impl Disk {
    fn new(name: &str) -> Disk {
        let dir = std::env::temp_dir().join(format!("avex-look-{name}-{}", std::process::id()));
        let _ = std::fs::remove_dir_all(&dir);
        std::fs::create_dir_all(&dir).unwrap();
        let mut a = Avex::open(&dir.join("avex.db")).unwrap();
        crate::seed::coach_demo(&mut a, SAT, &jiff::tz::TimeZone::UTC, 48, 7).unwrap();
        Disk(dir)
    }
    fn setting(&self, k: &str) -> Option<String> {
        Avex::open(&self.0.join("avex.db")).unwrap().setting(k).unwrap()
    }
}
impl Drop for Disk {
    fn drop(&mut self) {
        let _ = std::fs::remove_dir_all(&self.0);
    }
}

struct T {
    a: App,
    rec: Arc<Rec>,
    now: u64,
}

impl T {
    fn on(d: &Disk) -> T {
        let rec = Arc::new(Rec::default());
        let mut a = App::new(rec.clone(), 0, Link::spawn(Source::Dir(d.0.clone())), Clock::pinned(SAT));
        a.resize(780.0, 1736.0, 0.0, 0.0);
        assert!(a.settle_store(LIMIT));
        let mut t = T { a, rec, now: 16_000_000 };
        t.frame();
        t.frame();
        t
    }
    fn open(&mut self) {
        self.a.open_settings();
        self.a.open_appearance();
        self.frame();
        self.frame();
        assert_eq!(self.a.page, Page::Appearance);
    }
    fn frame(&mut self) {
        assert!(self.a.settle_store(LIMIT));
        crate::clock::pin(self.now);
        self.a.frame(self.now);
        self.now += 16_000_000;
        assert!(self.a.settle_store(LIMIT));
    }
    fn touch(&mut self, phase: Phase, x: f32, y: f32) {
        crate::clock::pin(self.now);
        self.a.touch(Touch { id: 1, phase, x: x * 2.0, y: y * 2.0, t_ns: self.now });
        self.now += 20_000_000;
    }
    fn rect(&self, name: &str) -> Option<[f32; 4]> {
        self.a.ui.marks.iter().find(|m| m.0 == name).map(|m| m.1)
    }
    /// A real tap at the middle of the named control, scrolled to when below the fold.
    fn tap(&mut self, name: &str) {
        self.a.wheel(-100_000.0);
        self.frame();
        let mut r = self.rect(name).unwrap_or_else(|| panic!("no {name}"));
        for _ in 0..30 {
            if r[1] + r[3] / 2.0 < 780.0 {
                break;
            }
            self.a.wheel(300.0);
            self.frame();
            r = self.rect(name).unwrap();
        }
        let (x, y) = (r[0] + r[2] / 2.0, r[1] + r[3] / 2.0);
        self.touch(Phase::Down, x, y);
        self.touch(Phase::Up, x, y);
        self.frame();
        self.frame();
    }
}

#[test]
fn a_preset_the_theme_and_monochrome_are_kept_locally_and_in_force_on_the_next_start() {
    let d = Disk::new("kept");
    {
        let mut t = T::on(&d);
        assert_eq!((t::accent(), t::ground()), (t::RED, Rgba::hex(0x110F0C)), "nothing kept: Red on Pearl");
        t.open();
        t.tap("accent:copper");
        assert_eq!(t.a.look.hex, "#8B5A35");
        assert_eq!((t::accent(), t::on_accent()), (Rgba::hex(0x8B5A35), Rgba::WHITE), "copper takes white ink");
        t.tap("theme:amoled");
        assert_eq!(t::ground(), Rgba::hex(0x000000));
        assert_eq!(d.setting(ap::KEY_ACCENT).as_deref(), Some("#8B5A35"));
        assert_eq!(d.setting(ap::KEY_AMOLED).as_deref(), Some("true"));
        for k in ap::KEYS {
            assert!(!relay_gym::avex::sync::is_synced_setting(k), "{k} stays on this phone");
        }
        t.tap("accent:ember");
        assert_eq!(t::on_accent(), t::ON_ACCENT_DARK, "ember takes dark ink");
        t.tap("monochrome");
        assert_eq!(t::accent(), t::INK, "the accent off everywhere");
        assert_eq!(d.setting(ap::KEY_ENABLED).as_deref(), Some("false"));
        assert!(t.a.back());
        assert_eq!(t.a.page, Page::Settings, "Back goes to Settings");
        assert!(t.a.back());
        assert_eq!(t.a.page, Page::Tabs);
    }
    t::set_palette(t::Palette::default());
    let mut t = T::on(&d);
    assert_eq!(t.a.look, Look { hex: "#D4761F".into(), mono: true, amoled: true, icon: String::new(), from_icon: false });
    assert_eq!((t::accent(), t::ground()), (t::INK, Rgba::hex(0x000000)), "in force from the first frames");
    t.open();
    t.tap("monochrome");
    assert_eq!(t::accent(), Rgba::hex(0xD4761F), "the pick comes back");
    t::set_palette(t::Palette::default());
}

#[test]
fn an_icon_goes_to_the_shell_and_matching_takes_its_colour() {
    let d = Disk::new("icon");
    let mut t = T::on(&d);
    t.open();
    assert!(t.rec.icons.lock().unwrap().is_empty(), "nothing asked of the shell for the shipped icon");
    t.tap("icon:NebulaTeal");
    assert_eq!(*t.rec.icons.lock().unwrap(), ["NebulaTeal"]);
    assert_eq!(d.setting(ap::KEY_ICON).as_deref(), Some("NebulaTeal"));
    assert_eq!(t::accent(), t::RED, "matching off: the accent stays");
    t.tap("match-icon");
    let teal = ap::icon_accent(0x209C99, 0xE2FFFB);
    assert_eq!(t::accent(), teal);
    assert!(t::contrast(t::palette().accent_text, t::ground()) >= 4.5, "its words read");
    t.tap("icon:Rs");
    assert_eq!(t.rec.icons.lock().unwrap().last().map(String::as_str), Some("Rs"));
    assert_eq!(t::accent(), t::RED, "Avex RS's own has no colour: the pick again");
    assert_eq!(d.setting(ap::KEY_ICON), None, "the shipped icon is kept as none");
    drop(t);
    // The next start hands the shell the kept icon again (it swaps only on leaving).
    let mut t = T::on(&d);
    t.open();
    t.tap("icon:GymIron");
    drop(t);
    let t = T::on(&d);
    assert_eq!(*t.rec.icons.lock().unwrap(), ["GymIron"]);
    t::set_palette(t::Palette::default());
}

#[test]
fn a_hex_typed_is_tried_at_once_and_a_wrong_one_said_on_enter() {
    let d = Disk::new("hex");
    let mut t = T::on(&d);
    t.open();
    t.tap("accent-custom");
    t.tap(ap::HEX);
    assert!(t.a.focus.is(ap::HEX));
    t.a.focus.text.clear();
    t.a.type_text("#3d4f73");
    t.frame();
    assert_eq!(t.a.look.hex, "#3D4F73");
    assert_eq!(t::accent(), Rgba::hex(0x3D4F73));
    assert_eq!(d.setting(ap::KEY_ACCENT).as_deref(), Some("#3D4F73"));
    t.a.focus.text.clear();
    t.a.type_text("#12");
    t.a.enter();
    t.frame();
    assert_eq!(t.a.appearance.as_ref().unwrap().error.as_deref(), Some("A colour is six hex digits, as #D4761F."));
    assert_eq!(t::accent(), Rgba::hex(0x3D4F73), "a half colour changes nothing");
    t::set_palette(t::Palette::default());
}
