//! Light with a shape in the air ([`crate::fx::glow`]) on the card: its lines at each moment with the tree over them, its
//! balls and what these are painted with, its mist, and the boxes paths aim for (`wgsl/glow.wgsl`).

use super::store::Store;
use crate::fx::{Glows, Line};
use relay_mesh::math::V3;

type Card<'a> = (&'a wgpu::Device, &'a wgpu::Queue);

/// It there: where in the heap it is said, and which of the picture's lights each of its flames is.
pub(super) struct Shining {
    pub at: u32,
    /// Where its lines are, to be laid there again once what flies among them is lit.
    pub lines: u32,
    pub fires: Vec<(usize, u32)>,
}

/// Lines as the shader reads them, those that `lit` tells of in the light that gets there.
pub(super) fn strokes(all: &[Line], many: usize, lit: &[(usize, V3)]) -> Vec<u32> {
    let mut lights = vec![[1f32; 3]; if lit.is_empty() { 0 } else { many }];
    lit.iter().for_each(|(i, l)| lights[*i] = *l);
    let mut words = Vec::with_capacity(all.len() * 16);
    for (i, l) in all.iter().enumerate() {
        let by = lights.get(i % many.max(1)).copied().unwrap_or([1.; 3]);
        let c = l.c.map(|c| -> V3 { std::array::from_fn(|k| c[k] * by[k]) });
        for k in 0..2 {
            words.extend(l.at[k].iter().chain([&l.r[k]]).map(|x| x.to_bits()));
        }
        words.extend(c[0].map(f32::to_bits));
        words.push(l.dot as u32);
        words.extend(c[1].iter().chain([&l.hides]).map(|x| x.to_bits()));
    }
    words
}

pub(super) fn shine(store: &mut Store, card: Card, g: &Glows) -> Result<Shining, String> {
    let p = g.parts();
    let mut own = |words: &[u32]| if words.is_empty() { Ok(0) } else { store.own(card.0, card.1, words) };
    let bits = |v: &[f32]| v.iter().map(|x| x.to_bits()).collect::<Vec<u32>>();
    let lines = own(&strokes(p.lines, p.many, &[]))?;
    let nodes: Vec<u32> = p.nodes.iter().flat_map(|(lo, hi, from, many)| lo.iter().chain(hi).map(|x| x.to_bits()).chain([*from, *many]).collect::<Vec<_>>()).collect();
    let mut balls = Vec::new();
    for (b, by) in p.balls {
        let o = b.own.as_ref().ok_or("it has an effect the shader has no paint for")?;
        let mut words = bits(&[b.at[0], b.at[1], b.at[2], b.r, by[0], by[1], by[2], b.reach]);
        words.push(match &o.fire { Some(f) => 2 + f.smoke as u32, None if o.bed => 4, None => o.shield as u32 });
        words.extend(match &o.fire {
            Some(f) => {
                let (wide, n, v) = f.boxes.as_ref().map_or((0., [0; 3], &[][..]), |b| (b.wide, b.n, &b.v[..]));
                let mut all = bits(&[f.lo[0], f.lo[1], f.lo[2], wide, f.hi[0], f.hi[1], f.hi[2], f.much, f.mid[0], f.mid[1], f.mid[2], f.round]);
                all.extend(n.map(|n| n as u32));
                all.push(own(bytemuck::cast_slice(v))?);
                all.extend(bits(&[f.blue[0], f.blue[1], f.blue[2], f.much_blue, f.r]));
                all.extend(bits(f.axis.0.as_flattened()));
                [own(&all)?, 0, 0]
            }
            None => [o.px, o.wild, o.rise].map(f32::to_bits),
        });
        words.push(o.rims);
        words.push(o.by.to_bits());
        words.extend(bits(o.ramp.as_flattened()));
        for k in 0..3 {
            words.extend(match o.skins.get(k) { Some(s) => { let (n, v) = s.parts(); [own(bytemuck::cast_slice(v))?, n as u32] } None => [0; 2] });
        }
        for k in 0..2 {
            words.extend(match o.noises.get(k) { Some(n) => { let (seed, v) = n.parts(); [own(bytemuck::cast_slice(v))?, seed] } None => [0; 2] });
        }
        if let Some(t) = &o.cells {
            words.extend([own(t.near.as_flattened())?, t.side as u32, own(bytemuck::cast_slice(&t.cells))?]);
        } else {
            words.extend(bits(&o.licks));
        }
        words.resize(40, 0);
        balls.extend(words);
    }
    let mut mists = Vec::new();
    for m in p.mists {
        mists.extend(bits(&[m.lo[0], m.lo[1], m.lo[2], m.step]));
        mists.extend(m.n.map(|n| n as u32));
        mists.push(own(bytemuck::cast_slice(&m.heat))?);
        mists.extend(bits(m.ramp.as_flattened()));
        mists.extend([m.glow.to_bits(), 0, 0]);
    }
    let (mut casts, mut fires) = (Vec::new(), Vec::new());
    for (light, flame, lo, wide, n, burns) in p.casts {
        let at = own(&flame.words())?;
        fires.push((light, at));
        casts.extend([light as u32, at]);
        casts.extend(bits(&[lo[0], lo[1], lo[2], wide]));
        casts.extend(n.map(|n| n as u32));
        casts.push(own(bytemuck::cast_slice(burns))?);
    }
    // What the tiles are to a fire first, then each fire.
    let mut chars: Vec<u32> = crate::fx::char::tiles().iter().flat_map(|t| [*t as u32, (*t >> 32) as u32]).collect();
    for c in p.chars {
        chars.extend(bits(&[c.foot[0], c.foot[1], c.foot[2], c.round, c.high, c.block]));
        chars.extend([c.seed, c.breath.to_bits()]);
        chars.extend(bits(c.ramp.as_flattened()));
        chars.extend([c.by.to_bits(), 0, 0]);
    }
    let many = |v: &[u32], each: usize| (v.len() / each) as u32;
    let mut said = bits(&p.ends[0]);
    said.push(p.many as u32);
    said.extend(bits(&p.ends[1]));
    said.extend([p.moments as u32, lines, own(&nodes)?, own(p.order)?, many(&balls, 40), own(&balls)?, many(&mists, 20), own(&mists)?, many(&casts, 10), own(&casts)?, p.chars.len() as u32, own(&chars)?]);
    Ok(Shining { at: own(&said)?, lines, fires })
}
