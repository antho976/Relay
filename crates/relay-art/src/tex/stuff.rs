//! What a material is beyond its colour: whether it glows, is seen through, lets light wander in it,
//! or has a coat or a nap. Said once in a recipe (`material(...)`), written into the .glb as glTF's own
//! extensions say it, drawn so by this crate's pictures, and told to the game's importer by the manifest.

use super::field::{Field, How, Kind};
use super::{bare, Layer, Paint, Rgb, Set, Texture};
use crate::recipe::{Recipe, Span, Warning};
use crate::render::material::by_name;
use serde::Serialize;
use serde_json::{json, Map, Value};

fn no(x: &f64) -> bool {
    *x == 0.
}

/// `material("Veil", like="veil", sheer=.6)`.
#[derive(Debug, Clone, Default, PartialEq, Serialize)]
pub struct Stuff {
    pub name: String,
    #[serde(skip_serializing_if = "Option::is_none")]
    pub color: Option<Rgb>,
    #[serde(skip_serializing_if = "Option::is_none")]
    pub rough: Option<f64>,
    #[serde(skip_serializing_if = "Option::is_none")]
    pub metal: Option<f64>,
    #[serde(skip_serializing_if = "Option::is_none")]
    pub glow: Option<Rgb>,
    /// How bright it glows; 1 is white paper in full light.
    #[serde(skip_serializing_if = "Option::is_none")]
    pub power: Option<f64>,
    /// How much is seen through cloth, looked at straight on.
    #[serde(skip_serializing_if = "no")]
    pub sheer: f64,
    #[serde(skip_serializing_if = "no")]
    pub glass: f64,
    #[serde(skip_serializing_if = "Option::is_none")]
    pub ior: Option<f64>,
    /// Glass has its colour after so many metres of it.
    #[serde(skip_serializing_if = "Option::is_none")]
    pub depth: Option<f64>,
    /// How far light wanders under the surface, in metres.
    #[serde(skip_serializing_if = "no")]
    pub soft: f64,
    /// Only where this fine tile lies ([`super::grain::number`]): the skin of a body whose set has its clothes too.
    #[serde(skip_serializing_if = "Option::is_none")]
    pub soft_on: Option<u8>,
    #[serde(skip_serializing_if = "no")]
    pub coat: f64,
    #[serde(skip_serializing_if = "Option::is_none")]
    pub coat_rough: Option<f64>,
    /// A nap that is bright at the edge of what is seen: velvet, wool.
    #[serde(skip_serializing_if = "no")]
    pub sheen: f64,
    #[serde(skip_serializing_if = "Option::is_none")]
    pub sheen_color: Option<Rgb>,
    /// Gone where its picture's alpha is under this.
    #[serde(skip_serializing_if = "Option::is_none")]
    pub cut: Option<f64>,
    /// How much of the light on one side of a leaf comes out at the other.
    #[serde(skip_serializing_if = "no")]
    pub through: f64,
    /// Each leaf is somewhere between its colour and this one.
    #[serde(skip_serializing_if = "Option::is_none")]
    pub other: Option<Rgb>,
    #[serde(skip_serializing_if = "Option::is_none")]
    pub two_sided: Option<bool>,
    /// The colour of its points says something to it: covers and water, which read it themselves.
    #[serde(skip_serializing_if = "std::ops::Not::not")]
    pub marks: bool,
    /// The leaves that wear it, whose picture it has.
    #[serde(skip_serializing_if = "Option::is_none")]
    pub leaf: Option<super::leafage::Leafage>,
    #[serde(skip)]
    pub span: Span,
}

