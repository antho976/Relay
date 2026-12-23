//! Colours as web pages write them, turned to the `#RRGGBB` a design holds: what an agent used to
//! CSS writes in a markup (`rgba(0,0,0,.3)`, `oklch(70% .1 200)`, `slategray`, `transparent`).

use super::parse_color;
use serde_json::Value;

/// CSS's named colours, each name with its value.
const NAMED: &str = "aliceblue f0f8ff antiquewhite faebd7 aqua 00ffff aquamarine 7fffd4 azure f0ffff beige f5f5dc bisque ffe4c4 black 000000 blanchedalmond ffebcd blue 0000ff \
blueviolet 8a2be2 brown a52a2a burlywood deb887 cadetblue 5f9ea0 chartreuse 7fff00 chocolate d2691e coral ff7f50 cornflowerblue 6495ed cornsilk fff8dc crimson dc143c cyan 00ffff \
darkblue 00008b darkcyan 008b8b darkgoldenrod b8860b darkgray a9a9a9 darkgreen 006400 darkgrey a9a9a9 darkkhaki bdb76b darkmagenta 8b008b darkolivegreen 556b2f darkorange ff8c00 \
darkorchid 9932cc darkred 8b0000 darksalmon e9967a darkseagreen 8fbc8f darkslateblue 483d8b darkslategray 2f4f4f darkslategrey 2f4f4f darkturquoise 00ced1 darkviolet 9400d3 \
deeppink ff1493 deepskyblue 00bfff dimgray 696969 dimgrey 696969 dodgerblue 1e90ff firebrick b22222 floralwhite fffaf0 forestgreen 228b22 fuchsia ff00ff gainsboro dcdcdc \
ghostwhite f8f8ff gold ffd700 goldenrod daa520 gray 808080 green 008000 greenyellow adff2f grey 808080 honeydew f0fff0 hotpink ff69b4 indianred cd5c5c indigo 4b0082 ivory fffff0 \
khaki f0e68c lavender e6e6fa lavenderblush fff0f5 lawngreen 7cfc00 lemonchiffon fffacd lightblue add8e6 lightcoral f08080 lightcyan e0ffff lightgoldenrodyellow fafad2 \
lightgray d3d3d3 lightgreen 90ee90 lightgrey d3d3d3 lightpink ffb6c1 lightsalmon ffa07a lightseagreen 20b2aa lightskyblue 87cefa lightslategray 778899 lightslategrey 778899 \
lightsteelblue b0c4de lightyellow ffffe0 lime 00ff00 limegreen 32cd32 linen faf0e6 magenta ff00ff maroon 800000 mediumaquamarine 66cdaa mediumblue 0000cd mediumorchid ba55d3 \
mediumpurple 9370db mediumseagreen 3cb371 mediumslateblue 7b68ee mediumspringgreen 00fa9a mediumturquoise 48d1cc mediumvioletred c71585 midnightblue 191970 mintcream f5fffa \
mistyrose ffe4e1 moccasin ffe4b5 navajowhite ffdead navy 000080 oldlace fdf5e6 olive 808000 olivedrab 6b8e23 orange ffa500 orangered ff4500 orchid da70d6 palegoldenrod eee8aa \
palegreen 98fb98 paleturquoise afeeee palevioletred db7093 papayawhip ffefd5 peachpuff ffdab9 peru cd853f pink ffc0cb plum dda0dd powderblue b0e0e6 purple 800080 \
rebeccapurple 663399 red ff0000 rosybrown bc8f8f royalblue 4169e1 saddlebrown 8b4513 salmon fa8072 sandybrown f4a460 seagreen 2e8b57 seashell fff5ee sienna a0522d silver c0c0c0 \
skyblue 87ceeb slateblue 6a5acd slategray 708090 slategrey 708090 snow fffafa springgreen 00ff7f steelblue 4682b4 tan d2b48c teal 008080 thistle d8bfd8 tomato ff6347 \
turquoise 40e0d0 violet ee82ee wheat f5deb3 white ffffff whitesmoke f5f5f5 yellow ffff00 yellowgreen 9acd32 transparent 00000000 none 00000000";

