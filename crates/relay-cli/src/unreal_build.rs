//! What a failed build says, cut down to what to fix. One missing include makes clang print the
//! same mistake from every file and generated header that meets it: the reply was 20 KB for one
//! cause. Here an error is told once, the project's own lines before the engine's, with what the
//! engine's headers say is missing (the include, the Build.cs module).

use crate::unreal_api::Code;
use regex::Regex;
use std::path::Path;

/// Errors told in full; more than these are nearly always consequences.
const SHOWN: usize = 10;

pub struct Digest {
    pub errors: Vec<String>,
    /// Errors left out: the same cause seen from other files, or past `SHOWN`.
    pub more: usize,
    pub hints: Vec<String>,
}

struct Found {
    at: String,
    own: bool,
    message: String,
    code: String,
    /// The compile step it came out of.
    step: usize,
}

pub fn digest(text: &str, project: &Path, code: impl FnOnce() -> Code) -> Digest {
    // clang `file:line:col: error: …`, MSVC and UnrealHeaderTool `file(line): error C1234: …`.
    let place = Regex::new(r"^(?P<file>(?:[A-Za-z]:)?[^:(]+?)(?::(?P<l>\d+):\d+|\((?P<m>\d+)(?:,\d+)?\))\s*:\s*(?:fatal )?[Ee]rror(?: \w+)?\s*:\s*(?P<what>.*)$").unwrap();
    let step = Regex::new(r"^\[\d+/\d+\]").unwrap();
    let link = Regex::new(r"(?:undefined symbol: |undefined reference to |unresolved external symbol )(?P<what>.*)$").unwrap();
    let tool = Regex::new(r"(?i)^\s*(?:\w+:\s+)?(?:error|fatal)\b(?: \w+)?\s*:").unwrap();
    let root = project.to_string_lossy();
    let lines: Vec<&str> = text.lines().collect();
    let (mut found, mut now): (Vec<Found>, usize) = (Vec::new(), 0);
    let mut total = 0;
    for (n, line) in lines.iter().enumerate() {
        if step.is_match(line) { now += 1; continue; }
        let line = line.trim_end();
        let (at, own, message, said) = if let Some(c) = place.captures(line) {
            let file = c["file"].replace(&*root, "");
            let own = file.len() < c["file"].len() && !file.contains("/Intermediate/");
            let number = c.name("l").or(c.name("m")).map_or("", |m| m.as_str());
            // clang prints the line of code below, as `  12 | …`.
            let said = lines.get(n + 1).and_then(|l| l.split_once(" | ")).filter(|(a, _)| a.trim().parse::<u32>().is_ok()).map_or("", |(_, code)| code.trim());
            (format!("{}:{number}", file.trim_start_matches('/')), own, c["what"].to_string(), said.to_string())
        } else if let Some(c) = link.captures(line) {
            ("link".to_string(), true, format!("undefined symbol: {}", c["what"].trim()), String::new())
        } else if tool.is_match(line) || line.starts_with("Unable to ") || line.contains("Could not find definition for module") {
            (String::new(), true, line.trim().to_string(), String::new())
        } else {
            continue;
        };
        total += 1;
        // One line of code is one mistake, however many errors clang makes of it.
        if found.iter().any(|f| !at.is_empty() && at != "link" && f.at == at || f.at == at && f.message == message) { continue; }
        found.push(Found { at, own, message, code: said, step: now });
    }
    // An engine or generated file is where a mistake in the project's own code shows.
    let cause: Vec<usize> = found.iter().filter(|f| f.own).map(|f| f.step).collect();
    let mut kept: Vec<&Found> = found.iter().filter(|f| f.own || !cause.contains(&f.step) && cause.is_empty()).collect();
    if kept.is_empty() { kept = found.iter().collect(); }
    kept.truncate(SHOWN);
    let errors = kept.iter().map(|f| {
        let mut out = if f.at.is_empty() { f.message.clone() } else { format!("{}: {}", f.at, f.message) };
        if !f.code.is_empty() { out.push_str(&format!("\n    {}", f.code)); }
        out
    }).collect::<Vec<_>>();
    let hints = hints(&kept, project, code);
    Digest { more: total - errors.len().min(total), errors, hints }
}

