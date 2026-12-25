//! Where the card's time goes: with `RELAY_ART_TIMES` set each piece of its work is timed by the card itself, and what each
//! kernel took is printed with the picture, beside how long the picture held the card and how long it waited for more to do.

use super::pipes::{Pipe, KINDS};

/// Marks in one set, two a piece; a picture with more pieces than all sets hold goes on untimed.
const SET: u32 = 4096;
const SETS: usize = 8;

pub(super) struct Clock {
    device: wgpu::Device,
    sets: Vec<wgpu::QuerySet>,
    of: Vec<(Pipe, f64)>,
    begun: std::time::Instant,
    /// Times the lists were gone over, and times the processor asked how many are left.
    pub turns: u32,
    pub asked: u32,
}

impl Clock {
    /// None unless times are asked for and the card tells them.
    pub fn new(device: &wgpu::Device) -> Option<Clock> {
        (std::env::var_os("RELAY_ART_TIMES").is_some() && device.features().contains(wgpu::Features::TIMESTAMP_QUERY))
            .then(|| Clock { device: device.clone(), sets: Vec::new(), of: Vec::new(), begun: std::time::Instant::now(), turns: 0, asked: 0 })
    }

    /// The marks round the next piece, of so much work.
    pub fn piece(&mut self, pipe: Pipe, work: f64) -> Option<wgpu::ComputePassTimestampWrites<'_>> {
        let at = self.of.len() as u32 * 2;
        let set = (at / SET) as usize;
        if set >= SETS { return None }
        if set >= self.sets.len() { self.sets.push(self.device.create_query_set(&wgpu::QuerySetDescriptor { label: None, ty: wgpu::QueryType::Timestamp, count: SET })) }
        self.of.push((pipe, work));
        Some(wgpu::ComputePassTimestampWrites { query_set: &self.sets[set], beginning_of_pass_write_index: Some(at % SET), end_of_pass_write_index: Some(at % SET + 1) })
    }

    /// Reads them all back and prints what they say.
    pub fn told(self, queue: &wgpu::Queue, size: [u32; 2]) {
        use wgpu::BufferUsages as U;
        let many = self.of.len() as u32 * 2;
        if many == 0 { return }
        let bytes = many as u64 * 8;
        let make = |usage| self.device.create_buffer(&wgpu::BufferDescriptor { label: None, size: bytes, usage, mapped_at_creation: false });
        let (on, to) = (make(U::QUERY_RESOLVE | U::COPY_SRC), make(U::COPY_DST | U::MAP_READ));
        let mut enc = self.device.create_command_encoder(&Default::default());
        for (i, s) in self.sets.iter().enumerate() {
            let from = i as u32 * SET;
            enc.resolve_query_set(s, 0..(many - from).min(SET), &on, from as u64 * 8);
        }
        enc.copy_buffer_to_buffer(&on, 0, &to, 0, bytes);
        if super::card::send(queue, enc).is_err() { return }
        to.slice(..).map_async(wgpu::MapMode::Read, |_| ());
        if self.device.poll(wgpu::PollType::wait_indefinitely()).is_err() { return }
        let Ok(got) = to.slice(..).get_mapped_range() else { return };
        let at: Vec<f64> = got.as_chunks::<8>().0.iter().map(|b| u64::from_le_bytes(*b) as f64 * queue.get_timestamp_period() as f64 / 1e6).collect();
        let mut by = [(0u32, 0f64, 0f64); KINDS];
        let (mut busy, mut until) = (0., at[0]);
        for ((pipe, work), t) in self.of.iter().zip(at.as_chunks::<2>().0) {
            let b = &mut by[*pipe as usize];
            // Two pieces may be on the card at once: what of this one none before it had.
            let own = (t[1] - t[0].max(until)).max(0.);
            *b = (b.0 + 1, b.1 + own, b.2 + work);
            busy += own;
            until = until.max(t[1]);
        }
        let mut all: Vec<_> = self.of.iter().map(|o| o.0).collect();
        all.sort_by_key(|p| *p as usize);
        all.dedup();
        all.sort_by(|a, b| by[*b as usize].1.total_cmp(&by[*a as usize].1));
        let each: Vec<String> = all.iter().filter(|p| by[**p as usize].1 >= 1.).map(|p| { let b = by[*p as usize]; format!("{p:?} {:.0} ms in {} pieces, {:.0} M", b.1, b.0, b.2 / 1e6) }).collect();
        eprintln!("card: {}x{}: {:.0} ms by the clock, {:.0} from first to last piece, {busy:.0} at work; {} turns, asked {} times; {}", size[0], size[1], self.begun.elapsed().as_secs_f64() * 1e3, until - at[0], self.turns, self.asked, each.join("; "));
    }
}
