//! What stays on the card from one picture to the next: the lists meshes are made of, pictures, maps of the world, and
//! the trees rays go down. All lists lie in one buffer, the heap, so that the shader reads any of them by a number.
//!
//! A list is known by where the program holds it, so that what did not change costs nothing at all, and else by what
//! is in it, so that a model read from its file again is not sent again.

use std::any::Any;
use std::collections::HashMap;
use std::sync::{Arc, Weak};

/// Words each list begins at a multiple of: whole points of three numbers and whole rows of four.
pub(super) const STEP: u32 = 12;
const FIRST: u64 = 16 << 20;
/// Of lists and of trees each, how many bytes that the last picture had no use for are kept for one that may: each frame of a
/// film leaves its own behind, and the desktop or a game has better use for that room.
const KEPT: u64 = 512 << 20;
/// Bytes a triangle takes in a tree, about.
pub(super) const TREE: u64 = 120;

/// A list on the card, and the picture it was last needed for.
struct Kept {
    at: u32,
    words: u32,
    used: u64,
}

pub(super) struct Tree {
    pub blas: wgpu::Blas,
    bytes: u64,
    used: u64,
}

pub(super) struct Store {
    pub heap: wgpu::Buffer,
    /// Where nothing is: from, and how long; in order, none next to another.
    free: Vec<(u32, u32)>,
    /// By what is in it.
    lists: HashMap<[u8; 32], Kept>,
    /// By where it is held, for as long as what holds it is there: what is shared is not written to.
    known: HashMap<usize, (Weak<dyn Any + Send + Sync>, [u8; 32])>,
    /// Lists of this picture alone.
    own: Vec<(u32, u32)>,
    pub trees: HashMap<[u8; 32], Tree>,
    /// Things worked out about lists by the processor that need not be again.
    pub facts: HashMap<[u8; 32], u64>,
    now: u64,
    most: u64,
}

/// Of things by when they were last used, their bytes and their names, those to let go of for picture `now`: what the last
/// one had no use for, the oldest first, until no more than `keep` bytes of all are left.
fn stale(all: impl Iterator<Item = (u64, u64, [u8; 32])>, now: u64, keep: u64) -> Vec<[u8; 32]> {
    let mut old: Vec<(u64, u64, [u8; 32])> = Vec::new();
    let mut left = 0;
    all.for_each(|x| { left += x.1; if x.0 + 1 < now { old.push(x) } });
    old.sort_unstable_by_key(|x| (x.0, x.2));
    old.into_iter().take_while(|x| { let more = left > keep; left -= x.1; more }).map(|x| x.2).collect()
}

fn full(most: u64) -> String {
    format!("the scene needs more than the {} MB that are to be had of the graphics card's memory", most >> 20)
}

fn heap(device: &wgpu::Device, bytes: u64) -> wgpu::Buffer {
    use wgpu::BufferUsages as U;
    device.create_buffer(&wgpu::BufferDescriptor { label: Some("heap"), size: bytes, usage: U::STORAGE | U::COPY_DST | U::COPY_SRC | U::BLAS_INPUT, mapped_at_creation: false })
}

impl Store {
    pub fn new(device: &wgpu::Device) -> Store {
        let words = (FIRST / 4) as u32 / STEP * STEP;
        Store { heap: heap(device, words as u64 * 4), free: vec![(0, words)], lists: HashMap::new(), known: HashMap::new(), own: Vec::new(), trees: HashMap::new(), facts: HashMap::new(), now: 0, most: 0 }
    }

    /// Lets go of all that lies on the card. What is known of lists by where the program holds them stays: they need no
    /// second look when they are sent again.
    pub fn empty(&mut self, device: &wgpu::Device) {
        let (known, facts) = (std::mem::take(&mut self.known), std::mem::take(&mut self.facts));
        *self = Store { known, facts, ..Store::new(device) };
    }

    pub fn bytes(&self) -> u64 {
        self.heap.size() + self.trees.values().map(|t| t.bytes).sum::<u64>()
    }

    /// What all of it may take.
    pub fn most(&self) -> u64 { self.most }