/// What the headers say about the names the compiler did not know.
fn hints(kept: &[&Found], project: &Path, code: impl FnOnce() -> Code) -> Vec<String> {
    let mut names: Vec<String> = Vec::new();
    let mut files: Vec<String> = Vec::new();
    let unknown = [r"incomplete (?:result )?type '(?:class |struct |const )*(\w+)", r"unknown type name '(\w+)'", r"undeclared identifier '(\w+)'", r"undefined symbol: (?:\w+ )*(\w+)::", r"forward (?:class|struct) '(\w+)'", r"member access into incomplete type '(?:class |struct )?(\w+)'"].map(|re| Regex::new(re).unwrap());
    let no_member = Regex::new(r"no member named '(\w+)' in '(\w+)'").unwrap();
    let no_file = Regex::new(r"'([^']+\.h)' file not found|include file: '([^']+\.h)'").unwrap();
    for f in kept {
        for re in &unknown {
            if let Some(c) = re.captures(&f.message) { names.push(c[1].to_string()); }
        }
        if let Some(c) = no_member.captures(&f.message) { names.push(format!("{}::{}", &c[2], &c[1])); }
        if let Some(c) = no_file.captures(&f.message) {
            files.push(c.get(1).or(c.get(2)).unwrap().as_str().to_string());
        }
    }
    names.dedup();
    if names.is_empty() && files.is_empty() { return Vec::new(); }
    let code = code();
    let rules = build_rules(project);
    let mut out: Vec<String> = Vec::new();
    for file in files {
        let Some(header) = code.header(&file) else { continue };
        let needs = code.needs(&header);
        if let (Some(include), Some(module)) = (needs.include, needs.module) {
            out.push(format!("{file}: #include \"{include}\"{}", module_note(&module, needs.plugin.as_deref(), needs.plugin_on, &rules)));
        }
    }
    for name in names.into_iter().take(8) {
        if let Some((owner, member)) = name.split_once("::") {
            if let Err(error) = code.tell(&name, None, false) {
                if let Some((_, near)) = error.to_string().split_once("Near: ") { out.push(format!("{owner} has no {member}; near: {near}")); }
            }
            continue;
        }
        let Some(place) = code.find(&name).into_iter().next() else { continue };
        let needs = code.needs(place.file());
        if let (Some(include), Some(module)) = (needs.include, needs.module) {
            out.push(format!("{name}: #include \"{include}\"{}", module_note(&module, needs.plugin.as_deref(), needs.plugin_on, &rules)));
        }
    }
    out.sort();
    out.dedup();
    out
}

fn module_note(module: &str, plugin: Option<&str>, on: bool, rules: &str) -> String {
    let mut out = String::new();
    if !rules.contains(&format!("\"{module}\"")) && !rules.contains(&format!("{module}.Build.cs")) {
        out.push_str(&format!(", and add \"{module}\" to the Build.cs"));
    }
    if let Some(plugin) = plugin.filter(|_| !on) { out.push_str(&format!(", and enable the plugin {plugin} in the .uproject")); }
    out
}

/// Every Build.cs of the project in one text, with their names.
fn build_rules(project: &Path) -> String {
    fn walk(dir: &Path, depth: usize, out: &mut String) {
        for entry in std::fs::read_dir(dir).into_iter().flatten().flatten() {
            let (path, name) = (entry.path(), entry.file_name().to_string_lossy().into_owned());
            if path.is_dir() && depth < 6 && !matches!(name.as_str(), "Content" | "Intermediate" | "Binaries") {
                walk(&path, depth + 1, out);
            } else if name.ends_with(".Build.cs") {
                out.push_str(&name);
                out.push_str(&std::fs::read_to_string(&path).unwrap_or_default().lines().filter(|l| !l.trim_start().starts_with("//")).collect::<Vec<_>>().join("\n"));
            }
        }
    }
    let mut out = String::new();
    for dir in ["Source", "Plugins"] { walk(&project.join(dir), 0, &mut out); }
    out
}

