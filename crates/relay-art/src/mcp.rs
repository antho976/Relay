//! `relay-art mcp`: the art_* tools over MCP's stdio JSON-RPC, each one call to the daemon
//! with the server's worktree as root. art_view, art_film and art_render return the picture itself as an image.

use crate::daemon::Client;
use serde_json::{json, Value};
use std::io::{BufRead, Write};
use std::path::PathBuf;

const PROTOCOLS: &[&str] = &["2026-07-28", "2025-11-25", "2025-06-18"];

fn tool(name: &str, description: &str, props: Value, required: &[&str]) -> Value {
    json!({"name": name, "description": description, "inputSchema": {"type": "object", "properties": props, "required": required, "additionalProperties": false}})
}

pub fn tools() -> Vec<Value> {
    let recipe = json!({"type": "string", "description": "Recipe file (.star), relative to the worktree"});
    let assets = json!({"type": "array", "items": {"type": "string"}, "description": "Asset names; all when left out"});
    let path = json!({"type": "string", "description": "A .glb, an .fbx or a recipe, relative to the worktree"});
    let figure = json!({"type": "string", "description": "Which figure of a recipe; not needed when there is one"});
    let numbers = json!({"type": "array", "items": {"type": "number"}});
    vec![
        tool("art_spec", &format!("The recipe API and these tools, under 1,500 tokens: read once before writing a recipe. New to it: topic start, a person and a prop whole. Each topic before that kind of work; core says what each costs. topic: {}.", crate::spec::TOPICS), json!({"topic": {"type": "string"}}), &[]),
        tool("art_build", "Builds a recipe's assets and figures through the cache and checks them: one line per asset or clip (ok, tris, cached, ms), failures with the recipe line and the fix.", json!({"recipe": recipe, "assets": assets}), &["recipe"]),
        tool("art_check", "Game checks on a recipe or on any .glb in the worktree.", json!({"path": {"type": "string"}}), &["path"]),
        tool("art_query", "Numbers instead of pictures. q is one of {\"bbox\": asset}, {\"clearance\": [a, b]}, {\"section\": [asset, z]}, {\"ray\": {\"from\": [x,y,z], \"dir\": [x,y,z]}}, {\"at\": [x,y,z]}, {\"layout\": true}, {\"physics\": asset} (mass, tipping; true: does the level hold); and of parts and bodies {\"parts\": asset}, {\"sizes\": figure}, {\"fit\": [a, b]}, {\"sweep\": [a, b], \"clip\"}, {\"sym\": asset}, {\"see\": part, \"turn\"} (art_spec topic review).", json!({"recipe": recipe, "q": {"type": "object"}}), &["recipe", "q"]),
        tool("art_where", "Which recipe line made the surface nearest a point (metres, Z up, level space when the recipe places things).", json!({"recipe": recipe, "point": {"type": "array", "items": {"type": "number"}}}), &["recipe", "point"]),
        tool("art_view", "A picture of one asset: a 2x2 sheet (front, side, top, three-quarter) by default. overlay: materials, wear, dirt or parts; one that texture() paints also textured (lit, its default), clay, checker, uv, maps, or one map: color, normal, orm, ao, rough, metal, height, edge. zoom and at look closer. A tex.tile by its name too, and an effect: four moments of it. About 790 tokens at 768 px; use art_query first.", json!({"recipe": recipe, "asset": {"type": "string"}, "overlay": {"type": "string"}, "views": {"type": "string"}, "size": {"type": "integer"}, "turn": {"type": "number"}, "tilt": {"type": "number"}, "zoom": {"type": "number"}, "at": {"type": "array", "items": {"type": "number"}, "description": "The point in the middle of the picture"}}), &["recipe", "asset"]),
        tool("art_diff", "What changed between two recipe files, per asset; b \"HEAD\" (git's) or \"snap\" (the last art_snap) compares one recipe with itself before; picture=true adds a before/after sheet with changed pixels marked.", json!({"a": {"type": "string"}, "b": {"type": "string"}, "picture": {"type": "boolean"}}), &["a", "b"]),
        tool("art_export", "Writes .glb files and manifest.json into dir, all or nothing; refuses while a check fails that accept does not name with a reason (the manifest, and ue_film's answer, repeat it). engine: unreal (UCX_ collision, the default) or godot (into its project: the next import gives each model its materials, collision, clips with events, sockets, ragdoll and blend space; what was changed there is kept).", json!({"recipe": recipe, "dir": {"type": "string"}, "assets": assets, "engine": {"type": "string", "enum": ["unreal", "godot"]}, "accept": {"type": "array", "description": "Failing checks to leave as they are, each by itself; mend them first", "items": {"type": "object", "properties": {"check": {"type": "string"}, "of": {"type": "string", "description": "Which, when it fails in several places: a model, a clip, a garment"}, "why": {"type": "string", "description": "What a player sees of it, and why it may stay"}}, "required": ["check", "why"], "additionalProperties": false}}}), &["recipe", "dir"]),
        tool("art_rig", "What a character or anything with bones is, and what is wrong with it: a .glb, an .fbx or a recipe's figure. Bones, weights, size, sides, and a line a clip. With clip: that clip measured (feet that slide or sink, joints that jump or bend the wrong way, hands inside the body, a loop that does not meet, the ground speed). bones + times: where those bones are. contacts: [{\"a\": \"hand_r\", \"b\": \"grip+0,0.02,0\", \"from\": s, \"to\": s, \"within\": m}].", json!({"path": path, "figure": figure, "clip": {"type": "string"}, "bones": {"type": "array", "items": {"type": "string"}}, "times": numbers, "contacts": {"type": "array", "items": {"type": "object"}}, "timing": {"type": "boolean", "description": "With clip: when each part starts, peaks and stops, as a chart in text, and its events"}, "tree": {"type": "boolean", "description": "Every bone, when there are more than 90"}}), &["path"]),
        tool("art_film", "A clip in clay, to judge a move by: a strip of its frames at one scale with the floor and the clip's scene drawn, a row a view (painted and lit: art_render with sheet or video). paint: materials, weights or bones. trails: bones whose path is drawn. follow keeps a travelling body in the middle. rest=true or no clip: the figure standing. figure may name an effect: its loop.", json!({"path": path, "figure": figure, "clip": {"type": "string"}, "frames": {"type": "integer"}, "times": numbers, "between": numbers, "views": {"type": "array", "items": {"type": "string"}, "description": "front, side, top, back, solid, or degrees round it: 40, or 60/-30 from below"}, "paint": {"type": "string"}, "trails": {"type": "array", "items": {"type": "string"}, "description": "Bones; \"grip_r.tip\" is a blade's swoosh"}, "onion": {"type": "boolean", "description": "All its frames over each other in one picture"}, "near": {"description": "Close up on a bone: \"hand_r\", \"head\", or [bone, metres]"}, "follow": {"type": "boolean"}, "rest": {"type": "boolean"}, "video": {"type": "boolean", "description": "Also as an .mp4"}, "shutter": {"type": "number", "description": "Blur what moves: how much of a frame the lens is open, .5 as in a film"}, "size": {"type": "integer", "description": "Pixels of one picture, 260"}, "out": {"type": "string", "description": "Where to write it, a .png (with video a .mp4); .relay-art/views when left out"}}), &["path"]),
        tool("art_render", "A finished picture, path traced: real light, glass, soft shadows, a clear background. For menu art, icons, sprites and promo pictures. path: a recipe (its render(..) by name, or `of` an asset) or a .glb/.fbx. Everything else is render()'s options (art_spec topic render): of, light, lights, env, camera, size, sizes, mats, floor, background, tone, exposure, bloom, sheet, out; and topic atmosphere: mood (saint, hero, forge, moonlit, crypt, battle: a whole look in a word), haze, smoke, rays, motes, halo, grade; topic effects: orbs, beams, lightning, auras, trails; draft=true for a quick look, video=true for an .mp4. Answers with noise, how much the subject covers, what is burnt out, and findings to act on.", and(json!({"crop": {"type": "array", "items": {"type": "number"}, "description": "[left, top, wide, high], pixels of size or shares: only that part"}, "zoom": {"type": "number", "description": "crop drawn this many times finer"}, "beside": {"type": "string", "description": "A reference picture: its same part is shown at the left"}, "mood": {"type": "string"}, "haze": {}, "fog": {}, "smoke": {}, "motes": {}, "halo": {}, "rays": {}, "vignette": {"type": "number"}, "grade": {}, "draft": {"type": "boolean", "description": "A look in a second"}, "video": {}, "relief": {}, "exact": {"type": "boolean"}}), json!({"path": path, "name": {"type": "string"}, "of": {}, "light": {}, "lights": {"type": "array", "items": {"type": "object"}}, "env": {}, "camera": {}, "size": {}, "sizes": {"type": "array", "items": {"type": "integer"}}, "mats": {"type": "object"}, "floor": {}, "background": {}, "tone": {"type": "string"}, "exposure": {"type": "number"}, "bloom": {"type": "number"}, "sheet": {"type": "object"}, "samples": {"type": "integer"}, "noise": {"type": "number"}, "seconds": {"type": "number"}, "seed": {"type": "integer"}, "denoise": {"type": "boolean"}, "caustics": {"type": "boolean"}, "depth": {"type": "integer"}, "glow": {"type": "boolean"}, "bits": {"type": "integer"}, "out": {"type": "string"}, "fresh": {"type": "boolean", "description": "Draw it again though nothing changed"}})), &["path"]),
        tool("art_effect", "Smoke, fire, a blast or a magic swirl for the game, from a real simulation: a flipbook .png with alpha, six way light maps, motion vectors and a .json of what Unreal and Godot need. No recipe. The rest: art_spec topic atmosphere.", json!({"kind": {"type": "string", "enum": crate::fluid::plume::KINDS}, "size": {"type": "integer", "description": "The sheet's longer side, 2048"}, "frames": {"type": "integer"}, "fps": {"type": "number"}, "loop": {"type": "boolean"}, "speed": {"type": "number"}, "color": {}, "fire": {}, "glow": {"type": "number"}, "thick": {"type": "number"}, "wind": {"type": "number"}, "seed": {"type": "integer"}, "sixway": {"type": "boolean"}, "vectors": {"type": "boolean"}, "normal": {"type": "boolean"}, "video": {"type": "boolean"}, "out": {"type": "string"}}), &["kind"]),
        tool("art_show", "Puts a model in front of the person, live, in the Viewport tab of their window, to turn, play, compare and point at parts. No picture comes back. Call it at each real step; what is shown then follows art_build by itself. of: one name or a list, all of the recipe when left out. pins: [{\"on\": part or bone, \"text\"}] or {\"at\": [x,y,z], \"text\"}. before: true opens a before/after slider. More: art_spec topic show.", json!({"path": path, "of": {}, "title": {"type": "string"}, "note": {"type": "string", "description": "One line: what to look at, or what changed"}, "clip": {"type": "string"}, "time": {"type": "number"}, "overlay": {"type": "string"}, "turn": {"type": "number"}, "tilt": {"type": "number"}, "zoom": {"type": "number"}, "at": numbers, "pins": {"type": "array", "items": {"type": "object"}}, "reference": {"type": "string", "description": "A picture in the worktree to hold it against"}, "before": {}}), &["path"]),
        tool("art_convert", "Writes a .glb, an .fbx or a recipe's figure as a .glb with its bones, weights, clips and face shapes. turn: degrees round Z; scale; clips: only these.", json!({"path": path, "out": {"type": "string"}, "figure": figure, "turn": {"type": "number"}, "scale": {"type": "number"}, "clips": {"type": "array", "items": {"type": "string"}}}), &["path", "out"]),
        tool("art_match", "Compares a model with a reference picture (PNG, JPEG, WebP; a sketch or painting on any ground), instead of by eye: finds the subject and the camera, then says by part and in cm what is too wide, short, missing or extra, where colours and fine detail differ, and a score in parts; beside the last match, what got better or worse. One picture: reference, yours from the same camera, differences. Start with this when there is a reference. When it is unsure give landmarks {\"head_top\": [x, y], ..}, box, polygon, mask, or turn and tilt. mine: a finished picture instead of a model. art_spec topic review.", json!({"path": path, "asset": {"type": "string"}, "reference": {"type": "string"}, "landmarks": {"type": "object"}, "box": numbers, "polygon": {"type": "array", "items": numbers}, "mask": {"type": "string"}, "turn": {"type": "number"}, "tilt": {"type": "number"}, "lens": {"type": "number"}, "clip": {"type": "string"}, "time": {"type": "number"}, "against": {"description": "The id of an earlier match, or false"}, "mine": {"type": "string"}}), &["reference"]),
        tool("art_trace", "Copies a design off a picture: lines drawn on the reference become places on the body, for f.line, f.cord, f.panel and at=. The camera is found from joints={\"head\": [x, y], \"upperarm_l\": .., \"hand_r\": ..} (four or more; \"head+0,0,.2\" is a place off one), or said. lines={\"collar\": [[x, y], [x, y, \"!\"], ..]} in the picture's pixels or shares, \"!\" a corner. One picture back: the reference with the body's edge and the lines, and the body with them. Trace on a figure with only its body and suit, before what hangs over them; art_spec topic review.", json!({"path": path, "figure": figure, "reference": {"type": "string"}, "joints": {"type": "object"}, "lines": {"type": "object"}, "camera": {"type": "object"}, "lens": {"type": "number"}, "turn": {"type": "number"}, "clip": {"type": "string"}, "time": {"type": "number"}, "on": {"description": "Parts or materials it lies on; all of it when left out"}, "size": numbers}), &["path"]),
        tool("art_review", "The gate before you call work done: every check there is and what no number of a recipe shows (inside-out faces, flicker, parts through each other over the clips, blurred or flat paint, LODs that jump, wrong size, cost by platform, lost at game size), at most ten findings with what a player sees and the fix, a verdict, and one sheet: all sides, close where it is worst, small as in the game. Look at the sheet too.", json!({"path": path, "asset": {"type": "string"}, "assets": assets, "platform": {"type": "string", "enum": ["mobile", "switch", "console", "pc"]}, "accept": {"type": "array", "items": {"type": "object"}, "description": "As art_export takes it"}}), &["path"]),
        tool("art_brief", "What a piece must be, kept in the worktree (art.brief.json) and checked by art_review; art_export refuses while it is unmet. set: {reference, must: [..], size, tris, clips, score}. met: {must-have: {\"part\" | \"material\" | \"bone\" | \"clip\" | \"region\": name}}, a proof that is there. drop: {must-have: why}. None of them: how it stands.", json!({"path": recipe, "asset": {"type": "string"}, "set": {"type": "object"}, "met": {"type": "object"}, "drop": {"type": "object"}}), &["path"]),
        tool("art_snap", "Remembers what a recipe makes and says what changed since the last time in any of its assets, with before and after pictures; meant: those you changed on purpose, the others are marked not_meant. Before and after an edit of a recipe that makes several things.", json!({"path": recipe, "meant": assets, "label": {"type": "string"}, "against": {"type": "string", "description": "last, HEAD, a label or an id"}, "keep": {"type": "boolean"}}), &["path"]),
    ]
}

