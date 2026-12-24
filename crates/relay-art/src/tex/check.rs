//! What can be wrong with a model's pictures, from numbers: places that overlap or lie outside,
//! too few or too many pixels, a colour that is all but black or white, rays that missed, and
//! what they take on the graphics card.

use super::{Maps, Said};
use crate::check::{Finding, Rules, Severity};

fn say(check: &'static str, severity: Severity, message: String, fix: &str) -> Finding {
    Finding { check, severity, message, fix: fix.into(), of: Vec::new(), at: None }
}

/// What a material with this name could be painted as: a line for texture().
fn could_be(name: &str) -> Option<String> {
    let low = name.to_lowercase();
    let cloth = ["thread", "canvas", "linen", "wool", "cotton", "fabric", "sock", "lace"];
    let like = super::mats::NAMES.iter().filter(|n| low.contains(**n)).max_by_key(|n| n.len()).copied().or_else(|| cloth.iter().any(|w| low.contains(w)).then_some("cloth"))?;
    let color = crate::render::material::to_hex(crate::render::material::by_name(name).color);
    Some(if matches!(like, "gold" | "brass" | "bronze" | "copper" | "iron" | "rust") { format!("\"{name}\": tex.like(\"{like}\")") } else { format!("\"{name}\": tex.like(\"{like}\", color=\"{color}\")") })
}

/// Light goes through it or comes from it: no picture is wanted on it.
fn bare(name: &str) -> bool {
    ["glass", "crystal", "water", "lens", "flame", "fire", "glow", "ember", "neon", "bulb", "lamplight"].iter().any(|w| name.to_lowercase().contains(w))
}

/// The checks of a painted model's or a tile's pictures. `tile`: it is meant to be laid many times. `told`: whether a
/// material wants no picture: its look was said with material(), or no line of the recipe names it, as a shoe's thread.
pub fn check(m: &Maps, rules: &Rules, tile: bool, told: &dyn Fn(&str) -> bool) -> Vec<Finding> {
    let mut out: Vec<Finding> = m.all().flat_map(|x| {
        let mut found = one(x, rules, tile, told);
        // Which of a model's sets it is about.
        if !m.others.is_empty() {
            found.iter_mut().for_each(|f| f.message = format!("{}: {}", x.material, f.message));
        }
        found
    }).collect();
    // The card holds all of them at once.
    let mb: f32 = m.all().map(|x| x.said.memory_mb).sum();
    if mb > rules.texture_mb {
        let of = if m.others.is_empty() { String::new() } else { format!(" for its {} sets", m.others.len() + 1) };
        out.push(say("texture_memory", Severity::Error, format!("{} MB on the graphics card{of}, most is {}", (mb * 10.).round() / 10., rules.texture_mb), "half the size= takes a quarter"));
    }
    out
}

fn one(m: &Maps, rules: &Rules, tile: bool, told: &dyn Fn(&str) -> bool) -> Vec<Finding> {
    use Severity::{Error, Warning};
    let s: &Said = &m.said;
    let mut out = Vec::new();
    let pixels = (m.size as f32).powi(2) * s.coverage.max(0.001);
    // A pixel here and there on a border is the rounding of an edge, or of a sliver thinner than one.
    if s.overlaps as f32 > (pixels * 3e-4).max(16.) {
        out.push(say("uv_overlap", if s.overlaps as f32 > pixels * 0.01 { Error } else { Warning }, format!("{} pixels ({:.1}% of what is used) lie under two faces: paint on one shows on both", s.overlaps, s.overlaps as f32 / pixels * 100.), "uv=\"auto\" lays every face by itself; or see view overlay=uv, where they are red"));
    }
    if s.outside > 0 {
        out.push(say("uv_outside", Error, format!("{} corners lie outside the picture (0 to 1)", s.outside), "uv=\"auto\", or a file whose UVs fit in one square"));
    }
    let left: Vec<&String> = s.unpainted.iter().filter(|n| !bare(n) && !told(n)).collect();
    if !left.is_empty() {
        let lines: Vec<String> = left.iter().filter_map(|n| could_be(n)).collect();
        let fix = if lines.is_empty() { "name it in texture(mats={...}) too, or say what it is with material(name, ..)".to_string() } else { format!("in texture(mats={{..}}): {}", lines.join(", ")) };
        out.push(say("unpainted", Warning, format!("{} has no paint and stays a material of its own", left.iter().map(|n| n.as_str()).collect::<Vec<_>>().join(", ")), &fix));
    }
    if !tile && (s.px_per_m < rules.texels[0] || s.px_per_m > rules.texels[1]) {
        let (few, next) = (s.px_per_m < rules.texels[0], if s.px_per_m < rules.texels[0] { m.size * 2 } else { m.size / 2 });
        out.push(say("texels", Warning, format!("{} pixels a metre, class {} wants {} to {}", s.px_per_m, rules.name, rules.texels[0], rules.texels[1]), &if few { if next > 4096 { "split the asset, or tex.tile() for what is this large".to_string() } else { format!("texture(size={next})") } } else { format!("texture(size={next}) is enough") }));
    }
    if m.size > rules.texture_max {
        out.push(say("texture_size", Error, format!("{0}x{0}, most is {1}", m.size, rules.texture_max), "a smaller size= in texture()"));
    }
    if s.dark > 0.9 || s.mean < 0.03 {
        out.push(say("black", Warning, format!("the colour is nearly black (mean {}): no light will show it", s.mean), "coal is about #2b2b2b; darker than that is rare"));
    }
    if s.light > 0.9 || s.mean > 0.96 {
        out.push(say("white", Warning, format!("the colour is nearly white (mean {}): it will glare", s.mean), "fresh snow is about #f2f2f2"));
    }
    if s.worst_stretch > 1.35 {
        out.push(say("uv_stretch", Warning, format!("the picture is stretched by up to {} on some faces", s.worst_stretch), "more pieces: a sharper edge, or another material, where it bends most"));
    }
    if let Some(miss) = s.missed.filter(|m| *m > 0.01) {
        out.push(say("bake_miss", Warning, format!("{:.1}% of the pixels found nothing of the detailed model within {:.4} m", miss * 100., s.cage.unwrap_or(0.)), "a larger cage= in texture(), or a light mesh nearer the detailed one"));
    }
    out
}

