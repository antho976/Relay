//! The line under a clip: how far it is, and a numbered pin for each note.

use gtk::prelude::*;
use gtk4 as gtk;
use std::cell::{Cell, RefCell};
use std::rc::Rc;

/// The pins at the ends stay whole.
const INSET: f64 = 9.0;
const PIN: f64 = 9.0;

type Called<T> = RefCell<Option<Box<dyn Fn(T)>>>;

pub struct Timeline {
    pub area: gtk::DrawingArea,
    at: Cell<f64>,
    pins: RefCell<Vec<Option<f64>>>,
    chosen: Cell<Option<usize>>,
    seek: Called<f64>,
    pick: Called<usize>,
}

impl Timeline {
    pub fn new(pinned: bool) -> Rc<Timeline> {
        let area = gtk::DrawingArea::new();
        area.add_css_class("review-timeline");
        area.set_content_height(if pinned { 38 } else { 18 });
        area.set_hexpand(true);
        let line = Rc::new(Timeline { area, at: Cell::default(), pins: RefCell::default(), chosen: Cell::default(), seek: RefCell::default(), pick: RefCell::default() });
        let weak = Rc::downgrade(&line);
        line.area.set_draw_func(move |area, cr, w, h| {
            if let Some(line) = weak.upgrade() { let _ = line.draw(area, cr, f64::from(w), f64::from(h)); }
        });
        let drag = gtk::GestureDrag::new();
        let weak = Rc::downgrade(&line);
        drag.connect_drag_begin(move |g, x, y| {
            let Some(line) = weak.upgrade() else { return };
            let w = f64::from(line.area.width());
            let pin = line.pins.borrow().iter().position(|at| at.is_some_and(|at| (place(at, w) - x).abs() <= PIN + 2.0 && y < 2.0 * PIN + 2.0));
            if let Some(n) = pin {
                g.set_state(gtk::EventSequenceState::Denied);
                if let Some(pick) = line.pick.borrow().as_ref() { pick(n); }
            } else {
                line.to(x);
            }
        });
        let weak = Rc::downgrade(&line);
        drag.connect_drag_update(move |g, dx, _| {
            let (Some(line), Some((x, _))) = (weak.upgrade(), g.start_point()) else { return };
            line.to(x + dx);
        });
        line.area.add_controller(drag);
        line
    }

    fn to(&self, x: f64) {
        let w = f64::from(self.area.width()) - 2.0 * INSET;
        if let Some(seek) = self.seek.borrow().as_ref() { seek(((x - INSET) / w.max(1.0)).clamp(0.0, 1.0)); }
    }

    /// The person went to this share of the clip.
    pub fn connect_seek(&self, f: impl Fn(f64) + 'static) { *self.seek.borrow_mut() = Some(Box::new(f)); }
    /// The person pressed this pin, from 0.
    pub fn connect_pick(&self, f: impl Fn(usize) + 'static) { *self.pick.borrow_mut() = Some(Box::new(f)); }

    pub fn set_at(&self, at: f64) {
        // Redrawn when the line moved by a visible amount, not on every frame of a long clip.
        if (self.at.get() - at).abs() * f64::from(self.area.width()) >= 0.25 {
            self.at.set(at);
            self.area.queue_draw();
        }
    }
    pub fn set_pins(&self, pins: Vec<Option<f64>>, chosen: Option<usize>) {
        self.chosen.set(chosen);
        *self.pins.borrow_mut() = pins;
        self.area.queue_draw();
    }

    fn draw(&self, area: &gtk::DrawingArea, cr: &gtk::cairo::Context, w: f64, h: f64) -> Result<(), gtk::cairo::Error> {
        let ink = area.color();
        let paint = |alpha: f32| cr.set_source_rgba(ink.red().into(), ink.green().into(), ink.blue().into(), (ink.alpha() * alpha).into());
        let y = h - 9.0;
        cr.set_line_width(4.0);
        cr.set_line_cap(gtk::cairo::LineCap::Round);
        paint(0.16);
        cr.move_to(INSET, y);
        cr.line_to(w - INSET, y);
        cr.stroke()?;
        let x = place(self.at.get(), w);
        paint(0.65);
        cr.move_to(INSET, y);
        cr.line_to(x, y);
        cr.stroke()?;
        paint(1.0);
        cr.arc(x, y, 6.0, 0.0, std::f64::consts::TAU);
        cr.fill()?;
        let pins = self.pins.borrow();
        for (n, at) in pins.iter().enumerate() {
            let Some(at) = at else { continue };
            let x = place(*at, w);
            pin(cr, x, PIN, n + 1, self.chosen.get() == Some(n))?;
            // A stem to the moment, so two pins side by side say which is where.
            paint(0.5);
            cr.set_line_width(1.0);
            cr.move_to(x, 2.0 * PIN + 1.0);
            cr.line_to(x, y - 3.0);
            cr.stroke()?;
        }
        Ok(())
    }
}

fn place(at: f64, w: f64) -> f64 {
    INSET + at.clamp(0.0, 1.0) * (w - 2.0 * INSET)
}

/// A note's number in a white disc, the same on the picture as on the line.
pub fn pin(cr: &gtk::cairo::Context, x: f64, y: f64, n: usize, chosen: bool) -> Result<(), gtk::cairo::Error> {
    cr.new_path();
    cr.arc(x, y, PIN + 1.0, 0.0, std::f64::consts::TAU);
    cr.set_source_rgba(0.0, 0.0, 0.0, 0.45);
    cr.fill()?;
    cr.arc(x, y, if chosen { PIN } else { PIN - 1.0 }, 0.0, std::f64::consts::TAU);
    cr.set_source_rgb(0.93, 0.93, 0.93);
    cr.fill()?;
    let text = n.to_string();
    cr.select_font_face("Geist", gtk::cairo::FontSlant::Normal, gtk::cairo::FontWeight::Bold);
    cr.set_font_size(11.0);
    let size = cr.text_extents(&text)?;
    cr.set_source_rgb(0.07, 0.07, 0.07);
    cr.move_to(x - size.width() / 2.0 - size.x_bearing(), y - size.height() / 2.0 - size.y_bearing());
    cr.show_text(&text)?;
    Ok(())
}