/// `text` as the colour a design holds, when it is one written another way: a CSS name, a function
/// (`rgb`, `rgba`, `hsl`, `hsla`, `oklch`, `oklab`), or hex digits that forgot their `#` or have
/// four (`#0008`). `None` for a colour a design already reads, and for what is no colour.
pub(super) fn color(text: &str) -> Option<String> {
    let text = text.trim();
    if text.starts_with('$') || parse_color(text).is_some() {
        return None;
    }
    let lower = text.to_ascii_lowercase();
    if let Some(short) = lower.strip_prefix('#').filter(|hex| hex.len() == 4 && hex.bytes().all(|b| b.is_ascii_hexdigit())) {
        return Some(short.chars().fold("#".to_string(), |out, c| format!("{out}{c}{c}")));
    }
    let mut words = NAMED.split_whitespace();
    while let (Some(name), Some(hex)) = (words.next(), words.next()) {
        if name == lower {
            return Some(format!("#{}", hex.to_ascii_uppercase()));
        }
    }
    if matches!(lower.len(), 6 | 8) && lower.bytes().all(|b| b.is_ascii_hexdigit()) {
        return Some(format!("#{lower}"));
    }
    let (name, inner) = lower.strip_suffix(')')?.split_once('(')?;
    // Numbers apart by blanks or commas, the last after a slash an opacity; `%` and `deg` as said.
    let parts: Vec<(f64, &str)> = inner.split(|c: char| c.is_whitespace() || c == ',' || c == '/').filter(|part| !part.is_empty())
        .map(|part| {
            let end = part.find(|c: char| !(c.is_ascii_digit() || matches!(c, '.' | '-' | '+'))).unwrap_or(part.len());
            Some((if part == "none" { 0. } else { part[..end].parse::<f64>().ok()? }, if part == "none" { "" } else { &part[end..] }))
        }).collect::<Option<_>>()?;
    let [a, b, c, ..] = parts[..] else { return None };
    if parts.len() > 4 {
        return None;
    }
    // A share of `whole`: a percent, or the number itself.
    let of = |(n, unit): (f64, &str), whole: f64| if unit == "%" { n / 100. * whole } else { n };
    let turn = |(n, unit): (f64, &str)| match unit {
        "turn" => n * 360.,
        "rad" => n.to_degrees(),
        _ => n,
    };
    let [r, g, b] = match name {
        "rgb" | "rgba" => [a, b, c].map(|part| of(part, 255.) / 255.),
        "hsl" | "hsla" => {
            let share = |part: (f64, &str)| (part.0 / 100.).clamp(0., 1.);
            let (h, s, l) = (turn(a).rem_euclid(360.) / 30., share(b), share(c));
            let at = |n: f64| {
                let k = (n + h) % 12.;
                l - s * l.min(1. - l) * (k - 3.).min(9. - k).clamp(-1., 1.)
            };
            [at(0.), at(8.), at(4.)]
        }
        "oklch" => {
            let (chroma, hue) = (of(b, 0.4), turn(c).to_radians());
            oklab(of(a, 1.), chroma * hue.cos(), chroma * hue.sin())
        }
        "oklab" => oklab(of(a, 1.), of(b, 0.4), of(c, 0.4)),
        _ => return None,
    };
    let byte = |v: f64| (v.clamp(0., 1.) * 255.).round() as u8;
    let alpha = parts.get(3).map_or(255, |part| byte(of(*part, 1.)));
    let solid = format!("#{:02X}{:02X}{:02X}", byte(r), byte(g), byte(b));
    Some(if alpha == 255 { solid } else { format!("{solid}{alpha:02X}") })
}