/// The sizes of the pictures inside a `.glb`: names, width and height.
pub fn sizes(glb: &[u8]) -> Vec<(String, u32, u32)> {
    let read = || -> Option<Vec<(String, u32, u32)>> {
        let j = u32::from_le_bytes(glb.get(12..16)?.try_into().ok()?) as usize;
        let doc: serde_json::Value = serde_json::from_slice(glb.get(20..20 + j)?).ok()?;
        let bin = glb.get(20 + j + 8..)?;
        Some(doc["images"].as_array()?.iter().enumerate().filter_map(|(i, im)| {
            let v = &doc["bufferViews"][im["bufferView"].as_u64()? as usize];
            let (at, n) = (v["byteOffset"].as_u64().unwrap_or(0) as usize, v["byteLength"].as_u64()? as usize);
            let (w, h) = measure(bin.get(at..at + n)?)?;
            Some((im["name"].as_str().map_or(format!("image {i}"), str::to_string), w, h))
        }).collect())
    };
    read().unwrap_or_default()
}

/// Width and height of a PNG or JPEG from its head.
fn measure(b: &[u8]) -> Option<(u32, u32)> {
    let be = |at: usize, n: usize| -> Option<u32> { Some(b.get(at..at + n)?.iter().fold(0, |s, x| s << 8 | *x as u32)) };
    if b.starts_with(b"\x89PNG") {
        return Some((be(16, 4)?, be(20, 4)?));
    }
    if !b.starts_with(&[0xff, 0xd8]) {
        return None;
    }
    let mut at = 2;
    loop {
        let kind = be(at + 1, 1)?;
        // The frame heads; C4, C8 and CC are something else.
        if (0xc0..=0xcf).contains(&kind) && ![0xc4, 0xc8, 0xcc].contains(&kind) {
            return Some((be(at + 7, 2)?, be(at + 5, 2)?));
        }
        at += 2 + be(at + 2, 2)? as usize;
    }
}

/// The checks of pictures a file from elsewhere holds.
pub fn check_file(glb: &[u8], rules: &Rules) -> Vec<Finding> {
    use Severity::{Error, Warning};
    let all = sizes(glb);
    let mut out = Vec::new();
    for (n, w, h) in &all {
        if !w.is_power_of_two() || !h.is_power_of_two() {
            out.push(say("texture_size", Warning, format!("{n} is {w}x{h}, not a power of two: Unreal makes no smaller copies of it"), "scale it to 1024, 2048 or 4096"));
        }
        if *w.max(h) > rules.texture_max {
            out.push(say("texture_size", Error, format!("{n} is {w}x{h}, most is {}", rules.texture_max), "scale it down"));
        }
    }
    let mb = all.iter().map(|(_, w, h)| *w as f32 * *h as f32).sum::<f32>() * 4. / 3. / (1 << 20) as f32;
    if mb > rules.texture_mb {
        out.push(say("texture_memory", Error, format!("{mb:.1} MB of pictures on the graphics card, most is {}", rules.texture_mb), "half the size takes a quarter"));
    }
    out
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn heads_are_read() {
        let p = super::super::paint::png(&[0; 8 * 4 * 3], 8, png::ColorType::Rgb);
        assert_eq!(measure(&p), Some((8, 4)));
        let j = [0xff, 0xd8, 0xff, 0xe0, 0, 4, 1, 2, 0xff, 0xc0, 0, 11, 8, 0, 48, 0, 64];
        assert_eq!(measure(&j), Some((64, 48)));
    }
}