/// `art_spec("materials")`.
pub const SPEC: &str = r##"What a material is beyond colour and pictures. Said once, at the top of the recipe's file or anywhere in it; it holds in
renders, views, the .glb and the engine. The name is the one parts have in mat=.
material("Veil", like="veil")              # a ready one; anything said besides goes over it
material("Rune", glow="#ff9a30", power=8)  # power: 1 is white paper in full light, 6 to 20 shines in a dark hall
like      cloth: veil gauze (seen through) silk satin velvet wool (a sheen) lace leaf (cut by the picture's alpha)
          clear: glass optic(a coated lens) frosted water ice gem   light in it: skin wax marble jade pearl   coat: lacquer varnish   light: ember neon lamp lava
leaves: foliage ivy fern fallen needles petals straw cushion (moss) (light comes through them; each leaf its own shade)   through 0..1   other= the shade some of them have
  a crown is deeper and redder than its one leaf, most of all against a low sun: gold is "#ffe27a", not "#ffcf3f"
plain, for a part with no picture of its own: steel iron brass leather linen hemp bakelite enamel ink wood feather; wet: a dark shine over stone that water runs on
sheer     0..1 seen through straight on, less from the side; light behind it shows in it. For cloth, never for glass.
glass     1, with ior and depth (metres till it has its colour; 0: a pane, flat and thin)      soft   metres light wanders under it: skin .004, wax .014
sheen     0..1 bright at its edge, sheen_color     coat 0..1, coat_rough     cut .5: gone where alpha is less
color rough metal   for what texture() does not paint (else its pictures count)     two_sided   on for sheer and cut
skin that is painted (tex.body, tex.like("skin")) has light in it by itself, in one set with the clothes; like="skin" gives it a set of its own.
Any word of tex.like() works here too (material("Rug", like="wool")): its colour, roughness and metal.
Painted too: keep it in texture(mats=). One that is sheer, glass, soft, coated, sheened or cut gets a set of its own by itself.
Holes: tex.layer(alpha=field), 1 there and 0 gone; the colour picture then has an alpha.
In the game: a .glb says all of it in glTF's own words, and manifest.json lists what each needs under "materials". ue_model {art}
makes it so by itself: seen through and lit at each pixel with no dither (no speckles in stills), subsurface profile, clear coat,
cloth, glow at its strength. A mesh with a sheer or glass part goes without Nanite: make that part an asset of its own.
For Godot, art_export(engine="godot") writes each as a .tres, which its model has on after the import: nothing to set there.

```
s = Asset("SM_Shrine")
s.box((.5, .5, .06), (0, 0, .03), "Stone")
s.lathe([(0, .06), (.05, .06), (.05, .24), (0, .25)], "Candle", seg=32)
s.lathe([(0, .25), (.01, .27), (0, .3)], "Flame", seg=16)
s.box((.4, .003, .4), (0, -.2, .28), "Lace", bev=.0005)
s.texture({"Stone": tex.like("stone"), "Candle": tex.like("wax"),
           "Lace": tex.mat(tex.layer(color="#e8e2d2", rough=.8), tex.layer(alpha=tex.noise("cells", size=.03).step(.3, .34)))}, size=512)
s.done()
material("Candle", like="wax")
material("Flame", like="lamp", power=14)
material("Lace", like="lace")
```
"##;

/// Ready ones: what `like=` may be.
pub const KINDS: &[&str] = &["veil", "gauze", "silk", "satin", "velvet", "wool", "lace", "leaf", "foliage", "cushion", "ivy", "fern", "fallen", "needles", "petals", "straw", "hemp", "glass", "optic", "frosted", "water", "ice", "gem", "skin", "wax", "marble", "jade", "lacquer", "varnish", "pearl", "ember", "neon", "lamp", "steel", "iron", "brass", "leather", "linen", "bakelite", "enamel", "ink", "wood", "feather", "lava", "wet"];

impl Stuff {
    pub fn like(kind: &str) -> Option<Stuff> {
        let c = |r: f64, g: f64, b: f64| Some([r, g, b]);
        let s = Stuff::default();
        Some(match kind {
            "veil" => Stuff { color: c(0.86, 0.83, 0.76), rough: Some(0.8), sheer: 0.62, sheen: 0.3, ..s },
            "gauze" => Stuff { color: c(0.80, 0.77, 0.70), rough: Some(0.9), sheer: 0.4, ..s },
            "silk" => Stuff { rough: Some(0.38), sheen: 0.45, two_sided: Some(true), ..s },
            "satin" => Stuff { rough: Some(0.28), sheen: 0.6, two_sided: Some(true), ..s },
            "velvet" => Stuff { rough: Some(0.95), sheen: 1., two_sided: Some(true), ..s },
            "wool" => Stuff { rough: Some(1.), sheen: 0.5, two_sided: Some(true), ..s },
            "lace" => Stuff { rough: Some(0.8), cut: Some(0.5), ..s },
            "leaf" => Stuff { rough: Some(0.55), cut: Some(0.5), soft: 0.001, ..s },
            // Moss: as dark as a cover's, dull, with a little light through its tips.
            "cushion" => Stuff { color: c(0.140, 0.180, 0.034), other: c(0.225, 0.250, 0.052), rough: Some(0.85), through: 0.35, ..s },
            "foliage" => Stuff { color: c(0.150, 0.218, 0.028), other: c(0.240, 0.265, 0.038), rough: Some(0.5), through: 0.55, ..s },
            // Old leaves dark and with a shine, young ones light.
            "ivy" => Stuff { color: c(0.040, 0.088, 0.024), other: c(0.120, 0.190, 0.040), rough: Some(0.48), through: 0.40, ..s },
            "fern" => Stuff { color: c(0.085, 0.160, 0.024), other: c(0.185, 0.255, 0.040), rough: Some(0.78), through: 0.60, ..s },
            "fallen" => Stuff { color: c(0.355, 0.182, 0.060), other: c(0.250, 0.125, 0.043), rough: Some(0.72), through: 0.25, ..s },
            "needles" => Stuff { color: c(0.062, 0.112, 0.032), other: c(0.120, 0.158, 0.038), rough: Some(0.55), through: 0.30, ..s },
            "petals" => Stuff { color: c(0.10, 0.16, 0.62), other: c(0.24, 0.28, 0.80), rough: Some(0.6), through: 0.40, ..s },
            "straw" => Stuff { color: c(0.360, 0.262, 0.110), other: c(0.520, 0.410, 0.215), rough: Some(0.7), through: 0.35, ..s },
            "hemp" => Stuff { color: c(0.235, 0.165, 0.085), rough: Some(0.95), sheen: 0.2, ..s },
            // Heavy cloth with weather on it: a lamp behind it shows through.
            "tent cloth" => Stuff { color: c(0.36, 0.30, 0.20), rough: Some(0.92), through: 0.18, two_sided: Some(true), ..s },
            "glass" => Stuff { color: c(1., 1., 1.), rough: Some(0.), glass: 1., ior: Some(1.5), ..s },
            // Glass with a coat on it: what goes through is warm, what comes back is stronger than from a bare pane.
            "optic" => Stuff { color: c(0.86, 0.72, 0.58), rough: Some(0.), glass: 1., ior: Some(1.85), ..s },
            "frosted" => Stuff { color: c(1., 1., 1.), rough: Some(0.4), glass: 1., ior: Some(1.5), ..s },
            "water" => Stuff { color: c(0.55, 0.80, 0.82), rough: Some(0.), glass: 1., ior: Some(1.33), depth: Some(1.5), ..s },
            "ice" => Stuff { color: c(0.62, 0.84, 0.92), rough: Some(0.12), glass: 1., ior: Some(1.31), depth: Some(0.35), ..s },
            "gem" => Stuff { color: c(0.55, 0.02, 0.05), rough: Some(0.), glass: 1., ior: Some(1.77), depth: Some(0.012), ..s },
            "skin" => Stuff { rough: Some(0.45), soft: 0.004, ..s },
            "wax" => Stuff { color: c(0.82, 0.72, 0.52), rough: Some(0.42), soft: 0.014, ..s },
            "marble" => Stuff { color: c(0.82, 0.80, 0.76), rough: Some(0.16), soft: 0.008, ..s },
            "jade" => Stuff { color: c(0.16, 0.42, 0.24), rough: Some(0.18), soft: 0.010, ..s },
            "lacquer" => Stuff { rough: Some(0.45), coat: 1., coat_rough: Some(0.03), ..s },
            "varnish" => Stuff { coat: 0.8, coat_rough: Some(0.12), ..s },
            "pearl" => Stuff { color: c(0.80, 0.76, 0.72), rough: Some(0.3), coat: 0.7, coat_rough: Some(0.08), sheen: 0.35, soft: 0.003, ..s },
            "steel" => Stuff { color: c(0.56, 0.57, 0.58), rough: Some(0.28), metal: Some(1.), ..s },
            "iron" => Stuff { color: c(0.30, 0.29, 0.28), rough: Some(0.5), metal: Some(1.), ..s },
            "brass" => Stuff { color: c(0.78, 0.56, 0.24), rough: Some(0.3), metal: Some(1.), ..s },
            "leather" => Stuff { color: c(0.085, 0.040, 0.018), rough: Some(0.55), ..s },
            "linen" => Stuff { color: c(0.62, 0.54, 0.40), rough: Some(0.9), ..s },
            "bakelite" => Stuff { color: c(0.016, 0.011, 0.009), rough: Some(0.32), ..s },
            "enamel" => Stuff { color: c(0.70, 0.64, 0.49), rough: Some(0.45), ..s },
            "ink" => Stuff { color: c(0.012, 0.011, 0.010), rough: Some(0.6), ..s },
            "wood" => Stuff { color: c(0.30, 0.17, 0.08), rough: Some(0.6), ..s },
            // Over stone that water runs on: darker, and it shines.
            "wet" => Stuff { color: c(0.022, 0.021, 0.018), rough: Some(0.55), sheer: 0.74, ..s },
            "feather" => Stuff { color: c(0.55, 0.51, 0.44), rough: Some(0.8), through: 0.2, two_sided: Some(true), ..s },
            "ember" => Stuff { color: c(0.03, 0.02, 0.02), rough: Some(0.9), glow: c(1., 0.19, 0.02), power: Some(6.), ..s },
            "lava" => Stuff { color: c(0.03, 0.02, 0.02), rough: Some(0.9), glow: c(1., 0.24, 0.02), power: Some(7.), ..s },
            "neon" => Stuff { color: c(0.05, 0.05, 0.05), rough: Some(0.3), glow: c(0.1, 0.7, 1.), power: Some(14.), ..s },
            "lamp" => Stuff { color: c(0.8, 0.8, 0.8), rough: Some(0.6), glow: c(1., 0.72, 0.42), power: Some(10.), ..s },
            _ => return None,
        })
    }

    /// A thing that glows and is called a flame is one.
    fn burns(&self) -> bool {
        (self.glow.is_some() || self.power.is_some()) && self.name.to_lowercase().contains("flame")
    }

    /// Whether an engine needs it to be a material of its own: nothing a picture holds says this.
    fn apart(&self) -> bool {
        self.sheer > 0. || self.glass > 0. || self.soft > 0. && self.soft_on.is_none() || self.coat > 0. || self.sheen > 0. || self.cut.is_some() || self.through > 0. || self.other.is_some() || self.two_sided.is_some()
    }

    pub fn two_sided(&self) -> bool {
        self.two_sided.unwrap_or(self.sheer > 0. || self.cut.is_some() || self.through > 0.)
    }

    /// Its colour, how rough and how much a metal, with what it does not say taken from its name.
    pub fn guess(&self) -> (Rgb, f64, f64) {
        let g = by_name(&self.name);
        let clear = self.sheer > 0. || self.glass > 0. || self.soft > 0.;
        let c = self.color.unwrap_or(if self.glass > 0. && g.glass <= 0. { [1.; 3] } else { g.color.map(|x| x as f64) });
        (c, self.rough.unwrap_or(g.rough as f64), self.metal.unwrap_or(if clear { 0. } else { g.metal as f64 }))
    }

    /// The same but for its name and what a painting says better.
    fn as_worn(&self, name: String) -> Stuff {
        Stuff { name, ..self.clone() }
    }

    /// Says all of it of a material of a .glb. What is painted keeps its pictures.
    pub fn onto(&self, m: &mut Value) {
        let r = |x: f64| (x * 1e4).round() / 1e4;
        let three = |c: Rgb| c.map(r);
        let painted = m["pbrMetallicRoughness"]["baseColorTexture"].is_object();
        let there = if self.sheer > 0. { r(1. - self.sheer) } else { 1. };
        if painted {
            if there < 1. {
                m["pbrMetallicRoughness"]["baseColorFactor"] = json!([1., 1., 1., there]);
            }
        } else {
            // What is not said is what the name says, as in a picture of it.
            let (c, rough, metal) = self.guess();
            // Glass that has its colour by depth is clear at its face.
            let [cr, cg, cb] = three(if self.glass > 0. && self.depth.is_some_and(|d| d > 0.) { [1.; 3] } else { c });
            m["pbrMetallicRoughness"] = json!({
                "baseColorFactor": [cr, cg, cb, there],
                "metallicFactor": r(metal),
                "roughnessFactor": r(rough),
            });
        }
        let mut ext = m["extensions"].as_object().cloned().unwrap_or_default();
        if self.glow.is_some() || self.power.is_some() {
            if !m["emissiveTexture"].is_object() {
                m["emissiveFactor"] = json!(three(self.glow.or(self.color).unwrap_or([1.; 3])).map(|x| x.min(1.)));
            }
            if let Some(p) = self.power.filter(|p| *p != 1.) {
                ext.insert("KHR_materials_emissive_strength".into(), json!({"emissiveStrength": r(p)}));
            }
        }
        if there < 1. {
            m["alphaMode"] = json!("BLEND");
            // Light that falls on one side of it is seen from the other.
            ext.insert("KHR_materials_diffuse_transmission".into(), json!({"diffuseTransmissionFactor": THROUGH}));
        } else if let Some(c) = self.cut {
            m["alphaMode"] = json!("MASK");
            m["alphaCutoff"] = json!(r(c));
        }
        if there >= 1. && self.through > 0. {
            ext.insert("KHR_materials_diffuse_transmission".into(), json!({"diffuseTransmissionFactor": r(self.through), "diffuseTransmissionColorFactor": three(self.guess().0)}));
        }
        if self.two_sided() {
            m["doubleSided"] = json!(true);
        }
        if self.glass > 0. {
            ext.insert("KHR_materials_transmission".into(), json!({"transmissionFactor": r(self.glass)}));
            // Of no depth it is a pane: light goes straight through.
            if self.depth == Some(0.) {
            } else if let Some(d) = self.depth {
                ext.insert("KHR_materials_volume".into(), json!({"thicknessFactor": r(d.min(0.05)), "attenuationDistance": r(d), "attenuationColor": three(self.color.unwrap_or([1.; 3]))}));
            } else {
                // Clear glass is green along its edge, where the eye goes through a hand's breadth of it.
                let clear = self.ior.is_none_or(|i| i == 1.5) && self.color.is_none_or(|c| c == [1.; 3]) && self.rough.unwrap_or(0.) < 0.2;
                ext.insert("KHR_materials_volume".into(), if clear { json!({"thicknessFactor": 0.01, "attenuationDistance": 0.08, "attenuationColor": [0.60, 0.80, 0.72]}) } else { json!({"thicknessFactor": 0.01}) });
            }
        }
        if let Some(i) = self.ior {
            ext.insert("KHR_materials_ior".into(), json!({"ior": r(i)}));
        }
        if self.coat > 0. {
            ext.insert("KHR_materials_clearcoat".into(), json!({"clearcoatFactor": r(self.coat), "clearcoatRoughnessFactor": r(self.coat_rough.unwrap_or(0.04))}));
        }
        if self.sheen > 0. {
            let c = self.nap().map(|x| r(x * self.sheen));
            ext.insert("KHR_materials_sheen".into(), json!({"sheenColorFactor": c, "sheenRoughnessFactor": 0.4}));
        }
        if !ext.is_empty() {
            m["extensions"] = Value::Object(ext);
        }
        // glTF has no word yet for light under a surface; this crate and its importers read it here.
        let mut own = Map::new();
        if self.sheer > 0. {
            own.insert("sheer".into(), json!(r(self.sheer)));
        }
        if self.soft > 0. {
            own.insert("soft".into(), json!(r(self.soft)));
            if let Some(t) = self.soft_on { own.insert("soft_on".into(), json!(t)); }
            // The colour light takes on under it: a picture of the face says it too late.
            own.insert("under".into(), json!(three(self.guess().0)));
        }
        if self.marks || self.through > 0. || self.other.is_some() { own.insert("marks".into(), json!(true)); }
        if self.through > 0. { own.insert("through".into(), json!(r(self.through))); }
        // One with a picture of its leaves has its own colour in that, and says how much of it the other one is.
        let pictured = self.leaf.is_some() && painted;
        if let Some(o) = self.other { own.insert("other".into(), json!(three(if pictured { let c = self.guess().0; std::array::from_fn(|k| o[k] / c[k].max(1e-3)) } else { o }))); }
        if pictured { own.insert("leaf".into(), json!(true)); }
        if !m["extras"].is_object() {
            m["extras"] = json!({});
        }
        m["extras"]["relay"] = Value::Object(own);
    }

    /// The colour of its nap: its own, lighter; velvet is not grey at its edge.
    fn nap(&self) -> Rgb {
        self.sheen_color.unwrap_or_else(|| self.color.unwrap_or([0.6; 3]).map(nap))
    }

    /// What a game's material needs to look so, for a script of another engine. Unreal's importer reads the .glb, and
    /// Godot gets it as files (`crate::godot`).
    pub fn needs(&self) -> Value {
        let r = |x: f64| (x * 1e4).round() / 1e4;
        let mut v = json!({"blend": if self.sheer > 0. || self.glass > 0. { "translucent" } else if self.cut.is_some() { "masked" } else { "opaque" }});
        let mut say = |k: &str, x: Value| v[k] = x;
        if self.two_sided() { say("two_sided", json!(true)); }
        if self.sheer > 0. { say("opacity", json!(r(1. - self.sheer))); }
        if let Some(p) = self.power.or(self.glow.map(|_| 1.)) { say("emissive_strength", json!(r(p))); }
        if let Some(c) = self.cut { say("cutoff", json!(r(c))); }
        let kind = if self.sheer > 0. { "sheer" } else if self.glass > 0. { "glass" } else if self.through > 0. { "foliage" } else if self.soft > 0. { "subsurface" } else if self.coat > 0. { "clear_coat" } else if self.sheen > 0. { "cloth" } else { "lit" };
        say("shading", json!(kind));
        if self.soft > 0. { say("scatter_cm", json!(r(self.soft * 100.))); }
        if let Some(t) = self.soft_on { say("scatter_on_tile", json!(t)); }
        if self.through > 0. { say("through", json!(r(self.through))); }
        if let Some(o) = self.other { say("other_color", json!(o.map(r))); }
        if self.coat > 0. { say("coat", json!([r(self.coat), r(self.coat_rough.unwrap_or(0.04))])); }
        if self.sheen > 0. { say("sheen", json!(r(self.sheen))); }
        if self.glass > 0. { say("ior", json!(self.ior.unwrap_or(1.5))); }
        v
    }
}

/// How light a cloth's nap is, of its colour: lighter, and as deep a colour still. Light that comes back along the hairs went through dyed fibre.
pub fn nap(x: f64) -> f64 {
    0.9 * x.max(0.).powf(0.65) + 0.02
}

/// How much of the light a sheer cloth stops goes on through it.
pub const THROUGH: f64 = 0.45;

/// What each material of a model's file is, by its name there: one painted alone keeps what it is in
/// its set, and a set of several has only what they all may share, how bright it glows.
pub fn worn(model: &str, texture: Option<&Texture>, all: &[Stuff]) -> Vec<Stuff> {
    let mut out: Vec<Stuff> = all.to_vec();
    let Some(t) = texture.filter(|_| !all.is_empty()) else { return out };
    let own: Vec<&String> = t.mats.iter().map(|m| &m.0).filter(|m| !t.sets.iter().any(|s| s.mats.contains(m))).collect();
    let sets = t.sets.iter().map(|s| (format!("M_{}_{}", bare(model), s.name), s.mats.iter().collect::<Vec<_>>()));
    for (name, mats) in std::iter::once((format!("M_{}", bare(model)), own)).chain(sets) {
        let of: Vec<&Stuff> = all.iter().filter(|s| mats.contains(&&s.name)).collect();
        match of[..] {
            [] => {}
            [one] if mats.len() == 1 => out.push(one.as_worn(name)),
            _ => {
                let power = of.iter().filter_map(|s| s.power.or(s.glow.map(|_| 1.))).reduce(f64::max);
                // Light goes under the skin where the skin is, whatever else is in its set.
                let skin = of.iter().find(|s| s.soft > 0. && s.soft_on.is_some());
                if power.is_some() || skin.is_some() {
                    out.push(Stuff { name, power, color: skin.and_then(|s| s.color), soft: skin.map_or(0., |s| s.soft), soft_on: skin.and_then(|s| s.soft_on), ..Default::default() });
                }
            }
        }
    }
    out
}

/// Gives every asset and figure what it is made of, once the whole recipe is read.
pub fn settle(r: &mut Recipe, all: Vec<Stuff>) -> Result<(), (Span, String)> {
    let mut known: Vec<String> = Vec::new();
    let mut used = vec![false; all.len()];
    let mut give = |text: &str, texture: &mut Option<Texture>| -> Result<Vec<Stuff>, (Span, String)> {
        let mut own = Vec::new();
        for (s, u) in all.iter().zip(&mut used) {
            if text.contains(&serde_json::to_string(&s.name).unwrap_or_default()) {
                *u = true;
                own.push(s.clone());
            }
        }
        if let Some(t) = texture {
            // The nap of a painted cloth is of its paint's colour: grey, it lay on velvet as a film of dust.
            for s in own.iter_mut().filter(|s| s.sheen > 0. && s.color.is_none() && s.sheen_color.is_none()) { s.sheen_color = t.mats.iter().find(|m| m.0 == s.name).and_then(|m| m.1.tone()).map(|c| c.map(nap)) }
            for s in &own { if s.burns() && !t.mats.iter().any(|m| m.0 == s.name) { alight(t, s) } }
            own.iter().try_for_each(|s| fit(t, s))?;
        }
        Ok(own)
    };
    for a in &mut r.assets {
        known.extend(a.parts.iter().map(|p| p.mat.clone()));
        a.stuffs = give(&serde_json::to_string(a).unwrap_or_default(), &mut a.texture)?;
    }
    for f in &mut r.figures {
        known.extend(f.parts.iter().map(|p| p.part.mat.clone()).chain(f.hung.iter().map(|h| h.mat.clone())));
        // What its chains are of is not in its text.
        let hung: Vec<&String> = f.hung.iter().map(|h| &h.mat).collect();
        let text = serde_json::to_string(f).unwrap_or_default() + &serde_json::to_string(&hung).unwrap_or_default();
        f.stuffs = give(&text, &mut f.texture)?;
        // A wing's skin is thin: light behind it shows in it, unless something else is said of it.
        if f.beast.as_ref().is_some_and(|b| b.winged()) && !f.stuffs.iter().any(|s| s.name == "Membrane") {
            let web = Stuff { name: "Membrane".into(), rough: Some(0.55), ..Stuff::like("leaf").unwrap_or_default() };
            // In a set with others, as told, it is as they are.
            if f.texture.as_mut().is_none_or(|t| fit(t, &web).is_ok()) { f.stuffs.push(web) }
        }
        // A chain hangs apart and is not in the pictures: it is of the gold the rest of her gold is painted as.
        for m in hung {
            if !f.stuffs.iter().any(|s| s.name == *m) {
                f.stuffs.extend(f.texture.as_ref().and_then(|t| t.mats.iter().find(|x| x.0 == *m)).and_then(|x| plainly(m, &x.1)));
            }
        }
    }
    for (s, _) in all.iter().zip(used).filter(|(_, u)| !u) {
        let names: Vec<&str> = known.iter().map(String::as_str).collect();
        let near = crate::starlib::nearest(&s.name, &names).map(str::to_string);
        r.warnings.push(Warning { at: s.span.clone(), message: format!("material({:?}) is of nothing this recipe makes", s.name), fix: near.map_or_else(|| "give a part mat= that name, or leave it out".into(), |n| format!("material({n:?}, ..)")) });
    }
    Ok(())
}

/// A painted material as one colour, one roughness and one metal: what most of it is.
pub(crate) fn plainly(name: &str, m: &super::Mat) -> Option<Stuff> {
    let mut s = Stuff { name: name.to_string(), ..Default::default() };
    for l in m.layers.iter().filter(|l| !l.multiply && l.alpha.is_none()) {
        let much = l.mask.as_ref().map_or(1., |m| usual(m).clamp(0., 1.));
        let mix = |a: f64, b: f64| a + (b - a) * much;
        let one = |x: &Field| usual(x).clamp(0., 1.);
        if let Some(c) = &l.color {
            let c = match c {
                Paint::One(c) => *c,
                Paint::Scan { of, tint, .. } => tint.plain(of),
                Paint::Ramp(f, of) => {
                    let at = one(f) * (of.len() - 1) as f64;
                    let (i, k) = (at as usize, at.fract());
                    let n = of[(i + 1).min(of.len() - 1)];
                    std::array::from_fn(|j| of[i][j] + (n[j] - of[i][j]) * k)
                }
            };
            s.color = Some(s.color.map_or(c, |a| std::array::from_fn(|j| mix(a[j], c[j]))));
        }
        for (to, of) in [(&mut s.rough, &l.rough), (&mut s.metal, &l.metal)] {
            if let Some(x) = of { *to = Some(to.map_or(one(x), |a| mix(a, one(x)))) }
        }
    }
    s.color.is_some().then_some(s)
}

/// What a field is over most of a plain surface: no edge, no hollow, no mark, noise at its middle.
fn usual(f: &Field) -> f64 {
    match f {
        Field::Num(x) => *x,
        Field::Scan { of, is, .. } => if *is == super::scan::Is::Rough { super::scan::rough(of) } else { 0. },
        Field::Noise(p) if matches!(p.kind, Kind::Spots | Kind::Scratches) => 0.,
        Field::Noise(_) | Field::Part | Field::Tall | Field::Wave { .. } => 0.5,
        Field::Ao(_) => 1.,
        Field::Op { how, of } => of.iter().map(usual).reduce(match how { How::Add => |a, b| a + b, How::Sub => |a, b| a - b, How::Mul => |a, b| a * b, How::Min => f64::min, How::Max => f64::max }).unwrap_or(0.),
        Field::Step { of, a, b } => { let t = ((usual(of) - a) / (b - a)).clamp(0., 1.); t * t * (3. - 2. * t) }
        Field::Pow { of, by } => usual(of).max(0.).powf(*by),
        _ => 0.,
    }
}

/// Makes room in how a model is painted for a material that is more than its pictures.
/// Paints a flame nobody painted: nearly out and blue at its foot, dark round the wick, white hot above it and deep orange to its tip. Of one
/// colour all over it is a drop of paint.
fn alight(t: &mut Texture, s: &Stuff) {
    let c = s.glow.or(s.color).unwrap_or([1., 0.72, 0.42]);
    let of = |r: f64, g: f64, b: f64| [c[0] * r, c[1] * g, c[2] * b];
    let up = Field::Tall.curve(&[[0., 0.], [0.07, 0.17], [0.17, 0.33], [0.36, 0.5], [0.62, 0.67], [0.84, 0.83], [1., 1.]]);
    let glow = Paint::Ramp(up, vec![[0.003, 0.010, 0.060], [0.030, 0.022, 0.050], of(0.34, 0.24, 0.16), of(1., 1., 1.), of(1., 0.86, 0.66), of(0.66, 0.40, 0.18), of(0.16, 0.05, 0.02)]);
    t.mats.push((s.name.clone(), super::Mat { layers: vec![Layer { color: Some(Paint::One([0.02; 3])), rough: Some(Field::Num(0.9)), metal: Some(Field::Num(0.)), glow: Some(glow), ..Default::default() }] }));
    let name: String = bare(&s.name).chars().map(|c| if c.is_ascii_alphanumeric() { c } else { '_' }).collect();
    t.sets.push(Set { name, mats: vec![s.name.clone()], size: 256, margin: 2 });
}

fn fit(t: &mut Texture, s: &Stuff) -> Result<(), (Span, String)> {
    let Some(m) = t.mats.iter_mut().find(|m| m.0 == s.name) else { return Ok(()) };
    if let Some(g) = s.glow.filter(|_| !m.1.layers.iter().any(|l| l.glow.is_some())) {
        m.1.layers.push(Layer { glow: Some(Paint::One(g)), ..Default::default() });
    }
    if !s.apart() {
        return Ok(());
    }
    if let Some(set) = t.sets.iter().find(|x| x.mats.contains(&s.name)) {
        if set.mats.len() > 1 {
            return Err((s.span.clone(), format!("material({:?}) is seen through, soft, coated or cut, so it needs a set to itself, and texture() has it in {:?} with others: sets={{..., {:?}: [{:?}]}}", s.name, set.name, bare(&s.name), s.name)));
        }
        return Ok(());
    }
    // Alone in the model's own set already; or a set of its own is made for it.
    if t.mats.iter().filter(|m| !t.sets.iter().any(|x| x.mats.contains(&m.0))).count() > 1 {
        let name: String = bare(&s.name).chars().map(|c| if c.is_ascii_alphanumeric() { c } else { '_' }).collect();
        t.sets.push(Set { name, mats: vec![s.name.clone()], size: (t.size / 2).max(256), margin: t.margin });
    }
    Ok(())
}

/// A .glb whose materials are what was said of them.
pub fn dressed(glb: Vec<u8>, stuffs: &[Stuff]) -> Vec<u8> {
    if stuffs.is_empty() || glb.len() < 20 {
        return glb;
    }
    let end = 20 + u32::from_le_bytes([glb[12], glb[13], glb[14], glb[15]]) as usize;
    let Some(mut doc) = glb.get(20..end).and_then(|t| serde_json::from_slice::<Value>(t).ok()) else { return glb };
    let mut said = vec![false; doc["materials"].as_array().map_or(0, Vec::len)];
    let mut more = Vec::new();
    leafed(&mut doc, stuffs, glb.len() - (end + 8).min(glb.len()), &mut more);
    for (m, y) in doc["materials"].as_array_mut().into_iter().flatten().zip(&mut said) {
        if let Some(s) = stuffs.iter().find(|s| m["name"] == *s.name) {
            s.onto(m);
            *y = true;
        }
    }
    if !said.contains(&true) {
        return glb;
    }
    let mut take = |k: &str| match doc[k].take() { Value::Array(a) => a, _ => Vec::new() };
    let (mut accessors, mut views) = (take("accessors"), take("bufferViews"));
    uncoloured(&mut doc, &mut accessors, &mut views);
    (doc["accessors"], doc["bufferViews"]) = (json!(accessors), json!(views));
    listed(&mut doc);
    let mut text = serde_json::to_vec(&doc).expect("json");
    while !text.len().is_multiple_of(4) {
        text.push(b' ');
    }
    let mut out = Vec::with_capacity(20 + text.len() + glb.len() - end + more.len());
    out.extend_from_slice(&glb[..8]);
    out.extend_from_slice(&((20 + text.len() + glb.len() - end + more.len()) as u32).to_le_bytes());
    out.extend_from_slice(&(text.len() as u32).to_le_bytes());
    out.extend_from_slice(b"JSON");
    out.extend_from_slice(&text);
    let bin = out.len();
    out.extend_from_slice(&glb[end..]);
    if !more.is_empty() {
        out.extend_from_slice(&more);
        let long = (out.len() - bin - 8) as u32;
        out[bin..bin + 4].copy_from_slice(&long.to_le_bytes());
    }
    out
}

/// Lays the pictures of their leaves on the materials that have some and are not painted: put after what the file holds, `had` bytes.
fn leafed(doc: &mut Value, stuffs: &[Stuff], had: usize, more: &mut Vec<u8>) {
    for i in 0..doc["materials"].as_array().map_or(0, Vec::len) {
        let m = &doc["materials"][i];
        let Some((s, leaf)) = stuffs.iter().find(|s| m["name"] == *s.name).and_then(|s| Some((s, s.leaf?))) else { continue };
        if m["pbrMetallicRoughness"]["baseColorTexture"].is_object() { continue }
        let (color, rough, _) = s.guess();
        let made = leaf.pictures(color, s.other.unwrap_or(color));
        let mut add = |doc: &mut Value, bytes: &[u8], end: &str| -> Value {
            for k in ["bufferViews", "images", "textures"] { if !doc[k].is_array() { doc[k] = json!([]) } }
            let list = |doc: &mut Value, k: &str, v: Value| -> usize { let a = doc[k].as_array_mut().expect("just made"); a.push(v); a.len() - 1 };
            let view = list(doc, "bufferViews", json!({"buffer": 0, "byteOffset": had + more.len(), "byteLength": bytes.len()}));
            more.extend_from_slice(bytes);
            while !more.len().is_multiple_of(4) { more.push(0) }
            let image = list(doc, "images", json!({"mimeType": "image/png", "name": format!("T_{}_{end}", bare(&s.name)), "bufferView": view}));
            json!({"index": list(doc, "textures", json!({"source": image}))})
        };
        let (color, way) = (add(doc, &made[0], "BC"), add(doc, &made[1], "N"));
        let m = &mut doc["materials"][i];
        m["pbrMetallicRoughness"] = json!({"baseColorTexture": color, "metallicFactor": 0., "roughnessFactor": (rough * 1e4).round() / 1e4});
        m["normalTexture"] = way;
    }
    if !more.is_empty() { doc["buffers"][0]["byteLength"] = json!(had + more.len()) }
}

/// Whether a file's material was said by a recipe of this crate.
pub fn is_said(m: &Value) -> bool {
    m["extras"]["relay"].is_object()
}

/// glTF multiplies a material's colour by the vertex colour, and ours holds wear and dirt: what has a
/// colour of its own does without. Where it is read all the same (a leaf's own shade and its wind, how wet a land is)
/// it goes as two more pairs of UVs, which no viewer lays on and no engine takes for a colour to bend: Unreal
/// keeps a mesh's colours as sRGB. They are the same bytes, looked at by twos.
pub fn uncoloured(doc: &mut Value, accessors: &mut Vec<Value>, views: &mut [Value]) {
    // A coat's layers are coloured by their points alone.
    let said: Vec<bool> = doc["materials"].as_array().into_iter().flatten().map(|m| is_said(m) && !crate::groom::pelt::is_pelt(m)).collect();
    let read: Vec<bool> = doc["materials"].as_array().into_iter().flatten().map(|m| m["extras"]["relay"]["marks"] == true).collect();
    let mut twos: Vec<(u64, usize)> = Vec::new();
    for p in doc["meshes"].as_array_mut().into_iter().flatten().flat_map(|m| m["primitives"].as_array_mut().into_iter().flatten()) {
        let Some(m) = p["material"].as_u64().map(|i| i as usize).filter(|i| said.get(*i) == Some(&true)) else { continue };
        let Some(a) = p["attributes"].as_object_mut() else { continue };
        let Some(c) = a.remove("COLOR_0").and_then(|c| c.as_u64()).filter(|_| read[m]) else { continue };
        let first = twos.iter().find(|t| t.0 == c).map(|t| t.1).unwrap_or_else(|| {
            let of = accessors[c as usize].clone();
            views[of["bufferView"].as_u64().unwrap_or(0) as usize]["byteStride"] = json!(4);
            for k in 0..2 {
                let mut two = of.clone();
                two["type"] = json!("VEC2");
                if k == 1 { two["byteOffset"] = json!(of["byteOffset"].as_u64().unwrap_or(0) + 2) }
                accessors.push(two);
            }
            twos.push((c, accessors.len() - 2));
            accessors.len() - 2
        });
        for (k, name) in MARKS.iter().enumerate() { a.insert((*name).into(), json!(first + k)); }
    }
}

/// Where a point's colour stands in a file when it is no colour: red and green, then blue and how it moves.
pub const MARKS: [&str; 2] = ["TEXCOORD_1", "TEXCOORD_2"];

/// glTF wants the extensions a file uses named at its top.
pub fn listed(doc: &mut Value) {
    let mut all: Vec<String> = doc["extensionsUsed"].as_array().into_iter().flatten().filter_map(|x| x.as_str().map(str::to_string)).collect();
    let had = all.len();
    for m in doc["materials"].as_array().into_iter().flatten() {
        let pictures = [&m["pbrMetallicRoughness"]["baseColorTexture"], &m["pbrMetallicRoughness"]["metallicRoughnessTexture"], &m["normalTexture"], &m["occlusionTexture"], &m["emissiveTexture"]];
        for k in std::iter::once(m).chain(pictures).filter_map(|x| x["extensions"].as_object()).flat_map(|x| x.keys()) {
            if !all.contains(k) {
                all.push(k.clone());
            }
        }
    }
    if all.len() > had {
        doc["extensionsUsed"] = json!(all);
    }
}

/// What a painted material keeps of what was said of it: `said` is it unpainted, `painted` with its pictures.
pub fn over(said: &Value, painted: Value) -> Value {
    if !is_said(said) {
        return painted;
    }
    let mut out = said.clone();
    let there = &said["pbrMetallicRoughness"]["baseColorFactor"][3];
    // Hair is no metal, and says in that channel which hair is which.
    let hair = said["extras"]["relay"]["hair"].is_object();
    for (k, v) in painted.as_object().into_iter().flatten() {
        // Each says its own: this one how light goes through it, that one its fine tiles.
        if let (true, Some(more), true) = (k == "extras", v.as_object(), out[k].is_object()) {
            more.iter().for_each(|(k, v)| out["extras"][k] = v.clone());
            continue;
        }
        out[k] = v.clone();
    }
    if there.as_f64().is_some_and(|a| a < 1.) {
        out["pbrMetallicRoughness"]["baseColorFactor"] = json!([1., 1., 1., there]);
    }
    if crate::groom::pelt::is_pelt(said) {
        out["doubleSided"] = said["doubleSided"].clone();
        out["pbrMetallicRoughness"]["baseColorFactor"] = said["pbrMetallicRoughness"]["baseColorFactor"].clone();
    }
    if hair { out["pbrMetallicRoughness"]["metallicFactor"] = json!(0.) }
    out
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn every_kind_is_whole_and_says_what_it_needs() {
        for k in KINDS {
            let s = Stuff { name: "X".into(), ..Stuff::like(k).unwrap() };
            let mut m = json!({"name": "X"});
            s.onto(&mut m);
            assert!(is_said(&m) && m["pbrMetallicRoughness"]["baseColorFactor"].as_array().unwrap().iter().all(|x| (0. ..=1.).contains(&x.as_f64().unwrap())), "{k}: {m}");
            assert!(s.needs()["blend"].is_string());
            // A blend and a cut are one or the other.
            assert_eq!(m["alphaMode"] == "BLEND", s.sheer > 0., "{k}");
        }
        assert!(Stuff::like("veal").is_none());
        let mut m = json!({"name": "X"});
        Stuff { name: "X".into(), ..Stuff::like("ember").unwrap() }.onto(&mut m);
        assert_eq!(m["extensions"]["KHR_materials_emissive_strength"]["emissiveStrength"], json!(6.));
    }

    #[test]
    fn a_painted_one_keeps_its_pictures_and_what_it_is() {
        let mut said = json!({"name": "M_Saint_Veil"});
        Stuff { name: "M_Saint_Veil".into(), ..Stuff::like("veil").unwrap() }.onto(&mut said);
        let m = over(&said, json!({"name": "M_Saint_Veil", "pbrMetallicRoughness": {"baseColorTexture": {"index": 0}}}));
        assert!(m["alphaMode"] == "BLEND" && m["pbrMetallicRoughness"]["baseColorTexture"]["index"] == 0 && m["pbrMetallicRoughness"]["baseColorFactor"][3] == json!(0.38), "{m}");
    }
}