/// Oklab as sRGB, each from 0 to 1 where the screen can show it.
fn oklab(l: f64, a: f64, b: f64) -> [f64; 3] {
    let cube = |v: f64| v * v * v;
    let (l, m, s) = (cube(l + 0.3963377774 * a + 0.2158037573 * b), cube(l - 0.1055613458 * a - 0.0638541728 * b), cube(l - 0.0894841775 * a - 1.2914855480 * b));
    let curve = |v: f64| if v <= 0.0031308 { 12.92 * v } else { 1.055 * v.powf(1. / 2.4) - 0.055 };
    [
        curve(4.0767416621 * l - 3.3077115913 * m + 0.2309699292 * s),
        curve(-1.2684380046 * l + 2.6097574011 * m - 0.3413193965 * s),
        curve(-0.0041960863 * l - 0.7034186147 * m + 1.7076147010 * s),
    ]
}

/// `text`, words among which some are colours (`0 4 12 rgba(0, 0, 0, .3)`), with each of those as
/// a design holds it. A function's own blanks and commas stay with it.
pub(super) fn colors(text: &str) -> String {
    let (mut out, mut word, mut depth) = (Vec::new(), String::new(), 0u32);
    for c in text.chars() {
        if c.is_whitespace() && depth == 0 {
            if !word.is_empty() {
                out.push(std::mem::take(&mut word));
            }
            continue;
        }
        match c {
            '(' => depth += 1,
            ')' => depth = depth.saturating_sub(1),
            _ => {}
        }
        word.push(c);
    }
    if !word.is_empty() {
        out.push(word);
    }
    out.into_iter().map(|word| match word.strip_suffix(',') {
        _ if !word.contains(|c: char| c.is_ascii_alphabetic() || c == '#') => word,
        Some(bare) => color(bare).unwrap_or(word.clone()),
        None => color(&word).unwrap_or(word),
    }).collect::<Vec<_>>().join(" ")
}

/// The colours in a value written as JSON, each under a key that holds one.
pub(super) fn colors_in(value: &mut Value) {
    match value {
        Value::Object(map) => for (key, value) in map {
            match value {
                Value::String(text) if matches!(key.as_str(), "color" | "fill" | "stroke") => if let Some(hex) = color(text) { *text = hex },
                Value::Array(list) if key == "colors" => for one in list {
                    if let Some(hex) = one.as_str().and_then(color) { *one = Value::String(hex) }
                },
                _ => colors_in(value),
            }
        },
        Value::Array(list) => list.iter_mut().for_each(colors_in),
        _ => {}
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use serde_json::json;

    #[test]
    fn a_web_pages_colours_are_a_designs() {
        for (text, hex) in [
            ("red", "#FF0000"), ("SlateGray", "#708090"), ("transparent", "#00000000"), ("#0008", "#00000088"), ("1a2b3c", "#1a2b3c"),
            ("rgb(255, 128, 0)", "#FF8000"), ("rgba(0,0,0,.5)", "#00000080"), ("rgb(100% 0% 0% / 50%)", "#FF000080"),
            ("hsl(120, 100%, 25%)", "#008000"), ("hsl(210deg 100% 50% / 0.5)", "#0080FF80"),
            ("oklch(0.62796 0.25768 29.234)", "#FF0000"), ("oklch(100% 0 0)", "#FFFFFF"), ("oklab(0 0 0)", "#000000"),
        ] {
            assert_eq!(color(text).as_deref(), Some(hex), "{text}");
        }
        for text in ["#fff", "$ink", "reddish", "rgb(1,2)", "rgb(a,b,c)", "url(x)", "", "calc(1 2 3)"] {
            assert_eq!(color(text), None, "{text}");
        }
    }

    #[test]
    fn colours_among_other_words_and_in_json_are_found() {
        assert_eq!(colors("0 4 12 rgba(0, 0, 0, .5)"), "0 4 12 #00000080");
        assert_eq!(colors("linear 90 red, $ink #fff"), "linear 90 #FF0000 $ink #fff");
        let mut value = json!({"kind": "linear", "stops": [{"at": 0, "color": "red"}], "name": "red", "colors": ["blue", "$ink"]});
        colors_in(&mut value);
        assert_eq!(value, json!({"kind": "linear", "stops": [{"at": 0, "color": "#FF0000"}], "name": "red", "colors": ["#0000FF", "$ink"]}));
    }
}
