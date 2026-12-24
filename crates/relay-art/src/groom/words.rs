//! The colours hair has by itself, by the words people have for them.

/// As a head of it looks in daylight: a colour picked from a photograph has the lamp's in it, and hair is seldom as
/// strong a yellow or a red as one thinks.
pub const WORDS: [(&str, &str); 23] = [
    ("black", "#17130f"), ("dark brown", "#2e211a"), ("brown", "#4b3627"), ("chestnut", "#54301f"), ("light brown", "#705540"), ("dark blonde", "#8c6c4c"),
    ("blonde", "#b58f66"), ("light blonde", "#d0b38c"), ("platinum", "#ddd0b6"), ("strawberry", "#a87a55"), ("ginger", "#97532c"), ("red", "#7f3a1f"),
    ("auburn", "#5b2c1e"), ("dark grey", "#55524f"), ("grey", "#83807c"), ("silver", "#b4b3b2"), ("white", "#dedbd5"), ("salt and pepper", "#625d58"),
    ("pink", "#c4788e"), ("purple", "#5b3f78"), ("blue", "#33538c"), ("teal", "#2f7f8c"), ("green", "#3f6b48"),
];

/// What is no one colour but two sorts of hair: the darker, and the share of white ones among it.
pub fn mixed(said: &str) -> Option<(&'static str, f32)> { (color(said) == color("salt and pepper")).then_some(("#332d29", 0.45)) }

/// The colour of such a word, or what words there are.
pub fn color(said: &str) -> Result<&'static str, String> {
    let s = said.trim().to_lowercase().replace(['-', '_'], " ").replace("blond ", "blonde ").replace("gray", "grey");
    let s = if s.ends_with("blond") { s + "e" } else { s };
    WORDS.iter().find(|w| w.0 == s).map(|w| w.1).ok_or_else(|| format!("a colour, \"#8a6b4f\", or a word for hair: {}", WORDS.map(|w| w.0).join(", ")))
}
