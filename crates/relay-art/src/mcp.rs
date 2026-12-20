//! `relay-art mcp`: the eight art_* tools over MCP's stdio JSON-RPC, each one call to the daemon
//! with the server's worktree as root. art_view returns the picture itself as an image.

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
    vec![
        tool("art_spec", "The recipe API and these tools, under 1,500 tokens. Read once before writing a recipe. topic: core, checks, layout or perf.", json!({"topic": {"type": "string"}}), &[]),
        tool("art_build", "Builds a recipe's assets through the cache and checks them: one line per asset (ok, tris, cached, ms), failures with the recipe line and the fix.", json!({"recipe": recipe, "assets": assets}), &["recipe"]),
        tool("art_check", "Game checks on a recipe or on any .glb in the worktree.", json!({"path": {"type": "string"}}), &["path"]),
        tool("art_query", "Numbers instead of pictures. q is one of {\"bbox\": asset}, {\"clearance\": [a, b]}, {\"section\": [asset, z]}, {\"ray\": {\"from\": [x,y,z], \"dir\": [x,y,z]}}, {\"at\": [x,y,z]}, {\"layout\": true}.", json!({"recipe": recipe, "q": {"type": "object"}}), &["recipe", "q"]),
        tool("art_where", "Which recipe line made the surface nearest a point (metres, Z up, level space when the recipe places things).", json!({"recipe": recipe, "point": {"type": "array", "items": {"type": "number"}}}), &["recipe", "point"]),
        tool("art_view", "A picture of one asset: a 2x2 sheet (front, side, top, three-quarter) by default. overlay: materials, wear, dirt or parts. About 790 tokens at 768 px; use art_query first.", json!({"recipe": recipe, "asset": {"type": "string"}, "overlay": {"type": "string"}, "views": {"type": "string"}, "size": {"type": "integer"}, "turn": {"type": "number"}, "tilt": {"type": "number"}}), &["recipe", "asset"]),
        tool("art_diff", "What changed between two recipe files, per asset; picture=true adds a before/after sheet with changed pixels marked.", json!({"a": {"type": "string"}, "b": {"type": "string"}, "picture": {"type": "boolean"}}), &["a", "b"]),
        tool("art_export", "Writes .glb files for UE5 (UCX_ collision included) and manifest.json into dir, all or nothing; refuses when a check fails unless force.", json!({"recipe": recipe, "dir": {"type": "string"}, "assets": assets, "force": {"type": "boolean"}}), &["recipe", "dir"]),
    ]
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
                Some(json!({"protocolVersion": v, "capabilities": {"tools": {}}, "serverInfo": {"name": "relay-art", "title": "Relay art", "version": env!("CARGO_PKG_VERSION")}, "instructions": "Read art_spec once, then build, query and check before you look."}))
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
                        let answer = client.as_mut().map(|c| c.call(req.clone())).unwrap_or_else(|| Err(std::io::Error::other("relay-art daemon not reachable")));
                        let answer = match answer {
                            Ok(a) => a,
                            Err(_) => {
                                // One reconnect: the daemon may have stopped when idle.
                                client = Client::connect().ok();
                                match client.as_mut().map(|c| c.call(req)) {
                                    Some(Ok(a)) => a,
                                    _ => json!({"ok": false, "error": {"message": "relay-art daemon not reachable"}}),
                                }
                            }
                        };
                        let mut content = vec![json!({"type": "text", "text": answer.to_string()})];
                        if name == "art_view" && answer["ok"] == true {
                            if let Some(p) = answer["path"].as_str() {
                                if let Ok(bytes) = std::fs::read(PathBuf::from(&root).join(p)) {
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
