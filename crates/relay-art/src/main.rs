//! `relay-art`: the daemon, its MCP server and a CLI with the same calls.
//!
//!   relay-art build <recipe> [asset ...]        relay-art check <recipe|file.glb>
//!   relay-art query <recipe> '<q as JSON>'      relay-art where <recipe> <x> <y> <z>
//!   relay-art view <recipe> <asset> [--overlay materials|wear|dirt|parts|textured|uv|maps|...] [--views sheet|front|side|top|solid] [--size N]
//!                  [--turn DEG --tilt DEG] [--zoom N] [--at X,Y,Z]
//!   relay-art diff <a> <b> [--picture]          relay-art export <recipe> <dir> [asset ...] [--godot]
//!                  [--accept '[{"check", "of", "why"}]']
//!   relay-art rig <file|recipe> [more ..]       relay-art film <file|recipe> [more ..]      more: clip=Walk size=400, or one JSON object
//!   relay-art convert <file|recipe> <out.glb> [more ..]
//!   relay-art render <recipe|file> [more ..]    finished pictures (relay-art spec render)
//!   relay-art match <recipe|file> '{"reference": "x.png"}'   relay-art review|brief|snap <recipe> [more ..]
//!   relay-art show <recipe|file> [more ..]      into the window's Viewport tab (relay-art spec show)
//!   relay-art grain <dir> [--pictures]          the fine tiles of the ready materials for an engine: one array of textures
//!   relay-art effect <kind> [more ..]           smoke, fire, a blast: a sheet of frames for a game (relay-art spec atmosphere)
//!   relay-art spec [topic]                      relay-art stats | stop [force=true]
//!   relay-art serve [--idle-secs N]             relay-art mcp
//!
//! `--root DIR` (default: the current folder) is the worktree every path is inside. `--local`
//! runs the call in this process instead of the daemon. Answers are one line of JSON; `--pretty`
//! spreads them out. It exits 1 when the call failed, or a model it built failed a check.

use relay_art::daemon::{self, Client, Options};
use relay_art::service::Service;
use serde_json::{json, Value};
use std::path::PathBuf;
use std::process::ExitCode;

/// What more a call is told: `{"clip": "Walk"}`, or `clip=Walk size=400 times=[0,.5]`.
fn more(words: &[String]) -> Option<Value> {
    match words {
        [one] if one.trim_start().starts_with('{') => serde_json::from_str::<Value>(one).ok().filter(Value::is_object),
        all => all.iter().map(|w| {
            let (k, v) = w.split_once('=').filter(|(k, _)| !k.is_empty() && k.chars().all(|c| c.is_alphanumeric() || c == '_'))?;
            // A number may begin with its point, as in a recipe.
            let v = serde_json::from_str(v).or_else(|_| v.parse::<f64>().map(|n| json!(n))).unwrap_or_else(|_| json!(v));
            Some((k.to_string(), v))
        }).collect::<Option<serde_json::Map<_, _>>>().map(Value::Object),
    }
}

fn usage() -> ExitCode {
    eprintln!("{}", include_str!("main.rs").lines().skip(2).take_while(|l| l.starts_with("//!")).map(|l| l.trim_start_matches("//!").trim_start_matches(' ')).collect::<Vec<_>>().join("\n"));
    ExitCode::from(2)
}

