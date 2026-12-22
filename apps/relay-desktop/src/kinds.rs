//! What kind of file a path is, as the trees show it: its icon and the icon's colour
//! (design 55, sheet 12). One table for Changes and Files, so a file looks the same in both.

/// The icon and its colour for the file at `path`.
pub fn of(path: &str) -> (&'static str, u32) {
    let name = path.rsplit('/').next().unwrap_or(path);
    let lower = name.to_ascii_lowercase();
    let extension = lower.rsplit_once('.').map_or("", |(_, extension)| extension);
    match lower.as_str() {
        ".gitignore" | ".gitattributes" | ".gitmodules" | ".relay-check-skip" => return ("git-branch", 0x8E8E8E),
        "cargo.lock" | "package-lock.json" | "yarn.lock" | "pnpm-lock.yaml" | "gradle.lockfile" => return ("lock", 0xCBA85A),
        "dockerfile" | "makefile" | "justfile" => return ("file-config", 0x9A9A9A),
        "license" | "licence" | "notice" => return ("file-text", 0x8E8E8E),
        _ if lower.starts_with(".env") => return ("key", 0xE5B454),
        _ => {}
    }
    match extension {
        "rs" => ("settings", 0xD8A27A),
        "kt" | "kts" | "java" | "gradle" => ("file-kotlin", 0xB392F0),
        "py" | "pyi" => ("file-python", 0x6CB6FF),
        "c" | "h" | "cc" | "cpp" | "hpp" | "cxx" => ("file-cpp", 0x6F9BEF),
        "ts" | "tsx" => ("file-ts", 0x5AA9E6),
        "js" | "jsx" | "mjs" | "cjs" => ("file-js", 0xE5C453),
        "sh" | "bash" | "zsh" | "fish" | "ps1" | "bat" => ("file-shell", 0x7FC98F),
        "html" | "htm" | "svelte" | "vue" | "astro" | "xml" => ("file-web", 0xE58A5C),
        "css" | "scss" | "sass" | "less" => ("file-style", 0xD48CCB),
        "json" | "jsonl" | "json5" | "ron" => ("file-braces", 0xE5C453),
        "toml" | "yaml" | "yml" | "ini" | "conf" | "cfg" | "properties" | "editorconfig" | "desktop" => ("file-config", 0x9A9A9A),
        "lock" => ("lock", 0xCBA85A),
        "md" | "mdx" | "rst" | "adoc" => ("file-markdown", 0x6CB6FF),
        "txt" | "log" => ("file-text", 0x8E8E8E),
        "csv" | "tsv" | "xlsx" | "ods" => ("file-table", 0x7FC98F),
        "sql" | "db" | "sqlite" | "sqlite3" => ("database", 0x7FB6C9),
        "png" | "jpg" | "jpeg" | "gif" | "webp" | "svg" | "ico" | "bmp" | "avif" => ("file-image", 0xA98BD8),
        "mp4" | "mkv" | "webm" | "mov" | "avi" => ("file-video", 0xE57F9A),
        "mp3" | "wav" | "ogg" | "flac" | "opus" | "m4a" => ("file-audio", 0x5FCFC0),
        "ttf" | "otf" | "woff" | "woff2" => ("file-font", 0xC9C9C9),
        "uasset" | "umap" | "blend" | "fbx" | "glb" | "gltf" | "obj" => ("file-asset", 0xE0A458),
        "so" | "a" | "dll" | "exe" | "bin" | "wasm" | "gguf" | "apk" | "aab" => ("cpu", 0xB392F0),
        "zip" | "tar" | "gz" | "xz" | "zst" | "bz2" | "7z" | "rar" | "jar" => ("file-archive", 0xC2A46B),
        "pem" | "key" | "crt" | "p12" | "jks" | "keystore" => ("key", 0xE5B454),
        "go" | "rb" | "php" | "swift" | "lua" | "zig" | "cs" | "scala" | "ex" | "exs" | "dart" | "nix" | "proto" | "graphql" | "cmake" => ("file-code", 0xA8A8A8),
        _ => ("file", 0x8E8E8E),
    }
}

#[cfg(test)]
mod tests {
    use super::of;

    #[test]
    fn a_file_is_known_by_its_name_first_and_its_ending_second() {
        assert_eq!(of("crates/relay-core/src/check.rs").0, "settings");
        assert_eq!(of("Cargo.lock").0, "lock");
        assert_eq!(of("apps/web/package-lock.json").0, "lock");
        assert_eq!(of(".gitignore").0, "git-branch");
        assert_eq!(of("deploy/.env.production").0, "key");
        assert_eq!(of("README.MD").0, "file-markdown");
        assert_eq!(of("a.b/c").0, "file", "a dot in a folder's name is no ending");
        assert_eq!(of("notes").0, "file");
    }
}