/// Two lots of a tool's arguments as one: `json!` reads only so many at once.
fn and(mut a: Value, b: Value) -> Value {
    if let (Some(a), Value::Object(b)) = (a.as_object_mut(), b) {
        a.extend(b);
    }
    a
}

/// The request a tool call becomes.
pub fn request(name: &str, args: &Value, root: &str) -> Option<Value> {
    let op = name.strip_prefix("art_")?;
    let mut req = args.clone();
    if !req.is_object() {
        req = json!({});
    }
    req["op"] = json!(op);
    req["root"] = json!(root);
    let roots = crate::service::write_roots_from_env();
    if !roots.is_empty() {
        req["write_roots"] = json!(roots);
    }
    Some(req)
}

pub fn serve(root: PathBuf) -> std::io::Result<()> {
    let root = root.canonicalize()?.to_string_lossy().to_string();
    let stdin = std::io::stdin();
    let mut out = std::io::stdout();
    let mut client: Option<Client> = None;
    for line in stdin.lock().lines() {
        let line = line?;
        let Ok(msg) = serde_json::from_str::<Value>(&line) else { continue };
        let id = msg.get("id").cloned();
        let result = match msg["method"].as_str() {
            Some("initialize") => {
                let asked = msg.pointer("/params/protocolVersion").and_then(Value::as_str).unwrap_or("");
                let v = PROTOCOLS.iter().find(|p| **p == asked).copied().unwrap_or(PROTOCOLS[2]);
                Some(json!({"protocolVersion": v, "capabilities": {"tools": {}}, "serverInfo": {"name": "relay-art", "title": "Relay art", "version": env!("CARGO_PKG_VERSION")}, "instructions": "Read art_spec once (topics solids, figures and clips before that work), then build, query and check before you look."}))
            }
            Some("tools/list") => Some(json!({"tools": tools()})),
            Some("ping") => Some(json!({})),
            Some("tools/call") => {
                let name = msg.pointer("/params/name").and_then(Value::as_str).unwrap_or("");
                let args = msg.pointer("/params/arguments").cloned().unwrap_or(json!({}));
                Some(match request(name, &args, &root) {
                    None => json!({"content": [{"type": "text", "text": format!("no tool named {name}")}], "isError": true}),
                    Some(req) => {
                        if client.is_none() {
                            client = Client::connect().ok();
                        }
                        // Word of a long one goes to whoever asked for it (`progressToken`).
                        let token = msg.pointer("/params/_meta/progressToken").cloned();
                        let told = move |now: &str, secs: u64| if let Some(t) = &token {
                            let mut out = std::io::stdout().lock();
                            let _ = writeln!(out, "{}", json!({"jsonrpc": "2.0", "method": "notifications/progress", "params": {"progressToken": t, "progress": secs, "message": format!("{secs} s: {now}")}})).and_then(|_| out.flush());
                        };
                        let answer = client.as_mut().map(|c| c.call_told(req.clone(), told.clone())).unwrap_or_else(|| Err(std::io::Error::other("relay-art daemon not reachable")));
                        let answer = match answer {
                            Ok(a) => a,
                            // Ended in the middle of its work, it would be again.
                            Err(e) if e.kind() == std::io::ErrorKind::Interrupted => { client = None; json!({"ok": false, "error": {"message": e.to_string()}}) }
                            Err(_) => {
                                // One reconnect: the daemon may have stopped when idle.
                                client = Client::connect().ok();
                                match client.as_mut().map(|c| c.call_told(req, told)) {
                                    Some(Ok(a)) => a,
                                    _ => json!({"ok": false, "error": {"message": "relay-art daemon not reachable"}}),
                                }
                            }
                        };
                        let mut content = vec![json!({"type": "text", "text": answer.to_string()})];
                        if matches!(name, "art_view" | "art_film" | "art_render" | "art_effect" | "art_match" | "art_trace" | "art_review" | "art_snap") && answer["ok"] == true {
                            if let Some(p) = answer["preview"].as_str().or(answer["path"].as_str()) {
                                if let Ok(bytes) = std::fs::read(PathBuf::from(&root).join(p)) {
                                    // A picture larger than a model takes goes as a smaller copy; the file keeps every pixel.
                                    let bytes = match crate::view::fit(&bytes, crate::view::MCP_SIDE) {
                                        Some((small, w, h)) => {
                                            content.push(json!({"type": "text", "text": format!("The picture is shown here at {w} x {h}; {p} has it at full size.")}));
                                            small
                                        }
                                        None => bytes,
                                    };
                                    content.push(json!({"type": "image", "mimeType": "image/png", "data": crate::service::base64_lite::encode(&bytes)}));
                                }
                            }
                        }
                        json!({"content": content, "isError": answer["ok"] != true})
                    }
                })
            }
            _ => None,
        };
        match (id, result) {
            (Some(id), Some(result)) => writeln!(out, "{}", json!({"jsonrpc": "2.0", "id": id, "result": result}))?,
            (Some(id), None) => writeln!(out, "{}", json!({"jsonrpc": "2.0", "id": id, "error": {"code": -32601, "message": "Method not found"}}))?,
            _ => continue,
        }
        out.flush()?;
    }
    Ok(())
}