fn main() -> ExitCode {
    relay_art::mem::tidy();
    let mut args: Vec<String> = std::env::args().skip(1).collect();
    let mut flag = |name: &str| -> bool {
        match args.iter().position(|a| a == name) {
            Some(i) => {
                args.remove(i);
                true
            }
            None => false,
        }
    };
    let (local, pretty, picture, force, pictures) = (flag("--local"), flag("--pretty"), flag("--picture"), flag("--force"), flag("--pictures"));
    let engine = if flag("--godot") { "godot" } else { "unreal" };
    let mut opt = |name: &str| -> Option<String> {
        let i = args.iter().position(|a| a == name)?;
        args.remove(i);
        (i < args.len()).then(|| args.remove(i))
    };
    let root = opt("--root").map(PathBuf::from).unwrap_or_else(|| std::env::current_dir().unwrap_or_default());
    let (overlay, views, size, idle) = (opt("--overlay"), opt("--views"), opt("--size"), opt("--idle-secs"));
    let accept = match opt("--accept").map(|t| serde_json::from_str::<Value>(&t)).transpose() {
        Ok(a) => a,
        Err(e) => {
            eprintln!("--accept is JSON, such as '[{{\"check\": \"poke\", \"of\": \"Robe\", \"why\": \"...\"}}]': {e}");
            return ExitCode::from(2);
        }
    };
    let eye = ["turn", "tilt", "zoom", "at"].map(|n| (n, opt(&format!("--{n}"))));
    let Some(cmd) = args.first().cloned() else { return usage() };
    let mut rest: Vec<String> = args[1..].to_vec();
    let root_s = match root.canonicalize() {
        Ok(r) => r.to_string_lossy().to_string(),
        Err(e) => {
            eprintln!("--root {}: {e}", root.display());
            return ExitCode::from(2);
        }
    };
    let req = match cmd.as_str() {
        "serve" => {
            let mut o = Options::default();
            if let Some(s) = idle.and_then(|s| s.parse().ok()) {
                o.idle = std::time::Duration::from_secs(s);
            }
            return match daemon::serve(o) {
                Ok(()) => ExitCode::SUCCESS,
                Err(e) => {
                    eprintln!("relay-art serve: {e}");
                    ExitCode::from(1)
                }
            };
        }
        "mcp" => return if relay_art::mcp::serve(root).is_ok() { ExitCode::SUCCESS } else { ExitCode::from(1) },
        "spec" => json!({"op": "spec", "topic": rest.first().cloned().unwrap_or_default()}),
        "stats" => json!({"op": "stats"}),
        "stop" => {
            let Some(mut r) = more(&rest).filter(|r| r.as_object().is_some_and(|o| o.keys().all(|k| k == "force"))) else {
                eprintln!("stop takes force=true, which ends what is being made for other folders too");
                return ExitCode::from(2);
            };
            if force { r["force"] = json!(true) }
            r["op"] = json!("shutdown");
            r
        }
        "build" if !rest.is_empty() => json!({"op": "build", "recipe": rest[0], "assets": rest[1..]}),
        "check" if !rest.is_empty() => json!({"op": "check", "path": rest[0]}),
        "query" if rest.len() == 2 => match serde_json::from_str::<Value>(&rest[1]) {
            Ok(q) => json!({"op": "query", "recipe": rest[0], "q": q}),
            Err(e) => {
                eprintln!("the query is JSON, such as '{{\"bbox\": \"SM_Knob\"}}': {e}");
                return ExitCode::from(2);
            }
        },
        "where" if rest.len() == 4 => {
            let p: Vec<f64> = rest[1..].iter().filter_map(|s| s.parse().ok()).collect();
            json!({"op": "where", "recipe": rest[0], "point": p})
        }
        "view" if rest.len() >= 2 => {
            let mut r = json!({"op": "view", "recipe": rest[0], "asset": rest[1]});
            if let Some(o) = overlay {
                r["overlay"] = json!(o);
            }
            if let Some(v) = views {
                r["views"] = json!(v);
            }
            if let Some(s) = size.and_then(|s| s.parse::<u64>().ok()) {
                r["size"] = json!(s);
            }
            for (n, v) in eye {
                let v: Vec<f64> = v.iter().flat_map(|v| v.split(',')).filter_map(|x| x.trim().parse().ok()).collect();
                match v[..] {
                    [] => {}
                    [x] => r[n] = json!(x),
                    _ => r[n] = json!(v),
                }
            }
            r
        }
        "rig" | "film" | "convert" | "render" | "effect" | "match" | "trace" | "review" | "brief" | "snap" | "show" if !rest.is_empty() => {
            // What more a call takes is the tool's own arguments, as one object.
            let at = if cmd == "convert" { 2 } else { 1 };
            // A word alone is a picture's, a clip's or an effect's own name.
            let named = |w: &String| !w.is_empty() && !w.contains(['=', '{']);
            let one = if cmd == "render" { rest.get(at).filter(|w| named(w)).cloned() } else { None };
            if let Some(n) = one { rest[at] = format!("name={n}") }
            let mut r = match more(rest.get(at..).unwrap_or_default()) {
                Some(v) => v,
                None => {
                    eprintln!("what follows is words such as clip=Walk size=400 times=[0,.5], or one JSON object, such as '{{\"clip\": \"Walk\"}}'");
                    return ExitCode::from(2);
                }
            };
            r["op"] = json!(cmd);
            r[if cmd == "effect" { "kind" } else { "path" }] = json!(rest[0]);
            if let Some(o) = rest.get(1).filter(|_| cmd == "convert") {
                r["out"] = json!(o);
            }
            r
        }
        "grain" if rest.len() == 1 => json!({"op": "grain", "dir": rest[0], "pictures": pictures}),
        "diff" if rest.len() == 2 => json!({"op": "diff", "a": rest[0], "b": rest[1], "picture": picture}),
        "export" if rest.len() >= 2 => json!({"op": "export", "recipe": rest[0], "dir": rest[1], "assets": rest[2..], "accept": accept, "force": force, "engine": engine}),
        _ => return usage(),
    };
    let mut req = req;
    req["root"] = json!(root_s);
    let roots = relay_art::service::write_roots_from_env();
    if !roots.is_empty() {
        req["write_roots"] = json!(roots);
    }
    let answer = if local {
        if req["op"] == "shutdown" {
            json!({"ok": true})
        } else {
            // What fell, grew and was painted once need not be again for a call that has no daemon.
            let disk = relay_art::cache::Cache::default_disk();
            disk.iter().for_each(|d| { relay_art::fx::maps::keep_in(d.clone()); relay_art::cloth::keep_in(d.clone()) });
            relay_art::tex::shelf::keep_in(disk.clone(), relay_art::tex::shelf::WORTH_MS);
            let _now = relay_art::now::Local::start(&root, &req);
            Service::new(relay_art::engine::Engine::new(relay_art::cache::Cache::new(relay_art::shelf::room(1 << 30, 8), disk))).handle(&req)
        }
    } else if req["op"] == "shutdown" && std::os::unix::net::UnixStream::connect(daemon::socket_path()).is_err() {
        json!({"ok": true, "stopping": false, "message": format!("no daemon is at work at {}", daemon::socket_path().display())})
    } else {
        // A daemon that stopped between the connect and the call (idle, or replaced by a new build)
        // is started again once.
        let once = || Client::connect().and_then(|mut c| {
            let mut a = c.call_told(req.clone(), |now, secs| eprintln!("relay-art: {secs} s: {now}"))?;
            if a["stopping"] == true { a["ended"] = json!(c.ended()) }
            Ok(a)
        });
        // One that was ended in the middle of its work would be again.
        match once().or_else(|e| if e.kind() == std::io::ErrorKind::Interrupted { Err(e) } else { once() }) {
            Ok(a) => a,
            Err(e) => {
                eprintln!("relay-art: {e}");
                return ExitCode::from(1);
            }
        }
    };
    if pretty {
        println!("{}", serde_json::to_string_pretty(&answer).unwrap_or_default());
    } else if let Some(text) = answer.get("text").and_then(Value::as_str) {
        println!("{text}");
    } else {
        println!("{answer}");
    }
    // Its answer is out: what is kept for the next call is written to the end.
    if local {
        let _ = std::io::Write::flush(&mut std::io::stdout());
        relay_art::shelf::settled();
    }
    // A build in which a model failed its checks answers, and is still no build to go on with.
    if answer["ok"] == true && answer["failed"].as_u64().unwrap_or(0) == 0 { ExitCode::SUCCESS } else { ExitCode::from(1) }
}