    /// A new picture, for which all of this may come to take up to `most` bytes.
    pub fn next(&mut self, most: u64) {
        self.now += 1;
        self.most = most;
        for (at, n) in std::mem::take(&mut self.own) {
            self.give(at, n);
        }
        self.known.retain(|_, k| k.0.strong_count() > 0);
        for k in stale(self.trees.iter().map(|(k, t)| (t.used, t.bytes, *k)), self.now, KEPT) {
            self.trees.remove(&k);
        }
        for k in stale(self.lists.iter().map(|(k, l)| (l.used, l.words as u64 * 4, *k)), self.now, KEPT) {
            if let Some(l) = self.lists.remove(&k) {
                self.give(l.at, l.words);
            }
        }
        if self.facts.len() > 4096 {
            self.facts.clear();
        }
    }

    fn give(&mut self, at: u32, words: u32) {
        let i = self.free.partition_point(|f| f.0 < at);
        self.free.insert(i, (at, words));
        if i + 1 < self.free.len() && self.free[i].0 + self.free[i].1 == self.free[i + 1].0 {
            self.free[i].1 += self.free.remove(i + 1).1;
        }
        if i > 0 && self.free[i - 1].0 + self.free[i - 1].1 == self.free[i].0 {
            self.free[i - 1].1 += self.free.remove(i).1;
        }
    }

    fn take(&mut self, words: u32) -> Option<u32> {
        let i = self.free.iter().position(|f| f.1 >= words)?;
        let at = self.free[i].0;
        self.free[i] = (at + words, self.free[i].1 - words);
        if self.free[i].1 == 0 {
            self.free.remove(i);
        }
        Some(at)
    }

    /// Lets go of what was longest not needed, a list or a tree; false when all that is left is this picture's.
    fn forget(&mut self) -> bool {
        let list = self.lists.iter().filter(|l| l.1.used < self.now).map(|(k, l)| (l.used, *k)).min();
        let tree = self.trees.iter().filter(|t| t.1.used < self.now).map(|(k, t)| (t.used, *k)).min();
        match (list, tree) {
            (Some(l), t) if t.is_none_or(|t| l.0 <= t.0) => {
                if let Some(k) = self.lists.remove(&l.1) {
                    self.give(k.at, k.words);
                }
                true
            }
            (_, Some(t)) => self.trees.remove(&t.1).is_some(),
            _ => false,
        }
    }

    fn room(&mut self, device: &wgpu::Device, queue: &wgpu::Queue, words: u64) -> Result<(u32, u32), String> {
        let words = words.max(1).next_multiple_of(STEP as u64);
        let n = u32::try_from(words).map_err(|_| full(self.most))?;
        loop {
            if let Some(at) = self.take(n) {
                return Ok((at, n));
            }
            // Larger while there is room for it, else what is old goes.
            let (old, limits) = (self.heap.size(), device.limits());
            let end = self.free.last().filter(|f| (f.0 + f.1) as u64 * 4 == old).map_or(0, |f| f.1 as u64 * 4);
            let need = old - end + words * 4;
            let most = self.most.saturating_sub(self.bytes() - old).min(limits.max_storage_buffer_binding_size).min(limits.max_buffer_size) / (STEP as u64 * 4) * (STEP as u64 * 4);
            if need <= most {
                let to = (need * 3 / 2).max(old * 2).min(most) / (STEP as u64 * 4) * (STEP as u64 * 4);
                let new = heap(device, to);
                let mut enc = device.create_command_encoder(&Default::default());
                enc.copy_buffer_to_buffer(&self.heap, 0, &new, 0, old);
                super::card::send(queue, enc)?;
                self.heap = new;
                self.give((old / 4) as u32, ((to - old) / 4) as u32);
            } else if !self.forget() {
                return Err(full(self.most));
            }
        }
    }

    /// A list that is this picture's alone; where it lies, in words.
    pub fn own(&mut self, device: &wgpu::Device, queue: &wgpu::Queue, words: &[u32]) -> Result<u32, String> {
        let (at, n) = self.room(device, queue, words.len() as u64)?;
        self.own.push((at, n));
        if !words.is_empty() {
            queue.write_buffer(&self.heap, at as u64 * 4, bytemuck::cast_slice(words));
        }
        Ok(at)
    }

