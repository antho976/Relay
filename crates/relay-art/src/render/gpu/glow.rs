//! Light with a shape in the air ([`crate::fx::glow`]) on the card: its lines at each moment with the tree over them, its
//! balls and what these are painted with, its mist, and the boxes paths aim for (`wgsl/glow.wgsl`).

use super::store::Store;
use crate::fx::Glows;

type Card<'a> = (&'a wgpu::Device, &'a wgpu::Queue);

/// It there: where in the heap it is said, and which of the picture's lights each of its flames is.
pub(super) struct Shining {
    pub at: u32,
    pub fires: Vec<(usize, u32)>,
}

pub(super) fn shine(store: &mut Store, card: Card, g: &Glows) -> Result<Shining, String> {
    let p = g.parts();
    // What is lit and no light is lit by the whole scene first.
    if p.lines.iter().any(|l| l.hides > 0.) {
        return Err("it has flecks in the air that are lit".into());
    }
    let mut own = |words: &[u32]| if words.is_empty() { Ok(0) } else { store.own(card.0, card.1, words) };
    let bits = |v: &[f32]| v.iter().map(|x| x.to_bits()).collect::<Vec<u32>>();
    let mut lines = Vec::with_capacity(p.lines.len() * 16);
    for l in p.lines {
        for k in 0..2 {
            lines.extend(l.at[k].iter().chain([&l.r[k]]).map(|x| x.to_bits()));
        }
        lines.extend(l.c[0].map(f32::to_bits));
        lines.push(l.dot as u32);
        lines.extend(l.c[1].map(f32::to_bits));
        lines.push(0);
    }
    let nodes: Vec<u32> = p.nodes.iter().flat_map(|(lo, hi, from, many)| lo.iter().chain(hi).map(|x| x.to_bits()).chain([*from, *many]).collect::<Vec<_>>()).collect();
    let mut balls = Vec::new();
    for (b, by) in p.balls {
        let o = b.own.as_ref().ok_or("it has a flame or a shield, which the shader has no paint for")?;
        let mut words = bits(&[b.at[0], b.at[1], b.at[2], b.r, by[0], by[1], by[2], b.reach]);
        words.push(o.shield as u32);
        words.extend(bits(&[o.px, o.wild, o.rise]));
        words.push(o.rims);
        words.push(o.by.to_bits());
        words.extend(bits(o.ramp.as_flattened()));
        for k in 0..3 {
            words.extend(match o.skins.get(k) { Some(s) => { let (n, v) = s.parts(); [own(bytemuck::cast_slice(v))?, n as u32] } None => [0; 2] });
        }
        for k in 0..2 {
            words.extend(match o.noises.get(k) { Some(n) => { let (seed, v) = n.parts(); [own(bytemuck::cast_slice(v))?, seed] } None => [0; 2] });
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
    let many = |v: &[u32], each: usize| (v.len() / each) as u32;
    let mut said = bits(&p.ends[0]);
    said.push(p.many as u32);
    said.extend(bits(&p.ends[1]));
    said.extend([p.moments as u32, own(&lines)?, own(&nodes)?, own(p.order)?, many(&balls, 40), own(&balls)?, many(&mists, 20), own(&mists)?, many(&casts, 10), own(&casts)?]);
    Ok(Shining { at: own(&said)?, fires })
}