#[cfg(test)]
mod tests {
    use super::*;

    const FAILED: &str = "Building GameEditor...
[1/3] Compile A.cpp
/g/Source/Game/A.h:15:26: error: variable has incomplete type 'class FOO_API'
   15 | class FOO_API UThing : public UObject
      |               ^
/g/Source/Game/A.h:15:50: error: expected ';' after top level declarator
/ue/Engine/Source/Runtime/Core/Public/Templates/IsAbstract.h:12:17: error: incomplete type 'UThing' used in type trait expression
/g/Intermediate/Build/Inc/A.gen.cpp:82:5: error: incomplete type 'UThing' named in nested name specifier
[2/3] Compile B.cpp
/g/Source/Game/A.h:15:26: error: variable has incomplete type 'class FOO_API'
/g/Source/Game/B.cpp:9:3: error: member access into incomplete type 'APawn'
    9 |   P->Jump();
/g/Source/Game/B.cpp:10:3: fatal error: 'Walks.h' file not found
12 errors generated.
[3/3] Link
ld.lld: error: undefined symbol: AWalker::Go()
>>> referenced by B.cpp
Result: Failed (OtherCompilationError)
";

    #[test]
    fn one_cause_is_told_once_with_what_is_missing() {
        let root = tempfile::tempdir().unwrap();
        let write = |path: &str, text: &str| {
            let path = root.path().join(path);
            std::fs::create_dir_all(path.parent().unwrap()).unwrap();
            std::fs::write(path, text).unwrap();
        };
        write("ue/Engine/Source/Runtime/Engine/Engine.Build.cs", "");
        write("ue/Engine/Source/Runtime/Engine/Classes/GameFramework/Pawn.h", "class APawn\n{\n};\n");
        write("ue/Engine/Plugins/Runtime/Walks/Walks.uplugin", "{}");
        write("ue/Engine/Plugins/Runtime/Walks/Source/Walks/Walks.Build.cs", "");
        write("ue/Engine/Plugins/Runtime/Walks/Source/Walks/Public/Walks.h", "class AWalker\n{\n};\n");
        write("g/Source/Game/Game.Build.cs", "\"Engine\"\n//\"Walks\"\n");
        let game = root.path().join("g");
        let text = FAILED.replace("/g/", &format!("{}/", game.display()));
        let said = digest(&text, &game, || Code::read(&root.path().join("ue"), &game));
        assert_eq!(said.errors, [
            "Source/Game/A.h:15: variable has incomplete type 'class FOO_API'\n    class FOO_API UThing : public UObject",
            "Source/Game/B.cpp:9: member access into incomplete type 'APawn'\n    P->Jump();",
            "Source/Game/B.cpp:10: 'Walks.h' file not found",
            "link: undefined symbol: AWalker::Go()"]);
        assert_eq!(said.more, 4);
        assert_eq!(said.hints, [
            "APawn: #include \"GameFramework/Pawn.h\"",
            "AWalker: #include \"Walks.h\", and add \"Walks\" to the Build.cs, and enable the plugin Walks in the .uproject",
            "Walks.h: #include \"Walks.h\", and add \"Walks\" to the Build.cs, and enable the plugin Walks in the .uproject"]);
    }

    #[test]
    fn errors_of_the_build_tool_itself_are_kept() {
        let said = digest("ERROR: Unable to find plugin 'Foo' (referenced via Game.uproject).\nResult: Failed (OtherCompilationError)\n", Path::new("/g"), || unreachable!());
        assert_eq!((said.errors.len(), said.more), (1, 0));
        let engine = digest("/ue/Engine/X.h:1:1: error: boom\n", Path::new("/g"), || unreachable!());
        assert_eq!(engine.errors, ["ue/Engine/X.h:1: boom"], "an error only the engine's files show is still told");
    }
}