    /// A list by what is in it, sent if it is not there.
    pub fn list(&mut self, device: &wgpu::Device, queue: &wgpu::Queue, bytes: &[u8]) -> Result<(u32, [u8; 32]), String> {
        let key = *blake3::hash(bytes).as_bytes();
        Ok((self.lay(device, queue, bytes, key)?, key))
    }

    /// Where the list `key` says all of lies, sent if it does not yet.
    fn lay(&mut self, device: &wgpu::Device, queue: &wgpu::Queue, bytes: &[u8], key: [u8; 32]) -> Result<u32, String> {
        if let Some(k) = self.lists.get_mut(&key) {
            k.used = self.now;
            return Ok(k.at);
        }
        let (at, words) = self.room(device, queue, bytes.len().div_ceil(4) as u64)?;
        if !bytes.is_empty() {
            queue.write_buffer(&self.heap, at as u64 * 4, bytes);
        }
        self.lists.insert(key, Kept { at, words, used: self.now });
        Ok(at)
    }

    /// One that is made from others, by what it is made of; what was made, when it had to be.
    pub fn made(&mut self, device: &wgpu::Device, queue: &wgpu::Queue, key: [u8; 32], make: impl FnOnce() -> Vec<u32>) -> Result<(u32, Option<Vec<u32>>), String> {
        if let Some(k) = self.lists.get_mut(&key) {
            k.used = self.now;
            return Ok((k.at, None));
        }
        let made = make();
        let (at, words) = self.room(device, queue, made.len() as u64)?;
        if !made.is_empty() {
            queue.write_buffer(&self.heap, at as u64 * 4, bytemuck::cast_slice(&made));
        }
        self.lists.insert(key, Kept { at, words, used: self.now });
        Ok((at, Some(made)))
    }

    /// The same of bytes that something holds on to: while `owner` is there, they are not even looked at again.
    pub fn known(&mut self, device: &wgpu::Device, queue: &wgpu::Queue, owner: Weak<dyn Any + Send + Sync>, bytes: &[u8]) -> Result<(u32, [u8; 32]), String> {
        let place = bytes.as_ptr() as usize;
        if let Some((_, key)) = self.known.get(&place).filter(|k| !bytes.is_empty() && k.0.strong_count() > 0) {
            let key = *key;
            return Ok((self.lay(device, queue, bytes, key)?, key));
        }
        let (at, key) = self.list(device, queue, bytes)?;
        if !bytes.is_empty() {
            self.known.insert(place, (owner, key));
        }
        Ok((at, key))
    }

    /// The same of a list the program shares.
    pub fn held<T: bytemuck::NoUninit + Send + Sync>(&mut self, device: &wgpu::Device, queue: &wgpu::Queue, of: &Arc<Vec<T>>) -> Result<(u32, [u8; 32]), String> {
        let owner: Weak<dyn Any + Send + Sync> = Arc::<Vec<T>>::downgrade(of);
        self.known(device, queue, owner, bytemuck::cast_slice(of))
    }

    /// Whether a tree is there; it is then this picture's.
    pub fn grown(&mut self, key: &[u8; 32]) -> bool {
        self.trees.get_mut(key).is_some_and(|t| { t.used = self.now; true })
    }

    /// Sees that a tree over so many triangles has room.
    pub fn plant(&mut self, key: [u8; 32], tris: u64, make: impl FnOnce() -> wgpu::Blas) -> Result<(), String> {
        let bytes = tris * TREE;
        while self.bytes() + bytes > self.most {
            if !self.forget() {
                return Err(full(self.most));
            }
        }
        self.trees.insert(key, Tree { blas: make(), bytes, used: self.now });
        Ok(())
    }
}

#[cfg(test)]
mod tests {
    #[test]
    fn a_film_does_not_fill_the_card_with_its_past() {
        let all = [(1, 40, [1; 32]), (2, 40, [2; 32]), (3, 40, [3; 32]), (4, 40, [4; 32])];
        // The next is the fifth: what the fourth had stays, however much there is, and of the rest the youngest.
        assert_eq!(super::stale(all.into_iter(), 5, 100), [[1; 32], [2; 32]]);
        assert_eq!(super::stale(all.into_iter(), 5, 160), [[0u8; 32]; 0]);
        assert_eq!(super::stale(all.into_iter(), 5, 0), [[1; 32], [2; 32], [3; 32]]);
    }
}
